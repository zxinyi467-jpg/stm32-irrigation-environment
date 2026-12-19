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

