// STM32F103C8T6 · ESP-01S AT 测试 v2（寄存器版，整文件替换 main.c）
// 与 v1 区别：接收轮询间隔 100us 改为 10us，等待窗 100ms 改为 1000ms，避免丢字节
// 接线不变：ESP TX->A10，ESP RX->A9，3V3/EN->3.3V，GND->蓝轨
// Watch 看 esp_ok / esp_try / esp_rx_len / esp_rx 展开内容
void SystemInit(void) { }
#define RCC_APB2ENR (*(volatile unsigned int *)0x40021018)
#define GPIOA_CRH   (*(volatile unsigned int *)0x40010804)
#define GPIOC_CRH   (*(volatile unsigned int *)0x40011004)
#define GPIOC_ODR   (*(volatile unsigned int *)0x4001100C)
#define USART1_SR   (*(volatile unsigned int *)0x40013800)
#define USART1_DR   (*(volatile unsigned int *)0x40013804)
#define USART1_BRR  (*(volatile unsigned int *)0x40013808)
#define USART1_CR1  (*(volatile unsigned int *)0x4001380C)
#define SYSTICK_CTRL (*(volatile unsigned int *)0xE000E010)
#define SYSTICK_LOAD (*(volatile unsigned int *)0xE000E014)
#define SYSTICK_VAL  (*(volatile unsigned int *)0xE000E018)
volatile char esp_rx[128];
volatile int esp_rx_len = 0;
volatile int esp_ok = 0;
volatile int esp_try = 0;
volatile int esp_ore = 0;
static void delay_us(unsigned int us){
    SYSTICK_LOAD = us * 8 - 1; SYSTICK_VAL = 0; SYSTICK_CTRL = 5;
    while ((SYSTICK_CTRL & (1 << 16)) == 0) { }
    SYSTICK_CTRL = 0;
}
static void delay_ms(unsigned int ms){ while (ms > 0){ delay_us(1000); ms--; } }
static void uart_send_char(char c){
    while ((USART1_SR & (1 << 7)) == 0) { }
    USART1_DR = c;
}
static void uart_send_str(const char *s){ while (*s){ uart_send_char(*s); s++; } }
int main(void){
    int i; int wait;
    RCC_APB2ENR = RCC_APB2ENR | (1 << 2) | (1 << 4) | (1 << 14);
    GPIOA_CRH = GPIOA_CRH & ~(0xFF << 4);
    GPIOA_CRH = GPIOA_CRH | (0xB << 4) | (0x4 << 8);
    GPIOC_CRH = GPIOC_CRH & ~(0xF << 20);
    GPIOC_CRH = GPIOC_CRH | (0x2 << 20);
    GPIOC_ODR = GPIOC_ODR | (1 << 13);
    USART1_BRR = 69;
    USART1_CR1 = (1 << 13) | (1 << 3) | (1 << 2);
    delay_ms(2000);
    while (1){
        esp_try++;
        esp_rx_len = 0; esp_ok = 0; esp_ore = 0;
        for (i = 0; i < 128; i++) esp_rx[i] = 0;
        uart_send_str("AT\r\n");
        wait = 0;
        while (wait < 100000){
            if (USART1_SR & (1 << 3)) esp_ore++;
            if (USART1_SR & (1 << 5)){
                char c = (char)(USART1_DR & 0xFF);
                if (esp_rx_len < 127){ esp_rx[esp_rx_len] = c; esp_rx_len++; }
            }
            delay_us(10);
            wait++;
        }
        for (i = 0; i + 1 < esp_rx_len; i++){
            if (esp_rx[i] == 'O' && esp_rx[i+1] == 'K'){ esp_ok = 1; break; }
        }
        if (esp_ok) GPIOC_ODR = GPIOC_ODR & ~(1 << 13);
        else GPIOC_ODR = GPIOC_ODR | (1 << 13);
        delay_ms(3000);
    }
}
