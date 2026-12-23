// Script coordinates are offsets in the original canvas. @ retains the current value.
static int stageNumber(const char **p,int current,int *ok,int depth){
 if(depth>6){*ok=0;return 0;}
 const char *q=*p;int sign=1;
 if(*q=='-'||*q=='+'){if(*q=='-')sign=-1;q++;}
 long n=0;
 if(*q=='@'){q++;n=current;}
 else if(*q=='('){
  q++;n=stageNumber(&q,current,ok,depth+1);
  if(*q!=')'){*ok=0;return 0;}q++;
 }else{
  int var=*q=='#';q+=var;char *end;
  long v=strtol(q,&end,10);
  if(end==q||v<0||v>(var?1023:32768)){*ok=0;return 0;}
  n=var?nums[v]:v;q=end;
 }
 if(n>32768||n< -32768){*ok=0;return 0;}
 n*=sign;
 while(*ok&&(*q=='/'||*q=='*')){
  char op=*q++;char *end;long k=strtol(q,&end,10);
  if(q==end||k<1||k>4096){*ok=0;return 0;}
  n=op=='/'?n/k:n*k;q=end;
  if(n>32768||n< -32768){*ok=0;return 0;}
 }
 if(*ok&&(*q=='+'||*q=='-'))n+=stageNumber(&q,current,ok,depth+1);
 *p=q;return (int)n;
}
static int stageArg(const char *word,int current,int *out){
 int ok=1;const char *q=word;
 int v=stageNumber(&q,current,&ok,0);
 if(!ok||*q||v< -8192||v>8192)return 0;
 *out=v;return 1;
}
static void stagePosition(Page *p,int i,const char *x,const char *y,int reset){
 Placement *a=p->place+i;
 if(!*x){if(reset)a->placed=a->x=a->y=0;return;}
 int v;
 // Uninitialised symbolic anchors use the engine's automatic spacing.
 if(*x=='#'&&atoi(x+1)>=0&&atoi(x+1)<1024&&!nums[atoi(x+1)])a->placed=a->x=0;
 else if(strcmp(x,"@")&&stageArg(x,a->x,&v)){a->x=v;a->placed=1;}
 if(!*y&&*x!='@')a->y=0;
 if(*y&&stageArg(y,a->y,&v))a->y=v;
}
static int stageCommand(Page *p,const char *s){
 char op[16],arg[6][96]={{0}};int i,n;
 if(!strncmp(s,"rdraw ",6)||!strncmp(s,"rwipe ",6)){
  char key[64]={0};int t=0;
  if(s[1]=='w')sscanf(s+6,"%63s %d",key,&t);else sscanf(s+6,"%d",&t);
  if(t>0&&t<=600&&(*key||!p->fx.mask[0])){strcpy(p->fx.mask,key);p->fx.time=t;}
  return 1;
 }
 if(strncmp(s,"mpl ",4)&&strncmp(s,"fg ",3))return 0;
 n=sscanf(s,"%*s %d %95s %95s %95s %95s %95s %95s",&i,arg[0],arg[1],arg[2],arg[3],arg[4],arg[5]);
 if(n<2||(unsigned)i>=5)return 0;
 if(*s=='f'&&(p->motion[i][0]||p->fx.track[i].fade||p->fx.track[i].move||p->arc[i][0]))return !strchr(arg[0],',');
 if(strchr(arg[0],',')){
  stagePosition(p,i,arg[1],arg[2],0);
  p->place[i].dim=0;
  return 0;
 }
 if(strlen(arg[0])>=sizeof op)return 1;
 strcpy(op,arg[0]);
 Placement *a=p->place+i;StageTrack *f=p->fx.track+i;
 if(!strcmp(op,"pos")){stagePosition(p,i,arg[1],arg[2],1);return 1;}
 int t=0;
 if(!stageArg(arg[1],0,&t)||t<1||t>600)return 1;
 if(!strcmp(op,"arc")&&n>=6){
  int arc[5]={t};
  for(int j=1;j<5&&j+2<n;j++)if(!stageArg(arg[j+1],0,arc+j))return 1;
  memcpy(p->arc[i],arc,sizeof arc);
 }else if(!strcmp(op,"fade")||!strcmp(op,"m2fade")){
  int start,end;
  if(stageArg(arg[2],255-a->dim,&start)&&stageArg(arg[3],255-a->dim,&end)&&(unsigned)start<=255&&(unsigned)end<=255){
   f->fade=t;f->first=start;f->last=end;a->dim=255-end;
  }
 }else if(!strcmp(op,"move")||!strncmp(op,"amove",5)){
  f->move=t;f->curve=op[0]=='a'?atoi(op+5):0;
  f->from=*a;stagePosition(p,i,arg[2],arg[3],0);
 }
 return 1;
}
