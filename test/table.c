/* Runs Sony's own colour table controller (av-cam +0x366710) from the copy of the camera's memory, as the camera would.
 * table <dev/mem file> <0 live view, 1 photo> <passes> [1: the other way through Sony's code]   per pass: was a table built */
typedef unsigned u32; typedef unsigned char u8;
static long sc(long n,long a,long b,long c,long d,long e,long f){register long r0 __asm__("r0")=a,r1 __asm__("r1")=b,r2 __asm__("r2")=c,r3 __asm__("r3")=d,r4 __asm__("r4")=e,r5 __asm__("r5")=f,r7 __asm__("r7")=n;__asm__ volatile("svc 0":"+r"(r0):"r"(r1),"r"(r2),"r"(r3),"r"(r4),"r"(r5),"r"(r7):"memory");return r0;}
static void p(const char*s){int n=0;while(s[n])n++;sc(4,1,(long)s,n,0,0,0);} static void px(u32 v){char b[10];for(int i=0;i<8;i++)b[i]="0123456789abcdef"[v>>(28-4*i)&15];b[8]=' ';b[9]=0;p(b);}
#define VA 0x43541000u
#define ST 0x44141000u   /* the state block: memory 0x84141000 */
__attribute__((used)) static void entry(long*sp){char**v=(char**)(sp+1);int fd=sc(5,(long)v[1],2|0400000,0,0,0,0);
 if((u32)sc(192,VA,0x1000000,7,0x11,fd,0x83541)!=VA){p("map failed\n");sc(248,1,0,0,0,0,0);}
 int photo=v[2][0]=='1',n=v[3][0]-'0'; static u8 in[0x400],out[0x400],dbg[0x100],misc[0x1000]; static u32 ctx[8];
 ctx[0]=(u32)in;ctx[2]=(u32)out;ctx[3]=ST;ctx[5]=(u32)dbg;*(u32*)(in+0xbc)=(u32)misc;
 in[1]=photo;in[0x23]=v[4][0]=='1'?7:8;in[0x22]=1;out[5]=photo;out[2]=photo?1:0;out[0x7e]=0;
 u32*t=(u32*)(ST+0x8c4+0x654*photo);
 for(int i=0;i<n;i++){u32 was=*t;*t=~0u;((void(*)(void*))(VA+0x366710+1))(ctx);int built=*t!=~0u;if(!built)*t=was;
  p("pass ");px(built);px(((u8*)ST)[0x89c]);p("\n");}
 sc(248,0,0,0,0,0,0);}
__attribute__((naked,used)) void _start(void){__asm__("mov r0,sp\n bic sp,sp,#7\n bl entry\n");}
