// STM32F103C8T6 · ESP-01S AT 测试（寄存器版）
// 接线（断电接）：ESP VCC->主板3.3，GND->蓝轨，EN/CH_PD->主板3.3
//   ESP TX->主板 A10，ESP RX->主板 A9，GPIO0/GPIO2 悬空
// 程序每3秒发一次 AT，回复存入 esp_rx 缓冲，Watch 看 esp_rx 和 esp_ok
// esp_ok=1 表示收到 OK，模块活着且波特率对（115200）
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
        esp_rx_len = 0; esp_ok = 0;
        for (i = 0; i < 128; i++) esp_rx[i] = 0;
        uart_send_str("AT\r\n");
        wait = 0;
        while (wait < 1000){
            if (USART1_SR & (1 << 5)){
                char c = (char)(USART1_DR & 0xFF);
                if (esp_rx_len < 127){ esp_rx[esp_rx_len] = c; esp_rx_len++; }
            }
            delay_us(100);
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
