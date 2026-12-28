/* Runs the save hook where the installer put it, in a copy of the camera's memory, with a stand-in for Sony's save routine that builds
 * the file as dcf_Lib::WriteMpoFile does and writes it to <out folder>/<photo number>.
 * harness <mem file> <libObj> <libmpr> <libptp> <libmprdummy> <out folder> <seed> <photos> <folder with real pictures 0 to 3>
 * photos: n a real picture (they take turns), r the same with odd preview sizes and places, M0 to M2 the grain switch, T0 to T6 the next photo was taken with that box whatever the menu says now, X its own data says nothing, B1 to B6 and B0 choose a Style Box in A7 Film Boxes, d damaged, v cut short, x of another kind, e preview ends with its mapping, q next one at once, R record with RAW part, W wait until the helper has ended, 0-9 tenths of a second
 *  odd ones: N real, but to be saved without grain, z null pointers, c two photos, u memory not mapped, h two mappings, b preview before the picture, g wide gap, s no preview, k header elsewhere, t tiny */
typedef unsigned u32; typedef unsigned char u8;
#include "data.h"
static long sc6(long n,long a,long b,long c,long d,long e,long f){register long r0 __asm__("r0")=a,r1 __asm__("r1")=b,r2 __asm__("r2")=c,r3 __asm__("r3")=d,r4 __asm__("r4")=e,r5 __asm__("r5")=f,r7 __asm__("r7")=n;__asm__ volatile("svc 0":"+r"(r0):"r"(r1),"r"(r2),"r"(r3),"r"(r4),"r"(r5),"r"(r7):"memory");return r0;}
static void p(const char*s){int n=0;while(s[n])n++;sc6(4,1,(long)s,n,0,0,0);} static void die(const char*s){p("HARNESS FAIL ");p(s);p("\n");sc6(248,1,0,0,0,0,0);}
static u32 hex(const char*s){u32 v=0;for(s+=2;*s;s++)v=v<<4|(*s<='9'?*s-'0':*s-'a'+10);return v;}
static u32 num(const char*s){u32 v=0;for(;*s;s++)v=v*10+*s-'0';return v;}
static void nap(u32 ms){u32 t[2]={0,0};while(ms>=1000){t[0]++;ms-=1000;}t[1]=ms*1000000;while(sc6(162,(long)t,(long)t,0,0,0,0)==-4);}
void*memset(void*d,int c,u32 n){u8*q=d;while(n--){*q++=c;__asm__ volatile("":::"memory");}return d;} void*memcpy(void*d,const void*s,u32 n){u8*q=d;const u8*r=s;while(n--){*q++=*r++;__asm__ volatile("":::"memory");}return d;}
__attribute__((used)) u32 rec[16],SLOT,result; static u32 seed; static u32 rnd(u32 n){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;u32 v=seed;while(v>=n){if(v>=n<<8&&n<1u<<20)v-=n<<8;else v-=n;}return v;}
__attribute__((naked,used)) static void stand(void){__asm__(".arm\n push {r0,r1}\n movw r0,#:lower16:rec\n movt r0,#:upper16:rec\n add r0,r0,#8\n stm r0,{r2-r11}\n sub r0,r0,#8\n ldr r1,[sp]\n str r1,[r0]\n ldr r1,[sp,#4]\n str r1,[r0,#4]\n add sp,sp,#8\n str sp,[r0,#48]\n str lr,[r0,#52]\n movw r0,#0xbeef\n bx lr\n");}
/* same frame as Sony's wrapper: six registers, 0x18 bytes, then the call through the pointer and the wait */
__attribute__((naked,used)) static void wrap(void){__asm__(".arm\n push {r4-r8,lr}\n sub sp,sp,#0x18\n movw ip,#:lower16:SLOT\n movt ip,#:upper16:SLOT\n ldr ip,[ip]\n ldr ip,[ip]\n blx ip\n movw r1,#:lower16:result\n movt r1,#:upper16:result\n str r0,[r1]\n bl during\n add sp,sp,#0x18\n pop {r4-r8,pc}\n");}
__attribute__((naked,used)) static void later(void){__asm__(".arm\n push {r4,r5,r7,lr}\n pop {r4,r5,r7,pc}\n");}
__attribute__((naked)) static u32 call(const u32*a,u32*out,u32 stack){__asm__("push {r4-r11,lr}\n mov ip,sp\n sub r2,r2,#64\n str ip,[r2,#0]\n str r1,[r2,#4]\n mov sp,r2\n mov lr,r0\n ldm lr,{r0-r3}\n mov r4,#0x44\n mov r5,#0x55\n mov r6,#0x66\n mov r7,#0x77\n mov r8,#0x88\n mov r9,#0x99\n mov r10,#0xaa\n mov r11,#0xbb\n bl wrap\n bl later\n ldr r0,[sp,#4]\n stm r0,{r4-r11}\n str sp,[r0,#32]\n mov r1,sp\n ldr sp,[sp]\n str r1,[r0,#36]\n pop {r4-r11,pc}\n");}
static const char*pics; static u32 turn;
static u32 pic_in(u32 at,u32 k,u32 max){char f[200];int i=0;while(pics[i]){f[i]=pics[i];i++;}f[i++]='/';f[i++]='0'+k;f[i]=0;int fd=sc6(5,(long)f,0,0,0,0,0);if(fd<0)die("no picture");u32 n=0,all=sc6(19,fd,0,2,0,0,0);sc6(19,fd,0,0,0,0,0);if(all>max)all=max;while(n<all){long w=sc6(3,fd,at+n,all-n<0x80000?all-n:0x80000,0,0,0);if(w<=0)die("picture not read");n+=w;}sc6(6,fd,0,0,0,0,0);return n;}
static u32*boxes,tk=99; static u32 lvl(struct sd*d){ if(d->mode!=M_LOOKS)return d->mode?4:0; u32 n=tk<7?tk:boxes[0]; if(boxes[19]!=BOX_MAGIC||n<1||n>6)return 0; const char*p=(char*)boxes+88+228*n; for(int i=0;i<NLOOKS;i++){int k=0;while(k<16&&p[k]==d->look[i].name[k])k++;if(k==16)return d->look[i].level;}return 0;}
static u8 mk[35580]; static int memfd;
static void maker(u32 b){ const u8*p=(u8*)boxes+88; for(u32 i=0;i<sizeof mk;i++)mk[i]=i-20000<3000||i<200?0:i*31+(i>>8)+7; if(b>6||boxes[19]!=BOX_MAGIC)return; static const u32 at[]={9260,12000,4085,35562}; for(int j=0;j<4;j++)for(int k=0;k<18;k++){u32 v=p[228*(j?0:b)+208+k]; if(v<249){v=v*v*v;while(v>=249<<12)v-=249<<12;while(v>=249)v-=249;} mk[at[j]+k]=v;}}
static u32 par[32],info[INFO/2]; static struct sd*d; static u32 shot,saving,expect; static const char*out;
static u32 hash(u32 a,u32 n){u32 h=1;for(const u32*w=(const u32*)a;n;n-=4)h=h*31+*w++;return h;}
#define HAT 0xb800u
__attribute__((used)) static void during(void){       /* what Sony does with the record it was given, straight away and later */
 static u32 my[INFO/4]; u32 had=rec[2]; if(!had||!rec[1]){nap(saving);return;} memcpy(my,(void*)had,INFO);
 u32 hdr=my[18],hsz=my[19],pic=my[20],n=my[21],sn=my[24],sz=my[25]; int own=had!=(u32)info; if((u32)own!=expect)die(own?"moved, but should not be":"not moved");
 for(u32 i=0;i<INFO/4;i++)if(my[i]!=info[i]&&i!=18&&i!=20&&i!=21&&i!=24)die("record changed"); if(own&&(my[20]!=my[18]+0x10000||my[24]<my[20]+my[21]||my[24]-my[20]-my[21]>4095||my[21]<=info[21]))die("layout of our memory");
 if(own){const u8*x=(u8*)sn,*y=(u8*)info[24];for(u32 i=0;i<sz;i++)if(x[i]!=y[i])die("preview changed");for(u32 i=0;i<0x10000;i++)if(((u8*)hdr)[i])die("header space not empty");}
 if(!expect&&(rec[3]!=1||!n||hsz!=0x10000||pic!=hdr+hsz||sn<pic+n||sn-pic-n>0x10000||!sz)){nap(saving);return;}
 nap(saving/2); memset((void*)hdr,0,hsz-HAT); u32 s=pic-HAT; for(u32 i=0;i<HAT;i++)((u8*)s)[i]=i*7+shot; *(u32*)s=0xe1ffd8ff;
 memset((void*)(pic+n),0,sn-pic-n); for(u32 i=0;i<0xa4;i++)((u8*)sn)[i]=0x5a;
 u32 len=sn+sz-s,pad=0x8000-(len&0x7fff); memset((void*)(s+len),0,pad<0x1000?pad:0x1000); len+=pad;
 char f[200];int k=0;while(out[k]){f[k]=out[k];k++;}f[k++]='/';f[k++]='0'+shot/10;f[k++]='0'+shot%10;f[k]=0; int fd=sc6(5,(long)f,0x241,0644,0,0,0);if(fd<0)die("cannot write the photo");
 for(u32 i=0;i<len;){long w=sc6(4,fd,s+i,len-i<0x80000?len-i:0x80000,0,0,0);if(w<=0)die("photo cut short");i+=w;} sc6(6,fd,0,0,0,0,0); nap(saving/2);}
