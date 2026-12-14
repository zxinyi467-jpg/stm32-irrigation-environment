// STM32F103C8T6 · 回差控制 + 继电器 + 水泵（寄存器版，不用任何库）
// 前置：土壤传感器 ADC 已读出干值和湿值（空气中 / 插水里两个数）。
// 用之前只改下面 DRY_RAW、WET_RAW 两个数，填你实测的 adc 值。
// 没填（还是 0）时程序判定故障、水泵保持关闭、PC13 快闪，不会乱开泵。
//
// 接线（断电接，接完拍照确认再上电）：
//   土壤传感器：红 VCC->主板 3.3，黑 GND->主板 GND，黄 AOUT->主板 A0（和上一步一样）
//   继电器模块：IN->主板 B0，VCC->MB-102 的 5V（不要用主板供电），GND->共地
//   水泵：5V 电源正极->继电器 COM，继电器 NO->水泵正极，水泵负极->5V 电源负极
//   水泵绝不接主板供电；继电器只负责通断，水泵电流不经过主板。
//
// 测试顺序（别跳步）：
//   1. 先不接水泵，只接继电器：探头悬空（干）应听到继电器吸合声，
//      探头插水里（湿）应断开。Watch 窗口看 humidity / pump_on / fault。
//      如果干湿动作反了，把 RELAY_ACTIVE_LOW 改成 0 再烧一次
//      （不同继电器模块触发电平不一样，这一步就是确认它）。
//   2. 第 1 步对了再接水泵，水泵放水里试，干开湿停。
//
// 逻辑（和简历一致）：湿度 <=30% 开泵，>=45% 停泵，中间保持原状态（回差防抖）；
// 3 次采样取平均；读数超出标定范围（探头脱落/短路）判定故障并停泵；
// 水泵连续运行超过 60 秒强制停泵（防干抽/防漏水时一直浇）。
//
// 工程设置和点灯时一样：只加这一个 main.c + startup 文件，
// 不要加 system_stm32f10x.c；空的 SystemInit 让时钟保持默认 8MHz。
// 注意：这份代码只做过主机语法检查、没有 ARM 工具链预编译，
// Keil 5 是真正的编译检查，报错把原文发回，不要自己改。

void SystemInit(void) { }

#define DRY_RAW 3370          // TODO: 填探头悬空在空气中的实测值（干值，较大的那个）
#define WET_RAW 1947          // TODO: 填探头插进水里的实测值（湿值，较小的那个）
#define RELAY_ACTIVE_LOW 0 // 继电器低电平触发填 1，高电平触发填 0（测试第 1 步确认）

#define RCC_APB2ENR (*(volatile unsigned int *)0x40021018)
#define GPIOA_CRL   (*(volatile unsigned int *)0x40010800)
#define GPIOB_CRL   (*(volatile unsigned int *)0x40010C00)
#define GPIOB_ODR   (*(volatile unsigned int *)0x40010C0C)
#define GPIOC_CRH   (*(volatile unsigned int *)0x40011004)
#define GPIOC_ODR   (*(volatile unsigned int *)0x4001100C)
#define ADC1_SR     (*(volatile unsigned int *)0x40012400)
#define ADC1_CR2    (*(volatile unsigned int *)0x40012408)
#define ADC1_SMPR2  (*(volatile unsigned int *)0x40012410)
#define ADC1_SQR3   (*(volatile unsigned int *)0x40012434)
#define ADC1_DR     (*(volatile unsigned int *)0x4001244C)
#define SYSTICK_CTRL (*(volatile unsigned int *)0xE000E010)
#define SYSTICK_LOAD (*(volatile unsigned int *)0xE000E014)
#define SYSTICK_VAL  (*(volatile unsigned int *)0xE000E018)

volatile unsigned int soil_raw = 0;  // 单次采样原始值
volatile unsigned int soil_avg = 0;  // 3 次平均后的值
volatile int humidity = 0;           // 换算出的湿度百分比 0~100
volatile int pump_on = 0;            // 1=水泵开，0=关
volatile int fault = 0;              // 1=传感器故障/未标定，已停泵

static void delay_ms(unsigned int ms)
{
    while (ms > 0)
    {
        SYSTICK_LOAD = 8000 - 1;     // 8MHz 时钟，8000 个周期 = 1ms
        SYSTICK_VAL = 0;
        SYSTICK_CTRL = 5;            // 使能 + 用处理器时钟
        while ((SYSTICK_CTRL & (1 << 16)) == 0)
        {
        }
        SYSTICK_CTRL = 0;
        ms = ms - 1;
    }
}

