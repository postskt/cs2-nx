// Resolve into scratch storage. Prediction must never run VM commands or load models.
static void warmActor(Page *p,int i){
 char mf[8][64]={{0}};Portrait a;
 char symbol[96];if(symbolKey(p,i,symbol))queueWarm(symbol,-1);
 if(*p->motion[i])parseMotionFields(p->motion[i],mf);
 if(nx_supported(ROOT "story-rigs/",mf)||!resolveParts(&a,i,p,mf))return;
 for(int k=0;k<3;k++)queueWarm(a.layer[k],!k&&!*a.layer[2]?p->expr[i]:-1);
}
static void warmCast(Page *p){
 if(!warm.thread)return;
 // Tail first: a cold render can decode the first actor while the worker handles the last.
 for(int i=4;i>=0;i--)if(*p->motion[i]||*p->fg[i])warmActor(p,i);
}
// Track literal string assignments locally. Conditional writes are left to the VM.
typedef struct {int index;char value[96];} WarmString;
static int expandWarm(char dst[256],const char *src,WarmString *vars,int n){
 int len=0;
 while(*src&&len<250){
  if(!strncmp(src,"$str",4)&&isdigit((unsigned char)src[4])){
   char *end;long id=strtol(src+4,&end,10);src=end;
   if(id<0||id>=1024)return 0;
   const char *v=strings[id];
   for(int j=n-1;j>=0;j--)if(vars[j].index==id){v=vars[j].value;break;}
   if(!*v)v="?";
   while(*v&&len<250)dst[len++]=*v++;
  }else dst[len++]=*src++;
 }
 dst[len]=0;return 1;
}
extern int nx_candidate(const char*,const char [][64]);
extern int nx_warm(int,const char*,const char [][64],const U*,U);
extern void nx_warm_stop(void);
extern unsigned nx_warm_stat(int);
static void predictCast(Page *p){
 if(!warm.thread||!buf||base>size||size-base<3||pc>=count)return;
 static Page scratch;scratch=*p;unsigned seen=0,resident=0;int mask=0;WarmString vars[24];int n=0;
 for(U j=pc;j<count&&j-pc<128&&seen!=31;j++){
  U off=get32(buf+base-4*(count-j));if(off>size-base-3)break;
  const unsigned char *s=buf+base+off+2;
  if(s[-1]!=48)continue;
  if(!memchr(s,0,size-(s-buf)))break;
  const char *cmd=(const char*)s;
  if(!strncmp(cmd,"next ",5)||!strncmp(cmd,"fex ",4)||!strncmp(cmd,"goto ",5))break;
  int i;char value[96];
  if(!strncmp(cmd,"eg ",3)){
   if(sscanf(cmd,"eg %d %95s",&i,value)==2&&(unsigned)i<6&&
      !strpbrk(value,"$,")&&strcmp(value,"pos")&&strcmp(value,"arc")&&
      strcmp(value,"stop")&&strcmp(value,"fade")&&strcmp(value,"blend")&&
      strncmp(value,"m2",2)&&strncmp(value,"amove",5))queueWarm(value,-1);
   continue;
  }
  if(!mask&&sscanf(cmd,"rwipe %63s %d",value,&i)==2&&i>0&&i<=600){
   queueWarm(value,0);mask=1;continue;
  }
  if(!strncmp(cmd,"str ",4)&&n<24&&sscanf(cmd,"str %d %95s",&vars[n].index,vars[n].value)==2){n++;continue;}
  if(strncmp(cmd,"mpl ",4)&&strncmp(cmd,"fg ",3))continue;
  if(sscanf(cmd,"%*s %d %95s",&i,value)!=2||(unsigned)i>=5||(seen&(1u<<i)))continue;
  char *comma=strchr(value,',');if(!comma)continue;
  if(*cmd=='m'){if(!expandWarm(scratch.motion[i],value,vars,n))continue;}
  else{if(strchr(value,'$'))continue;*comma++=0;strcpy(scratch.fg[i],value);scratch.expr[i]=atoi(comma);
   // An expression icon belongs to the current body, even when hidden.
   size_t len=strlen(value);
   if((resident&(1u<<i))&&len>=6&&!strcasecmp(value+len-6,"maikon")){
    char symbol[96];if(symbolKey(&scratch,i,symbol))queueWarm(symbol,-1);
    continue;
   }
   scratch.motion[i][0]=0;}
  char fields[8][64];
  parseMotionFields(scratch.motion[i],fields);
  if(nx_candidate(ROOT "story-rigs/",fields)){
   // A two-key cut may start on the resident body. Look one key
   // further for each occupied slot without adding another worker.
   int same=nx_warm(i,ROOT "story-rigs/",fields,live<=1&&bgSerial?&scaled[0][0]:NULL,bgSerial);
   if(live>1&&same&&!(resident&(1u<<i))){resident|=1u<<i;continue;}
  }
  else warmActor(&scratch,i);
  seen|=1u<<i;
 }
}
