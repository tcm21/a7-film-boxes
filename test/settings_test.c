/* The real ARM code of settings.c against a stand-in for the camera's message service. */
static void out(const char*s){int n=0;while(s[n])n++;register long r0 __asm__("r0")=1,r1 __asm__("r1")=(long)s,r2 __asm__("r2")=n,r7 __asm__("r7")=4;__asm__ volatile("svc 0":"+r"(r0):"r"(r1),"r"(r2),"r"(r7):"memory");}
static void quit(int c){register long r0 __asm__("r0")=c,r7 __asm__("r7")=248;__asm__ volatile("svc 0":"+r"(r0):"r"(r7));for(;;);}
static int msg[16],busy,seen[16],n,failsend,size=1,syncs; static unsigned char store=5;
static int eq(const char*a,const char*b){while(*a&&*a==*b)a++,b++;return *a==*b;}
static int al(int q,void**p,int s,int w){if(q!=0x3e014d||s!=0x40||w!=1||busy)quit(2);for(int i=0;i<16;i++)msg[i]=0x5a5a5a5a;busy=1;*p=msg;return 0;}
static int sn(int q,void*p){if(q!=0x3e014d||p!=msg)quit(3);n++;for(int i=0;i<16;i++)seen[i]=msg[i];if(msg[3]!=q||msg[4]||msg[5])quit(4);if(failsend)return -1;
 int nargs=msg[0]==0||msg[0]==2?1:msg[0]==3?2:msg[0]==8?3:msg[0]==15?0:9;if(msg[2]!=nargs)quit(5);for(int i=6+nargs;i<16;i++)if(msg[i])quit(6);int id=msg[0]==8?msg[7]:msg[6];
 if(msg[0]!=15&&id!=0x107075c){msg[1]=-2;return 0;}
 if(msg[0]==0)msg[1]=size;if(msg[0]==2)msg[1]=4;if(msg[0]==3){*(unsigned char*)msg[7]=store;msg[1]=1;}if(msg[0]==8){if(msg[6]!=0x107)quit(7);store=*(unsigned char*)msg[8];msg[1]=1;}if(msg[0]==15){syncs++;msg[1]=0;}return 0;}
static int fr(int q,void*p){if(!busy||p!=msg)quit(8);busy=0;return 0;}
void*dlopen(const char*a,int b){return eq(a,"libosal_uipc.so")?(void*)1:0;}
void*dlsym(void*l,const char*s){return eq(s,"osal_valloc_msg_wait")?(void*)al:eq(s,"osal_snd_sync_msg")?(void*)sn:eq(s,"osal_free_msg")?(void*)fr:0;}
extern int Java_com_a7boxes_BoxSettings_nativeSetting(void*,void*,int,int,int);
#define S(o,i,v) Java_com_a7boxes_BoxSettings_nativeSetting(0,0,o,i,v)
static void ok(const char*t,int c){out(c?"PASS ":"FAIL ");out(t);out("\n");if(!c)quit(1);}
__attribute__((used)) static void go(void){
 ok("setting messages: read",S(1,0x107075c,0)==5&&seen[0]==3);ok("  attribute",S(0,0x107075c,0)==4);ok("  write, and read back",S(2,0x107075c,0xfe)==0&&store==0xfe&&S(1,0x107075c,0)==0xfe);
 ok("  store",S(3,0,0)==0&&syncs==1&&!busy);ok("  unknown setting refused",S(1,0x1234567,0)==-2&&S(2,0x1234567,1)==-2&&store==0xfe);
 size=4;n=0;ok("  a longer setting is never read or written",S(1,0x107075c,0)==-10003&&S(2,0x107075c,1)==-10003&&n==2&&store==0xfe);size=1;failsend=1;ok("  no answer: error",S(1,0x107075c,0)<0);quit(0);}
__attribute__((naked,used)) void _start(void){__asm__("mov r0,sp\n bic sp,sp,#7\n bl go\n");}
