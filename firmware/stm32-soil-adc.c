// STM32F103C8T6 土壤传感器 ADC 读取（寄存器版）
// 接线：传感器 VCC->3.3V，GND->GND，AOUT->PA0（ADC1 通道 0）
// 用法：Keil 调试运行，Watch 窗口看 soil_raw（0-4095）
// 电容式传感器特性：越干数值越大，越湿数值越小

#define RCC_APB2ENR (*(volatile unsigned int *)0x40021018)
#define GPIOA_CRL   (*(volatile unsigned int *)0x40010800)
#define GPIOC_CRH   (*(volatile unsigned int *)0x40011004)
#define GPIOC_ODR   (*(volatile unsigned int *)0x4001100C)
#define ADC1_SR     (*(volatile unsigned int *)0x40012400)
#define ADC1_CR2    (*(volatile unsigned int *)0x40012408)
#define ADC1_SMPR2  (*(volatile unsigned int *)0x40012410)
#define ADC1_SQR3   (*(volatile unsigned int *)0x40012434)
#define ADC1_DR     (*(volatile unsigned int *)0x4001244C)

void SystemInit(void) { }

volatile unsigned int soil_raw = 0;

static void delay(void)
{
    volatile unsigned int i;
    for (i = 0; i < 200000; i++)
    {
    }
}

static void adc_init(void)
{
    RCC_APB2ENR = RCC_APB2ENR | (1 << 2);   // GPIOA 时钟
    RCC_APB2ENR = RCC_APB2ENR | (1 << 9);   // ADC1 时钟

    GPIOA_CRL = GPIOA_CRL & ~(0xF << 0);    // PA0 模拟输入

    ADC1_SMPR2 = ADC1_SMPR2 | (7 << 0);     // 通道0 采样时间最长 239.5 周期
    ADC1_SQR3 = 0;                          // 转换序列第一个通道 = 0

    ADC1_CR2 = ADC1_CR2 | (7 << 17);        // EXTSEL=111 软件触发
    ADC1_CR2 = ADC1_CR2 | (1 << 20);        // EXTTRIG 使能触发
    ADC1_CR2 = ADC1_CR2 | (1 << 0);         // ADON 上电
    delay();
    ADC1_CR2 = ADC1_CR2 | (1 << 3);         // RSTCAL 复位校准
    while (ADC1_CR2 & (1 << 3)) { }
    ADC1_CR2 = ADC1_CR2 | (1 << 2);         // CAL 校准
    while (ADC1_CR2 & (1 << 2)) { }
}

static unsigned int adc_read(void)
{
    ADC1_CR2 = ADC1_CR2 | (1 << 22);        // SWSTART 软件启动转换
    while ((ADC1_SR & (1 << 1)) == 0) { }   // 等 EOC 转换完成
    return ADC1_DR & 0xFFF;
}

int main(void)
{
    RCC_APB2ENR = RCC_APB2ENR | (1 << 4);   // GPIOC 时钟（PC13 灯）
    GPIOC_CRH = GPIOC_CRH & ~(0xF << 20);
    GPIOC_CRH = GPIOC_CRH | (0x2 << 20);

    adc_init();

    while (1)
    {
        soil_raw = adc_read();
        GPIOC_ODR = GPIOC_ODR ^ (1 << 13);
        delay();
    }
}
