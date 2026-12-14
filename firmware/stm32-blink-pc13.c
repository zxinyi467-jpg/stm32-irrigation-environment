// STM32F103C8T6 最小系统板 · 板载 LED 闪烁（寄存器版，不用任何库）
// 用途：2026-12-10 STM32 一期第 2 步——Keil 5 里认到 ST-Link 后，烧进去看板载 LED 闪。
// 板子假设：板载 LED 接 PC13，低电平亮（绝大多数 F103C8T6 最小系统板/Blue Pill 都是这样）。
//   烧之前先看一眼板子丝印：LED 旁边如果写着 PC13，直接用；如果写的是别的引脚，
//   把下面 PC13 相关的三处（CRH 的位、ODR 的位）改成那个引脚再烧。
// 延时是粗略的软件循环，不是精确 1 秒——只要肉眼看到一亮一灭、节奏均匀就算过；
//   闪得太快就把 delay 里的 800000 改大，太慢就改小。
// Keil 5 步骤：新建工程 → 选 STM32F103C8 → 只加这一个 main.c →
//   Options for Target → Debug 选 ST-LINK Debugger，Settings 里选 SWD；
//   Utilities 里同样选 ST-LINK → Build → Download。下载无报错、LED 闪烁即通过。

// 寄存器地址（STM32F103 参考手册）：
//   RCC_APB2ENR  0x40021018：第 4 位 IOPCEN，给 GPIOC 开时钟
//   GPIOC_CRH    0x40011004：第 20–23 位是 PC13 的模式/配置
//   GPIOC_ODR    0x4001100C：第 13 位是 PC13 的输出电平

#define RCC_APB2ENR (*(volatile unsigned int *)0x40021018)
#define GPIOC_CRH   (*(volatile unsigned int *)0x40011004)
#define GPIOC_ODR   (*(volatile unsigned int *)0x4001100C)

static void delay(void)
{
    volatile unsigned int i;
    for (i = 0; i < 800000; i++)
    {
        // 空循环，只耗时间
    }
}

int main(void)
{
    // 1. 给 GPIOC 开时钟（不给时钟，后面写寄存器没用）
    RCC_APB2ENR = RCC_APB2ENR | (1 << 4);

    // 2. PC13 设为推挽输出、2MHz：CRH 第 20–23 位先清零，再写 0b0010
    GPIOC_CRH = GPIOC_CRH & ~(0xF << 20);
    GPIOC_CRH = GPIOC_CRH | (0x2 << 20);

    // 3. 循环翻转 PC13：LED 低电平亮、高电平灭
    while (1)
    {
        GPIOC_ODR = GPIOC_ODR ^ (1 << 13);  // 翻转第 13 位
        delay();
    }
}
