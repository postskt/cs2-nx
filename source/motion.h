#include <ctype.h>
static int nums[1024];
static char strings[1024][96];
// Opt-in, monotonic completion bits. Never persist ordinary story variables.
static unsigned char completion[1024],unlocked[1024];
static void mergeCompletion(void){
 for(int i=0;i<1024;i++)if(unlocked[i])nums[i]=1;
}
static void readCompletion(void){
 memset(completion,0,sizeof completion);memset(unlocked,0,sizeof unlocked);
 FILE *f=fopen(ROOT "clear-flags.txt","r");if(!f)return;
 char line[64],path[96],extra;int id;
 while(fgets(line,sizeof line,f)){
  if(sscanf(line,"%d %c",&id,&extra)!=1||(unsigned)id>=1024)continue;
  completion[id]=1;
  snprintf(path,sizeof path,ROOT "clear-%d.flag",id);
  FILE *in=fopen(path,"rb");
  if(in){unlocked[id]=fgetc(in)=='1';fclose(in);}
 }
 fclose(f);mergeCompletion();
}
static int finishStory(int persist){
 int ok=1;
 for(int i=0;i<1024;i++)if(completion[i]&&!unlocked[i]&&nums[i]==1){
  unlocked[i]=1;
  if(!persist)continue;
  char path[96];snprintf(path,sizeof path,ROOT "clear-%d.flag",i);
  FILE *out=fopen(path,"wb");
  if(!out){ok=0;continue;}
  int written=fputc('1',out);if(fclose(out)||written==EOF)ok=0;
 }
 return ok;
}
static void resetStoryVars(void){
 memset(nums,0,sizeof nums);memset(strings,0,sizeof strings);
 pendingVar=-1;pendingForm[0]=0;mergeCompletion();
}
static const char *ws(const char *s){while(*s==' '||*s=='\t')s++;return s;}
static long atom(const char **s,int *ok){
 const char *a=ws(*s);int type=*a=='#'?1:!strncmp(a,"$str",4)?4:0;
 a+=type;char *end;long v=strtol(a,&end,10);
 if(end==a||(type&&(v<0||v>=1024))){*ok=0;return 0;}
 *s=ws(end);return type==1?nums[v]:type==4?strtol(strings[v],NULL,10):v;
}
static long sumValue(const char **s,int *ok){
 long a=atom(s,ok);
 while(*ok&&(**s=='+'||**s=='-')){
  int sign=*(*s)++=='+'?1:-1;
  long b=atom(s,ok);a=(int)((U)a+sign*(U)b);
 }
 return a;
}
static int expression(const char **s,int level,int *ok,int depth){
 if(depth>40){*ok=0;return 0;}
 *s=ws(*s);
 if(level<2){
  int v=expression(s,level+1,ok,depth+1);
  while(*ok&&!strncmp(*s,level?"&&":"||",2)){
   *s+=2;int r=expression(s,level+1,ok,depth+1);
   v=level?v&&r:v||r;
  }
  return v;
 }
 if(**s=='!'){(*s)++;return !expression(s,2,ok,depth+1);}
 if(**s=='('){
  (*s)++;int r=expression(s,0,ok,depth+1);
  if(**s!=')')*ok=0;else *s=ws(*s+1);
  return r;
 }
 if(!strncmp(*s,"$str",4)){
  int id,n;
  if(sscanf(*s,"$str%d%n",&id,&n)==1&&(unsigned)id<1024){
   const char *op=ws(*s+n);
   if(!strncmp(op,"==",2)||!strncmp(op,"!=",2)){
    const char *q=ws(op+2);
    if(*q=='"'){
     const char *e=strchr(q+1,'"');if(!e){*ok=0;return 0;}
     *s=ws(e+1);size_t len=e-q-1;
     int eq=strlen(strings[id])==len&&!memcmp(strings[id],q+1,len);
     return *op=='='?eq:!eq;
    }
   }
  }
 }
 long a=strchr("=<>",**s)?0:sumValue(s,ok);
 const char *ops[]={"==","!=",">=","<=",">","<"};
 for(int i=0;i<6;i++){
  int len=strlen(ops[i]);
  if(!strncmp(*s,ops[i],len)){
   *s+=len;long b=atom(s,ok);
   return i==0?a==b:i==1?a!=b:i==2?a>=b:i==3?a<=b:i==4?a>b:a<b;
  }
 }
 return a!=0;
}
static const char *guard(const char *s){
 s=ws(s);
 if(strncmp(s,"if(",3)&&strncmp(s,"if (",4))return s;
 s=ws(s+2)+1;int ok=1,v=expression(&s,0,&ok,0);
 if(!ok||*s!=')')return NULL;
 return v?ws(s+1):"";
}
static int parseMotionFields(const char *raw,char out[8][64]){
 int f=0,j=0;memset(out,0,8*64);
 for(const char *p=raw;*p&&f<8;p++){
  if(*p==','){out[f][j]=0;f++;j=0;}
  else if(j<63)out[f][j++]=*p;
 }
 if(f<8)out[f][j]=0;
 return f+1;
}
#include "history_store.h"
static int saveWithLog(const char *path,const Page *page,int pageNum,const Page *ring,int cur){
 char tmp[256],bak[256];if(strlen(path)>245)return 0;
 snprintf(tmp,sizeof tmp,"%s.tmp",path);snprintf(bak,sizeof bak,"%s.bak",path);
 FILE *f=fopen(tmp,"wb");if(!f)return 0;
 U magic=0x35563253,pnum=(U)pageNum;
 int ok=fwrite(&magic,4,1,f)==1&&fwrite(curScene,64,1,f)==1&&fwrite(&pc,4,1,f)==1&&
  fwrite(&pnum,4,1,f)==1&&fwrite(nums,sizeof nums,1,f)==1&&
  fwrite(strings,sizeof strings,1,f)==1&&fwrite(page,sizeof *page,1,f)==1;
 U script=crc32(0,buf,size),sum=crc32(0,(Bytef*)page,sizeof *page);
 sum=crc32(sum,(Bytef*)nums,sizeof nums);sum=crc32(sum,(Bytef*)strings,sizeof strings);
 sum=crc32(sum,(Bytef*)curScene,64);sum=crc32(sum,(Bytef*)&pc,4);sum=crc32(sum,(Bytef*)&pnum,4);
 AudioPosition pos={0};if(capturePosition)capturePosition(&pos,page->bus);
 int cursor=pageNum<0?saveCursor:-1;
 sum=crc32(sum,(Bytef*)&cursor,sizeof cursor);
 sum=crc32(sum,(Bytef*)&pos,sizeof pos);
 ok=ok&&fwrite(&cursor,sizeof cursor,1,f)==1&&fwrite(&pos,sizeof pos,1,f)==1&&fwrite(&script,4,1,f)==1&&fwrite(&sum,4,1,f)==1;
 if(ok)ok=logWrite(f,ring,cur);
 if(fclose(f)!=0)ok=0;
 if(!ok){remove(tmp);return 0;}
 FILE *old=fopen(path,"rb");int hadOld=old!=NULL;
 if(old){fclose(old);remove(bak);if(rename(path,bak)){remove(tmp);return 0;}}
 if(rename(tmp,path)){if(hadOld)rename(bak,path);remove(tmp);return 0;}
 return 1;
}
static int saveState(const char *path,const Page *page,int num){
 return saveWithLog(path,page,num,NULL,0);
}
// Keep S2V1/S2V2 layout. Never overwrite live VM variables on a failed read.
typedef struct {int values[1024];char text[1024][96];Page page;} SavePayload;
static int validPageData(const Page *p){
 for(int i=0;i<6;i++){
  const Overlay *o=p->overlay+i;
  if(o->key[63]||o->x< -8192||o->x>8192||o->y< -8192||o->y>8192||(unsigned)o->alpha>255)return 0;
 }
 for(int i=0;i<2;i++){
  const Snow *snow=p->snow+i;
  if(snow->key[63]||(unsigned)snow->count>128||(unsigned)snow->alpha>255||
     (unsigned)snow->speed>20000||snow->drift< -20000||snow->drift>20000)return 0;
 }
 if(p->name[95]||p->text[1023]||p->voice[95]||p->bgm[95]||p->se[95]||p->bg[95]||p->fx.mask[63])return 0;
 for(int i=0;i<5;i++)if(p->motion[i][255]||p->fg[i][95])return 0;
 return 1;
}
static int loadWithLog(const char *path,Page *page,int *pageNum,Page *ring){
 FILE *f=fopen(path,"rb");
 if(!f&&strlen(path)<246){char bak[256];snprintf(bak,sizeof bak,"%s.bak",path);f=fopen(bak,"rb");}
 if(!f)return 0;
 SavePayload *data=calloc(1,sizeof *data);
 U magic=0,savedPc=0,pnum=0;char sc[64]={0};
 int ok=data&&fread(&magic,4,1,f)==1&&(magic==0x31563253||magic==0x32563253||magic==0x33563253||magic==0x34563253||magic==0x35563253)&&
  fread(sc,64,1,f)==1&&sc[0]&&!sc[63]&&fread(&savedPc,4,1,f)==1&&
  fread(&pnum,4,1,f)==1&&pnum&&pnum!=0x80000000u&&
  fread(data->values,sizeof nums,1,f)==1&&fread(data->text,sizeof strings,1,f)==1&&
  fread(&data->page,magic==0x31563253?offsetof(Page,place):magic==0x32563253?offsetof(Page,bus):magic==0x33563253?offsetof(Page,overlay):magic==0x34563253?offsetof(Page,snow):sizeof(Page),1,f)==1&&validPageData(&data->page);
 int cursor=-1;AudioPosition pos={0};U script=0,expected=0;
 if(ok&&magic>=0x33563253){
  U sum=crc32(0,(Bytef*)&data->page,magic==0x33563253?offsetof(Page,overlay):magic==0x34563253?offsetof(Page,snow):sizeof(Page));
  sum=crc32(sum,(Bytef*)data->values,sizeof nums);sum=crc32(sum,(Bytef*)data->text,sizeof strings);
  sum=crc32(sum,(Bytef*)sc,64);sum=crc32(sum,(Bytef*)&savedPc,4);sum=crc32(sum,(Bytef*)&pnum,4);
  ok=fread(&cursor,sizeof cursor,1,f)==1&&cursor>=-1&&cursor<16;
  sum=crc32(sum,(Bytef*)&cursor,sizeof cursor);
  ok=ok&&fread(&pos,sizeof pos,1,f)==1;
  sum=crc32(sum,(Bytef*)&pos,sizeof pos);
  ok=ok&&fread(&script,4,1,f)==1&&fread(&expected,4,1,f)==1&&sum==expected;
  for(int i=0;i<4;i++){
   MusicBus *v=data->page.bus+i;
   if(v->key[95]||(unsigned)v->from>100||(unsigned)v->to>100||(unsigned)v->ticks>36000)ok=0;
  }
 }else if(ok&&*data->page.bgm){
  MusicBus *v=data->page.bus;strcpy(v->key,data->page.bgm);v->from=v->to=100;v->revision=1;
 }
 int priorCount=0;
 LogRecord *rows=ok&&ring&&magic>=0x33563253?logRead(f,&priorCount):NULL;
 fclose(f);
 for(int i=0;ok&&i<1024;i++)if(data->text[i][95])ok=0;
 if(!ok){free(rows);free(data);return 0;}
 unsigned char *prior=buf;U oldSize=size,oldBase=base,oldCount=count,oldPc=pc;
 char oldScene[64];memcpy(oldScene,curScene,sizeof oldScene);buf=NULL;
 ok=scene(sc)&&savedPc<=count&&(magic<0x33563253||script==crc32(0,buf,size));
 // Negative page numbers refer to the instruction immediately after fex sel.
 // Validate the marker before resumePage rewinds it. No VM side effects here.
 if(ok&&(int)pnum<0){
  ok=savedPc>0&&size-base>=3;
  if(ok){
   U off=get32(buf+base-4*(count-savedPc+1));
   ok=off<=size-base-3;
   if(ok){
    const char *cmd=(const char*)buf+base+off+2;
    char form[64];int id;
    ok=cmd[-1]==48&&memchr(cmd,0,size-base-off-2)&&
       sscanf(ws(cmd),"fex sel %63s %d",form,&id)==2&&(unsigned)id<1024;
   }
  }
 }
 if(!ok){
  free(buf);buf=prior;size=oldSize;base=oldBase;count=oldCount;pc=oldPc;
  memcpy(curScene,oldScene,sizeof oldScene);free(rows);free(data);return 0;
 }
 if(ring){
  logPrior=priorCount;
  for(int i=0;i<priorCount;i++){
   Page *p=ring+64-priorCount+i;
   memset(p,0,sizeof *p);
   memcpy(p->name,rows[i].name,sizeof p->name);
   memcpy(p->text,rows[i].text,sizeof p->text);
   memcpy(p->voice,rows[i].voice,sizeof p->voice);
  }
 }
 free(rows);
 free(prior);pc=savedPc;*pageNum=(int)pnum;
 memcpy(nums,data->values,sizeof nums);mergeCompletion();memcpy(strings,data->text,sizeof strings);
 *page=data->page;free(data);restorePosition=pos;restoreMusic=1;restoreCursor=cursor;
 pendingVar=-1;pendingForm[0]=0;scriptAt=0;memset(pendingTrack,0,sizeof pendingTrack);
 return 1;
}
static int loadState(const char *path,Page *page,int *num){
 return loadWithLog(path,page,num,NULL);
}
#include "stage_commands.h"
// Transient effects are dispatched only for newly advanced pages.
enum { SE_LANES=6, SE_BASE=3 };
typedef struct {char key[96];int action,loop,gain;} EffectCue;
static EffectCue effects[SE_LANES];
static void effectCommand(Page *p,const char *s){
 int lane=0,loop=0,delay=0,volume=100;
 if(!*s){
  p->se[0]=0;
  for(int i=0;i<SE_LANES;i++)effects[i]=(EffectCue){.action=-1};
  return;
 }
 if(isdigit((unsigned char)*s)){
  char *end;long v=strtol(s,&end,10);
  if(v<0||v>=SE_LANES||(*end&&!isspace((unsigned char)*end)))return;
  lane=(int)v;s=ws(end);
 }
 EffectCue *e=effects+lane;
 if(!strncmp(s,"loop ",5)){loop=1;s=ws(s+5);}
 char key[96]={0};int n=sscanf(s,"%95s %d %d",key,&delay,&volume);
 if(!*key||!strcmp(key,"end")||!strcmp(key,"stop")){
  *e=(EffectCue){.action=-1};p->se[0]=0;return;
 }
 if(!strcmp(key,"vol")){
  if(n>=2)e->gain=1+(delay<0?0:delay>100?100:delay);
  return;
 }
 if(!strcmp(key,"loop")||!strcmp(key,"fade"))return;
 *e=(EffectCue){.action=1,.loop=loop,.gain=n>=3?1+(volume<0?0:volume>100?100:volume):e->gain};
 strcpy(e->key,key);strcpy(p->se,key);
}
#include "overlay_commands.h"
static void command(Page *p,const char *s){
 if(!strcmp(s,"wait"))queuedFx.cursor=queuedFx.end;
 if(!strncmp(s,"particle2 ",10)){snowCommand(p,s+10);return;}
 if(!strcmp(s,"eg")||!strncmp(s,"eg ",3)){overlayCommand(p,s+2);return;}
 if(!strncmp(s,"forcemesdel ",12)){p->suppressMessage=atoi(s+12)!=0;return;}
 if(stageCommand(p,s))return;
 if(!strncmp(s,"pcm ",4)){
  char token[96],op[16];
  int n=sscanf(s+4,"%95s %15s",token,op);
  if(n==2&&strspn(token,"0123456789")==strlen(token)&&!strcmp(op,"end")){
   if(!strcmp(token,"0"))p->voice[0]=0;
  }else if(n>=1)strcpy(p->voice,token);
  return;
 }
 if(!strcmp(s,"bgm")){memset(p->bus,0,sizeof p->bus);p->bgm[0]=0;return;}
 if(!strncmp(s,"bgm ",4)){
  char key[96]={0};int channel=0,t=0,a=100,b=100;
  const char *q=ws(s+4);
  if(isdigit((unsigned char)*q)){char *end;channel=strtol(q,&end,10);q=end;if((unsigned)channel>=4)return;}
  MusicBus *v=p->bus+channel;
  int n=sscanf(q,"%95s %d %d %d",key,&t,&a,&b);
  if(!strcasecmp(key,"fade")){
   if(n<3)return;
   if(n==3){b=a;a=v->to;}
  }else if(!strcasecmp(key,"vol")){if(n<2)return;a=b=t;t=0;}
  else if(n<1||isdigit((unsigned char)*key)||!strcasecmp(key,"end")||!strcasecmp(key,"stop")){
   a=v->to;b=0;if(t<=0)v->key[0]=0;
  }else{strcpy(v->key,key);a=t>0?0:100;b=100;}
  v->from=a<0?0:a>100?100:a;v->to=b<0?0:b>100?100:b;
  v->ticks=t<0?0:t>36000?36000:t;v->revision++;
  if(*v->key)strcpy(p->bgm,v->key);else p->bgm[0]=0;
  return;
 }
 if(!strncmp(s,"se ",3)||!strcmp(s,"se")){effectCommand(p,ws(s+2));return;}
 if(!strncmp(s,"cg ",3)){
  int slot=0;char a[96]={0};
  if(sscanf(s+3,"%d %95s",&slot,a)==2){if(slot==0&&strchr(a,'_'))strcpy(p->bg,a);}
  else if(sscanf(s+3,"%95s",a)==1&&strcmp(a,"fade")&&strcmp(a,"pos")&&strcmp(a,"arc")&&
          strcmp(a,"tone")&&strcmp(a,"attr_def")&&strcmp(a,"stop")&&!(isdigit((unsigned char)a[0])&&!a[1]))strcpy(p->bg,a);
  return;
 }
 if(!strncmp(s,"max ",4)){
  int ok=1;const char *q=s+4;long dest=atom(&q,&ok),best=0;int winner=0;
  for(int i=0;ok&&*ws(q)&&i<1024;i++){
   long curr=atom(&q,&ok);if(i==0||curr>best){winner=i;best=curr;}
  }
  if(ok&&(unsigned)dest<1024)nums[dest]=winner;
  return;
 }
 int id,v,k;char val[96],key[12];
 if(sscanf(s,"strcmp %d $str%d %95s",&id,&k,val)==3&&(unsigned)id<1024&&(unsigned)k<1024){
  nums[id]=strcmp(strings[k],val);return;
 }
 if(sscanf(s,"#%d += %d",&id,&v)==2&&(unsigned)id<1024){nums[id]=(int)((U)nums[id]+(U)v);return;}
 if(sscanf(s,"#%d = %d",&id,&v)==2&&(unsigned)id<1024)nums[id]=v;
 else if(sscanf(s,"str %d %95s",&id,val)==2&&(unsigned)id<1024)strcpy(strings[id],val);
 else if(!strcmp(s,"mpl")){memset(p->motion,0,sizeof p->motion);memset(p->place,0,sizeof p->place);}
 else if(!strcmp(s,"fg")){memset(p->fg,0,sizeof p->fg);memset(p->expr,0,sizeof p->expr);}
 else if(sscanf(s,"%11s %d %95s",key,&id,val)==2&&(unsigned)id<5){
  if(!strcmp(key,"mpl")){p->motion[id][0]=0;p->place[id]=(Placement){0};}
  if(!strcmp(key,"fg")){p->fg[id][0]=0;p->expr[id]=0;}
 }
 else if(!strcmp(s,"bg"))p->bg[0]=0;
 else if(sscanf(s,"%11s %d %95s",key,&id,val)==3&&(unsigned)id<5){
  if(!strcmp(key,"bg")&&id==0){
   // Movement and solid fills are commands, not HG-3 file names.
   if(!strcmp(val,"m2move"))return;
   if(!strcasecmp(val,"$ff000000")){strcpy(p->bg,"bg_black");return;}
   if(!strcasecmp(val,"$ffffffff")){strcpy(p->bg,"bg_white");return;}
   if(strcmp(val,"pos")&&strcmp(val,"blur")&&strcmp(val,"mode")&&strcmp(val,"scale")&&strcmp(val,"fade")&&strcmp(val,"arc")&&strcmp(val,"blend")&&strcmp(val,"quake")&&strcmp(val,"move")&&strncmp(val,"amove",5))strcpy(p->bg,val);
   return;
  }
  if(!strcmp(key,"fg")&&strchr(val,',')){
   char *q=strchr(val,',');*q++=0;
   strcpy(p->fg[id],val);p->expr[id]=atoi(q);return;
  }
  if(strcmp(key,"mpl")||!strchr(val,','))return;
  char *q=val;int j=0;
  while(*q&&j<250){
   if(!strncmp(q,"$str",4)&&isdigit((unsigned char)q[4])){
    long index=strtol(q+4,&q,10);
    const char *a=index>=0&&index<1024&&strings[index][0]?strings[index]:"?";
    while(*a&&j<250)p->motion[id][j++]=*a++;
   }else p->motion[id][j++]=*q++;
  }
  p->motion[id][j]=0;
 }
}


static int portraitChanged(const Page *a,const Page *b){
 for(int i=0;i<5;i++)if(strcmp(a->motion[i],b->motion[i])||strcmp(a->fg[i],b->fg[i])||a->expr[i]!=b->expr[i])return 1;
 return 0;
}
