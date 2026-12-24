#pragma once
// Bounded FES event VM. Global assignments are transactional until an event succeeds.
typedef struct {
 char name[48],file[48];
 int frame[2],id,x,y,pri,visible,enabled,button;
} FObject;
typedef struct {
 int local[1024],global[1024],n,exitCode,exited,right,current;
 FObject obj[96];
 char cue[48];
} FState;
static struct {
 char *text,*line[8192];
 int count,active,steps,failed,index[16],num,focus,arc[5];
 FState live,trial;
} fes;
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
static int fCondition(FState *s,const char *src,int *ok){
 if(!strcmp(src,"(_CLICK_R_)"))return s->right;
 char clicked[48],extra;
 if(sscanf(src,"(_CLICK_L_==%47[^)]%c",clicked,&extra)==2&&extra==')')
  return !s->right&&s->current>=0&&!strcmp(s->obj[s->current].name,clicked);
 char tmp[512];int n=0;
 while(*src){
  if(n>480){*ok=0;return 0;}
  if(*src=='$'||*src=='\\'){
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
 int ip=fLabel(label),active[25]={1},level=0;
 if(ip<0)return 0;
 for(;ip<fes.count&&!s->exited;ip++){
  if(++fes.steps>4096)return 0;
  const char *l=fes.line[ip];if(*l=='#')break;
  fes.failed=ip;
  if(!strncmp(l,"if ",3)){
   if(level>=24)return 0;
   int ok=1;active[level+1]=active[level]&&fCondition(s,l+3,&ok);level++;
   if(!ok)return 0;
   continue;
  }
  if(!strcmp(l,"endif")){if(!level)return 0;level--;continue;}
  if(!strcmp(l,"else")){if(!level)return 0;active[level]=active[level-1]&&!active[level];continue;}
  if(!active[level])continue;
  char obj[64]={0},op[64]={0},a[64]={0},b[64]={0};
  int fields=sscanf(l,"%63s %63s %63s %63s",obj,op,a,b);
  if(!strcmp(obj,"next")||!strcmp(obj,"call")){
   if(!fRun(s,op,depth+1))return 0;
   if(!strcmp(obj,"next"))return 1;
   continue;
  }
  if(!strcmp(obj,"exit")){
   s->exited=1;return fInt(s,op,&s->exitCode)&&s->exitCode>=0;
  }
  if((*obj=='$'||*obj=='\\')&&!strcmp(op,"=")){
   char *end;long k=strtol(obj+1,&end,10);
   if(fields!=3||*end||end==obj+1||k<0||k>=1024||!fInt(s,a,(*obj=='$'?s->global:s->local)+k))return 0;
   continue;
  }
  if(!strcmp(obj,"wait")||!strcmp(obj,"keyskip")||!strcmp(obj,"baseimg")||
     !strcmp(op,"draw")||!strcmp(op,"fade")||!strcmp(op,"lock")||!strcmp(op,"play"))continue;
  if(!strcmp(op,"arc")){if(sscanf(l,"%*s arc %d %d %d %d %d",fes.arc,fes.arc+1,fes.arc+2,fes.arc+3,fes.arc+4)!=5)return 0;continue;}
  int at=fObject(s,obj),hit=0;
  for(int j=0;j<s->n;j++){
   FObject *o=s->obj+j;
   if(j!=at&&(at>=0||strncmp(o->name,obj,strlen(obj))||o->name[strlen(obj)]!='['))continue;
   hit=1;
   int val;if(!fInt(s,a,&val))return 0;
   if(!strcmp(op,"enable"))o->enabled=val;
   else if(!strcmp(op,"disp"))o->visible=val;
   else if(!strcmp(op,"pri"))o->pri=val;
   else if(!strcmp(op,"setid")&&(unsigned)val<2)o->id=val;
   else if(!strcmp(op,"pos")&&fInt(s,b,&o->y))o->x=val;
   else return 0;
  }
  if(!hit&&strcmp(op,"disp"))return 0;
 }
 return !level||s->exited;
}
static void fReset(void){
 free(fes.text);memset(&fes,0,sizeof fes);
}
static int fLoad(const char *path){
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
 FState *s=&fes.live;s->current=-1;
 memcpy(s->global,nums,sizeof nums);
 int mode=0;
 for(int i=0;i<fes.count;i++){
  char *l=fes.line[i];
  if(*l=='#'){
   mode=!strcmp(l,"#OBJECT FILE ID.0 DISP PRI PL")?1:
        !strcmp(l,"#OBJECT FILE ID.0 ID.1 PL PRI ENABLE DISP")?2:
        !strcmp(l,"#OBJECT FILE CHANNEL STYPE")?3:0;
   continue;
  }
  if(!mode)continue;
  if(mode==3){sscanf(l,"%*s %47s",s->cue);continue;}
  if(s->n>=96)return 0;
  FObject *o=s->obj+s->n++;char id[48];
  if(mode==1){
   if(sscanf(l,"%47s %47s %47s %d %d",o->name,o->file,id,&o->visible,&o->pri)!=5||!fInt(s,id,o->frame))return 0;
  }else{
   if(sscanf(l,"%47s %47s %d %d %*s %d %d %d",o->name,o->file,o->frame,o->frame+1,&o->pri,&o->enabled,&o->visible)!=7)return 0;
   char event[64];snprintf(event,sizeof event,"%s.push_l",o->name);o->button=fLabel(event)>=0;
   if(!o->button){
    char match[80];snprintf(match,sizeof match,"(_CLICK_L_==%s)",o->name);
    for(int j=0;j<fes.count;j++)if(strstr(fes.line[j],match)){o->button=1;break;}
   }
  }
 }
 if(!s->n||!fRun(s,"start",0)||s->exited)return 0;
 for(int i=0;i<s->n;i++){
  FObject *o=s->obj+i;
  if(o->button&&o->enabled&&o->visible){
   if(fes.num>=16)return 0;
   fes.index[fes.num++]=i;
  }
 }
 fes.focus=-1;return fes.num>0;
}
static int fEvent(FState *s,int index,const char *action){
 if((unsigned)index>=(unsigned)fes.num)return 0;
 s->current=fes.index[index];char label[72];
 snprintf(label,sizeof label,"%s.%s",s->obj[s->current].name,action);
 return fLabel(label)<0||fRun(s,label,0);
}
static int fFocus(int index){
 if(index==fes.focus)return 1;
 fes.steps=0;fes.trial=fes.live;memset(fes.arc,0,sizeof fes.arc);
 if(fes.focus>=0&&!fEvent(&fes.trial,fes.focus,"unfocus"))return 0;
 if(!fEvent(&fes.trial,index,"focus")||fes.trial.exited)return 0;
 fes.live=fes.trial;fes.focus=index;return 1;
}
static int fClick(int index,int right,int *code){
 fes.steps=0;fes.trial=fes.live;fes.trial.right=right;
 if((unsigned)index>=(unsigned)fes.num)return 0;
 fes.trial.current=fes.index[index];
 if(!right&&!fEvent(&fes.trial,index,"push_l"))return 0;
 if(!fes.trial.exited&&(!fRun(&fes.trial,"wait",0)||!fes.trial.exited))return 0;
 *code=fes.trial.exitCode;return 1;
}
