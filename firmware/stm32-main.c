// STM32F103C8T6 · 智能灌溉与环境监测主程序（寄存器版）
// 2026-12-13 实测合并：土壤 ADC(PA0) + 回差继电器(PB0) + DHT11(PB1)
// 标定实测：干 raw=3370，湿 raw=1947；湿度<=30%开泵，>=45%停泵
// 继电器高电平触发（跳线 H）；故障停泵；连续60秒强制停泵防干抽
// Watch: humidity, pump_on, fault, dht_humi, dht_temp, dht_ok
void SystemInit(void) { }
#define DRY_RAW 3370
#define WET_RAW 1947
#define RCC_APB2ENR (*(volatile unsigned int *)0x40021018)
#define GPIOA_CRL   (*(volatile unsigned int *)0x40010800)
#define GPIOB_CRL   (*(volatile unsigned int *)0x40010C00)
#define GPIOB_IDR   (*(volatile unsigned int *)0x40010C08)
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
volatile unsigned int soil_raw = 0;
volatile unsigned int soil_avg = 0;
volatile int humidity = 0;
volatile int pump_on = 0;
volatile int fault = 0;
volatile int dht_humi = 0;
volatile int dht_temp = 0;
volatile int dht_ok = 0;
volatile int dht_fail = 0;
static void delay_us(unsigned int us){
    SYSTICK_LOAD = us * 8 - 1; SYSTICK_VAL = 0; SYSTICK_CTRL = 5;
    while ((SYSTICK_CTRL & (1 << 16)) == 0) { }
    SYSTICK_CTRL = 0;
}
static void delay_ms(unsigned int ms){ while (ms > 0){ delay_us(1000); ms--; } }
static void relay_set(int on){
    pump_on = on;
    if (on) GPIOB_ODR = GPIOB_ODR | (1 << 0);
    else    GPIOB_ODR = GPIOB_ODR & ~(1 << 0);
}
static unsigned int adc_read(void){
    ADC1_CR2 = ADC1_CR2 | (1 << 22);
    while ((ADC1_SR & (1 << 1)) == 0) { }
    return ADC1_DR & 0xFFF;
}
static int wait_level(int level, int timeout_us){
    int t = 0;
    while (t < timeout_us){
        if (((GPIOB_IDR >> 1) & 1) == (unsigned int)level) return 1;
        delay_us(1); t = t + 2;
    }
    return 0;
}
static int dht11_read(void){
    unsigned char data[5]; int i, j;
    for (i = 0; i < 5; i++) data[i] = 0;
    GPIOB_CRL = GPIOB_CRL & ~(0xF << 4);
    GPIOB_CRL = GPIOB_CRL | (0x3 << 4);
    GPIOB_ODR = GPIOB_ODR & ~(1 << 1);
    delay_ms(20);
    GPIOB_ODR = GPIOB_ODR | (1 << 1);
    delay_us(30);
    GPIOB_CRL = GPIOB_CRL & ~(0xF << 4);
    GPIOB_CRL = GPIOB_CRL | (0x8 << 4);
    GPIOB_ODR = GPIOB_ODR | (1 << 1);
    if (!wait_level(0, 200)) return 0;
    if (!wait_level(1, 200)) return 0;
    if (!wait_level(0, 200)) return 0;
    for (i = 0; i < 5; i++){
        for (j = 0; j < 8; j++){
            if (!wait_level(1, 200)) return 0;
            delay_us(40);
            data[i] = (unsigned char)(data[i] << 1);
            if ((GPIOB_IDR >> 1) & 1) data[i] = (unsigned char)(data[i] | 1);
            if (!wait_level(0, 200)) return 0;
        }
    }
    if (((data[0] + data[1] + data[2] + data[3]) & 0xFF) != data[4]) return 0;
    dht_humi = data[0]; dht_temp = data[2];
    return 1;
}
int main(void){
    unsigned int sum; int n; int pump_seconds = 0; int loop_count = 0;
    RCC_APB2ENR = RCC_APB2ENR | (1 << 2) | (1 << 3) | (1 << 4) | (1 << 9);
    GPIOA_CRL = GPIOA_CRL & ~(0xF << 0);
    GPIOB_CRL = GPIOB_CRL & ~(0xF << 0);
    GPIOB_CRL = GPIOB_CRL | (0x2 << 0);
    GPIOC_CRH = GPIOC_CRH & ~(0xF << 20);
    GPIOC_CRH = GPIOC_CRH | (0x2 << 20);
    relay_set(0);
    GPIOC_ODR = GPIOC_ODR | (1 << 13);
    ADC1_SMPR2 = ADC1_SMPR2 | (7 << 0);
    ADC1_SQR3 = 0;
    ADC1_CR2 = ADC1_CR2 | (7 << 17) | (1 << 20) | (1 << 0);
    delay_ms(10);
    ADC1_CR2 = ADC1_CR2 | (1 << 3);
    while (ADC1_CR2 & (1 << 3)) { }
    ADC1_CR2 = ADC1_CR2 | (1 << 2);
    while (ADC1_CR2 & (1 << 2)) { }
    delay_ms(1000);
    while (1){
        sum = 0;
        for (n = 0; n < 3; n++){ soil_raw = adc_read(); sum += soil_raw; delay_ms(50); }
        soil_avg = sum / 3;
        if ((int)soil_avg > DRY_RAW + 300 || (int)soil_avg < WET_RAW - 300
            || soil_avg < 50 || soil_avg > 4050){
            fault = 1; relay_set(0); pump_seconds = 0;
            GPIOC_ODR = GPIOC_ODR ^ (1 << 13);
            delay_ms(200);
            continue;
        }
        fault = 0;
        humidity = (DRY_RAW - (int)soil_avg) * 100 / (DRY_RAW - WET_RAW);
        if (humidity < 0) humidity = 0;
        if (humidity > 100) humidity = 100;
        if (humidity <= 30) relay_set(1);
        else if (humidity >= 45) relay_set(0);
        if (pump_on){
            pump_seconds++;
            if (pump_seconds >= 60){ relay_set(0); pump_seconds = 0; delay_ms(5000); }
            GPIOC_ODR = GPIOC_ODR & ~(1 << 13);
        } else {
            pump_seconds = 0;
            GPIOC_ODR = GPIOC_ODR | (1 << 13);
        }
        loop_count++;
        if (loop_count >= 2){
            loop_count = 0;
            if (dht11_read()) dht_ok++; else dht_fail++;
        }
        delay_ms(1000);
    }
}
