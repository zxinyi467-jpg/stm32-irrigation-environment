// STM32F103C8T6 · DHT11 温湿度读取（寄存器版，不用任何库）
// 前置：土壤 ADC 和继电器回差已跑通再做这一步；这份是单独验证 DHT11 的，
// 验证完再把读取函数合并进主程序。
//
// 接线（断电接，以模块丝印为准）：
//   DHT11 VCC -> 主板 3.3（用 3.3V 供电，信号电平和主板一致）
//   DHT11 GND -> 主板 GND
//   DHT11 DATA/OUT -> 主板 B1（B0 已被继电器 IN 占用，不要接 B0）
//   蓝色小板模块一般自带上拉电阻；如果读数一直失败，
//   在 DATA 和 3.3 之间并一个 4.7k 电阻（散件包里有）再试。
//
// 怎么看结果：Keil Debug（Ctrl+F5）-> Watch 窗口添加
// dht_humi、dht_temp、dht_ok、dht_fail，Run（F5）。
// 正常：dht_ok 每 2 秒加 1，温湿度是合理数值（比如湿度 40~70、温度 10~25）。
// 一直失败：先查供电和 DATA 有没有接反，再加上拉电阻，
// 还不行把 dht_fail 的增长情况和接线照片发回。
//
// 原理一句话：DHT11 是单总线，主控先拉低 20ms 发起信号，
// 传感器回 40 个 bit（湿度、温度、校验和），高电平 26us 是 0、70us 是 1，
// 靠量高电平宽度区分。时序用 SysTick 按 8MHz 精确计时。
//
// 工程设置和点灯时一样：只加这一个 main.c + startup 文件，
// 不要加 system_stm32f10x.c；空的 SystemInit 让时钟保持默认 8MHz。
// 注意：这份代码只做过主机语法检查、没有 ARM 工具链预编译，
// Keil 5 是真正的编译检查，报错把原文发回，不要自己改。

void SystemInit(void) { }

#define RCC_APB2ENR  (*(volatile unsigned int *)0x40021018)
#define GPIOB_CRL    (*(volatile unsigned int *)0x40010C00)
#define GPIOB_IDR    (*(volatile unsigned int *)0x40010C08)
#define GPIOB_ODR    (*(volatile unsigned int *)0x40010C0C)
#define GPIOC_CRH    (*(volatile unsigned int *)0x40011004)
#define GPIOC_ODR    (*(volatile unsigned int *)0x4001100C)
#define SYSTICK_CTRL (*(volatile unsigned int *)0xE000E010)
#define SYSTICK_LOAD (*(volatile unsigned int *)0xE000E014)
#define SYSTICK_VAL  (*(volatile unsigned int *)0xE000E018)

volatile int dht_humi = 0;   // 湿度 %RH
volatile int dht_temp = 0;   // 温度 摄氏度
volatile int dht_ok = 0;     // 成功次数
volatile int dht_fail = 0;   // 失败次数

static void delay_us(unsigned int us)
{
    SYSTICK_LOAD = us * 8 - 1;       // 8MHz 时钟，8 个周期 = 1us
    SYSTICK_VAL = 0;
    SYSTICK_CTRL = 5;
    while ((SYSTICK_CTRL & (1 << 16)) == 0)
    {
    }
    SYSTICK_CTRL = 0;
}

static void delay_ms(unsigned int ms)
{
    while (ms > 0)
    {
        delay_us(1000);
        ms = ms - 1;
    }
}

// 等 PB1 变成 level（0 或 1），最多等 timeout_us 微秒；等到返回 1，超时返回 0
static int wait_level(int level, int timeout_us)
{
    int t = 0;
    while (t < timeout_us)
    {
        if (((GPIOB_IDR >> 1) & 1) == (unsigned int)level)
            return 1;
        delay_us(1);
        t = t + 2;                   // 轮询本身有开销，按约 2us 一步估
    }
    return 0;
}

static int dht11_read(void)
{
    unsigned char data[5];
    int i, j;

    for (i = 0; i < 5; i++)
        data[i] = 0;

    // 起始信号：PB1 设为推挽输出，拉低 20ms，再释放
    GPIOB_CRL = GPIOB_CRL & ~(0xF << 4);
    GPIOB_CRL = GPIOB_CRL | (0x3 << 4);
    GPIOB_ODR = GPIOB_ODR & ~(1 << 1);
    delay_ms(20);
    GPIOB_ODR = GPIOB_ODR | (1 << 1);
    delay_us(30);

    // 切回上拉输入，听传感器回应
    GPIOB_CRL = GPIOB_CRL & ~(0xF << 4);
    GPIOB_CRL = GPIOB_CRL | (0x8 << 4);   // 输入 + 上拉/下拉
    GPIOB_ODR = GPIOB_ODR | (1 << 1);     // ODR=1 选上拉

    if (wait_level(0, 200) == 0)          // 传感器拉低 80us 应答
        return 0;
    if (wait_level(1, 200) == 0)          // 再拉高 80us
        return 0;
    if (wait_level(0, 200) == 0)          // 然后开始发数据
        return 0;

    for (i = 0; i < 5; i++)
    {
        for (j = 0; j < 8; j++)
        {
            if (wait_level(1, 200) == 0)  // 等这一位的高电平开始
                return 0;
            delay_us(40);                 // 40us 后采样：0 的高电平已结束，1 的还在
            data[i] = (unsigned char)(data[i] << 1);
            if ((GPIOB_IDR >> 1) & 1)
                data[i] = (unsigned char)(data[i] | 1);
            if (wait_level(0, 200) == 0)  // 等这一位结束
                return 0;
        }
    }

    if (((data[0] + data[1] + data[2] + data[3]) & 0xFF) != data[4])
        return 0;                         // 校验和对不上，数据作废

    dht_humi = data[0];
    dht_temp = data[2];
    return 1;
}

int main(void)
{
    RCC_APB2ENR = RCC_APB2ENR | (1 << 3);   // IOPBEN
    RCC_APB2ENR = RCC_APB2ENR | (1 << 4);   // IOPCEN
    GPIOC_CRH = GPIOC_CRH & ~(0xF << 20);
    GPIOC_CRH = GPIOC_CRH | (0x2 << 20);    // PC13 输出（板载 LED，低电平亮）
    GPIOC_ODR = GPIOC_ODR | (1 << 13);      // LED 灭

    delay_ms(1000);                         // DHT11 上电后等 1 秒再读

    while (1)
    {
        if (dht11_read())
        {
            dht_ok = dht_ok + 1;
            GPIOC_ODR = GPIOC_ODR & ~(1 << 13);  // 读成功 LED 亮一下
            delay_ms(100);
            GPIOC_ODR = GPIOC_ODR | (1 << 13);
        }
        else
        {
            dht_fail = dht_fail + 1;
        }
        delay_ms(2000);                     // DHT11 两次读取至少间隔 1 秒
    }
}
