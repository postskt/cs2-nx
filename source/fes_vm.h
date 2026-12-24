#pragma once
#include "fes_anim.h"
// Bounded FES event VM. Global assignments are transactional until an event succeeds.
typedef struct {
 FAnim anim;
 char name[48],file[48];
 int frame[2],id,x,y,pri,visible,enabled,button;
} FObject;
typedef struct {
 int clock,end;
 int local[1024],global[1024],n,exitCode,exited,right,current;
 FObject obj[96];
 char cue[48];
} FState;
typedef struct {
 char *text,*line[8192];
 int count,active,steps,failed,index[16],num,focus,arc[5];
 FState live,trial;
 char child[48];int nested,pressed;
} FVM;
static FVM fes;
static int fLabel(const char *name){
 for(int i=0;i<fes.count;i++)
  if(*fes.line[i]=='#'&&!strcasecmp(fes.line[i]+1,name))return i+1;
 return -1;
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
 long v=strtol(arg,&end,10);
 if(end==arg){
  if(kind)return 0;
  for(int i=0;i<fes.count;i++){
   char key[64],tail;int k;
   if(sscanf(fes.line[i],"%63s %d %c",key,&k,&tail)==2&&!strcmp(key,arg)){*out=k;return 1;}
  }
  return 0;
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
static int fCalc(FState *s,const char **q,int level,int *ok){
 if(level>12){*ok=0;return 0;}
 int sum=0,term=1;char add='+',mul='*';
 for(;;){
  *q=ws(*q);
  int neg=**q=='-',value;
  if(neg||**q=='+')*q=ws(*q+1);
  int var=**q=='$'?1:**q=='\\'?2:0;if(var)++*q;
  if(**q=='('){
   ++*q;value=fCalc(s,q,level+1,ok);
   if(!*ok||**q!=')'){*ok=0;return 0;}
   ++*q;
  }else if(!var&&!strncmp(*q,"_FRAME_",7)){
   value=s->clock;*q+=7;
  }else{
   char *end;long v=strtol(*q,&end,10);
   if(end==*q||v<0||v>2147483648LL){*ok=0;return 0;}
   value=(int)v;*q=end;
  }
  if(var){
   if((U)value>=1024){*ok=0;return 0;}
   value=var==2?s->local[value]:s->global[value];
  }
  if(neg)value=(int)(0U-(U)value);
  if(!fOp(term,mul,value,&term)){*ok=0;return 0;}
  *q=ws(*q);
  if(**q&&strchr("*/%",**q)){mul=*(*q)++;continue;}
  fOp(sum,add,term,&sum);term=1;mul='*';
  if(**q!='+'&&**q!='-')return sum;
  add=*(*q)++;
 }
}
static int fAssign(FState *s,const char *line){
 char *end;long k=strtol(line+1,&end,10);
 if(end==line+1||k<0||k>=1024)return 0;
 int *dest=(*line=='$'?s->global:s->local)+k;
 const char *q=ws(end);char op=*q;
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
static int fObject(FState *,const char *);
static int fCondition(FState *s,const char *src,int *ok){
 char tmp[512];int n=0;
 while(*src){
  if(n>480){*ok=0;return 0;}
  if(!strncmp(src,"_CLICK_L_",9)||!strncmp(src,"_CLICK_R_",9)){
   int right=src[7]=='R',down=s->current>=0&&right==s->right;
   src=ws(src+9);
   if(!strncmp(src,"==",2)||!strncmp(src,"!=",2)){
    const char *q=ws(src+2);
    if(isalpha((unsigned char)*q)||*q=='_'){
     char key[48];size_t len=strcspn(q," \t)&|");
     if(len>=sizeof key){*ok=0;return 0;}
     memcpy(key,q,len);key[len]=0;
     int match=down&&fObject(s,key)==s->current;
     tmp[n++]='0'+(*src=='!'?!match:match);src=q+len;continue;
    }
   }
   tmp[n++]='0'+down;
  }else if(*src=='@'){
   const char *name=s->current<0?NULL:strchr(s->obj[s->current].name,'[');
   int index;
   if(!name||sscanf(name,"[%d]",&index)!=1){*ok=0;return 0;}
   n+=snprintf(tmp+n,32,"%d",index);src++;
  }else if(*src=='$'||*src=='\\'){
   int local=*src++=='\\';char *end;long i=strtol(src,&end,10);
   if(end==src||i<0||i>=1024){*ok=0;return 0;}
   n+=snprintf(tmp+n,32,"%d",local?s->local[i]:s->global[i]);src=end;
  }else if(strchr("0123456789()=!<>+-&| \t",*src))tmp[n++]=*src++;
  else{*ok=0;return 0;}
 }
 tmp[n]=0;const char *p=tmp;int result=expression(&p,0,ok,0);
 if(*p)*ok=0;
 return result;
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
  int fields=sscanf(l,"%63s %63s %63s %63s",obj,op,a,b);
  if(!strcmp(obj,"execfes")&&*op){
   if(strlen(op)>=sizeof fes.child)return 0;
   strcpy(fes.child,op);s->exitCode=-4;s->exited=1;return 1;
  }
  if(fes.nested&&!strcmp(obj,"deletebgbutton"))continue;
  if(fes.nested&&!strcmp(obj,"next")&&!strcasecmp(op,"wait"))return 1;
  if(!strcmp(obj,"call")){
   if(!strcmp(op,"_SYS_FEXSEL_CAPTURE")||!strcmp(op,"SYSVOICE"))continue;
   int action=!strcmp(op,"_SYS_SAVE_FORCE")?-1:!strcmp(op,"_SYS_LOAD_FORCE")?-2:!strcmp(op,"_SYS_SYSTEM_FORCE")?-3:0;
   if(action){s->exitCode=action;s->exited=1;return 1;}
  }
  if(!strcmp(obj,"$g_SYSVOICE_TYPE")&&!strcmp(op,"="))continue;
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
  int at=fObject(s,obj),hit=0;
  for(int j=0;j<s->n;j++){
   FObject *o=s->obj+j;
   if(j!=at&&(at>=0||strncmp(o->name,obj,strlen(obj))||o->name[strlen(obj)]!='['))continue;
   hit=1;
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
 raw[n]=0;fes.text=raw;
 for(char *p=raw;*p;){
  char *l=p;p+=strcspn(p,"\r\n");if(*p)*p++=0;
  l=(char*)ws(l);l[strcspn(l,";")]=0;
  size_t len=strlen(l);while(len&&isspace((unsigned char)l[len-1]))l[--len]=0;
  if(!len)continue;
  if(fes.count==8192)return 0;
  fes.line[fes.count++]=l;
 }
 return 1;
}
static int fRead(const char *path,int nested){
 if(!fSource(path))return 0;
 fes.nested=nested;
 FState *s=&fes.live;s->current=-1;s->right=-1;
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
 fes.child[0]=0;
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
