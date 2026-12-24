#pragma once
#include "fes_anim.h"
#include "fes_config.h"
// Bounded FES event VM. Global assignments are transactional until an event succeeds.
typedef struct {int x,y,valid;} FAnchor;
typedef struct {
 FAnchor anchor;
 FAnim anim;
 char name[48],file[48];
 int frame[2],id,x,y,pri,visible,enabled,button;
} FObject;
typedef struct {
 FOptions pending;unsigned long long modified;
 int clock,end,childResult;
 int local[1024],global[1024],n,exitCode,exited,right,current;
 FObject obj[96];
 char cue[48],soundObject[48],soundKey[48];
 int soundEvent,writes;
 struct {int id;char value[96];} writeset[64];
} FState;
typedef struct {
 char *text,*line[8192];
 unsigned short macro[8192];int macros;
 int count,active,steps,failed,index[16],num,focus,arc[5];
 FState live,trial;
 char soundNames[48][48];int soundCount;
 char child[48],resume[64];int nested,pressed,fadeIn,fadeOut;
} FVM;
static FVM fes;
static int fLabel(const char *name){
 for(int i=0;i<fes.count;i++)
  if(*fes.line[i]=='#'&&!strcasecmp(fes.line[i]+1,name))return i+1;
 return -1;
}
// Macro names denote integers. A dollar prefix dereferences that integer.
static int fSymbol(const char **src,int *value){
 const char *p=*src;
 if(!isalpha((unsigned char)*p)&&*p!='_')return 0;
 while(isalnum((unsigned char)*p)||*p=='_')p++;
 size_t len=p-*src;
 for(int i=0;i<fes.macros;i++){
  const char *l=fes.line[fes.macro[i]];
  if(strncmp(l,*src,len)||(l[len]!=' '&&l[len]!='\t'))continue;
  char *end;const char *num=ws(l+len);
  long long n=strtoll(num,&end,10);
  if(end==num||*end||n<(-2147483647LL-1)||n>2147483647LL)return 0;
  *src=p;*value=(int)n;return 1;
 }
 return 0;
}
static int fInt(FState *s,const char *arg,int *out){
 char *end;int kind=*arg=='$'?1:*arg=='\\'?2:0;
 arg+=!!kind;
 if(kind==2&&!strncmp(arg,"(\\",2)){
  int a,b,c=0,n=0;
  if(sscanf(arg,"(\\%d+%d)%n",&a,&b,&n)!=2||!n||(unsigned)a>=1024)return 0;
  if(arg[n]&&sscanf(arg+n,"%d",&c)!=1)return 0;
  long long i=(long long)s->local[a]+b;if(i<0||i>=1024)return 0;
  *out=(int)((U)s->local[i]+(U)c);return 1;
 }
 int symbol;
 long v;
 if(fSymbol(&arg,&symbol)){v=symbol;end=(char*)arg;}
 else{
 long v0=strtol(arg,&end,10);v=v0;
 if(end==arg){
  if(kind)return 0;
  for(int i=0;i<fes.count;i++){
   char key[64],tail;int k;
   if(sscanf(fes.line[i],"%63s %d %c",key,&k,&tail)==2&&!strcmp(key,arg)){*out=k;return 1;}
  }
  return 0;
 }
 }
 if(kind){
  if(v<0||v>=1024)return 0;
  v=kind==1?s->global[v]:s->local[v];
 }
 if(*end=='+'||*end=='-'){
  char *next;long add=strtol(end,&next,10);if(next==end)return 0;
  v=(int)((U)v+(U)add);end=next;
 }
 *out=(int)v;return !*end;
}
static int fHandler(const char *name,const char *event,char *label){
 snprintf(label,72,"%s.%s",name,event);
 if(fLabel(label)>=0)return 1;
 const char *sub=strchr(name,'[');
 if(!sub)return 0;
 snprintf(label,72,"%.*s.%s",(int)(sub-name),name,event);
 return fLabel(label)>=0;
}
static int fOp(int a,char op,int b,int *out){
 switch(op){
 case '+':*out=(int)((U)a+(U)b);break;
 case '-':*out=(int)((U)a-(U)b);break;
 case '*':*out=(int)((U)a*(U)b);break;
 case '/':if(!b)return 0;*out=(int)((long long)a/b);break;
 case '%':if(!b)return 0;*out=(int)((long long)a%b);break;
 default:return 0;
 }
 return 1;
}
static int fObject(FState *,const char *);
// Precedence climbing. Skipped operands are parsed but never dereferenced.
static int fExpr(FState *s,const char **q,int min,int depth,int eval,int *ok){
 if(depth>24){*ok=0;return 0;}
 const char *p=ws(*q);
 int v=0;
 if(*p=='!'||*p=='-'||*p=='+'){
  char sign=*p++;
  v=fExpr(s,&p,8,depth+1,eval,ok);
  if(sign=='!')v=!v;
  if(sign=='-')v=(int)(0U-(U)v);
 }else if(!strncmp(p,"_CLICK_L_",9)||!strncmp(p,"_CLICK_R_",9)){
  v=s->current>=0&&(p[7]=='R')==s->right;
  p=ws(p+9);
  if(!strncmp(p,"==",2)||!strncmp(p,"!=",2)){
   const char *key=ws(p+2);
   if(isalpha((unsigned char)*key)||(*key=='_'&&strncmp(key,"_FRAME_",7))){
    char name[48];size_t len=strcspn(key," \t)&|");
    if(len>=sizeof name){*ok=0;return 0;}
    memcpy(name,key,len);name[len]=0;
    v=(eval&&v&&fObject(s,name)==s->current)^(*p=='!');
    p=key+len;
   }
  }
 }else if(*p=='@'){
  if(eval){
   const char *a=(U)s->current<(U)s->n?strchr(s->obj[s->current].name,'['):NULL;
   if(!a||sscanf(a,"[%d]",&v)!=1){*ok=0;return 0;}
  }
  p++;
 }else if(!strncmp(p,"_EXITCODE_",10)){
  p+=10;v=s->childResult;
 }else if(!strncmp(p,"_FRAME_",7)){
  p+=7;v=s->clock;
 }else{
  char var=(*p=='$'||*p=='\\')?*p++:0;
  if(*p=='('){
   p++;v=fExpr(s,&p,1,depth+1,eval,ok);
   if(!*ok||*p!=')'){*ok=0;return 0;}
   p++;
  }else if(isalpha((unsigned char)*p)||*p=='_'){
   if(!fSymbol(&p,&v)){*ok=0;return 0;}
  }else{
   char *end;long long n=strtoll(p,&end,10);
   if(!isdigit((unsigned char)*p)||n>2147483648LL){*ok=0;return 0;}
   p=end;v=(int)n;
  }
  if(eval&&var){
   if((U)v>=1024){*ok=0;return 0;}
   v=var=='$'?s->global[v]:s->local[v];
  }
 }
 static const struct {const char *op;int prec;} ops[]={
  {"||",1},{"&&",2},{"==",3},{"!=",3},{"<=",4},{">=",4},{"<<",5},{">>",5},{"<",4},{">",4},
  {"+",6},{"-",6},{"*",7},{"/",7},{"%",7},{NULL,0}};
 while(*ok){
  p=ws(p);int i=0;
  while(ops[i].op&&strncmp(p,ops[i].op,strlen(ops[i].op)))i++;
  if(ops[i].prec<min)break;
  p+=strlen(ops[i].op);
  int run=eval&&!(i==0&&v)&&!(i==1&&!v);
  int b=fExpr(s,&p,ops[i].prec+1,depth+1,run,ok);
  if(!*ok||!eval)continue;
  switch(i){
   case 0:v=v||b;break;case 1:v=v&&b;break;
   case 2:v=v==b;break;case 3:v=v!=b;break;
   case 4:v=v<=b;break;case 5:v=v>=b;break;
   case 6:case 7:if((U)b>=32)*ok=0;else v=(int)(i==6?(U)v<<b:(U)v>>b);break;
   case 8:v=v<b;break;case 9:v=v>b;break;
   default:if(!fOp(v,*ops[i].op,b,&v))*ok=0;
  }
 }
 *q=p;return v;
}
static int fCalc(FState *s,const char **q,int level,int *ok){
 return fExpr(s,q,1,level,1,ok);
}
// Only writes made by the current form are copied on event dispatch.
static const char *fString(FState *s,int id){
 if((U)id>=1024)return NULL;
 for(int i=0;i<s->writes;i++)if(s->writeset[i].id==id)return s->writeset[i].value;
 return strings[id];
}
static void fCommitStrings(FState *s){
 for(int i=0;i<s->writes;i++)strcpy(strings[s->writeset[i].id],s->writeset[i].value);
}
static const char *fResolve(FState *s,const char *token){
 if(strncmp(token,"$str",4))return token;
 char *end;long id=strtol(token+4,&end,10);
 if(end==token+4||*end||id<0||id>=1024)return NULL;
 return fString(s,(int)id);
}
static int fKey(FState *s,const char *token,char *dst){
 const char *name=fResolve(s,token);
 if(!name||!*name||strlen(name)>=48||name[strspn(name,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")])return 0;
 memmove(dst,name,strlen(name)+1);return 1;
}
static int fStrvar(FState *s,const char *line){
 char a[96]={0},b[96],c[96]={0},tail,tmp[96];
 int n=sscanf(line,"%*s %95s %95s %95s %c",a,b,c,&tail);
 int get=!strcmp(a,"get"),dest;
 if(n<2||n>3||!fInt(s,get?b:a,&dest)||(U)dest>=1024)return 0;
 const char *value=NULL;
 if(get){
  if(n!=3)return 0;
  const char *q=c;int ok=1,id=fCalc(s,&q,0,&ok);
  if(!ok||*q)return 0;
  value=fString(s,id);
 }else if(n==2)value=fResolve(s,b);
 else{
  const char *q=c;int ok=1,num=fCalc(s,&q,0,&ok);
  const char *fmt=strchr(b,'%');
  if(!ok||*q||!fmt)return 0;
  const char *suffix=fmt+1;int width=0;
  if(*suffix=='0'&&suffix[1]>='1'&&suffix[1]<='9'){width=suffix[1]-'0';suffix+=2;}
  if(*suffix!='d'||strchr(suffix+1,'%'))return 0;
  int size=snprintf(tmp,sizeof tmp,"%.*s%0*d%s",(int)(fmt-b),b,width,num,suffix+1);
  if(size<0||size>=sizeof tmp)return 0;
  value=tmp;
 }
 if(!value||strlen(value)>=96)return 0;
 int at=0;while(at<s->writes&&s->writeset[at].id!=dest)at++;
 if(at>=64)return 0;
 if(at==s->writes)s->writes++;
 s->writeset[at].id=dest;memmove(s->writeset[at].value,value,strlen(value)+1);
 return 1;
}
static int fSetting(FState *s,const char *line){
 char cmd[16],first[64],second[64],index[64],tail;
 int n=sscanf(line,"%15s %63s %63s %63s %c",cmd,first,second,index,&tail);
 if(n!=3&&n!=4)return 0;
 int m2=!strncmp(cmd,"m2_",3),get=!strcmp(cmd+(m2?3:0),"getconf");
 const char *key=m2?first:second,*arg=m2?second:first;
 const char *names[]={"vol_master","vol_bgm","vol_se","vol_voice","vol_play","eff_blink","eff_lip"};
 int slot=-1,ok=1;
 if(n==4&&!m2){
  const char *q=index;int i=fCalc(s,&q,0,&ok);
  if(!ok||*q)return 0;
  if(!strcmp(key,"play")&&(U)i<32)slot=CFG_PLAY+i;
  if(!strcmp(key,"fshadow")&&(U)i<2)slot=CFG_OUTLINE+i;
  if(!strcmp(key,"sysplay")&&(U)i<3)slot=CFG_SYS+i;
 }else if(n==3){
  const char *rules[]={"fullskip","stillread","contvoice","contauto","contskip","waitpcm"};
  for(int i=0;!m2&&i<6;i++)if(!strcmp(key,rules[i]))slot=CFG_FULLSKIP+i;
  if(!m2&&!strcmp(key,"fontweight"))slot=CFG_BOLD;
  if(!m2&&!strcmp(key,"wndcolor"))slot=CFG_OPACITY;
  if(!m2&&!strcmp(key,"messpd"))slot=CFG_MSG;
  if(!m2&&!strcmp(key,"autospd"))slot=CFG_AUTO;
  if(!m2&&get&&(!strcmp(key,"autospd_b")||!strcmp(key,"autospd_c"))){
   int dest;if(!fInt(s,arg,&dest)||(U)dest>=1024)return 0;
   int speed=(s->modified&(1ULL<<CFG_AUTO)?s->pending.value:settings.value)[CFG_AUTO];
   s->global[dest]=key[8]=='b'?autoBase(speed):autoChar(speed);
   return 1;
  }
  for(int i=m2?5:0;i<(m2?7:5);i++)if(!strcmp(key,names[i]))slot=i;
 }
 if(slot<0)return 0;
 unsigned long long bit=1ULL<<slot;
 if(get){
  int dest;if(!fInt(s,arg,&dest)||(U)dest>=1024)return 0;
  int v=(s->modified&bit?s->pending.value:settings.value)[slot];
  (m2?s->local:s->global)[dest]=slot==CFG_OPACITY?(int)((U)v<<24):v;
 }else{
  int v=fCalc(s,&arg,0,&ok);if(slot==CFG_OPACITY)v=(U)v>>24;
  if(!ok||*arg||!configValid(slot,v))return 0;
  s->pending.value[slot]=v;s->modified|=bit;
 }
 return 1;
}
static int fApplySettings(FState *s){
 if(!s->modified)return 0;
 for(int i=0;i<CFG_TOTAL;i++)if(s->modified&(1ULL<<i))settings.value[i]=s->pending.value[i];
 s->modified=0;return 1;
}
static int fCondition(FState *s,const char *src,int *ok){
 int result=fCalc(s,&src,0,ok);
 if(*src)*ok=0;
 return *ok&&result!=0;
}
static int fAssign(FState *s,const char *line){
 const char *end=line+1;int k;
 if(*end=='('){
  int valid=1;end++;k=fCalc(s,&end,0,&valid);
  if(!valid||*end!=')')return 0;
  end++;
 }else if(!fSymbol(&end,&k)){
  char *tail;long n=strtol(end,&tail,10);
  if(tail==end||n<0||n>=1024)return 0;
  end=tail;k=(int)n;
 }
 if((U)k>=1024)return 0;
 int *dest=(*line=='$'?s->global:s->local)+k;
 const char *q=ws(end);char op=*q;
 if((op=='+'||op=='-')&&q[1]==op&&!q[2])return fOp(*dest,op,1,dest);
 if(op&&strchr("+-*/%",op))q++;
 if(*q!='=')return 0;
 q=ws(q+1);int ok=1,value;
 if(isalpha((unsigned char)*q)&&!strpbrk(q," \t")){
  if(!fInt(s,q,&value))return 0;
 }else{
  value=fCalc(s,&q,0,&ok);if(!ok||*q)return 0;
 }
 if(op!='='&&!fOp(*dest,op,value,&value))return 0;
 *dest=value;return 1;
}
static int fObject(FState *s,const char *name){
 if(!strcmp(name,"@"))return s->current;
 char buf[64];const char *p=strstr(name,"[\\");
 if(p){
  int a;if(sscanf(p,"[\\%d]",&a)!=1||(unsigned)a>=1024)return -1;
  snprintf(buf,sizeof buf,"%.*s[%d]",(int)(p-name),name,s->local[a]);name=buf;
 }
 for(int i=0;i<s->n;i++)if(!strcmp(s->obj[i].name,name))return i;
 return -1;
}
// Coordinates are local to the unscaled HG-3 frame, including keypos mode 1.

static int (*fMeasure)(const char *,int,int *,int *);
static int fGeometry(FState *s,const char *line,int w,int h,FAnchor *anchor){
 char op[24],a[64],b[64],c[64],tail;
 int n=sscanf(line,"%*s %23s %63s %63s %63s %c",op,a,b,c,&tail);
 if(n<3||n>4||w<=0||h<=0)return 0;
 if(!strcmp(op,"getsize")){
  int x,y,z=-1;
  if(!fInt(s,a,&x)||!fInt(s,b,&y)||(U)x>=1024||(U)y>=1024)return 0;
  if(n==4&&(!fInt(s,c,&z)||(U)z>=1024))return 0;
  s->global[x]=w;s->global[y]=h;
  if(z>=0)s->global[z]=0; // Flat image; no depth information.
  return 1;
 }
 if(n!=4||strcmp(op,"keypos")||strcmp(a,"1"))return 0;
 int ok=1;const char *p=b,*q=c;
 int x=fCalc(s,&p,0,&ok),y=fCalc(s,&q,0,&ok);
 if(!ok||*p||*q||(U)x>=(U)w||(U)y>=(U)h)return 0;
 *anchor=(FAnchor){x,y,1};return 1;
}
static int fRun(FState *s,const char *label,int depth){
 if(depth>16)return 0;
 int ip=fLabel(label),active[25]={1},taken[25]={0},otherwise[25]={0},level=0;
 if(ip<0)return 0;
 for(;ip<fes.count&&!s->exited;ip++){
  if(++fes.steps>4096)return 0;
  const char *l=fes.line[ip];if(*l=='#')break;
  fes.failed=ip;
  if(!strncmp(l,"if ",3)){
   if(level>=24)return 0;
   int ok=1;active[level+1]=active[level]&&fCondition(s,l+3,&ok);level++;
   taken[level]=active[level];otherwise[level]=0;
   if(!ok)return 0;
   continue;
  }
  if(!strcmp(l,"endif")){if(!level)return 0;level--;continue;}
  if(!strcmp(l,"else")||!strncmp(l,"elseif ",7)||!strncmp(l,"else if ",8)){
   if(!level||otherwise[level])return 0;
   int ok=1;otherwise[level]=!l[4];
   active[level]=active[level-1]&&!taken[level]&&
    (otherwise[level]||fCondition(s,l+(l[4]==' '?8:7),&ok));
   if(!ok)return 0;
   taken[level]|=active[level];continue;
  }
  if(!active[level])continue;
  char obj[64]={0},op[64]={0},a[64]={0},b[64]={0};
  sscanf(l,"%63s %63s %63s %63s",obj,op,a,b);
  if(!strcmp(obj,"getconf")||!strcmp(obj,"setconf")||!strcmp(obj,"m2_getconf")||!strcmp(obj,"m2_setconf")){
   if(!fSetting(s,l))return 0;
   continue;
  }
  if(!strcmp(obj,"strvar")){if(!fStrvar(s,l))return 0;continue;}
  if(!strcmp(obj,"sysvoice")){
   int k;if(!fInt(s,op,&k)||(U)k>=1024)return 0;
   if((U)s->global[k]>2&&s->global[k]!=-1)s->global[k]=0;
   continue;
  }
  int audioObj=0;
  for(int j=0;j<fes.soundCount;j++)if(!strcmp(fes.soundNames[j],obj)){audioObj=1;break;}
  if(!strcmp(op,"load")){
   int at=fObject(s,obj);
   if(at>=0){if(!fKey(s,a,s->obj[at].file))return 0;}
   else{
    if(!audioObj||strlen(obj)>=48||!fKey(s,a,s->soundKey))return 0;
    strcpy(s->soundObject,obj);
   }
   continue;
  }
  if(audioObj&&(!strcmp(op,"channel")||!strcmp(op,"blend")))continue;
  if(audioObj&&!strcmp(op,"stop")){s->soundEvent=-1;continue;}
  if(!strcmp(op,"play")&&!strcmp(obj,s->soundObject)){s->soundEvent=1;continue;}
  if((!strcmp(obj,"next")||!strcmp(obj,"call")||!strcmp(obj,"execfes"))&&!strncmp(op,"$str",4)){
   if(!fKey(s,op,op))return 0;
  }
  if(!strcmp(obj,"execfes")&&*op){
   if(strlen(op)>=sizeof fes.child)return 0;
   fes.resume[0]=0;
   if(ip+1<fes.count)sscanf(fes.line[ip+1],"next %63s",fes.resume);
   s->childResult=-1;
   strcpy(fes.child,op);s->exitCode=-4;s->exited=1;return 1;
  }
  if(!strcmp(obj,"endfes")){s->childResult=-1;continue;}
  if(fes.nested&&!strcmp(obj,"deletebgbutton"))continue;
  if(fes.nested&&!strcmp(obj,"next")&&!strcasecmp(op,"wait"))return 1;
  if(!strcmp(obj,"call")){
   if(!strcmp(op,"_SYS_FEXSEL_CAPTURE")||(!strcmp(op,"SYSVOICE")&&fLabel(op)<0))continue;
   int action=!strcmp(op,"_SYS_SAVE_FORCE")?-1:!strcmp(op,"_SYS_LOAD_FORCE")?-2:!strcmp(op,"_SYS_SYSTEM_FORCE")?-3:0;
   if(action){s->exitCode=action;s->exited=1;return 1;}
  }
  if(!strcmp(obj,"next")||!strcmp(obj,"call")){
   if(!fRun(s,op,depth+1))return 0;
   if(!strcmp(obj,"next"))return 1;
   continue;
  }
  if(!strcmp(obj,"exit")){
   s->exited=1;return fInt(s,op,&s->exitCode)&&s->exitCode>=0;
  }
  if(*obj=='$'||*obj=='\\'){
   if(!fAssign(s,l))return 0;
   continue;
  }
  if(!strcmp(obj,"wait")){
   if(!*op)s->clock=s->end>s->clock?s->end:s->clock;
   else{int delay;if(!fInt(s,op,&delay)||(unsigned)delay>3600)return 0;s->clock+=delay;}
   continue;
  }
  if(!strcmp(obj,"keyskip")||!strcmp(obj,"baseimg")||
     !strcmp(op,"draw")||!strcmp(op,"lock")||!strcmp(op,"play"))continue;
  if(fes.nested&&!strcmp(op,"fade")){
   int frames,from,to;
   if(sscanf(l,"%*s fade %d %d %d",&frames,&from,&to)==3&&frames>0&&frames<=3600){
    if(from==0&&to==255)fes.fadeIn=frames;
    if(from==255&&to==0)fes.fadeOut=frames;
   }
  }
  int at=fObject(s,obj),hit=0;
  for(int j=0;j<s->n;j++){
   FObject *o=s->obj+j;
   if(j!=at&&(at>=0||strncmp(o->name,obj,strlen(obj))||o->name[strlen(obj)]!='['))continue;
   hit=1;
   if(!strcmp(op,"getsize")||!strcmp(op,"keypos")){
    int w,h;char key[48];
    if(!fMeasure||!fKey(s,o->file,key)||!fMeasure(key,o->frame[o->id],&w,&h)||
       !fGeometry(s,l,w,h,&o->anchor))return 0;
    continue;
   }
   if(fTrack(&o->anim,l,s->clock,&s->end))continue;
   int ax,ay;
   if(!strcmp(op,"scale")&&sscanf(l,"%*s scale %d%% %d%%",&ax,&ay)==2&&(unsigned)ax<=400&&(unsigned)ay<=400){
    o->anim.pose.sx.a=ax*.01f;o->anim.pose.sy.a=ay*.01f;continue;
   }
   int val;if(!fInt(s,a,&val))return 0;
   if(!strcmp(op,"settbl")&&(unsigned)val<2){
    const char *q=b;int ok=1;
    o->frame[val]=fCalc(s,&q,0,&ok);if(!ok||*q)return 0;
   }else if(!strcmp(op,"enable"))o->enabled=val;
   else if(!strcmp(op,"disp"))o->visible=val;
   else if(!strcmp(op,"pri"))o->pri=val;
   else if(!strcmp(op,"setid")&&(unsigned)val<2)o->id=val;
   else if(!strcmp(op,"pos")&&fInt(s,b,&o->y))o->x=val;
   else return 0;
  }
  if(!hit&&strcmp(op,"disp")&&strcmp(op,"fade")&&!(fes.nested&&!strcmp(op,"enable")))return 0;
 }
 return !level||s->exited;
}
static void fReset(void){
 free(fes.text);memset(&fes,0,sizeof fes);
}
static int fSource(const char *path){
 fReset();
 U n=0;unsigned char *bytes=asset_bytes(path,&n);
 if(!bytes||!n||n>2097152){free(bytes);return 0;}
 char *raw=realloc(bytes,n+1);if(!raw){free(bytes);return 0;}
 int ok;
 if(n>=16&&!memcmp(raw,"FES",3)){
  uLongf len=2097152;char *plain=malloc(len+1);
  ok=plain&&uncompress((Bytef*)plain,&len,(Bytef*)raw+16,n-16)==Z_OK;
  free(raw);if(!ok){free(plain);return 0;}raw=plain;n=len;
 }
 raw[n]=0;fes.text=raw;int macro=0;
 for(char *p=raw;*p;){
  char *l=p;p+=strcspn(p,"\r\n");if(*p)*p++=0;
  l=(char*)ws(l);l[strcspn(l,";")]=0;
  size_t len=strlen(l);while(len&&isspace((unsigned char)l[len-1]))l[--len]=0;
  if(!len)continue;
  if(fes.count==8192)return 0;
  if(*l=='#')macro=!strcmp(l,"#MACRO");
  else if(macro)fes.macro[fes.macros++]=fes.count;
  fes.line[fes.count++]=l;
 }
 return 1;
}
static int fRead(const char *path,int nested){
 if(!fSource(path))return 0;
 fes.nested=nested;
 FState *s=&fes.live;s->childResult=-1;s->current=-1;s->right=-1;
 memcpy(s->global,nums,sizeof nums);
 int mode=0;
 for(int i=0;i<fes.count;i++){
  char *l=fes.line[i];
  if(*l=='#'){
   mode=!strcmp(l,"#OBJECT FILE ID.0 DISP PRI PL")?1:
        !strcmp(l,"#OBJECT FILE ID.0 ID.1 PL PRI ENABLE DISP")?2:
        !strcmp(l,"#OBJECT FILE CHANNEL STYPE")?3:
        nested&&!strcmp(l,"#OBJECT FILE ID.0 PL PRI DISP")?4:
        nested&&!strcmp(l,"#OBJECT FILE PL PRI DISP ENABLE ID.0")?5:0;
   continue;
  }
  if(fes.soundCount<48&&(!strncmp(l,"SOUND ",6)||mode==3)){
   if(sscanf(l,mode==3?"%47s":"SOUND %47s",fes.soundNames[fes.soundCount])==1)fes.soundCount++;
  }
  if(!mode)continue;
  if(mode==3){sscanf(l,"%*s %47s",s->cue);continue;}
  if(s->n>=96)return 0;
  FObject *o=s->obj+s->n++;char id[48];
  if(mode==4){
   if(sscanf(l,"%47s %47s %d %*s %d %d",o->name,o->file,o->frame,&o->pri,&o->visible)!=5)return 0;
  }else if(mode==5){
   if(sscanf(l,"%47s %47s %*s %d %d %d %d",o->name,o->file,&o->pri,&o->visible,&o->enabled,o->frame)!=6)return 0;
   char name[48];strcpy(name,o->name);o->button=1;
   for(int j=0;j<fes.count;j++){
    char decl[48];int total;
    if(sscanf(fes.line[j],"BUTTON %47[^[][%d]",decl,&total)!=2||strcmp(name,decl))continue;
    if(total<1||total>16||strlen(name)>40||s->n+total>96)return 0;
    for(int k=0;k<total;k++){
     FObject *part=k?s->obj+s->n++:o;
     if(k)*part=*o;
     snprintf(part->name,sizeof part->name,"%s[%d]",name,k);
    }
    break;
   }
  }else if(mode==1){
   if(sscanf(l,"%47s %47s %47s %d %d",o->name,o->file,id,&o->visible,&o->pri)!=5||!fInt(s,id,o->frame))return 0;
  }else{
   if(sscanf(l,"%47s %47s %d %d %*s %d %d %d",o->name,o->file,o->frame,o->frame+1,&o->pri,&o->enabled,&o->visible)!=7)return 0;
   char event[72];o->button=fHandler(o->name,"push_l",event)||fHandler(o->name,"release_l",event);
   if(!o->button){
    char match[80];snprintf(match,sizeof match,"_CLICK_L_==%s",o->name);
    for(int j=0;j<fes.count;j++){
     const char *hit=strstr(fes.line[j],match);
     if(hit&&strchr(")&| \t",hit[strlen(match)])){o->button=1;break;}
    }
   }
  }
 }
 if(!fRun(s,"start",0))return 0;
 for(int i=0;i<s->n;i++){
  char *file=s->obj[i].file;
  if(!strncmp(file,"$str",4)&&!fKey(s,file,file))return 0;
 }
 if(nested&&fes.child[0])return 1;
 if(!s->n||s->exited)return 0;
 for(int i=0;i<s->n;i++){
  FObject *o=s->obj+i;
  if(o->button&&o->enabled&&o->visible){
   if(fes.num>=16)return 0;
   fes.index[fes.num++]=i;
  }
 }
 s->clock=0;s->right=-1;fes.focus=-1;return fes.num>0;
}
static int fLoad(const char *path){return fRead(path,0);}
static int fEvent(FState *s,int index,const char *action){
 if((unsigned)index>=(unsigned)fes.num)return 0;
 s->current=fes.index[index];char label[72];
 return !fHandler(s->obj[s->current].name,action,label)||fRun(s,label,0);
}
static int fFocus(int index){
 if(index==fes.focus)return 1;
 fes.steps=0;fes.trial=fes.live;
 for(int i=0;i<fes.trial.n;i++)fPrune(&fes.trial.obj[i].anim,fes.trial.clock);
 if(fes.focus>=0&&!fEvent(&fes.trial,fes.focus,"unfocus"))return 0;
 if(!fEvent(&fes.trial,index,"focus")||fes.trial.exited)return 0;
 fes.live=fes.trial;fes.focus=index;return 1;
}
static int fRelease(int index,int right,int *code){
 if(!fes.trial.exited&&!fEvent(&fes.trial,index,right?"release_r":"release_l"))return 0;
 if(!fes.trial.exited&&(!fRun(&fes.trial,"wait",0)||!fes.trial.exited))return 0;
 *code=fes.trial.exitCode;return 1;
}
// 0 rejected, 1 dispatched, 2 captured until the matching button is up.
static int fInput(int index,int right,int held,int *code){
 if(fes.pressed){
  if(index!=fes.pressed-1||right!=fes.trial.right)return 0;
  if(held)return 2;
  fes.pressed=0;
  if(fes.live.clock>fes.trial.clock)fes.trial.clock=fes.live.clock;
  return fRelease(index,right,code);
 }
 fes.steps=0;fes.trial=fes.live;fes.trial.right=right;
 if((unsigned)index>=(unsigned)fes.num)return 0;
 fes.trial.current=fes.index[index];
 fes.child[0]=fes.resume[0]=0;
 if(!fEvent(&fes.trial,index,right?"push_r":"push_l"))return 0;
 char label[72];
 if(held&&!fes.trial.exited&&fHandler(fes.trial.obj[fes.trial.current].name,right?"release_r":"release_l",label)){
  fes.pressed=index+1;return 2;
 }
 return fRelease(index,right,code);
}
static int fClick(int index,int right,int *code){
 return fInput(index,right,0,code)==1;
}

// Resume a suspended execfes followed by next LABEL. Keep writes private
// until its return handler succeeds. A second child requires a fresh event.
static int fChildReturn(int result){
 if(!fes.child[0]||result<0)return 0;
 char label[64];strcpy(label,fes.resume);
 fes.child[0]=fes.resume[0]=0;fes.steps=0;
 fes.trial.exited=0;fes.trial.exitCode=0;fes.trial.right=-1;
 fes.trial.childResult=result;
 if(!label[0])return 1;
 if(!fRun(&fes.trial,label,0)||fes.child[0]||(!fes.nested&&fes.trial.exited))return 0;
 fes.live=fes.trial;
 return 1;
}
