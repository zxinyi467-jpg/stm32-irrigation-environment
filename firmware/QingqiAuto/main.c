/* STM32F103C8 8 MHz HSI. See README before commissioning.
 * Remote commands only in a paired build. PB0 high active.
 */
/* Unpaired template. Use pair.js to make a private build directory.
 * Only set ENABLE_RELAY to 1 after bench verification. */
#define JOIN ""
#define ENABLE_RELAY 1
#define PAIRED 0
static const unsigned char secret[32]={0};

static const char join_cmd[]=JOIN;
#define TOPIC "zxy/stm32/irrigation"
typedef unsigned int U;
typedef unsigned char B;
#define R(a) (*(volatile U *)(a))
#define PA R(0x40010800)
#define PB R(0x40010C00)
#define IN R(0x40010C08)
#define OUT R(0x40010C10)
#define ADC R(0x40012408)
#define SR R(0x40004400)
#define DR R(0x40004404)
#define CNT R(0x40000024)
volatile U ms,soil_avg,pump_on,fault=1,samples,dht_ok,dht_fail,dht_valid;
volatile int soil_humidity,dht_humi,dht_temp;
volatile U esp_ok,wifi_ok,tcp_ok,mqtt_ok,report_count,retries,step,last_step,last_error;
volatile U rx_errors,packet_id,last_ack,connack=255,oled_ok;
static volatile B ring[1024];
static volatile U head,tail;
void SystemInit(void){}
static volatile U run_ms,cutoff;
void SysTick_Handler(void){
    ms++;
    if(pump_on){
        if(++run_ms>=60000){OUT=65536;cutoff=1;}
    }else run_ms=0;
}
void USART2_IRQHandler(void)
{
    U sr=SR, c=DR, next=(head+1)&1023;
    if((sr&15)||next==tail){rx_errors++;return;}
    if(sr&32){ring[head]=(B)c;head=next;}
}
static void us(U n)
{
    U t=CNT;
    while(((CNT-t)&65535)<n){}
}
static int due(U t){return ms-t<0x80000000U;}
static int adc_wait(U mask)
{
    U t=ms;
    while(ADC&mask)if(ms-t>=5)return 0;
    return 1;
}
static int init(void)
{
    R(0x40021018)|=0x20C;
    OUT=1U<<16;
    PB=(PB&~0xFF0000FFU)|0x66000082U;
    OUT=0xC2;
    PA=(PA&~0xFF0FU)|0x4B00;
    R(0x4002101C)|=0x20001;
    R(0x40000028)=7;
    R(0x4000002C)=65535;
    R(0x40000014)=1;
    R(0x40000000)=1;
    R(0xE000E014)=7999;
    R(0xE000E018)=0;
    R(0xE000E010)=7;
    R(0x40004408)=69;
    R(0x4000440C)=0x202C;
    R(0xE000E104)=1U<<6;
    R(0x40012410)=7;
    R(0x40012434)=0;
    ADC=0x1E0001;
    us(1000);
    ADC|=8;
    if(!adc_wait(8))return 0;
    ADC|=4;
    return adc_wait(4);
}
static U read_adc(void)
{
    U t=ms;
    ADC|=1U<<22;
    while(!(R(0x40012400)&2))if(ms-t>=3)return 4096;
    return R(0x4001244C)&4095;
}
/* SHA-256 / HMAC, single foreground caller. Fixed 32-byte key.
 * Inputs limited to 95 ASCII bytes. Truncate to the first 128 bits. */
