/* PC: cl /W4 /std:c11 demo.c && demo.exe
   STM32 HAL: define TARGET_F103, add this file and demo.h to the project. */
#include <stdint.h>
#include <string.h>
#include "demo.h"
#ifdef TARGET_F103
#include "stm32f1xx_hal.h"
extern SPI_HandleTypeDef hspi1;
static int bus(uint8_t *tx,uint8_t *rx,uint16_t n){
 HAL_GPIO_WritePin(GPIOA,GPIO_PIN_4,GPIO_PIN_RESET);
 int ok=HAL_SPI_TransmitReceive(&hspi1,tx,rx,n,30)==HAL_OK;
 HAL_GPIO_WritePin(GPIOA,GPIO_PIN_4,GPIO_PIN_SET);
 return ok;
}
#else
#include <stdio.h>
#include <assert.h>
static uint8_t mem[8192];
static int wel;
static int bus(uint8_t *tx,uint8_t *rx,uint16_t n){
 unsigned a,i;
 memset(rx,0,n);
 switch(tx[0]){
 case 0x9f:rx[1]=0xef;rx[2]=0x40;rx[3]=0x17;return 1;
 case 5:rx[1]=(uint8_t)(wel?2:0);return 1;
 case 6:wel=1;return 1;
 case 3:case 2:
 a=((unsigned)tx[1]<<16)|((unsigned)tx[2]<<8)|tx[3];
 if(a+n-4>sizeof mem)return 0;
 if(tx[0]==3){memcpy(rx+4,mem+a,n-4);return 1;}
 if(!wel||a%256+n-4>256)return 0;
 for(i=4;i<n;i++)mem[a+i-4]&=tx[i];
 wel=0;return 1;
 default:return 0;
 }
}
#endif
static int ready(void){
 uint8_t t[2]={5,0},r[2];
 for(int i=0;i<500;i++){
  if(!bus(t,r,2))return 0;
  if(!(r[1]&1))return 1;
 }
 return 0;
}
int flash_ok(void){
 uint8_t t[4]={0x9f},r[4];
 return ready()&&bus(t,r,4)&&r[1]==0xef&&r[2]==0x40&&r[3]==0x17;
}
static int read8(unsigned a,uint8_t *out){
 uint8_t t[12]={3,0,(uint8_t)(a>>8),(uint8_t)a},r[12];
 if(!ready()||!bus(t,r,12))return 0;
 memcpy(out,r+4,8);return 1;
}
static uint8_t crc(const uint8_t *p){
 uint8_t v=0;
 for(int i=0;i<7;i++){
  v^=p[i];
  for(int k=0;k<8;k++)v=(uint8_t)((v<<1)^((v&128)?7:0));
 }
 return v;
}
static int blank(const uint8_t *p){
 for(int i=0;i<8;i++)if(p[i]!=255)return 0;
 return 1;
}
static int append(unsigned base,uint8_t *p){
 uint8_t b[8],t[12]={2},r[12],e[1]={6},s[2]={5,0};
 if(!flash_ok())return 0;
 p[7]=crc(p);
 for(unsigned a=base;a<base+4096;a+=8){
  if(!read8(a,b))return 0;
  if(!blank(b))continue;
  if(!bus(e,r,1)||!bus(s,r,2)||!(r[1]&2))return 0;
  t[2]=(uint8_t)(a>>8);t[3]=(uint8_t)a;memcpy(t+4,p,8);
  return bus(t,r,12)&&read8(a,b)&&!memcmp(p,b,8);
 }
 return 0; /* full: never auto-erase */
}
int save_limits(uint8_t lo,uint8_t hi){
 uint8_t b[8]={0xa1,lo,hi};
 return lo<hi&&hi<=100&&append(0,b);
}
int load_limits(uint8_t *lo,uint8_t *hi){
 uint8_t b[8];if(!lo||!hi||!flash_ok())return 0;
 for(int a=4088;a>=0;a-=8){
  if(!read8((unsigned)a,b))return 0;
  if(b[0]==0xa1&&b[1]<b[2]&&b[2]<=100&&b[7]==crc(b)){
   *lo=b[1];*hi=b[2];return 1;
  }
 }
 return 0;
}
int add_log(uint32_t sec,uint8_t humidity,uint8_t on){
 uint8_t b[8]={0xb1,humidity,on,(uint8_t)sec,(uint8_t)(sec>>8),(uint8_t)(sec>>16),(uint8_t)(sec>>24)};
 return humidity<=100&&on<=1&&append(4096,b);
}
int get_log(unsigned slot,uint32_t *sec,uint8_t *humidity,uint8_t *on){
 uint8_t b[8];if(slot>=512||!sec||!humidity||!on||!flash_ok()||!read8(4096+8*slot,b))return 0;
 if(b[0]!=0xb1||b[7]!=crc(b))return 0;
 *humidity=b[1];*on=b[2];
 *sec=b[3]|((uint32_t)b[4]<<8)|((uint32_t)b[5]<<16)|((uint32_t)b[6]<<24);return 1;
}
/* Input: calibrated relative moisture, -1 on sensor failure. */
int pump_step(int h,int prev,int lo,int hi){
 if(h<0||h>100||lo<0||lo>=hi||hi>100)return 0;
 if(h<=lo)return 1;
 if(h>=hi)return 0;
 return prev!=0;
}
#if !defined(TARGET_F103) && !defined(SYSTEM_TEST)
int main(void){
 int samples[]={29,31,29,31,45,44,-1},expect[]={1,1,1,1,0,0,0},on=0;
 uint8_t l,h;uint32_t sec;
 memset(mem,255,sizeof mem);
 for(int i=0;i<7;i++){
  on=pump_step(samples[i],on,30,45);assert(on==expect[i]);printf("%d -> %d\n",samples[i],on);
 }
 assert(!pump_step(-1,1,30,45)&&pump_step(30,0,30,45)&&!pump_step(45,1,30,45));
 assert(!load_limits(&l,&h)&&!save_limits(50,30));
 assert(save_limits(30,45)&&save_limits(32,48)&&load_limits(&l,&h)&&l==32&&h==48);
 mem[15]^=1;assert(load_limits(&l,&h)&&l==30&&h==45);
 assert(add_log(123456,29,1)&&get_log(0,&sec,&l,&h)&&sec==123456&&l==29&&h==1);
 memset(mem+4096,0,4096);assert(!add_log(1,2,0));
 puts("PASS: hysteresis, fault, boundaries, limits, CRC fallback, log, full region (PC mock only)");
 return 0;
}
#endif
