/* Runs the look hook exactly where the installer put it, in a copy of the camera's memory, with stand-ins for Sony's functions.
 * harness <mem file> <libObj base> <camera core memory file> <setting> <style> <box> [more styles and boxes] */
typedef unsigned u32;
static long sc6(long n,long a,long b,long c,long d,long e,long f){register long r0 __asm__("r0")=a,r1 __asm__("r1")=b,r2 __asm__("r2")=c,r3 __asm__("r3")=d,r4 __asm__("r4")=e,r5 __asm__("r5")=f,r7 __asm__("r7")=n;__asm__ volatile("svc 0":"+r"(r0):"r"(r1),"r"(r2),"r"(r3),"r"(r4),"r"(r5),"r"(r7):"memory");return r0;}
static void p(const char*s){int n=0;while(s[n])n++;sc6(4,1,(long)s,n,0,0,0);} static void die(const char*s){p("HARNESS FAIL ");p(s);p("\n");sc6(248,1,0,0,0,0,0);}
static u32 hex(const char*s){u32 v=0;for(s+=2;*s;s++)v=v<<4|(*s<='9'?*s-'0':*s-'a'+10);return v;}
/* the stand-in records everything it was given: r0-r11, sp, lr and three stack words */
__attribute__((used)) u32 rec[17], which;
__attribute__((naked,used)) static void stand38(void){__asm__("push {r0,r1}\n movw r0,#:lower16:which\n movt r0,#:upper16:which\n mov r1,#0x38\n str r1,[r0]\n b 1f\n"
 ".globl stand3c\nstand3c: push {r0,r1}\n movw r0,#:lower16:which\n movt r0,#:upper16:which\n mov r1,#0x3c\n str r1,[r0]\n"
 "1: movw r0,#:lower16:rec\n movt r0,#:upper16:rec\n add r0,r0,#8\n stm r0,{r2-r11}\n sub r0,r0,#8\n ldr r1,[sp]\n str r1,[r0]\n ldr r1,[sp,#4]\n str r1,[r0,#4]\n add sp,sp,#8\n str sp,[r0,#48]\n str lr,[r0,#52]\n"
 " ldr r1,[sp]\n str r1,[r0,#56]\n ldr r1,[sp,#4]\n str r1,[r0,#60]\n ldr r1,[sp,#8]\n str r1,[r0,#64]\n push {r4,lr}\n bl during\n pop {r4,lr}\n movw r0,#0xbeef\n bx lr\n");}
extern void stand3c(void);
/* calls f with r0-r3 and three stack words from a[], known values in r4-r11; checks they survive. Returns r0. */
__attribute__((naked)) static u32 call(u32 f,const u32*a,u32*out){__asm__("push {r4-r11,lr}\n sub sp,sp,#52\n str r2,[sp,#48]\n mov ip,r0\n mov lr,r1\n ldr r4,[lr,#16]\n str r4,[sp]\n ldr r4,[lr,#20]\n str r4,[sp,#4]\n ldr r4,[lr,#24]\n str r4,[sp,#8]\n ldr r4,[lr,#28]\n str r4,[sp,#44]\n"
 " str sp,[r2,#40]\n ldm lr,{r0-r3}\n mov r4,#0x44\n mov r5,#0x55\n mov r6,#0x66\n mov r7,#0x77\n mov r8,#0x88\n mov r9,#0x99\n mov r10,#0xaa\n mov r11,#0xbb\n adr lr,1f\n bx ip\n"
 "1: str r0,[sp,#40]\n ldr r0,[sp,#48]\n stm r0,{r4-r11}\n str sp,[r0,#32]\n ldr r0,[sp,#40]\n add sp,sp,#52\n pop {r4-r11,pc}\n");}
static volatile u32*isp; static u32 seen[4]; static int dfd;
/* what Sony's function finds when it is called, and the camera core's answer: its own colours if it may write; if held, the
 * tail of a write that was already under way */
__attribute__((used)) static void during(void){u32 w=0;unsigned long long at=0x83b319a0ull,ps;sc6(140,dfd,0,(u32)at,(long)&ps,0,0);sc6(3,dfd,(long)&w,4,0,0,0);
 seen[0]=w;seen[1]=isp[0xc0+40];seen[2]=isp[0x143];seen[3]++;
 if(w==0x30a8f500){for(int i=0;i<96;i++)isp[0xc0+i]=i*3;for(int i=0;i<9;i++)isp[0x143+i]=100+i;}else{for(int i=60;i<96;i++)isp[0xc0+i]=7;for(int i=5;i<9;i++)isp[0x143+i]=9;}}