#define ROT(x,n) (((x)>>(n))|((x)<<(32-(n))))
static const U roundK[64]={
0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
static B scratch[192],digest[32],tag[33];
static void sha(U len)
{
    static U w[64];
    U h[8]={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    U a,b,c,d,e,f,g,j,t,y,i,z,x,k=(len+72)&~63U;
    scratch[len]=128;
    for(i=len+1;i<k;i++)scratch[i]=0;
    scratch[k-2]=(B)(len>>5);scratch[k-1]=(B)(len<<3);
    for(z=0;z<k;z+=64){
        for(i=0;i<16;i++){
            x=z+4*i;
            w[i]=((U)scratch[x]<<24)|((U)scratch[x+1]<<16)|((U)scratch[x+2]<<8)|scratch[x+3];
        }
        for(i=16;i<64;i++){
            x=w[i-15];y=w[i-2];
            w[i]=w[i-16]+w[i-7]+(ROT(x,7)^ROT(x,18)^(x>>3))+(ROT(y,17)^ROT(y,19)^(y>>10));
        }
        a=h[0];b=h[1];c=h[2];d=h[3];e=h[4];f=h[5];g=h[6];j=h[7];
        for(i=0;i<64;i++){
            t=j+(ROT(e,6)^ROT(e,11)^ROT(e,25))+((e&f)^((~e)&g))+roundK[i]+w[i];
            y=(ROT(a,2)^ROT(a,13)^ROT(a,22))+((a&b)^(a&c)^(b&c));
            j=g;g=f;f=e;e=d+t;d=c;c=b;b=a;a=t+y;
        }
        h[0]+=a;h[1]+=b;h[2]+=c;h[3]+=d;h[4]+=e;h[5]+=f;h[6]+=g;h[7]+=j;
    }
    for(i=0;i<32;i++)digest[i]=(B)(h[i/4]>>(24-8*(i%4)));
}
static void signMessage(const B *msg,U len)
{
    U i;
    for(i=0;i<64;i++)scratch[i]=(B)(0x36^(i<32?secret[i]:0));
    for(i=0;i<len;i++)scratch[i+64]=msg[i];
    sha(64+len);
    for(i=0;i<64;i++)scratch[i]=(B)(0x5c^(i<32?secret[i]:0));
    for(i=0;i<32;i++)scratch[64+i]=digest[i];
    sha(96);
    for(i=0;i<32;i++)tag[i]=(B)"0123456789abcdef"[(digest[i/2]>>(i%2?0:4))&15];
}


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
    /* A dry or invalid sensor cannot restart the pump after time-out.
     * Require a valid wet sample after the cooldown. */
    if(mode==3){
        if(due(until)&&!fault&&soil_avg<=atPercent(high))mode=0;
    }else if(mode&&due(until))mode=0;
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


/* raw is a 3-sample mean, or an immediate out-of-range reading.
 * Compare raw directly at calibrated thresholds. */
static void control(U raw)
{
    samples++;
    soil_avg=raw;
    fault=invalidSoil(raw);
    soil_humidity=((SOIL_DRY-(int)raw)*100+SOIL_SPAN/2)/SOIL_SPAN;
    if(soil_humidity<0)soil_humidity=0;
    if(soil_humidity>100)soil_humidity=100;
    drive();
}
static int level(U x)
{
    U t=CNT;
    while((IN&2)!=x)if(((CNT-t)&65535)>150)return 0;
    return 1;
}
static int dht(void)
{
    B data[5];
    U i,j,t;
    OUT=2U<<16;
    PB=(PB&~240U)|0x60;
    us(20000);
    OUT=2;
    PB=(PB&~240U)|0x80;
    us(10);
    if(!level(0)||!level(2)||!level(0))return 0;
    for(i=0;i<5;i++){
        data[i]=0;
        for(j=0;j<8;j++){
            if(!level(2))return 0;
            t=CNT;
            if(!level(0))return 0;
            data[i]=(B)(data[i]*2+(((CNT-t)&65535)>48));
        }
    }
    if((B)(data[0]+data[1]+data[2]+data[3])!=data[4]||data[0]>100)return 0;
    dht_humi=data[0];dht_temp=data[2];
    return 1;
}

/* SSD1306, 128x64, PB6 clock and PB7 data with external pull-ups. */
static void scl(U x){OUT=x?64:64U<<16;us(3);}
static void sda(U x){OUT=x?128:128U<<16;us(3);}
static void octet(U v)
{
    U i;
    for(i=0;i<8;i++){sda(v&128);scl(1);scl(0);v<<=1;}
    sda(1);scl(1);if(IN&128)oled_ok=0;scl(0);
}
static void begin(U mode){sda(1);scl(1);sda(0);scl(0);octet(0x78);octet(mode);}
static void stop(void){sda(0);scl(1);sda(1);}
static void display_init(void)
{
    static const B seq[]={174,213,128,168,63,211,0,64,141,20,32,2,161,200,218,18,129,127,217,241,219,64,164,166,175};
    U i,j;
    oled_ok=1;
    begin(0);for(i=0;i<sizeof(seq);i++)octet(seq[i]);stop();
    for(i=0;i<8&&oled_ok;i++){
        begin(0);octet(176+i);octet(0);octet(16);stop();
        begin(64);for(j=0;j<128;j++)octet(0);stop();
    }
}
static void glyph(U k)
{
    static const B font[][5]={
        {62,81,73,69,62},{0,66,127,64,0},{66,97,81,73,70},{33,65,69,75,49},
        {24,20,18,127,16},{39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},
        {54,73,73,73,54},{6,73,73,41,30},{70,73,73,73,49},{1,1,127,1,1},
        {127,8,8,8,127},{127,9,9,9,6},{127,2,12,2,127},{8,8,8,8,8}};
    U i;
    for(i=0;i<5;i++)octet(font[k][i]);
    octet(0);octet(0);
}
static void row(U n,U a,U b,int valid)
{
    U d;
    begin(0);octet(176+2*n);octet(0);octet(16);stop();
    begin(64);glyph(10+n);
    for(d=1000;d;d/=10)glyph(valid?a/d%10:15);
    octet(0);octet(0);octet(0);
    if(n==3)glyph(14);
    for(d=100;d;d/=10)glyph(valid?b/d%10:15);
    stop();
}

/* One QoS1 report in flight. Incoming commands are QoS0 only. */
static B packet[256],frame[128];
static U frameLength,frameUsed,kind,replySoon;
static U size,remaining,deadline,errors_seen,reply,prompt,sent,accepted,connected,ip;
static char line[192];
static U used;
volatile char esp_rx[192];
volatile U esp_rx_len,soil_raw;
static void put(U c){if(size<sizeof(packet))packet[size++]=(B)c;}
static void word(U v){put(v>>8);put(v);}
static void text(const char *s){while(*s)put((B)*s++);}
static void number(U v)
{
    B a[10];U i=0;
    do{a[i++]=(B)('0'+v%10);v/=10;}while(v);
    while(i)put(a[--i]);
}
static void field(U v,U valid){if(valid)number(v);else text("null");}
static void signedNumber(U v,U valid){put(',');if(valid)number(v);else text("-1");}
static void build(U login)
{
    U id,i;
    if(login==2){
        size=0;put(0x82);put(0);word(1);word(sizeof(CMD)-1);text(CMD);put(0);
        packet[1]=(B)(size-2);return;
    }
    challengeOpen=0;
    if(!login){
        sequence++;
        if(sequence-bootBase>=8000000)armed=0;
        size=0;text("S,");number(sequence);
        signedNumber(soil_humidity,!fault);signedNumber(dht_temp,dht_valid);
        signedNumber(dht_humi,dht_valid);signedNumber(pump_on,1);
        signedNumber(low,1);signedNumber(high,1);signedNumber(applied,1);signedNumber(ENABLE_RELAY?mode:4,1);
        signMessage(packet,size);
    }
    size=0;put(login?16:50);put(0);
    if(login){
        word(4);text("MQTT");put(4);put(2);word(60);
        word(11);text("zxy");
        id=R(0x1FFFF7E8)^R(0x1FFFF7EC)^R(0x1FFFF7F0);
        for(i=0;i<8;i++){put("0123456789abcdef"[id&15]);id>>=4;}
    }else{
        packet_id=packet_id%65535+1;
        word(sizeof(TOPIC)-1);text(TOPIC);word(packet_id);
        text("{\"soil\":");field(soil_humidity,!fault);
        text(",\"temp\":");field(dht_temp,dht_valid);
        text(",\"humi\":");field(dht_humi,dht_valid);
        text(",\"n\":");number(sequence);
        text(",\"pump\":");number(pump_on);text(",\"lo\":");number(low);
        text(",\"hi\":");number(high);text(",\"ack\":");number(applied);
        text(",\"mode\":");number(ENABLE_RELAY?mode:4);
        if(armed){text(",\"mac\":\"");text((const char*)tag);put('"');}
        put('}');
        if(size>=130&&size<sizeof(packet)){
            for(i=size;i>2;i--)packet[i]=packet[i-1];
            packet[1]=(B)(128|((size-2)&127));packet[2]=(B)((size-2)>>7);
            size++;return;
        }
    }
    packet[1]=(B)(size-2);
}
enum { WAIT=0,AT=1,MODE=2,JOINING=3,TCP=4,LOGIN=5,POST=6,ONLINE=7,
       ECHO=8,CLOSE=9,MUX=10,NORMAL=11,IP=12,LOGIN_PROMPT=13,POST_PROMPT=14,SUB_PROMPT=15,SUB=16 };
static void fail(U code)
{
    if(step!=WAIT){last_step=step;last_error=code;retries++;}
    frameUsed=challengeOpen=0;
    if(mode==1){mode=0;pump_on=0;drive();}
    step=WAIT;deadline=ms+5000;
    esp_ok=wifi_ok=tcp_ok=mqtt_ok=0;
    used=remaining=0;
}
static void tx(U c)
{
    U t=ms;
    while(!(SR&128))if(ms-t>=3){fail(4);return;}
    if(step!=WAIT)DR=c;
}
static void command(U state,const char *s,U timeout)
{
    step=state;reply=prompt=sent=accepted=connected=ip=0;
    deadline=ms+timeout;
    while(*s&&step!=WAIT)tx((B)*s++);
}
static void request(U login)
{
    U n;
    build(login);
    if(size>=sizeof(packet)){fail(5);return;}
    command(login==2?SUB_PROMPT:(login?LOGIN_PROMPT:POST_PROMPT),"AT+CIPSEND=",4000);
    n=size;
    if(n>=100)tx('0'+n/100);
    if(n>=10)tx('0'+(n/10)%10);
    tx('0'+n%10);tx(13);tx(10);
}
static int starts(const char *s)
{
    U i=0;
    while(s[i]){if(line[i]!=s[i])return 0;i++;}
    return 1;
}
static int eq(const char *s)
{
    U i=0;
    while(s[i]&&line[i]==s[i])i++;
    return s[i]==0&&line[i]==0;
}
static void response(void)
{
    U i;
    if(!used)return;
    line[used]=0;
    if(!starts("AT+CWJAP")){
        for(i=0;i<=used;i++)esp_rx[i]=line[i];
        esp_rx_len=used;
    }
    if(eq("OK"))reply=1;
    else if(eq("SEND OK"))sent=1;
    else if(eq("CONNECT")||eq("CONNECTED")||eq("Linked"))connected=1;
    else if(starts("+CIFSR:STAIP,\"")&&!starts("+CIFSR:STAIP,\"0.0.0.0\"")
            &&line[14]>='1'&&line[14]<='9')ip=1;
    else if(eq("WIFI DISCONNECT")||eq("WIFI DISCONNECTED")){
        if(wifi_ok)fail(6);
    }else if(eq("CLOSED")||eq("Unlink")||eq("0,CLOSED")){
        if(tcp_ok||step==TCP)fail(7);
    }else if(eq("ERROR")||eq("FAIL")||eq("SEND FAIL")||eq("ALREADY CONNECTED")
             ||starts("busy")||eq("ready")||eq("link is not valid")){
        if(step==CLOSE&&(eq("ERROR")||eq("FAIL")))reply=1;
        
        else fail(2);
    }
}
/* Parse across IPD boundaries. Refuse retained commands and unknown frames.
 * Only QoS0 is requested for commands. Never interpret data as AT text. */
static void mqttByte(U c)
{
    U n;
    if(!frameUsed){kind=c;frameUsed=1;return;}
    if(frameUsed==1){
        if(!c||c>=128){fail(8);return;}
        frameLength=c;frameUsed++;return;
    }
    frame[frameUsed++-2]=(B)c;
    if(frameUsed!=frameLength+2)return;
    n=frameLength;frameUsed=0;
    if((kind&240)==48){
        if(kind==48&&n>sizeof(CMD)+1&&frame[0]==0&&frame[1]==sizeof(CMD)-1&&match(frame+2,CMD)){
            if(!applyCommand(frame+sizeof(CMD)+1,n-sizeof(CMD)-1))denied++;
            else replySoon=1;
        }else denied++;
    }else if(step==LOGIN&&kind==32&&n==2&&frame[0]==0){
        connack=frame[1];if(!connack)accepted=1;else fail(9);
    }else if(step==SUB&&kind==144&&n==3&&!frame[0]&&frame[1]==1&&!frame[2]){
        accepted=1;
    }else if(step==POST&&kind==64&&n==2){
        last_ack=frame[0]*256U+frame[1];if(last_ack==packet_id)accepted=1;
    }else fail(8);
}
static void receive(U c)
{
    U i,n;
    if(step==WAIT)return;
    if(remaining){
        remaining--;
        mqttByte(c);return;
    }
    if(c==13)return;
    if(c==10){response();used=0;return;}
    if(!used&&c=='>'){prompt=1;return;}
    if(!used&&c==' ')return;
    if(c==':'&&used>=6&&starts("+IPD,")){
        n=0;
        for(i=5;i<used;i++){
            if(line[i]<'0'||line[i]>'9'||n>1024){fail(8);return;}
            n=n*10+line[i]-'0';
        }
        if(!n||n>1024){fail(8);return;}
        remaining=n;used=0;return;
    }
    if(!c||used>=sizeof(line)-1){fail(8);return;}
    line[used++]=(char)c;
}
/* No waiting for AT replies in the local control path.
 * Only the short UART writes poll TXE, with a bounded timeout. */
static void network(void)
{
    U i,budget=512;
    while(tail!=head&&budget){receive(ring[tail]);tail=(tail+1)&1023;budget--;}
    if(errors_seen!=rx_errors){errors_seen=rx_errors;fail(3);return;}
    if(step==WAIT){
        if(due(deadline))command(AT,"AT\r\n",2000);
        return;
    }
    if(step==ONLINE){
        if(replySoon||due(deadline)){replySoon=0;request(0);}
        return;
    }
    if(due(deadline)){fail(1);return;}
    if(step==SUB_PROMPT||step==LOGIN_PROMPT||step==POST_PROMPT){
        if(prompt){
            step=step==SUB_PROMPT?SUB:(step==LOGIN_PROMPT?LOGIN:POST);
            if(step==POST){issued=ms;challenge=sequence;challengeOpen=armed;}
            deadline=ms+9000;
            for(i=0;i<size&&step!=WAIT;i++)tx(packet[i]);
        }
        return;
    }
    if(step==LOGIN||step==POST||step==SUB){
        if(sent&&accepted){
            if(step==LOGIN&&armed){request(2);return;}
            if(step==LOGIN||step==SUB){mqtt_ok=1;deadline=ms;}
            else{report_count++;deadline=ms+10000;}
            step=ONLINE;
        }
        return;
    }
    if(!reply)return;
    switch(step){
    case AT: esp_ok=1;command(ECHO,"ATE0\r\n",2000);break;
    case ECHO: command(MODE,"AT+CWMODE=1\r\n",3000);break;
    case MODE: command(CLOSE,"AT+CIPCLOSE\r\n",3000);break;
    case CLOSE: command(MUX,"AT+CIPMUX=0\r\n",3000);break;
    case MUX: command(NORMAL,"AT+CIPMODE=0\r\n",3000);break;
    case NORMAL:
        if(join_cmd[0])command(JOINING,join_cmd,30000);
        else command(IP,"AT+CIFSR\r\n",3000);
        break;
    case JOINING: command(IP,"AT+CIFSR\r\n",3000);break;
    case IP:
        if(!ip){fail(10);break;}
        wifi_ok=1;
        command(TCP,"AT+CIPSTART=\"TCP\",\"broker.emqx.io\",1883\r\n",25000);
        break;
    case TCP:
        if(connected){tcp_ok=1;connack=255;request(1);}
        break;
    }
}
int main(void)
{
    U adc_ready=init(),soil_at=0,dht_at=2100,screen_at=300,page=0;
    U sum=0,count=0;
    reserveEpoch();
    deadline=2600;
    for(;;){
        if(due(soil_at)){
            soil_at=ms+50;
            soil_raw=adc_ready?read_adc():4096;
            if(invalidSoil(soil_raw)){
                sum=count=0;control(soil_raw);
            }else{
                sum+=soil_raw;
                if(++count==3){control(sum/3);sum=count=0;}
            }
        }
        if(challengeOpen&&ms-issued>=15000)challengeOpen=0;
        network();
        if(due(dht_at)){
            dht_at=ms+2200;
            dht_valid=dht();
            if(dht_valid)dht_ok++;else dht_fail++;
        }
        if(due(screen_at)){
            screen_at=ms+250;
            if(!oled_ok){display_init();screen_at=ms+1000;}
            else{
                if(page==0)row(0,soil_avg,soil_humidity,!fault);
                if(page==1)row(1,dht_temp,dht_ok%1000,dht_valid);
                if(page==2)row(2,dht_humi,dht_fail%1000,dht_valid);
                if(page==3)row(3,pump_on,mqtt_ok,1);
                page=(page+1)%4;
            }
        }
    }
}



