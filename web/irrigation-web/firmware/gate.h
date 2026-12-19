#include "auth.h"
#define CMD "zxy/stm32/cmd"
volatile U low=30,high=45,mode,applied,sequence,armed,denied;
static U started,until,issued,bootBase,challenge,challengeOpen;
#define SOIL_DRY 3604
#define SOIL_WET 1651
#define SOIL_SPAN (SOIL_DRY-SOIL_WET)
#define SOIL_MIN 1351U
#define SOIL_MAX 3904U
#if SOIL_MIN >= SOIL_WET || SOIL_WET >= SOIL_DRY || SOIL_DRY >= SOIL_MAX || SOIL_MAX >= 4095
#error Invalid soil calibration
#endif
static int invalidSoil(U raw){return raw<SOIL_MIN||raw>SOIL_MAX;}
static U atPercent(U p){return SOIL_DRY-(SOIL_SPAN*p+50U)/100U;}
/* Paired builds only. Reserve the LAST 1 KiB of a 64 KiB STM32F103C8.
 * One unused halfword per reset, no erase. On failure disable remote
 * control. Never reuse this key after erasing or rolling back the page. */
static void reserveEpoch(void)
{
#if PAIRED
    volatile unsigned short *journal=(volatile unsigned short*)0x0800FC00;
    U i,j;
    for(i=0;i<512&&journal[i]==0x512A;i++){}
    if(i==512)return;
    for(j=i;j<512;j++)if(journal[j]!=65535)return;
    if(R(0x4002200C)&1)return;
    R(0x40022004)=0x45670123;R(0x40022004)=0xCDEF89AB;
    if(R(0x40022010)&128)return;
    R(0x4002200C)=0x34;
    R(0x40022010)=1;
    journal[i]=0x512A;
    while(R(0x4002200C)&1){}
    R(0x40022010)=128;
    if((R(0x4002200C)&0x14)||journal[i]!=0x512A)return;
    bootBase=i*8000000U;
    sequence=bootBase;armed=1;
#endif
}
static void drive(void)
{
    if(cutoff||(pump_on&&ms-started>=59900)){cutoff=0;mode=3;until=ms+5000;}
    if(mode&&due(until))mode=0;
    if(fault||soil_avg<=atPercent(high)||mode>=2){
        pump_on=0;if(mode==1)mode=0;
    }else if(!pump_on&&(mode==1||soil_avg>=atPercent(low))){
        started=ms;pump_on=1;
    }
#if ENABLE_RELAY
    OUT=pump_on?1:65536;
#else
    OUT=65536;pump_on=0;
#endif
}
static U decimal(const B *m,U *index,U end)
{
    U n=0,i=*index;
    if(i>=end||m[i]<'1'||m[i]>'9')return 0;
    while(i<end&&m[i]>='0'&&m[i]<='9'){
        if(n>429496729U||(n==429496729U&&m[i]>'5'))return 0;
        n=10*n+m[i++]-'0';
    }
    *index=i;return n;
}
static U match(const B *p,const char *s)
{
    U i=0;
    while(s[i]){if(p[i]!=(B)s[i])return 0;i++;}
    return 1;
}
static int applyCommand(const B *p,U length)
{
    U n,l,h,op,i=2,end,diff=0;
    if(!armed||!mqtt_ok||!challengeOpen||ms-issued>=15000||length<43||length>70)return 0;
    end=length-33;
    if(!match(p,"C,")||p[end]!=',')return 0;
    n=decimal(p,&i,end);
    if(!n||n!=challenge||i>=end||p[i++]!=',')return 0;
    if(match(p+i,"on,")){op=1;i+=3;}
    else if(match(p+i,"off,")){op=2;i+=4;}
    else if(match(p+i,"auto,")){op=0;i+=5;}
    else if(match(p+i,"set,")){op=4;i+=4;}
    else return 0;
    l=decimal(p,&i,end);
    if(i>=end||p[i++]!=',')return 0;
    h=decimal(p,&i,end);
    if(i!=end||!l||l>=h||h>99)return 0;
    signMessage(p,end);
    for(i=0;i<32;i++)diff|=tag[i]^p[end+1+i];
    if(diff||ms-issued>=15000)return 0;
    challengeOpen=0;
    if(op==1&&(!ENABLE_RELAY||fault||pump_on||mode==3||soil_avg<=atPercent(high)))return 0;
    if(op==4){low=l;high=h;}
    else if(mode!=3){mode=op;until=ms+60000;}
    applied=n;drive();return 1;
}

