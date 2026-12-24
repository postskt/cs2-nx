static int formCount,formPos,formValues[16];
static U formLabels[16][80];
#include "form_layout.h"
#include "reveal.h"
#include "panel_probe.h"
#include "fes_vm.h"
// Retain intermediate script owners so each WAIT handler sees its child's result.
static FVM *chartStack[5];
static int chartDepth,chartIn,chartOut;
static void chartClear(void){
 while(chartDepth){
  FVM *vm=chartStack[--chartDepth];free(vm->text);free(vm);
 }
}
static int chartPush(void){
 if(chartDepth>=5)return 0;
 FVM *vm=malloc(sizeof *vm);if(!vm)return 0;
 *vm=fes;chartStack[chartDepth++]=vm;memset(&fes,0,sizeof fes);return 1;
}
static int chartReturn(void){
 int result=0,ok=1;
 if(chartDepth){
  FVM *parent=malloc(sizeof *parent);
  if(!parent){chartClear();return 0;}
  *parent=fes;
  while(chartDepth){
   FVM *vm=chartStack[--chartDepth];fes=*vm;free(vm);
   if(fes.child[0]){
    fes.trial=fes.live;
    ok=fChildReturn(result);
   }else if(fLabel("EXIT")>=0){
    fes.steps=0;ok=fRun(&fes.live,"EXIT",0);
    if(ok&&fes.fadeOut)chartOut=fes.fadeOut;
   }
   if(fes.live.exited)result=fes.live.exitCode;
   fReset();if(!ok){chartClear();break;}
  }
  fes=*parent;free(parent);
 }
 if(!ok||!fChildReturn(result))return 0;
 fes.focus=-1;return fFocus(formPos);
}
// Suspend the parent, including its script buffer, while resolving the chart.
static int nativeChart(void){
 chartClear();chartIn=chartOut=30;if(!fes.active)return 0;
 FVM *parent=malloc(sizeof *parent);if(!parent)return 0;
 *parent=fes;memset(&fes,0,sizeof fes);
 char path[180];int ok=pathFor(path,parent->child,"fes")&&fRead(path,1);
 for(int depth=0;ok&&fes.child[0]&&depth<4;depth++){
  if(!pathFor(path,fes.child,"fes")){ok=0;break;}
  ok=chartPush()&&fRead(path,1);
 }
 memset(&chart,0,sizeof chart);
 if(ok&&!fes.child[0]&&fes.num){
  for(int i=0;i<fes.num;i++){
   FObject *o=fes.live.obj+fes.index[i];
   if(!i)strcpy(chart.key,o->file);
   if(strcmp(chart.key,o->file)){ok=0;break;}
   chart.id[i]=o->frame[0];chart.delta[i]=o->frame[1]-o->frame[0];
   for(int j=0;j<2;j++){
    Sprite *v=sprite(o->file,o->frame[j]);if(!v||!v->t.data)ok=0;
   }
  }
  chart.count=fes.num;
  Sprite *bg=sprite(chart.key,0);ok=ok&&bg&&bg->t.data;
 }else ok=0;
 if(ok&&fes.fadeIn)chartIn=fes.fadeIn;
 if(ok)ok=chartPush();
 if(!ok)chartClear();
 fReset();fes=*parent;free(parent);return ok;
}
static U formEpoch;
static int formMeasure(const char *key,int frame,int *w,int *h){
 Sprite *sp=sprite(key,frame);if(!sp||!sp->t.data)return 0;
 *w=sp->t.w;*h=sp->t.h;return 1;
}
static int nativeForm(void){
 fMeasure=formMeasure;
 char path[180];fReset();
 if(!genericUI||!pathFor(path,pendingForm,"fes")||!fLoad(path))return 0;
 static FState initial;initial=fes.live;
 int cancel=-999;
 fClick(0,1,&cancel);
 for(int i=0;i<fes.num;i++){
  if(!fFocus(i)||!fClick(i,0,formValues+i))return 0;
  for(int j=0;j<i;j++)if(formValues[i]==formValues[j])return 0;
  FObject *btn=fes.live.obj+fes.index[i];
  Sprite *hot=sprite(btn->file,btn->frame[btn->id]);if(!hot||!hot->t.data)return 0;
 }
 fes.live=initial;fes.focus=-1;
 if(!fFocus(0))return 0;
 for(int i=0;i<fes.live.n;i++){
  FObject *o=fes.live.obj+i;if(!o->visible)continue;
  Sprite *v=sprite(o->file,o->frame[o->id]);if(!v||!v->t.data)return 0;
 }
 memset(&layout,0,sizeof layout);memset(&reveal,0,sizeof reveal);
 layout.cancel=cancel;strcpy(layout.sound,fes.live.cue);
 for(int i=0;i<fes.num;i++){
  FObject *o=fes.live.obj+fes.index[i];
  FormPart *b=&layout.button[layout.buttons++];
  strcpy(b->key,o->file);b->code=formValues[i];b->id=o->frame[0];b->x=o->x;b->y=o->y;
 }
 memcpy(nums,fes.live.global,sizeof nums);fCommitStrings(&fes.live);
 if(!galleryPlayback&&fApplySettings(&fes.live))options(1);
 formEpoch=SDL_GetTicks();fes.active=1;formCount=fes.num;return 1;
}
static void drawNativeForm(int sample){
 U now=SDL_GetTicks();
 int tick=(now-formEpoch)*60ULL/1000;
 if(fes.focus!=formPos){
  fes.live.clock=tick;
  fFocus(formPos);
 }
 if(sample>=0)tick=sample;
 else if(layout.age<0)tick=1000000;
 FState *state=fes.pressed?&fes.trial:&fes.live;
 int order[96],n=0;
 for(int i=0;i<state->n;i++){
  FObject *o=state->obj+i;if(!o->visible)continue;
  int j=n++;
  while(j&&state->obj[order[j-1]].pri>o->pri){order[j]=order[j-1];j--;}
  order[j]=i;
 }
 int moving=tick<state->end;
 for(int i=0;i<n;i++){
  FObject *o=state->obj+order[i];
  animatedLayer(o->file,o->frame[o->id],o->x,o->y,&o->anim,tick);
 }
 if(sample<0)layout.age=moving?layout.age+1:-1;
}
static int readForm(void){
 formCount=formPos=0;
 if(nativeForm())return formCount;
 if(fes.count){
  FILE *log=fopen(ROOT "fes.log","a");
  if(log){fprintf(log,"%s fallback at instruction %d\n",pendingForm,fes.failed+1);fclose(log);}
 }
 fReset();
 FILE *f=fopen(ROOT "choices.txt","rb");if(!f)return 0;
 char line[512];
 while(formCount<16&&fgets(line,sizeof line,f)){
  const char *s=guard(line);char key[64];int code,off=0;
  if(!s||sscanf(s,"%63s %d %n",key,&code,&off)!=2||!off||strcasecmp(key,pendingForm))continue;
  line[strcspn(line,"\r\n")]=0;
  decode((const unsigned char*)s+off,formLabels[formCount],80);
  formValues[formCount++]=code;
 }
 fclose(f);if(formCount)readLayout();return formCount;
}
static int openForm(void){
 audioStopVoice();
 if(!readForm()){answerForm(0);return -1;}
 if(reveal.enabled)beginReveal();
 if(!reveal.enabled)transition(18,0);
 return 2;
}
static int resumePage(const Page *page,int num){
 pendingVar=-1;pendingForm[0]=0;
 if(num>=0)return 1;
 if(!pc)return -1;
 Page resume=*page;pc--;
 int result=advance(&resume)==2?openForm():-1;
 if(result==2&&(unsigned)restoreCursor<(unsigned)formCount)formPos=restoreCursor;
 restoreCursor=-1;return result;
}
static void drawForm(void){
 memset(pixels,0,sizeof pixels);
 if(fes.active){drawNativeForm(-1);return;}
 if(drawLayout())return;
 layer("titlepe",2,0,0);
 int first=(formPos/6)*6;
 for(int j=first;j<formCount&&j<first+6;j++){
  int y=105+74*(j-first),selected=j==formPos;
  for(int v=0;v<59;v++)for(int u=0;u<472;u++)
   blend(404+u,y+v,selected?0x985621:0xffffff,235);
  draw(formLabels[j],470,y+40,27,selected?0xffffff:0x704127);
  if(selected)text32(U">",426,y+40,27,0xffffff);
 }
 label("A  SELECT",886,661);
}
static FILE *routeLog;
static void routeMovie(const char *arg){fprintf(routeLog,"movie %.80s\n",arg);}
static void routeProbe(void){
 FILE *f=fopen(ROOT "routes.probe","rb");if(!f)return;
 FILE *out=fopen(ROOT "routes.log","w");if(!out){fclose(f);return;}
 void (*oldMovie)(const char*)=movieEvent;
 routeLog=out;movieEvent=routeMovie;
 readCompletion();memset(unlocked,0,sizeof unlocked);
 char line[256];int run=0;
 while(fgets(line,sizeof line,f)&&run<12){
  static Page p;memset(&p,0,sizeof p);resetStoryVars();
  answerForm(0);if(!initVM())break;initNames();
  U startedAt=SDL_GetTicks();
  startTrace();char *cursor=line;int n=0,questions=0,r=-1;
  while(n<50000&&questions<64){
   r=advance(&p);if(r<=0)break;
   if(r==1){
    if(*p.fx.mask){
     const char *suffix=strrchr(p.fx.mask,'_');
     if(suffix&&suffix[1]=='0'&&strlen(suffix)>3){
      Sprite *m=wipeSprite(p.fx.mask);
      fprintf(out,"mask %s resolved=%s\n",p.fx.mask,m?m->t.key:"missing");
     }
    }
    n++;continue;
   }
   if(!readForm()){r=-2;break;}
   if(reveal.enabled){
    chartProbe(out,run,1);revealProbe(out,run);continue;
   }
   if(!questions)chartProbe(out,run,0);
   char *end;long v=strtol(cursor,&end,10);
   if(end==cursor){r=-3;break;}cursor=end;
   for(formPos=0;formPos<formCount&&formValues[formPos]!=v;formPos++){}
   if(formPos>=formCount){r=-4;break;}
   int options=formCount;
   while(options&&formValues[options-1]<0)options--;
   if((!run&&(!questions||options==4))||options==2){
    layout.age=100;drawForm();
    for(int y=0;y<720;y++)for(int x=0;x<1280;x++)pixels[y][x]|=0xff000000;
    char path[128];snprintf(path,sizeof path,ROOT "route-%d-%d.png",options,run);
    png_image im={.version=PNG_IMAGE_VERSION,.format=PNG_FORMAT_RGBA,.width=1280,.height=720};
    png_image_write_to_file(&im,path,0,pixels,0,NULL);
   }
   answerForm(formValues[formPos]);questions++;
  }
  fprintf(out,"elapsed_ms=%u\n",SDL_GetTicks()-startedAt);
  endTrace(out);
  if(!r&&pc==count)finishStory(0);
  if(run<3)chartProbe(out,run,2);
  fprintf(out,"run=%d result=%d pages=%d choices=%d scene=%s pc=%u/%u\n",++run,r,n,questions,curScene,pc,count);fflush(out);
 }
 movieEvent=oldMovie;routeLog=NULL;memset(unlocked,0,sizeof unlocked);
 fclose(f);fclose(out);
 answerForm(0);memset(nums,0,sizeof nums);memset(strings,0,sizeof strings);initVM();initNames();
}
