// STM32F103C8T6 继电器触发电平测试（寄存器版）
// 接线：继电器 VCC->5V，GND->GND，IN->PB0
// 现象：PB0 每约0.5秒翻转一次，听继电器咔哒声、看继电器指示灯
// 判断：PB0=高电平时吸合=高电平触发；PB0=低电平时吸合=低电平触发

#define RCC_APB2ENR (*(volatile unsigned int *)0x40021018)
#define GPIOB_CRL   (*(volatile unsigned int *)0x40010C00)
#define GPIOB_ODR   (*(volatile unsigned int *)0x40010C0C)
#define GPIOC_CRH   (*(volatile unsigned int *)0x40011004)
#define GPIOC_ODR   (*(volatile unsigned int *)0x4001100C)

void SystemInit(void) { }

volatile unsigned int pb0_level = 0;

static void delay(void)
{
    volatile unsigned int i;
    for (i = 0; i < 400000; i++)
    {
    }
}

int main(void)
{
    RCC_APB2ENR = RCC_APB2ENR | (1 << 3);   // GPIOB 时钟
    RCC_APB2ENR = RCC_APB2ENR | (1 << 4);   // GPIOC 时钟

    GPIOB_CRL = GPIOB_CRL & ~(0xF << 0);    // PB0 推挽输出
    GPIOB_CRL = GPIOB_CRL | (0x2 << 0);

    GPIOC_CRH = GPIOC_CRH & ~(0xF << 20);   // PC13 推挽输出
    GPIOC_CRH = GPIOC_CRH | (0x2 << 20);

    while (1)
    {
        GPIOB_ODR = GPIOB_ODR | (1 << 0);   // PB0 = 高
        GPIOC_ODR = GPIOC_ODR & ~(1 << 13); // PC13 灯亮
        pb0_level = 1;
        delay();

        GPIOB_ODR = GPIOB_ODR & ~(1 << 0);  // PB0 = 低
        GPIOC_ODR = GPIOC_ODR | (1 << 13);  // PC13 灯灭
        pb0_level = 0;
        delay();
    }
}