static void hit(u32 mgr,u32 slot,u32 id,const u32*x){u32 a[8]={mgr,id,x[0],x[1],x[2],x[3],x[4],x[5]},out[12];
 u32 f=*(u32*)(*(u32*)mgr+slot); which=0; u32 r=call(f,a,out);
 if(r!=0xbeef)die("return value"); if(which!=slot)die("wrong Sony function");
 for(int i=0;i<4;i++)if(rec[i]!=a[i])die("argument"); for(int i=0;i<8;i++){if(out[i]!=0x44u+0x11u*i)die("register on the way out");}
 if(out[8]!=out[10])die("stack pointer");if(rec[12]&7)die("stack alignment"); for(int i=0;i<3;i++)if(rec[14+i]!=a[4+i])die("stack argument");}
/* a menu with rows, for Sony's own getStringResId, which has the installer's change at its end */
static u32 ROOT[10],MID[10],ROW[10],nested;
static u32 m8(u32 t,u32*r){(void)t;*r=(u32)ROOT;return 1;} static u32 m1c(u32 t,u32 i){(void)t;(void)i;return 3;}
static u32 m64(u32 t,u32 i,u32 n,u32*r){(void)t;if(n!=3)die("row number");*r=(u32)(i==(u32)ROOT&&nested?MID:ROW);return 1;}
static u32 m60(u32 t,u32 i){(void)t;return i==(u32)MID;} static u32 m38(u32 t,u32 i){(void)t;return i?((u32*)i)[3]:~0u;}
static u32 rowtext(u32 o,u32 text,u32 icon,int sub){static u32 vt[32],obj[1],util[1];vt[2]=(u32)m8;vt[7]=(u32)m1c;vt[25]=(u32)m64;vt[24]=(u32)m60;vt[14]=(u32)m38;
 obj[0]=(u32)vt;util[0]=(u32)obj;nested=sub;ROW[3]=text;ROW[4]=icon;MID[3]=0x1234;u32 a[8]={(u32)util,1,2,3,4,5,6,7},out[12];u32 r=call((o+0x869832)|1,a,out);
 for(int i=0;i<8;i++)if(out[i]!=0x44u+0x11u*i)die("register after the row's text");if(out[8]!=out[10])die("stack after the row's text");return r;}
static void map(int fd,u32 a,u32 n,int prot,int fl){if((u32)sc6(192,a,n,prot,fl|0x10,fd,fd<0?0:a>>12)!=a)die("map");}
static u32 num(const char*s){u32 v=0;for(;*s;s++)v=v*10+*s-'0';return v;}
static void px(u32 v){char b[10];for(int i=0;i<8;i++)b[i]="0123456789abcdef"[v>>(28-4*i)&15];b[8]=' ';b[9]=0;p(b);}
__attribute__((used)) static void entry(long*sp){int n=sp[0];char**v=(char**)(sp+1); int fd=sc6(5,(long)v[1],2|0400000,0,0,0,0); if(fd<0)die("open"); u32 o=hex(v[2]);
 dfd=sc6(5,(long)v[3],2|0400000,0,0,0,0); if(dfd<0)die("open core"); isp=(volatile u32*)sc6(192,0,0x1000,3,1,dfd,0xf3215); if((u32)isp>0xfffff000u)die("map core");
 map(fd,o+0x132a000,0x1000,5,1);map(fd,o+0x14a9000,0x1000,3,1);map(fd,o+0x1384000,0x1000,1,1);map(fd,0x42005000,0x1000,5,1);map(fd,o+0x869000,0x1000,5,1);map(-1,o+0x841000,0x1000,7,0x22);
 *(unsigned short*)(o+0x841710)=0xf8df;*(unsigned short*)(o+0x841712)=0xf000;*(u32*)(o+0x841714)=(u32)stand3c;
 sc6(0xf0002,o+0x841000,o+0x842000,0,0,0,0);
 u32 mgr[2]={o+0x1384fa8,0};
 for(int k=5;k+1<n;k+=2){if(num(v[k])==99){u32 ts[2]={num(v[k+1])/10,num(v[k+1])%10*100000000};p("waiting\n");while(sc6(162,(long)ts,(long)ts,0,0,0,0)==-4);continue;}u32 b[6]={num(v[k]),num(v[k+1]),1,0xfffffffe,2,0x5a5a}; u32 c=seen[3]; hit((u32)mgr,0x3c,num(v[4]),b); if(seen[3]!=c+1)die("Sony's function not called once"); p("seen ");px(seen[0]);px(seen[1]);px(seen[2]);p("\n");
  p("rows ");for(int s=0;s<2;s++){for(u32 i=0;i<6;i++)px(rowtext(o,0x204e126,0x205c869+i,s));px(rowtext(o,0x204e126,0x205c8b7,s));px(rowtext(o,0x204e126,0x20ca281,s));px(rowtext(o,0x204e146,0x205c86a,s));}p("\n");}
 int f=sc6(5,(long)"/",0,0,0,0,0); if(f>8)die("files left open"); p("harness ok\n");sc6(248,0,0,0,0,0,0);}
__attribute__((naked,used)) void _start(void){__asm__("mov r0,sp\n bic sp,sp,#7\n bl entry\n");}