static void map(int fd,u32 a,u32 n,int prot,int fl){if((u32)sc6(192,a,n,prot,fl|0x10,fd,fd<0?0:a>>12)!=a)die("map");}
#define ST 0x18000u
#define PH 0x25700000u
static void hit(u32 a1,u32 a2,u32 cnt){u32 a[4]={0x1234567c,a1,a2,cnt},o[12],k=hash((u32)info,sizeof info)*31+hash((u32)par,sizeof par);call(a,o,ST+0x4000);
 if(result!=0xbeef)die("return value"); if(rec[0]!=a[0]||rec[1]!=a[1]||rec[3]!=a[3])die("argument"); if(rec[2]!=a[2]&&!expect)die("record swapped");
 for(int i=0;i<8;i++){if(rec[4+i]!=0x44u+0x11u*i)die("register on the way in");if(o[i]!=0x44u+0x11u*i)die("register on the way out");} if(o[8]!=o[9]||rec[12]!=o[8]-0x30)die("stack pointer");
 if(k!=hash((u32)info,sizeof info)*31+hash((u32)par,sizeof par))die("Sony's record was changed");}
__attribute__((used)) static void entry(long*sp){char**v=(char**)(sp+1);int fd=sc6(5,(long)v[1],2|0400000,0,0,0,0);if(fd<0)die("open");memfd=fd;u32 o=hex(v[2]),m=hex(v[3]),pt=hex(v[4]),md=hex(v[5]);out=v[6];pics=v[9];seed=num(v[7])*2654435761u|1;
 map(fd,o+0x13de000,0x1000,3,1);map(fd,pt+0x1e000,0x1000,5,1);map(fd,md+0x9000,0x1000,3,1);map(fd,ST,0x4000,3,1);map(fd,o+0x14a9000,0x1000,3,1);boxes=(u32*)(o+BOX_OFF);map(-1,m+0x1f2000,0x1000,7,0x22);
 *(unsigned short*)(m+0x1f23de)=0xbf00;*(unsigned short*)(m+0x1f23e0)=0xf8df;*(unsigned short*)(m+0x1f23e2)=0xf000;*(u32*)(m+0x1f23e4)=(u32)stand;sc6(0xf0002,m+0x1f2000,m+0x1f3000,0,0,0,0);
 SLOT=o+0x13dec08;d=(struct sd*)(md+0x9650); for(int i=0;i<32;i++)par[i]=0x1000+i;
 for(const char*c=v[8];*c;c++){
  if(*c>='0'&&*c<='9'){nap(100*(*c-'0'));continue;} if(*c=='T'){tk=*++c-'0';continue;} if(*c=='X'){tk=8;continue;} if(*c=='B'){boxes[0]=*++c-'0';continue;} if(*c=='M'){d->mode=*++c-'0';continue;} if(*c=='W'){for(int i=0;i<150&&d->busy;i++)nap(50);continue;}
  shot++; saving=*c=='q'?20:200; sc6(91,PH-0x100000,0x1000000,0,0,0,0); int real=0; for(const char*t="nreqRNdvx";*t;t++)real|=*t==*c; expect=lvl(d)&&!d->bad&&(*c=='n'||*c=='r'||*c=='e'||*c=='q'||*c=='R');
  u32 n=1000001+shot*7,sz=30001,gap; u32 which=turn&3; if(real){turn++;map(-1,PH+0x10000,0xc00000,3,0x22);n=pic_in(PH+0x10000,which,~0u);sc6(91,PH+0x10000,0xc00000,0,0,0,0);} if(*c=='v')n/=2; if(*c=='r')sz=1100+rnd(300000); if(*c=='t')n=4000;
  u32 pic=PH+0x10000,sn=(pic+n+4095)&~4095u; if(*c=='r'&&rnd(4)==0)sn=(pic+n+3)&~3u; if(*c=='g')sn+=0x11000; if(*c=='e')sz=0x8000; gap=sn-pic-n;(void)gap;
  u32 end=(sn+sz+4095)&~4095u;
  u32 lim=*c=='e'?end:end+0x9000; map(-1,PH,lim-PH,3,0x22);
  for(u32 a=PH;a<end;a+=4)*(u32*)a=a*2654435761u+shot; if(real)pic_in(pic,which,n); if(real&&sn<pic+n)die("bench"); if(*c=='d')for(u32 i=0;i<64;i++)((u8*)pic)[n/2+i]=0xff; if(*c=='x')for(u32 i=0;i<700;i++)if(((u8*)pic)[i]==0xff&&((u8*)pic)[i+1]==0xc0)((u8*)pic)[i+11]=0x22; *(u32*)pic=0x8400dbff; ((u8*)pic)[n-2]=0xff;((u8*)pic)[n-1]=0xd9; for(u32 a=0;a<sz;a++)((u8*)sn)[a]=a*13+shot; ((u8*)sn)[0]=0xff;((u8*)sn)[1]=0xd8;
  for(int i=0;i<INFO/2;i++)info[i]=0; info[18]=PH;info[19]=0x10000;info[20]=pic;info[21]=n;info[22]=0x40c4000;info[23]=8000;info[24]=sn;info[25]=sz; info[400]=0xabcd0000+shot; maker(tk<9?tk:boxes[0]); info[14]=(u32)mk;info[15]=sizeof mk; if(sc6(181,memfd,(long)mk,sizeof mk,0,(long)mk,0)!=sizeof mk)die("note not written"); /* here /proc/self/mem is the file with the camera's memory: what we do not share with it has to be written there */ if(*c=='R'){info[0x690/4]=0x2a000000;info[0x694/4]=sz;info[0x698/4]=0x2a100000;info[0x69c/4]=24337152;}
  if(*c=='b'){info[24]=PH-0x80000;} if(*c=='s'){info[24]=info[25]=0;} if(*c=='k'){info[18]=PH-0x20000;} if(*c=='h')sc6(125,(pic+0x20000),0x1000,1,0,0,0);
  if(*c=='u')sc6(91,PH,lim-PH,0,0,0,0);
  u32 h0=*c=='u'?0:hash(PH,end-PH); if(*c=='h'||*c=='u'||*c=='e')saving=60;
  if(*c=='u'||*c=='h'){info[25]=sz; u32 z=info[21]; info[401]=z;}
  if(*c=='u'){u32 t[4]={0x1234567c,(u32)par,(u32)info,2};(void)t;}
  if(*c=='z')hit(0,0,1); else if(*c=='c')hit((u32)par,(u32)info,2); else if(*c=='u'||*c=='h'||(*c=='e'&&!expect)){u32 k=info[21];(void)k; rec[1]=0; u32 keep=(u32)par; hit(0,(u32)info,1);(void)keep;} else hit((u32)par,(u32)info,1);
  if(expect&&h0!=hash(PH,end-PH))die("Sony's memory was changed");
  if(*c!='q')nap(60);
  tk=99;
 }
 for(int i=0;i<140&&d->busy;i++)nap(50); if(d->busy)die("helper did not end"); nap(30); if(d->in)die("lock left on");
 if(d->log){struct log*l=(struct log*)d->log;if(l->buf)die("memory not given back");for(u32 i=0;i<sizeof*l;i+=4096){u32 w=sizeof*l-i<4096?sizeof*l-i:4096;if(sc6(181,fd,d->log+i,w,0,0x60000000+i,0)!=(long)w)die("save log");}d->log=0x60000000;}   /* a place that the copy does not use */
 int f=sc6(5,(long)"/",0,0,0,0,0);if(f>4)die("files left open");p("harness ok\n");sc6(248,0,0,0,0,0,0);}
__attribute__((naked,used)) void _start(void){__asm__("mov r0,sp\n bic sp,sp,#7\n bl entry\n");}
