#pragma once
#include <stdint.h>
int flash_ok(void);
int save_limits(uint8_t lo,uint8_t hi);
int load_limits(uint8_t *lo,uint8_t *hi);
int add_log(uint32_t sec,uint8_t humidity,uint8_t on);
int get_log(unsigned slot,uint32_t *sec,uint8_t *humidity,uint8_t *on);
int pump_step(int h,int prev,int lo,int hi);