static void relay_set(int on)
{
    pump_on = on;
    if (RELAY_ACTIVE_LOW)
    {
        if (on)
            GPIOB_ODR = GPIOB_ODR & ~(1 << 0);   // PB0 拉低吸合
        else
            GPIOB_ODR = GPIOB_ODR | (1 << 0);
    }
    else
    {
        if (on)
            GPIOB_ODR = GPIOB_ODR | (1 << 0);    // PB1 拉高吸合
        else
            GPIOB_ODR = GPIOB_ODR & ~(1 << 0);
    }
}

static unsigned int adc_read(void)
{
    ADC1_CR2 = ADC1_CR2 | (1 << 22);             // SWSTART 启动一次转换
    while ((ADC1_SR & (1 << 1)) == 0)            // 等 EOC
    {
    }
    return ADC1_DR & 0xFFF;
}

int main(void)
{
    unsigned int sum;
    int n;
    int pump_seconds = 0;

    // 打开 GPIOA、GPIOB、GPIOC、ADC1 时钟
    RCC_APB2ENR = RCC_APB2ENR | (1 << 2);        // IOPAEN
    RCC_APB2ENR = RCC_APB2ENR | (1 << 3);        // IOPBEN
    RCC_APB2ENR = RCC_APB2ENR | (1 << 4);        // IOPCEN
    RCC_APB2ENR = RCC_APB2ENR | (1 << 9);        // ADC1EN

    GPIOA_CRL = GPIOA_CRL & ~(0xF << 0);         // PA0 模拟输入（土壤传感器）
    GPIOB_CRL = GPIOB_CRL & ~(0xF << 0);
    GPIOB_CRL = GPIOB_CRL | (0x2 << 0);          // PB0 推挽输出（继电器 IN）
    GPIOC_CRH = GPIOC_CRH & ~(0xF << 20);
    GPIOC_CRH = GPIOC_CRH | (0x2 << 20);         // PC13 输出（板载 LED，低电平亮）

    relay_set(0);                                // 上电先确保水泵关
    GPIOC_ODR = GPIOC_ODR | (1 << 13);           // LED 灭

    ADC1_SMPR2 = ADC1_SMPR2 | (7 << 0);          // 通道 0 采样时间最长，读数稳
    ADC1_SQR3 = 0;                               // 只采通道 0
    ADC1_CR2 = ADC1_CR2 | (7 << 17);            // EXTSEL=111 软件触发
    ADC1_CR2 = ADC1_CR2 | (1 << 20);            // EXTTRIG 使能触发
    ADC1_CR2 = ADC1_CR2 | (1 << 0);              // ADON 上电
    delay_ms(10);
    ADC1_CR2 = ADC1_CR2 | (1 << 3);              // RSTCAL
    while (ADC1_CR2 & (1 << 3))
    {
    }
    ADC1_CR2 = ADC1_CR2 | (1 << 2);              // CAL
    while (ADC1_CR2 & (1 << 2))
    {
    }

    while (1)
    {
        sum = 0;
        for (n = 0; n < 3; n++)                  // 3 次采样取平均
        {
            soil_raw = adc_read();
            sum = sum + soil_raw;
            delay_ms(50);
        }
        soil_avg = sum / 3;

        if (DRY_RAW <= WET_RAW || (int)soil_avg > DRY_RAW + 300
            || (int)soil_avg < WET_RAW - 300
            || soil_avg < 50 || soil_avg > 4050)
        {
            fault = 1;                           // 未标定/探头脱落/短路：停泵
            relay_set(0);
            pump_seconds = 0;
            GPIOC_ODR = GPIOC_ODR ^ (1 << 13);   // LED 快闪表示故障
            delay_ms(200);
            continue;
        }
        fault = 0;

        // 干大湿小：湿度% = (干值 - 当前值) / (干值 - 湿值)
        // 能走到这里说明 DRY_RAW > WET_RAW（否则上面已判故障停泵），不会除零
        {
            int span = DRY_RAW - WET_RAW;
            humidity = (DRY_RAW - (int)soil_avg) * 100 / span;
        }
        if (humidity < 0)
            humidity = 0;
        if (humidity > 100)
            humidity = 100;

        if (humidity <= 30)
            relay_set(1);                        // 太干：开泵
        else if (humidity >= 45)
            relay_set(0);                        // 够湿：停泵
        // 30~45 之间什么都不做，保持原状态，这就是回差

        if (pump_on)
        {
            pump_seconds = pump_seconds + 1;
            if (pump_seconds >= 60)
            {
                relay_set(0);                    // 连续 60 秒强制停，防干抽
                pump_seconds = 0;
                delay_ms(5000);                  // 停 5 秒再重新判断
            }
            GPIOC_ODR = GPIOC_ODR & ~(1 << 13);  // 浇水时 LED 常亮
        }
        else
        {
            pump_seconds = 0;
            GPIOC_ODR = GPIOC_ODR | (1 << 13);   // 待机 LED 灭
        }

        delay_ms(1000);                          // 每秒判断一次
    }
}
