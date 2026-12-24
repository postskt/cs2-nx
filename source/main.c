#include <switch.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include "runtime.h"
static U pixels[720][1280];
static FT_Face face,primaryFont,alternateFont;
#include "fes_config.h"
#include "glyph_cache.h"
static void selectFont(void){
 if(!alternateFont)settings.value[CFG_FONT]=0;
 FT_Face next=settings.value[CFG_FONT]?alternateFont:primaryFont;
 if(next!=face){face=next;memset(glyphs,0,sizeof glyphs);}
}
#include "video.h"
// A premultiplied greyscale overlay for dialogue only. The first byte is
// the remaining background weight and the second is the text contribution.
static unsigned short ink[208][1280];
static int recordingClick;
static int logClip;
static void blend(int x,int y,U rgb,int a){
 if(logClip&&(y<105||y>=660))return;
 if(!a||(unsigned)x>=1280||(unsigned)y>=720)return;
 if(compositor.direct&&y>=512&&x>=160&&x<1120){
  if(recordingClick&&(unsigned)(x-976)<64&&(unsigned)(y-656)<48){packet.click[y-656][x-976]=(rgb&0xffffff)|((U)a<<24);return;}
  packet.icons[y-512][x-160]=(rgb&0xffffff)|((U)a<<24);return;
 }
 if(a==255){pixels[y][x]=(pixels[y][x]&0xff000000)|(rgb&0xffffff);return;}
 unsigned char *p=(unsigned char*)&pixels[y][x];
 for(int j=0;j<3;j++)p[j]=(p[j]*(255-a)+((rgb>>(8*j))&255)*a)/255;
}
static void draw(U *s,int x,int y,int pt,U color){
 FT_Set_Pixel_Sizes(face,0,pt);int left=x;
 for(;*s;s++){
  if(*s==10){x=left;y+=pt+15;continue;}
  if(*s=='['&&pt==38){
   U *a=s+1,*b=a;
   while(*b&&*b!='/'&&*b!=']')b++;
   U *e=b;while(*e&&*e!=']')e++;
   if(*b=='/'&&*e==']'&&b>a&&e>b+1){
    int w=(b-a)*pt;
    if(x+w>1190){x=left;y+=pt+23;}
    *b=*e=0;draw(a,x,y,pt,color);draw(b+1,x,y-37,16,0xd6dd86);
    *b='/';*e=']';s=e;x+=w;FT_Set_Pixel_Sizes(face,0,pt);continue;
   }
  }
  CachedGlyph *g=lookupGlyph(*s,pt);
  if(!g)continue;
  int w=g->advance;
  if(x+w>1190){x=left;y+=pt+15;}
  for(int r=0;r<g->h;r++)for(int c=0;c<g->w;c++){
   int alpha=g->data[r*g->w+c];
   if(alpha)blend(x+g->left+c,y-g->top+r,color,alpha);
  }
  x+=w;
 }
}
static void drawOutlined(U *s,int x,int y,int pt,U color,U outline){
 for(int dy=-2;dy<=2;dy++)for(int dx=-2;dx<=2;dx++)if(dx||dy)draw(s,x+dx,y+dy,pt,outline);
 draw(s,x,y,pt,color);
}
static void label(const char*s,int x,int y){
 U str[128];decode((const unsigned char*)s,str,128);drawOutlined(str,x,y,20,0xffffff,0x101820);
}
typedef __CHAR32_TYPE__ char32_t;
#include "stage.h"
#include "dialogue.h"
static const int shortcuts[]={6,7,9,10,5,12,2,11,8,0,1};
enum { shortcutCount=sizeof shortcuts/sizeof *shortcuts };
static int skipToggle;
#include "read_history.h"
#include "movie.h"
static int snowfall(const Page *p){
 for(int i=0;i<2;i++)if((p->snow[i].count&&p->snow[i].alpha)||
     (tick<sceneFx.jobs.end&&sceneFx.jobs.snow[i].ticks))return 1;
 return 0;
}
// Stable per-flake parameters; one continuous clock across dialogue pages.
static void drawSnow(const Page *p,U now){
 for(int slot=0;slot<2;slot++){
  Snow v=p->snow[slot];LayerFade *f=sceneFx.jobs.snow+slot;
  if(f->ticks&&tick<sceneFx.jobs.end){v=sceneFx.jobs.flakes[slot];v.alpha=layerOpacity(f,tick);}
  if(!v.count||!v.alpha)continue;
  Sprite *sp=sprite(v.key,-1);if(!sp||!sp->t.data)continue;
  Texture *t=&sp->t;if(t->w>128||t->h>128)continue;
  U seed=1973+slot*314159;
  for(int i=0;i<v.count;i++){
   seed=1664525*seed+1013904223;
   float depth=.45f+(seed&255)*.002f;
   double seconds=now*.001;
   int w=1+(int)(t->w*depth),h=1+(int)(t->h*depth);
   double px=(seed>>16)+seconds*v.drift*.01*depth+9*sin(seconds*1.4+i*3.1);
   double py=((seed>>8)&65535)+seconds*v.speed*.01*depth;
   int x=(int)(px-floor(px/(960+w))*(960+w))-w;
   int y=(int)fmod(py,720+h)-h;
   for(int j=0;j<h;j++){
    if((unsigned)(y+j)>=720)continue;
    const U *row=t->data+(j*t->h/h)*t->w;
    for(int u=0;u<w;u++){
     if((unsigned)(x+u)>=960)continue;
     U c=row[u*t->w/w];blend(160+x+u,y+j,c,(c>>24)*v.alpha/255);
    }
   }
  }
 }
}
static U stageStamp,barStamp,inkStamp;
static void render(Page *p,int n,int state){
 int alpha=settings.value[CFG_OPACITY]*255/100;
 if(alpha&&!hidden)compositor.allowDirect=0;
 int snow=snowfall(p);
 if(snow)compositor.allowDirect=0;
 stage(p);
 stageStamp=barStamp=inkStamp=SDL_GetTicks();
 if(snow)drawSnow(p,SDL_GetTicks());
 if(hidden||p->suppressMessage)return;
 if(alpha){
  FAnim fade={0};fade.pose.alpha=(FCurve){0,1,alpha,alpha};
  animatedLayer("sys_meswnd_a",1,0,512,&fade,0);
  if(p->name[0])animatedLayer("sys_meswnd_a",15,0,512,&fade,0);
 }


 for(int i=0;i<13;i++){
  int disabled=(i==11&&!p->voice[0])||(i==10&&!quickExists)||(i==4&&n<=1);
  layer("sys_meswnd_a",i+(disabled?1100:((quick>=0&&shortcuts[quick]==i)||(autoRead&&i==1)||(skipToggle&&i==0))?1200:1000),0,512);
 }
 barStamp=SDL_GetTicks();
 if(state<=0)label(state?"UNSUPPORTED / ERROR":"END",88,340);
 static U lastName[96],lastLine[1024];static int lastSize=-1;
 static int left[208],right[208];
 static int lastLimit=-1;
 static int lastStyle=-1;
 int style=settings.value[CFG_BOLD]+2*settings.value[CFG_OUTLINE]+4*settings.value[CFG_SHADOW]+8*settings.value[CFG_FONT];
 if(lastStyle!=style||lastLimit!=letterLimit||lastSize!=large||memcmp(lastName,p->name,sizeof lastName)||memcmp(lastLine,p->text,sizeof lastLine)){
  lastStyle=style;lastLimit=letterLimit;lastSize=large;memcpy(lastName,p->name,sizeof lastName);memcpy(lastLine,p->text,sizeof lastLine);
  dialogueInk(p,large);
  for(int y=0;y<208;y++){
   int l=0,r=1280;
   while(l<r&&!ink[y][l])l++;
   while(l<r&&!ink[y][r-1])r--;
   left[y]=l;right[y]=r;
  }
 }
 inkStamp=SDL_GetTicks();
 for(int y=0;y<208;y++)for(int x=left[y];x<right[y];x++){
  unsigned short v=ink[y][x];if(!v)continue;
  if(compositor.direct&&x>=160&&x<1120){packet.text[y][x-160]=v;continue;}
  unsigned char *dst=(unsigned char*)&pixels[y+512][x];
  int w=255-(v&255),fg=v>>8;
  for(int c=0;c<3;c++)dst[c]=fg+dst[c]*w/255;
 }
}
#include "forms.h"
#include "recollection.h"
#include "predict.h"
#include "cast_probe.h"
#include "stage_probe.h"
#include "portrait_probe.h"
#include "face_probe.h"
#include "acting_probe.h"
#include "idle_probe.h"
#include "native_probe.h"
#include "rig_probe.h"
#include "profile_probe.h"
#include "story_probe.h"
#include <unistd.h>
static int selectProfile(void){
 FILE *f=fopen("sdmc:/cs2-nx/active.txt","r");
 if(!f)return chdir("sdmc:/cs2-v4")==0;
 char id[64],path[128];int n=fscanf(f,"%63s",id);fclose(f);
 if(n!=1||strspn(id,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=strlen(id))return 0;
 snprintf(path,sizeof path,"sdmc:/cs2-nx/games/%s",id);
 if(chdir(path))return 0;
 f=fopen("classic.ui","rb");genericUI=!f;if(f)fclose(f);
 return 1;
}
int main(void){
 if(!selectProfile()){consoleInit(NULL);printf("CS2 NX: missing game profile. Press + to exit.\n");
 padConfigureInput(1,HidNpadStyleSet_NpadStandard);PadState p;padInitializeDefault(&p);
 while(appletMainLoop()){padUpdate(&p);if(padGetButtonsDown(&p)&HidNpadButton_Plus)break;consoleUpdate(NULL);}
 consoleExit(NULL);return 1;}
 padConfigureInput(1,HidNpadStyleSet_NpadStandard);
 PadState pad;padInitializeDefault(&pad);
 hidInitializeTouchScreen();
 FILE *soft=fopen(ROOT "cpu.video","rb");
 int gpu=!soft&&videoInit();if(soft)fclose(soft);
 Framebuffer fb={0};if(!gpu){framebufferCreate(&fb,nwindowGetDefault(),1280,720,PIXEL_FORMAT_RGBA_8888,2);
 framebufferMakeLinear(&fb);}
 FT_Library lib;
 if(FT_Init_FreeType(&lib))return 1;
 PlFontData systemFont={0};
 if(FT_New_Face(lib,ROOT "font.ttc",0,&face)){
  if(R_FAILED(plInitialize(PlServiceType_User))||R_FAILED(plGetSharedFontByType(&systemFont,PlSharedFontType_Standard))||
     FT_New_Memory_Face(lib,systemFont.address,systemFont.size,0,&face))return 1;
 }
 primaryFont=face;
 if(FT_New_Face(lib,ROOT "font-alt.ttc",0,&alternateFont))alternateFont=NULL;
 audioInit();options(0);selectFont();
 FILE *sway=fopen(ROOT "procedural.stage","rb");if(sway){idleEnabled=1;fclose(sway);}
 FILE *still=fopen(ROOT "still.stage","rb"); int restEnabled=!still&&!idleEnabled;
 if(still){idleEnabled=0;fclose(still);}
 nx_idle(idleEnabled);
 int viewer=0;
 static Page pages[64];int cur=0,high=0,dirty=1;
 int state=initVM()?1:-1;
 if(genericUI)voiceMenuInit();
 FILE *cfgProbe=fopen(ROOT "config.probe","rb");
 if(cfgProbe){
  int write=fgetc(cfgProbe)=='W';fclose(cfgProbe);
  {
   int values[5]={75,65,35,85,25};
   int ok=soundForm(values,write);
   if(write&&ok){
    ok=fSetting(&fes.trial,"m2_setconf eff_blink 0")&&fSetting(&fes.trial,"m2_setconf eff_lip 1");
    if(roleCount==3){
     settings.value[CFG_ROLE]=40;settings.value[CFG_ROLE+1]=70;
     settings.value[CFG_PLAY+3]=0;settings.value[CFG_SYS+1]=0;
    }
    if(ok&&fApplySettings(&fes.trial))options(1);
   }
   screen=CONFIG;focus=roleCount?6:2;
   int hit=0;
   if(write&&roleCount){
    hit=configPoint(860,501,1);
    hit+=configPoint(750,615,1);
    focus=0;hit+=configPoint(97,237,1);hit+=configPoint(318,237,0);
    hit+=configPoint(207,332,1);configDrag=-1;options(1);
    focus=6;
   }
   panel(pages,0);panelShot("volume",write,0);screen=focus=0;
   FILE *styleFlag=fopen(ROOT "style.probe","rb");
   if(styleFlag){
    fclose(styleFlag);
    Page sample={0};
    memcpy(sample.name,U"Guide",sizeof U"Guide");
    memcpy(sample.text,U"文字显示测试  Dialogue 123",sizeof U"文字显示测试  Dialogue 123");
    render(&sample,1,1);panelShot("before",write,0);
    screen=CONFIG;
    if(write){
     configPoint(860,310,1);configPoint(930,375,1);configPoint(862,435,1);
     configPoint(518,575,1);configPoint(940,246,1);options(1);
    }
    panel(pages,0);panelShot("basic",write,0);screen=0;
    render(&sample,1,1);panelShot("style",write,0);
   }
   int normal=SDL_AtomicGet(&gain);ducking=1;applyMix();
   int low=SDL_AtomicGet(&gain);ducking=0;applyMix();
   FILE *log=fopen(ROOT "config.log","w");
   if(log){
    fprintf(log,"write=%d ok=%d volumes=%d,%d,%d,%d,%d blink=%d lip=%d gain=%d,%d voice=%d se=%d\n",
      write,ok,values[0],values[1],values[2],values[3],values[4],eyesOn,lipsOn,normal,low,
      audioReady?Mix_Volume(0,-1):-1,audioReady?Mix_Volume(1,-1):-1);
    fprintf(log,"touch=%d groups=%d,%d msg=%d auto=%d\n",hit,settings.value[otherVoice(0)],settings.value[otherVoice(1)],settings.value[CFG_MSG],settings.value[CFG_AUTO]);
    fprintf(log,"style=%d,%d,%d opacity=%d font=%d %s\n",settings.value[CFG_BOLD],settings.value[CFG_OUTLINE],settings.value[CFG_SHADOW],settings.value[CFG_OPACITY],settings.value[CFG_FONT],face->family_name?face->family_name:"?");
    fprintf(log,"roles=%d\n",roleCount);
    for(int i=0;i<roleCount;i++){
     const char *key=roleClips[i][0];
     int story=roleGain(key,0,0),sys=roleGain(key,1,0);
     fprintf(log,"bank=%s dialogue=%d system=%d",voiceBank[i],story,sys);
     for(int j=0;j<3;j++){
      int played=previewRole(i);
      fprintf(log," %s:%d",systemKey,played?Mix_Volume(2,-1):-1);
     }
     fprintf(log,"\n");
    }
    fclose(log);
   }
  }
 }
 initNames();indexPortraits();readRigs();initLipIndex();nx_profiles(ROOT "m2.index");startWarm();startPrefetch();if(compositor.enabled)dkQueueWaitIdle(video.queue);if(state>0){storyProbe();rigProbe();nativeProbe();profileProbe();idleProbe();actingProbe();castProbe();testPortraits();faceProbe();routeProbe();stageProbe();}
 readCompletion();
 FILE *qf=fopen(ROOT "save.bin","rb");quickExists=qf!=NULL;if(qf)fclose(qf);
 int title=state>0,clockFrame=0;
 if(genericUI&&title)menuLoad();
 int menuTest=-1;
 FILE *menuProbe=fopen(ROOT "title.probe","rb");
 if(menuProbe){
  fclose(menuProbe);
  if(menuVM.ready){
   menuTest=0;
   FILE *anchors=fopen(ROOT "anchors.log","w");
   if(anchors){
    for(int g=0;g<2;g++)for(int i=0;i<menuVM.count[g];i++){
     MenuTrack *t=menuVM.button[g]+i;
     int x=160+(t->left+t->anchor.x)*15/16,y=(t->top+t->anchor.y)*15/16;
     fprintf(anchors,"%s size=%dx%d script=%d center=%d,%d hit=%d expected=%d\n",t->name,t->w,t->h,t->anchor.valid,x,y,menuHit(g,x,y),i);
    }
    fclose(anchors);
   }
   int at=menuVM.intro;
   if(introVM.total){
    int ticks[]={75,240,422,493,560,640};
    for(int j=0;j<6;j++){menuFrame(0,0,0,ticks[j]);panelShot("intro",j,0);}
   }
   menuFrame(0,0,0,menuVM.fade/2);panelShot("title",0,0);
   menuFrame(0,0,0,at+10);panelShot("title",1,0);
   menuFrame(0,0,0,at+menuVM.end[0]);panelShot("title",2,0);
   menuFrame(0,1,1,at+menuVM.end[0]);panelShot("title",3,0);
   menuFrame(1,1,1,menuVM.end[1]);panelShot("title",4,0);
  }
  FILE *r=fopen(ROOT "title.log","w");if(r){fprintf(r,"ready=%d intro=%d main=%d extra=%d snow=%d bg=%s:%d\n",menuVM.ready,menuVM.intro,menuVM.end[0],menuVM.end[1],menuVM.snow,menuVM.back.file,menuVM.back.normal);fclose(r);}
 }
 if(!title&&state>0)state=advance(pages);
 FILE *probe=fopen(ROOT "ui.probe","r");
 int capture=probe!=NULL,step=0;if(probe)fclose(probe);
 FILE *directFlag=fopen(ROOT "direct.probe","r");
 int checkDirect=directFlag!=NULL,firstCheck=directFlag&&fgetc(directFlag)==49;if(directFlag)fclose(directFlag);
 int stageTest=0;
 FILE *timing=fopen(ROOT "timing.probe","rb");
 if(timing){fclose(timing);timing=fopen(ROOT "timing.log","w");}
 int holdMs=0,holdPage=0;
 int rangeStart=0,rangeEnd=0,lipX=-1,lipY=-1;
 FILE *rangeFile=fopen(ROOT "flow.probe","r");
 if(rangeFile){
  if(!timing&&fscanf(rangeFile,"%d%d%d%d%d%d",&rangeStart,&rangeEnd,&lipX,&lipY,&holdMs,&holdPage)>=2&&rangeStart>0&&rangeEnd>=rangeStart&&rangeEnd<10000)
   timing=fopen(ROOT "flow.log","w");
  else rangeStart=rangeEnd=0;
  fclose(rangeFile);
 }
 // Flow probe only: defer PNG encoding until playback has finished.
 U *poseShots[4]={0};int shotCount=0,shotKey[5]={0};
 U nextPress=0;
 int flowFrames=0,flowDirect=0,flowMoving=0,blendFrames=0;U blendEnd=0,blendGap=0;
 U flowLast=0,flowGap=0,flowStart=0,flowEnd=0;
 moviePad=&pad;movieFB=&fb;movieGPU=gpu;
 FILE *clips=fopen(ROOT "clips.probe","r");
 if(clips){
  char key[96];movieLimit=60;
  for(int i=0;i<16&&!movieQuit&&fscanf(clips,"%95s",key)==1;i++)playMovie(key);
  fclose(clips);movieLimit=0;dirty=1;
 }
 if(timing&&genericUI&&rangeStart&&state>0){
  movieEvent=playMovie;
  titleScreen();panelShot("menu",0,0);
 }
 if(timing&&state>0){title=0;started=1;state=advance(pages);
  for(int i=1;i<rangeStart&&state==1;i++)state=advance(pages);
  if(rangeStart){cur=high=rangeStart-1;pages[cur%64]=pages[0];}
 }

 // Optional interactive review. Enter the normal event loop, without auto-play.
 FILE *previewFile=fopen(ROOT "preview.probe","r");
 if(previewFile){
  int target=0;
  if(!timing&&state==1&&fscanf(previewFile,"%d",&target)==1&&target>0&&target<10000){
   title=0;started=1;
   for(int n=1;n<=target&&state==1;n++){
    Page next=pages[cur%64];state=advance(&next);
    if(state==1){cur=high=n-1;pages[cur%64]=next;}
   }
  }
  fclose(previewFile);
 }
 FILE *stageFlag=fopen(ROOT "playback.probe","rb");
 if(stageFlag&&state>0){
  title=0;started=1;state=advance(pages);stageTest=1;
 }
 if(stageFlag)fclose(stageFlag);
 int panelTest=0,chartProbeFrame=-1,chartOK=0,chartLevel=0,chartTick=0;
 U *chartShots=NULL;
 FILE *chartFlag=fopen(ROOT "chart.probe","rb");
 if(chartFlag){fclose(chartFlag);chartShots=malloc(320*180*36*sizeof(U));}
 int checkStep=0,probeNum=0,resumeCapture=0;
 if(state>0&&loadWithLog(ROOT "resume.probe",pages,&probeNum,pages)){
  title=0;started=1;state=resumePage(pages,probeNum);
  checkStep=state==2&&reveal.enabled;
  resumeCapture=state==2&&!reveal.enabled;
 }
 FILE *galleryProbe=fopen(ROOT "extra.probe","rb");
 if(galleryProbe){
  fclose(galleryProbe);
  galleryInit(ROOT "extra-test/");
  galleryMark('M',"bgm01");extraTrack=0;
  FILE *report=fopen(ROOT "extra.log","w");
  if(report&&beginCollectionScene(pages,"qa_pick.cst")){
   int first=advance(pages),opened=first==2?openForm():-1;
   int options=formCount,second=-1,result=-1;
   fprintf(report,"native=%d\n",fes.active);
   if(opened==2&&options>=2){
    answerForm(formValues[1]);second=advance(pages);result=nums[42];
   }
   fReset();formCount=formPos=0;endCollectionScene(pages);
   fprintf(report,"pick=%d open=%d choices=%d next=%d value=%d restored=%d\n",first,opened,options,second,result,nums[42]);
  }
  for(screen=MUSIC;screen<=AFTER;screen++){
   panel(pages,0);panelShot("extra",screen,0);
   FSkin *skin=extraSkin();
   if(report)fprintf(report,"screen=%d rows=%d groups=%d,%d,%d\n",screen,skin?skin->count:0,skin?skin->group[0]:0,skin?skin->group[1]:0,skin?skin->group[2]:0);
   if(screen==CG){
    galleryMark('C',"test_cg");gallerySlot=1;
    if(report)fprintf(report,"unlock=%d locked=%d frame=%d\n",!!galleryKey('C',0),!galleryKey('C',1),extraFrame(skin,0,0,0,0));
    panel(pages,0);panelShot("open",screen,0);
    cgPage=1;panel(pages,0);panelShot("next",screen,0);
    cgPage=gallerySlot=0;
   }
  }
  screen=CG;
  for(int i=0;i<4;i++){
   extraSwitch(1);
   if(report)fprintf(report,"tab=%d page=%d slot=%d\n",screen,cgPage,gallerySlot);
  }
  FILE *testAudio=fopen(ROOT "album.probe","rb");
  if(testAudio){
   fclose(testAudio);galleryMark('M',"probe_fx");screen=MUSIC;
   albumMode=2;int start=albumPlay(0);
   albumControl(HidNpadButton_X);int held=albumPaused;
   albumControl(HidNpadButton_X);
   U until=SDL_GetTicks()+6000;
   while(start&&!SDL_TICKS_PASSED(SDL_GetTicks(),until)&&!albumPoll())SDL_Delay(10);
   int next=extraTrack;albumControl(HidNpadButton_StickL);
   int prev=extraTrack;albumControl(HidNpadButton_Y);
   if(report)fprintf(report,"audio start=%d paused=%d next=%d prev=%d stopped=%d peak=%d\n",start,held,next,prev,extraTrack,SDL_AtomicGet(&audible));
   albumMode=1;focus=0;
  }
  if(report)fclose(report);
  extraTrack=-1;screen=0;entries=collectionDirty=0;
 }else if(title&&!capture&&!timing&&!checkDirect&&!stageTest&&!started&&galleryInit(ROOT)){
  galleryMark('M',"bgm01");
 }
 if(!capture&&!timing&&!stageTest)movieEvent=playMovie;
 int historyTest=-1;
 if(!title&&state==1&&cur>=4){
  FILE *check=fopen(ROOT "history.probe","rb");
  if(check){
   fclose(check);historyTest=-2;
   const char *tmp=ROOT "history-check.tmp";
   if(slotExists(tmp)==0&&slotExists(ROOT "history-check.tmp.bak")==0&&
      saveWithLog(tmp,pages+cur%64,cur+1,pages,cur)){
    Page copy;int num;
    if(loadWithLog(tmp,&copy,&num,pages)){pages[0]=copy;cur=high=0;}
    remove(tmp);
   }
  }
 }
 U galleryRetry=0;
 seenLoad();
 uint64_t activeKey=0;
 int wasRead=0,resumeAuto=0,blockR=0;
 U nextSeenSave=0;
 FILE *seenFlag=fopen(ROOT "seen.probe","rb");
 int seenTest=seenFlag?fgetc(seenFlag):0;if(seenFlag)fclose(seenFlag);
 int choiceProbe=seenTest=='Q'||seenTest=='N',choiceTicks=0;
 if(choiceProbe)settings.value[CFG_CONTAUTO]=seenTest=='Q';
 int stopProbe=seenTest=='S',stopPhase=0;
 if(stopProbe)settings.value[CFG_FULLSKIP]=1;
 int realProbe=stopProbe||seenTest=='T'||seenTest=='H'||seenTest=='J'||seenTest=='K'||seenTest=='U',voiceState=0,spoken=0,probeInput=0;
 FILE *seenLog=seenTest?fopen(ROOT "seen.log","w"):NULL;
 int seenStep=0;
 int reading=-1,letters=0,instant=0;
 U textStart=0,finishedAt=0;
 FILE *readFlag=fopen(ROOT "reader.probe","rb");
 int readTest=readFlag!=NULL;if(readFlag)fclose(readFlag);
 FILE *readLog=readTest?fopen(ROOT "reader.log","w"):NULL;
 while(!movieQuit&&appletMainLoop()){
  if(collectionDirty&&(!galleryRetry||SDL_TICKS_PASSED(SDL_GetTicks(),galleryRetry)))galleryRetry=galleryFlush()?0:SDL_GetTicks()+5000;
  U pageAt=timing?SDL_GetTicks():0,preparedAt=0;
  int wasDirect=compositor.direct;
  compositor.direct=compositor.allowDirect=0;
  int speaking=audioReady&&Mix_Playing(0);
  if(ducking!=speaking){ducking=speaking;applyMix();}
  padUpdate(&pad);u64 k=padGetButtonsDown(&pad);
  if(k&HidNpadButton_Plus)break;
  if((seenTest||readTest)&&title&&!screen&&(!menuVM.ready||realProbe))k=HidNpadButton_A;
  if(wasDirect&&k){
   // Restore a CPU snapshot only if input interrupts direct presentation.
   syncLayers();render(pages+cur%64,cur+1,state);
  }
  if(checkStep)k=panelCheck(&checkStep,state);
  int testPress=stageTest&&!dirty&&state==1&&cur<3&&tick>duration;
  if(timing&&!dirty&&!title&&!screen&&state==1&&tick>duration&&SDL_GetTicks()>=nextPress)testPress=1;
  if(testPress&&rangeStart&&timing){
   if(genericUI&&audioReady){
    Mix_HookMusic(NULL,NULL);
    for(int j=0;j<4;j++)if(tracks[j].d.stream)
     fprintf(timing,"bus=%d loops=%u start=%lld end=%lld fade=%d/%d\n",j,tracks[j].loops,(long long)tracks[j].start,(long long)tracks[j].end,tracks[j].elapsed,tracks[j].length);
    Mix_HookMusic(musicCallback,NULL);
   }
   fprintf(timing,"blend=%d frames=%d elapsed=%u gap=%u arc_delay=%d\n",sceneFx.blend,blendFrames,blendEnd-flowStart,blendGap,sequence[1].arcAt);
   fprintf(timing,"prepared=%u stills=%u rig_hits=%u result=%d submissions=%d direct=%d transition=%d duration=%d elapsed=%u max_gap=%u models=%d\n",nx_warm_stat(7),nx_warm_stat(6),nx_warm_stat(1),cur+1,flowFrames,flowDirect,flowMoving,duration,flowEnd-flowStart,flowGap,animated);
   fflush(timing);
   if(cur+1>=rangeEnd||snowfall(pages+cur%64)||hasOverlay(pages+cur%64)||live>1||pages[cur%64].fx.mask[0]||animated){
    syncLayers();render(&pages[cur%64],cur+1,state);panelShot("flow",cur+1,0);
   }
   for(int j=0;j<shotCount;j++){
    char path[160];snprintf(path,sizeof path,ROOT "pose-%d-%d.png",cur+1,j);
    png_image im={.version=PNG_IMAGE_VERSION,.format=PNG_FORMAT_RGBA,.width=960,.height=512};
    png_image_write_to_file(&im,path,0,poseShots[j],0,NULL);
    free(poseShots[j]);poseShots[j]=NULL;
   }
   shotCount=0;memset(shotKey,0,sizeof shotKey);
   pageAt=SDL_GetTicks();
   if(cur+1>=rangeEnd){fprintf(timing,"done\n");fclose(timing);timing=NULL;break;}
  }
  if(historyTest==-2)historyTest=0;
  else if(historyTest>=0&&logSlide)k=0;
  else if(historyTest>=0){
   static const u64 keys[]={HidNpadButton_Up,HidNpadButton_L,HidNpadButton_A,HidNpadButton_R,HidNpadButton_X,HidNpadButton_Y,HidNpadButton_B};
   if((historyTest==0||historyTest==7)?screen!=0:screen!=LOG)historyTest=-1;
   else{
    if(historyTest>0)panelShot("history",historyTest,screen);
    FILE *report=fopen(ROOT "history.log","a");
    if(report){fprintf(report,"step=%d screen=%d cur=%d pc=%u top=%d selected=%d playing=%d rows=%d mixer=%d prior=%d chunk=%d more=%d\n",historyTest,screen,cur,pc,history.top,history.selected,logPlaying,logSkin.count,audioReady&&Mix_Playing(0),logPrior,logChunk,logMore);fclose(report);}
    if(historyTest==7){historyTest=-1;k=0;}else k=keys[historyTest++];
   }
  }
  if(testPress)k=HidNpadButton_A;
  if(menuTest==5&&menuVM.group==0&&menuVM.frame>0&&menuVM.frame<menuVM.intro)k=HidNpadButton_A;
  if(menuTest>=0&&menuVM.group==(screen==EXTRA)&&menuVM.frame>=menuVM.end[screen==EXTRA]+(screen?0:menuVM.intro)){
   static const u64 sequenceKeys[]={HidNpadButton_Down,HidNpadButton_Down,HidNpadButton_Down,HidNpadButton_A,HidNpadButton_B};
   FILE *trace=fopen(ROOT "menu-events.log","a");
   if(trace){fprintf(trace,"%d screen=%d choice=%d focus=%d tick=%d\n",menuTest,screen,choice,focus,menuVM.frame);fclose(trace);}
   if(menuTest==5){
    panelShot("live",menuTest,screen);menuTest=-1;
   }else{
    if(menuTest==4)panelShot("live",menuTest,screen);
    k=sequenceKeys[menuTest++];
   }
  }
  if(chartShots&&panelTest==8&&screen==GRAPH&&fadeAt<fadeFrames){k=0;}
  else if(panelTest){
   int action=(panelTest+1)/2;
   if(panelTest&1){
    int slot=formIndex(-action);if(slot<0||screen)break;
    formPos=slot;layout.age=-1;drawForm();k=HidNpadButton_A;
   }else{
    if(!screen)break;
    if(!chartShots||action!=4)panelShot("system",action,screen);
    if(screen==LOAD){
     manage.op=SLOT_DELETE;manage.src=slotPage*9+focus;manage.ask=1;
     panel(pages,cur);panelShot("confirm",action,screen);slotReset();
    }
    k=HidNpadButton_B;
   }
  }
  if(suspended&&(k&HidNpadButton_Minus)){title=1;screen=0;k=0;dirty=1;}
  if(suspended)k&=(state==2?(HidNpadButton_AnyUp|HidNpadButton_AnyDown|HidNpadButton_AnyLeft|HidNpadButton_AnyRight):0)|HidNpadButton_A|HidNpadButton_B|HidNpadButton_Minus|HidNpadButton_X|HidNpadButton_Y;

  // A touch must start and end on the same settled menu item.
  static int touchedMenu=-1,touchedGroup=-1,menuDown;
  if(menuVM.ready&&title&&!viewer&&(!screen||screen==EXTRA)){
   int group=screen==EXTRA;
   HidTouchScreenState touch={0};
   if(hidGetTouchScreenStates(&touch,1)>0){
    int ready=menuVM.group==group&&menuVM.frame>=menuVM.end[group]+(group?0:menuVM.intro);
    if(!ready||k||touch.count>1||group!=touchedGroup)touchedMenu=-1;
    if(ready&&!k&&touch.count==1){
     int hit=menuHit(group,touch.touches[0].x,touch.touches[0].y);
     if(!menuDown){
      touchedMenu=hit;touchedGroup=group;
      if(hit>=0){if(group)focus=hit;else choice=hit;hot=dirty=1;uiSound(0);}
     }else if(hit!=touchedMenu)touchedMenu=-1;
    }
    if(!touch.count){
     if(touchedMenu>=0&&touchedMenu==(group?focus:choice))k=HidNpadButton_A;
     touchedMenu=-1;
    }
    menuDown=touch.count!=0;
   }
  }else touchedMenu=-1;
  if(menuVM.ready&&title&&!viewer&&(!screen||screen==EXTRA)){
   int g=screen==EXTRA;
   if(menuVM.group!=g||menuVM.frame<menuVM.end[g]+(g?0:menuVM.intro)){
    dirty=1;
    if(k){menuVM.skip=1;if(k&HidNpadButton_A)k=0;}
   }
  }
  if((seenTest=='K'||seenTest=='U')&&!title&&!screen&&reading==cur&&!cur){
   int turns=seenTest=='K'?2:1;
   if(!probeInput)k=HidNpadButton_Down;
   else if(probeInput<=turns)k=HidNpadButton_Left;
   else if(probeInput==turns+1)k=HidNpadButton_A;
   probeInput++;
  }
  int oldPage=cur,normalStep=0,fresh=0;
  int oldScreen=screen,oldTitle=title,oldChoice=choice,oldFocus=focus;
  int dy=!!(k&HidNpadButton_AnyDown)-!!(k&HidNpadButton_AnyUp);
  int dx=!!(k&HidNpadButton_AnyRight)-!!(k&HidNpadButton_AnyLeft);
  if(choiceProbe&&state==2&&!screen&&!title&&++choiceTicks==10){
   if(seenLog){fprintf(seenLog,"choice auto=%d resume=%d\n",autoRead,resumeAuto);fflush(seenLog);}
   k=HidNpadButton_A;
  }
  int accept=!!(k&HidNpadButton_A),cancel=!!(k&HidNpadButton_B);
  int requested=-1;
  int modal=screen||viewer||title||quick>=0;
  if(dy||dx)hot=1;
  saveCursor=formPos;
  int choosing=state==2&&!screen&&!title;
  if(choosing&&reveal.enabled){
   k=0;
   int elapsed=(int)((SDL_GetTicks()-reveal.start)*60ULL/1000);
   if(elapsed>=reveal.end[9]){
    finishReveal();state=1;accept=1;k=HidNpadButton_A;dirty=1;
   }else drawReveal(elapsed);
  }else if(choosing){
   int captured=fes.active&&fes.pressed;
   if(captured){
    cancel=fes.trial.right;
    accept=!(padGetButtons(&pad)&(cancel?HidNpadButton_B:HidNpadButton_A));
    dx=dy=k=0;
   }
   if(genericUI&&(k&HidNpadButton_L)&&cur==high){
    saveCursor=formPos;
    if(saveWithLog(ROOT "save.bin",pages+cur%64,-(cur+1),pages,cur))quickExists=1;
   }
   if(dy||dx){formPos=(formPos+(dy?dy:dx)+formCount)%formCount;layout.age=0;formMoveSound();dirty=1;}
   if(!captured&&genericUI&&formCount){
    HidTouchScreenState touch={0};static int touched;
    if(hidGetTouchScreenStates(&touch,1)>0){
     if(touch.count&&!touched){
      int x=(int)touch.touches[0].x-160,y=touch.touches[0].y;
      for(int j=layout.buttons-1;j>=0;j--){
       FormPart *b=layout.button+j;int at=formIndex(b->code);
       Sprite *sp=sprite(b->key,b->id);if(at<0||!sp||!sp->t.data)continue;
       int xx=(b->x+sp->xy[0])*15/16,yy=(b->y+sp->xy[1])*15/16;
       if(x>=xx&&y>=yy&&x<xx+sp->t.w*15/16&&y<yy+sp->t.h*15/16){
        formPos=at;accept=dirty=1;break;
       }
      }
     }
     touched=touch.count>0;
    }
   }
   char handler[72];
   if(!captured&&cancel&&fes.active&&
      (fHandler(fes.live.obj[fes.index[formPos]].name,"push_r",handler)||
       fHandler(fes.live.obj[fes.index[formPos]].name,"release_r",handler)))accept=1;
   else if(!captured&&cancel&&formIndex(layout.cancel)>=0){formPos=formIndex(layout.cancel);accept=1;}
   k=0;
   if(accept){
    int code=formValues[formPos];dirty=1;
    if(!captured)uiSound(cancel?2:1);
    if(fes.active){
     fes.live.clock=(SDL_GetTicks()-formEpoch)*60ULL/1000;
     int held=!!(padGetButtons(&pad)&(cancel?HidNpadButton_B:HidNpadButton_A));
     int status=fFocus(formPos)?fInput(formPos,cancel,held,&code):0;
     if(status==2)layout.age=0;
     if(status!=1)continue;
     if(!suspended&&fApplySettings(&fes.trial))options(1);
     if(fes.trial.soundEvent&&!(suspended&&code<0))
     {
      int playedKey=playSystemKey(fes.trial.soundEvent>0?fes.trial.soundKey:NULL);
      if(panelTest){
       FILE *trace=fopen(ROOT "systems.log","a");
       if(trace){fprintf(trace,"sound=%s played=%d\n",fes.trial.soundKey,playedKey);fclose(trace);}
      }
     }
    }
    if(code<0){
     if(suspended){uiSound(2);continue;}
     if(code==-4){
      if((fes.active&&nativeChart())||readChart()){
       screen=GRAPH;chartLevel=chartDepth;chartTick=fes.live.clock;
      }else uiSound(2);
     }else{
      Sprite *base=sprite(code==-3?"sys_config":"sl_base",code==-2);
      if((base&&base->t.data)||(code==-3?configRow("bg",0):slotRow("bg",code==-2))){
       if(code==-1)snapshot();
       screen=code==-1?SAVE:code==-2?LOAD:CONFIG;
      }else uiSound(2);
     }
     focus=notice=0;
    }else{
     if(fes.active){
      memcpy(nums,fes.trial.global,sizeof nums);fCommitStrings(&fes.trial);
      fReset();
     }
     for(int j=0;j<layout.writes;j++){
      int *r=layout.store[j];if(r[0]==code)nums[r[1]]=r[2];
     }
     answerForm(code);state=1;k=HidNpadButton_A;transition(32,4);
    }
   }
  }
  if(screen!=GRAPH&&modal&&(dy||dx||accept||cancel||(k&(HidNpadButton_L|HidNpadButton_R))))uiSound(cancel?2:accept?1:0);
  if(choosing){}else if(screen==GRAPH){
   if(cancel){audioStopVoice();screen=focus=0;dirty=1;}
   else if(dx||dy){focus=(focus+(dx?dx:dy)+chart.count)%chart.count;dirty=1;}
   else if(accept)playChart(focus);
   k=0;
  }else if(screen==LOG){
   int step=!!(k&HidNpadButton_R)-!!(k&HidNpadButton_L);
   dirty=!!k||logSlide;
   if(cancel){audioStopVoice();logPlaying=-1;screen=focus=0;}
   else if(accept){
    Page *entry=pages+historyIndex(&history,history.selected);
    audioStopVoice();logPlaying=-1;
    if(entry->voice[0]){
     audioPlayVoice(entry->voice);
     if(audioReady&&Mix_Playing(0))logPlaying=history.selected;
    }
   }else if(dy||dx||step)logMove(dy?dy:4*(step?step:dx));
   else if((k&HidNpadButton_X)&&logMore)logChunk++;
   else if((k&HidNpadButton_Y)&&logChunk>0)logChunk--;
   if(logPlaying>=0&&!Mix_Playing(0)){logPlaying=-1;dirty=1;}
   k=0;
  }else if(screen){
   dirty=!!k||(menuVM.ready&&screen==EXTRA&&dirty);
   if(screen==CONFIG){
    static int down;
    HidTouchScreenState t={0};
    if(hidGetTouchScreenStates(&t,1)>0){
     if(t.count==1){
      int result=configPoint(((int)t.touches[0].x-160)*16/15,t.touches[0].y*16/15,!down);
      if(result){dirty=1;cancel=result==2;dx=dy=accept=0;k=0;}
     }else configDrag=-1;
     down=t.count!=0;
    }
   }
   if(screen==MUSIC){
    albumControl(k);
    if(albumPoll())dirty=1;
   }
   int count=screen==CONFIG?ruleStart()+6:screen==EXTRA?(menuVM.ready?6:5):screen==MUSIC?20:screen==SAVE||screen==LOAD?9:3;
   int delta=screen==SAVE||screen==LOAD?dy*3+dx:screen==MUSIC?dy+10*dx:dy;
   int pg=!!(k&HidNpadButton_R)-!!(k&HidNpadButton_L);
   if(screen>=MUSIC&&screen<=AFTER&&!galleryView.data){
    int tab=!!(k&HidNpadButton_ZR)-!!(k&HidNpadButton_ZL);
    if(tab){extraSwitch(tab);delta=pg=dx=dy=accept=cancel=0;k=0;uiSound(0);}
    else if(screen==MUSIC&&pg){
     int level=settings.value[CFG_BGM]+pg*10;
     settings.value[CFG_BGM]=level<0?0:level>100?100:level;applyMix();
    }
   }
   int slots=screen==SAVE||screen==LOAD,overwrite=0;
   if(slots&&manage.ask){
    if(cancel||(accept&&!manage.yes)){slotReset();notice=0;}
    else if(accept){
     if(!manage.op)overwrite=1;
     else{
      int dst=slotPage*9+focus;
      int ok=slotApply(manage.op,manage.src,dst,manage.occupied);
      if(ok){
       if(manage.op==SLOT_DELETE&&newestSlot==manage.src)newestSlot=-2;
       else if(manage.op==SLOT_MOVE){
        if(newestSlot==manage.src)newestSlot=dst;
        else if(newestSlot==dst)newestSlot=manage.src;
       }else if(manage.op==SLOT_COPY&&newestSlot==dst)newestSlot=-2;
       if(newestSlot==-2){int page=slotPage;slotStart();slotPage=page;}
      }
      notice=ok?4:3;
     }
     slotReset();
    }else if(dx||dy)manage.yes=!manage.yes;
    pg=delta=cancel=0;accept=overwrite;
   }else if(slots&&manage.op&&cancel){
    slotReset();notice=0;accept=cancel=delta=pg=0;
   }else if(slots&&!manage.op&&(k&(HidNpadButton_ZR|HidNpadButton_X|HidNpadButton_Y))){
    int src=slotPage*9+focus;char path[128];slotPath(path,src);
    if(slotExists(path)==1){
     manage.src=src;notice=0;
     manage.op=k&HidNpadButton_ZR?SLOT_DELETE:k&HidNpadButton_Y?SLOT_MOVE:SLOT_COPY;
     manage.ask=manage.op==SLOT_DELETE;
    }else notice=3;
    accept=cancel=delta=pg=0;
   }
   if(pg&&(screen==SAVE||screen==LOAD)){slotPage=(slotPage+pg+10)%10;notice=0;}
   if(screen==CG&&galleryView.data){
    if(cancel){free(galleryView.data);memset(&galleryView,0,sizeof galleryView);}
    else if(dx||dy||accept)galleryBrowse(dx?dx:dy?dy:1);
    cancel=accept=delta=0;
   }else if(screen==CG){
    delta=!!(k&HidNpadButton_X)-!!(k&HidNpadButton_Y);
    if(delta||pg){cgPage=delta?0:(cgPage+pg+groupPages(focus))%groupPages(focus);gallerySlot=0;}
    else if(dx||dy){
     int total=9;while(total>1&&galleryGroup(focus,cgPage,total-1)<0)total--;
     gallerySlot=(gallerySlot+dx+3*dy+total*4)%total;
    }
   }else if(screen==REPLAY||screen==AFTER){
    delta=!!(k&HidNpadButton_X)-!!(k&HidNpadButton_Y);
    if(delta){cgPage=gallerySlot=0;}
    else if(screen==REPLAY&&(pg||dx)){cgPage=(cgPage+pg+dx+groupPages(focus))%groupPages(focus);gallerySlot=0;}
    else if(dy){
     int total=screen==AFTER?3:4;
     while(total>1&&galleryGroup(focus,cgPage,total-1)<0)total--;
     gallerySlot=(gallerySlot+dy+total)%total;
    }
   }
   if(delta){focus=(focus+delta+count*5)%count;notice=0;}
   if(slots&&manage.op&&accept){
    int dst=slotPage*9+focus;char path[128];slotPath(path,dst);
    if(dst!=manage.src){manage.occupied=slotExists(path)==1;manage.ask=1;manage.yes=0;}
    else uiSound(2);
    accept=0;
   }
   if(screen==CONFIG&&focus>=ruleStart()&&!cancel){
    int i=focus-ruleStart();
    if(dx||accept)ruleSet(i,dx?dx<0:!ruleOn(i));
   }else if(screen==CONFIG&&!focus&&!cancel&&(k&(HidNpadButton_StickL|HidNpadButton_StickR|HidNpadButton_ZL|HidNpadButton_ZR|HidNpadButton_Minus))){
    if(k&HidNpadButton_StickL)settings.value[CFG_BOLD]^=1;
    if(k&HidNpadButton_StickR)settings.value[CFG_OUTLINE]^=1;
    if(k&HidNpadButton_Minus)settings.value[CFG_SHADOW]^=1;
    if(k&HidNpadButton_ZL){settings.value[CFG_FONT]^=1;selectFont();}
    if(k&HidNpadButton_ZR)settings.value[CFG_OPACITY]=(settings.value[CFG_OPACITY]+10)/10*10%110;
   }else if(screen==CONFIG&&!focus&&!cancel&&(dx||pg)){
    int idx=dx?CFG_MSG:CFG_AUTO,v=settings.value[idx]-(dx?dx:pg);
    settings.value[idx]=v<0?0:v>10?10:v;
   }else if(screen==CONFIG&&focus>=6+roleCount&&!cancel){
    int slot=otherVoice(focus-6-roleCount);
    if(dx||accept){settings.value[slot]=dx?dx<0:!settings.value[slot];applyMix();}
   }else if(screen==CONFIG&&focus>=6&&!cancel){
    int role=focus-6;
    if(k&HidNpadButton_X)settings.value[CFG_PLAY+3+role]^=1;
    if(k&HidNpadButton_Y)settings.value[CFG_SYS+role]^=1;
    if(dx){
     int v=settings.value[CFG_ROLE+role]+dx*5;
     settings.value[CFG_ROLE+role]=v<0?0:v>100?100:v;
    }
    if(accept&&!previewRole(role))uiSound(2);
    if(k)applyMix();
   }else if(screen==CONFIG&&!focus&&(k&(HidNpadButton_X|HidNpadButton_Y))){
    if(k&HidNpadButton_X)eyesOn=!eyesOn;
    if(k&HidNpadButton_Y)lipsOn=!lipsOn;
    uiSound(1);
   }else if(cancel){
    if(screen==CONFIG){
     if(auditioning)playSystemKey(NULL);
     if(genericUI)soundForm(settings.value,1);
     options(1);
    }
    if(screen>=MUSIC){albumStop();screen=EXTRA;focus=sub;audioPlayBgm("bgm01");}
    else{screen=0;focus=notice=0;}
   }else if(screen==CONFIG&&(dx||accept)){
    if(!focus)large=!large;
    else{
     int channel=focus-1;int v=settings.value[channel]+(dx?dx:1)*5;
     volumeSet(channel,v);
    }
   }else if(accept){
    if(screen==EXTRA){
     static const int modes[]={CG,REPLAY,MUSIC,EXTRA,AFTER};
     int action=menuVM.ready?menuVM.button[1][focus].action-5:focus;
     if(action==5){screen=focus=0;}
     else if(action!=3){systemVoice(7+action);sub=focus;screen=modes[action];focus=cgPage=gallerySlot=0;}
    }else if(screen==REPLAY||screen==AFTER){
     int n=galleryGroup(focus,cgPage,gallerySlot);
     if(beginCollectionScene(pages,galleryKey(screen==REPLAY?'R':'A',n))){
      suspended->cur=cur;suspended->high=high;suspended->started=started;suspended->state=state;
      suspended->menu=screen;suspended->who=focus;suspended->entry=gallerySlot;
      title=screen=cur=high=0;started=1;state=advance(pages);fresh=1;
     }
    }else if(screen==CG){
     galleryBrowse(1);
    }else if(screen==MUSIC){
     albumPlay(focus);
    }else if(screen==SAVE||screen==LOAD){
     char path[128];slotPath(path,slotPage*9+focus);
     if(screen==SAVE){
      int exists=slotExists(path);
      if(cur!=high||exists<0)notice=3;
      else if(exists&&!overwrite){manage.ask=1;manage.yes=0;notice=0;}
      else if(saveWithLog(path,pages+cur%64,state==2?-(cur+1):cur+1,pages,cur)){savePreview(path);newestSlot=slotPage*9+focus;notice=1;}else notice=3;
     }else{
      Page loaded={0};int num;
      if(loadWithLog(path,&loaded,&num,pages)){
       cur=high=title=screen=0;started=state=1;pages[0]=loaded;
       state=resumePage(&loaded,num);
      }else notice=3;
     }
    }
   }
   k=0;
  }else if(!title&&state==1&&quick<0&&!hidden&&dy<0){
   screen=LOG;k=0;dirty=1;
  }else if(!title&&(quick>=0||dy||dx)){

   dirty=1;
   if(hidden){hidden=0;}
   else if(quick<0){quick=0;uiSound(0);}
   else if(cancel)quick=-1;
   else if(accept){
    int action=shortcuts[quick];quick=-1;focus=notice=0;
    if(action<=1)requested=action;
    if(action==6){snapshot();systemVoice(15);screen=SAVE;}
    if(action==7){systemVoice(17);screen=LOAD;}
    if(action==5)screen=CONFIG;
    if(action==12&&readChart())screen=GRAPH;
    if(action==2)screen=LOG;
    if(action==11)audioStopVoice();
    if(action==8)hidden=1;
    if(action==9&&cur==high)quickExists=saveWithLog(ROOT "save.bin",&pages[cur%64],state==2?-(cur+1):cur+1,pages,cur);
    if(action==10){
     int num;Page loaded={0};
     if(loadWithLog(ROOT "save.bin",&loaded,&num,pages)){reading=-1;cur=high=0;pages[0]=loaded;state=resumePage(&loaded,num);}
    }
   }else quick=(quick+dx+dy+shortcutCount)%shortcutCount;
   k=0;
  }else if(!title&&hidden&&k){hidden=0;dirty=1;k=0;}
  else if(!title&&(k&HidNpadButton_Minus)){title=1;dirty=1;k=0;audioStopVoice();}
  else if(title&&genericUI&&(k&HidNpadButton_X)&&menuVM.back.name[0]){
   if(menuVM.ready)menuVM.ready=0;else menuLoad();
   choice=hot=0;dirty=1;k=0;
  }
  else if(title&&(k&HidNpadButton_X)){viewer=viewer?0:1;k=0;dirty=1;}
  else if(viewer){
   if(cancel){viewer=0;dirty=1;}
   else if(accept||dx){viewer=3-viewer;dirty=1;}
   k=0;
  }else if(title){
   int simple=genericUI&&!menuVM.ready;
   int count=simple?4:5;
   if(dy){choice=(choice+dy+count)%count;dirty=1;}
   if(simple){

    if(accept){
     if(choice==3)break;
     if(choice==1){int num;Page loaded={0};if(loadWithLog(ROOT "save.bin",&loaded,&num,pages)){
      pages[0]=loaded;cur=high=title=0;started=1;state=resumePage(&loaded,num);}}
     else if(choice==2){large=!large;options(1);}
     else if(!started||state<=0){
      resetStoryVars();initNames();
      cur=high=logPrior=0;memset(pages,0,sizeof pages);state=initVM()?advance(pages):-1;
      if(state==2)state=openForm();
      started=1;title=0;
     }else title=0;
     dirty=1;
    }
    accept=0;
   }
   if(accept){
    int action=menuVM.ready?menuVM.button[0][choice].action:choice;
    if(action==4)break;
    systemVoice(3+action);
    focus=notice=0;
    if(action==1)screen=LOAD;
    if(action==2)screen=CONFIG;
    if(action==3){screen=EXTRA;if(menuVM.ready)focus=1;}
    if(!action){
     title=0;
     if(started&&state<=0){
      resetStoryVars();initNames();cur=high=logPrior=0;
      memset(pages,0,sizeof pages);reading=-1;
      state=initVM()?advance(pages):-1;
     }else if(!started)state=advance(pages);
     started=1;
     if(state==2)state=openForm();
    }
    dirty=1;
   }
   k=0;
  }
  u64 held=choosing||modal||screen||quick>=0||hidden?0:padGetButtons(&pad);
  if(testPress)held=HidNpadButton_A;
  int textDirty=0;
  if(seenTest&&!title&&!screen&&reading==cur&&state==1){
   if(realProbe){
    int playing=audioReady&&Mix_Playing(0);
    if(seenLog&&playing!=voiceState){fprintf(seenLog,"voice=%d page=%d time=%u\n",playing,cur,SDL_GetTicks());fflush(seenLog);}
    voiceState=playing;
    if(stopProbe){
     if(!stopPhase)k=HidNpadButton_X;
     else held|=HidNpadButton_R;
    }else if(seenTest=='T'){if(!cur&&!autoRead)k=HidNpadButton_ZR;}
    else if(seenTest=='H')held|=HidNpadButton_R;
    else if(seenTest=='J')k=HidNpadButton_X;
   }else if(choiceProbe){if(!cur&&!autoRead&&!choiceTicks)k=HidNpadButton_ZR;}
   else if(seenTest=='W'&&cur<2){if(finishedAt)k=HidNpadButton_A;}
   else if(seenTest=='A')k=HidNpadButton_X;
   else held|=HidNpadButton_R;
  }
  if(requested>=0&&state==1&&cur==high&&reading==cur){
   autoRead=requested==1;finishedAt=0;
   skipToggle=requested==0&&maySkip(wasRead);
   if(realProbe&&seenLog){fprintf(seenLog,"shortcut=%d auto=%d skip=%d\n",requested,autoRead,skipToggle);fflush(seenLog);}
  }else if(skipToggle&&(title||screen||viewer||hidden||quick>=0||state<=0||cur!=high||
           (!choosing&&(k||(held&HidNpadButton_R)))))skipToggle=0;
  if(skipToggle&&!choosing&&!modal&&state==1)held|=HidNpadButton_R;
  if(!(held&HidNpadButton_R)&&!choosing)blockR=0;
  if(blockR)held&=~HidNpadButton_R;
  if(!testPress&&!timing&&!stageTest&&state==1&&!choosing&&cur==high&&
     (reading!=cur||!maySkip(wasRead))){
   held&=~HidNpadButton_R;k&=~(HidNpadButton_X|HidNpadButton_Y);
  }
  if(quick>=0||viewer||cur<high)autoRead=0;
  if(!modal&&!choosing&&!title&&!screen&&!hidden&&cur==high&&state==1&&reading==cur){
   if(readTest==1){k=HidNpadButton_ZR;readTest=2;}
   else if(readTest==2&&cur==1&&letterLimit>=5&&letterLimit<letters){
    k=HidNpadButton_A;readTest=3;
   }else if(readTest==3&&letterLimit==letters){
    if(readLog){fprintf(readLog,"manual page=%d letters=%d auto=%d\n",cur,letterLimit,autoRead);fflush(readLog);}
    readTest=4;k=HidNpadButton_A;
   }else if(readTest==4&&cur==2){readTest=5;k=HidNpadButton_ZR;}
   if(k&HidNpadButton_ZR){autoRead=!autoRead;k=0;textDirty=1;finishedAt=0;}
   else if(k||(held&HidNpadButton_R)){textDirty=autoRead;autoRead=0;}
   if((k&HidNpadButton_A)&&letterLimit<letters){
    instant=1;k=0;textDirty=1;
   }else if(autoRead&&finishedAt&&SDL_GetTicks()-finishedAt>=autoWait(letters,settings.value[CFG_AUTO])&&
            autoReady(pendingVoice||(audioReady&&Mix_Playing(0)),tick<duration||fadeAt<fadeFrames)){
    k=HidNpadButton_A;
   }
  }else if(requested<0&&(modal||choosing||hidden||state!=1))autoRead=0;
  if(k&(HidNpadButton_A|HidNpadButton_Y|HidNpadButton_X)||(held&HidNpadButton_R)){
   int isY=(k&HidNpadButton_Y)!=0,isX=(k&HidNpadButton_X)!=0;
   normalStep=!isY&&!isX&&!(held&HidNpadButton_R)&&!choosing&&!oldScreen&&!oldTitle;
   int skip=(isY||isX)?50:1;
   Page origin=pages[cur%64];
   while(skip--){
   if(cur<high)cur++;
   else if(state>0){
    Page next=pages[cur%64];state=advance(&next);
    int stopHeld=(navigationStop&StopContinuous)&&(held&HidNpadButton_R);
    int stopJump=(navigationStop&StopJump)&&(isX||isY);
    if(stopHeld||stopJump){
     if(stopProbe&&seenLog){
      fprintf(seenLog,"boundary=%u page=%d held=%d jump=%d\n",navigationStop,cur+1,!!stopHeld,!!stopJump);
      fflush(seenLog);stopPhase++;
     }
     if(stopHeld)blockR=1;
     skipToggle=0;held&=~HidNpadButton_R;
     k&=~(HidNpadButton_X|HidNpadButton_Y);
     normalStep=1;skip=0;
    }
    if(!state&&!suspended&&!galleryPlayback&&!test&&!finishStory(1))notice=3;
    if(state==2){
     resumeAuto=autoRead&&settings.value[CFG_CONTAUTO];
     blockR=stopHeld||!settings.value[CFG_CONTSKIP];
     if(blockR)skipToggle=0;
     autoRead=0;break;
    }
    if(state==1){fresh=normalStep;high=++cur;pages[cur%64]=next;}
   }
   if(state<=0)break;
   if((isX||isY)&&cur==high&&!settings.value[CFG_FULLSKIP]&&!seenLookup(pageKey(pages+cur%64),0))break;
   if(isX){int moving=0;for(int i=0;i<5;i++)moving|=pages[cur%64].arc[i][0];if(moving)break;}
   if(isY&&portraitChanged(&origin,pages+cur%64))break;
   }
   dirty=1;
  }
  if(choosing&&state==1&&!screen&&!title){
   autoRead=resumeAuto;resumeAuto=0;
   if(!settings.value[CFG_CONTSKIP])blockR=1;
  }
  if(title||state<=0)resumeAuto=0;
  if(suspended&&!title&&state==2&&pendingVar>=0&&(!choosing||accept))state=openForm();
  if(suspended&&(title||state<=0)){
   fReset();memset(&reveal,0,sizeof reveal);formPos=formCount=0;
   cur=suspended->cur;high=suspended->high;started=suspended->started;state=suspended->state;
   screen=suspended->menu;focus=suspended->who;gallerySlot=suspended->entry;
   endCollectionScene(pages);title=dirty=1;k=0;audioStopVoice();audioPlayBgm("bgm01");
  }
  // A nested chart owns the screen, but not the parent form timeline.
  if(oldScreen==GRAPH&&!screen&&state==2&&fes.active){
   chartOK=chartReturn();layout.age=0;
   formEpoch=SDL_GetTicks()-(U)(((unsigned long long)chartTick*1000+59)/60);
   if(chartShots)chartProbeFrame=0;
  }
  if(oldScreen!=LOG&&screen==LOG){audioStopVoice();logOpen(cur,high);}
  if(oldScreen!=screen&&(screen==SAVE||screen==LOAD)){slotReset();slotStart();}
  if(!suspended&&state==2&&pendingVar>=0&&!screen&&!oldTitle&&(!choosing||accept)&&oldScreen==0){
   dirty=1;state=openForm();
  }
  if(!title&&cur==high&&(k&HidNpadButton_L)){
   if(saveWithLog(ROOT "save.bin",&pages[cur%64],state==2?-(cur+1):cur+1,pages,cur))quickExists=1;
   dirty=1;k=0;
  }
  if(!title&&(k&HidNpadButton_ZL)){
   int pnum=0;Page loaded={0};
   if(loadWithLog(ROOT "save.bin",&loaded,&pnum,pages)){reading=-1;cur=high=0;pages[0]=loaded;state=resumePage(&loaded,pnum);dirty=1;}
   k=0;
  }
  if((k&HidNpadButton_B)&&cur>0&&high-cur<63){cur--;dirty=1;}
  if(!capture&&!reveal.enabled){
   if(oldScreen!=screen&&(oldScreen==GRAPH||screen==GRAPH)){
    int frames=state==2&&fes.active?(screen==GRAPH?chartIn:chartOut):30;
    transition(frames>0?frames:30,0);
   }else if(!genericUI&&(oldTitle!=title||oldScreen!=screen)){
    int swapped=title&&oldTitle&&(screen==EXTRA||oldScreen==EXTRA)&&(!screen||!oldScreen);
    if(swapped)transition(48,2);
    else if(oldTitle&&!title&&oldScreen==PLAY){
     layer("titlepe",2,0,0);memcpy(titleBase,pixels,sizeof pixels);transition(136,6);
    }else if(oldTitle&&oldScreen==PLAY)transition(46,3);
    else if(title&&screen==PLAY)transition(46,4);
    else transition(32,title?4:5);
    hot=0;
   }else if(!genericUI&&title&&(!screen||screen==EXTRA)&&(oldChoice!=choice||oldFocus!=focus))transition(8,1);
  }
  if(!title&&!screen&&slide==6&&fadeAt<fadeFrames&&k)fadeAt=fadeFrames;
  if((title&&!oldTitle)||(!title&&state<=0&&dirty)||(state==2&&!choosing))storyEffects(1);
  int stepForwardFrame=0;
  if(dirty&&!screen&&state!=2&&oldScreen!=LOG){
   int stepForward=normalStep&&cur==oldPage+1&&state==1&&!title;
   stepForwardFrame=stepForward&&fresh;
   if(!title)warmCast(pages+cur%64);
   if(stepForward)rememberFor(pages+oldPage%64,pages+cur%64);
   else memset(&sceneFx,0,sizeof sceneFx);
   duration=tick=0;
   if(!title){
    Page *dst=pages+cur%64;
    int fast=(held&HidNpadButton_R)&&cur!=oldPage&&state==1&&
             (cur<high||maySkip(seenLookup(pageKey(dst),0)));
    if(fast||restoreMusic||cur<oldPage||((k&(HidNpadButton_X|HidNpadButton_Y))&&cur!=oldPage))storyEffects(1);
    else if(state==1&&(fresh||choosing||(oldTitle&&!cur&&reading<0))){
     unsigned played=storyEffects(0);
     if(seenLog&&played){fprintf(seenLog,"effects=%u page=%d\n",played,cur);fflush(seenLog);}
    }
    cue(dst,fresh,fast);
   }
   if(stepForward)planStage(pages+oldPage%64,pages+cur%64);
   else if(!title)tick=600;
  }
  if(sceneFx.start&&duration&&tick<duration&&!screen&&!title&&state==1){
   // Schedule against absolute deadlines so 16/17 ms rounding never
   // submits the same tick twice. Allow a 2 ms lead for queue submission.
   U age=SDL_GetTicks()-sceneFx.start;
   U due=((tick+1)*1000ULL+59)/60;
   if(age<due&&due-age>2)SDL_Delay(due-age-2);
   U elapsed=(SDL_GetTicks()-sceneFx.start)*60ULL/1000;
   if(elapsed<=(U)tick)elapsed=tick+1;
   tick=elapsed>(U)duration?duration:(int)elapsed;
  }
  static U initialReads,initialDirect;
  if(stageTest&&cur==3&&dirty){initialReads=compositor.readbacks;initialDirect=compositor.fastFrames;}
  if(timing)preparedAt=SDL_GetTicks();
  U drawBegin=(stageTest||timing)?SDL_GetTicks():0;
  int faceDirty=0;
  if(!screen&&!title){
   U stamp=SDL_GetTicks();
   // While a stage track is running, use its exact scheduled frame for
   // face keys too. After the track ends continue from the same epoch.
   faceDirty=stepForwardFrame?0:(duration&&tick<=duration?
    advanceActingFrame(stamp,(U)tick):advanceActing(stamp));
   faceDirty|=updatePlayingFaces(stamp,audioReady&&Mix_Playing(0));
  }
  static U lastIdle;
  U now=SDL_GetTicks();
  if(!title&&!screen&&state==1&&!capture&&!stageTest&&!timing&&!checkStep&&!testPress){
   if(reading!=cur||fresh||oldTitle||choosing||oldScreen==LOAD){
    reading=cur;textStart=now;finishedAt=0;letters=0;
    while(letters<1024&&pages[cur%64].text[letters])letters++;
    activeKey=cur==high?pageKey(pages+cur%64):0;
    wasRead=seenLookup(activeKey,0);
    if(!maySkip(wasRead))skipToggle=0;
    int skipping=!!(held&HidNpadButton_R)||!!(k&(HidNpadButton_X|HidNpadButton_Y));
    instant=cur<high||(wasRead&&settings.value[CFG_STILLREAD])||(skipping&&maySkip(wasRead));
    if(realProbe&&pages[cur%64].voice[0])spoken++;
    if(realProbe&&seenLog)fprintf(seenLog,"%s pc=%d first=%04x pcm=%s time=%u ",curScene,pc,pages[cur%64].text[0],pages[cur%64].voice,now);
    if(seenLog){fprintf(seenLog,"page=%d read=%d instant=%d auto=%d\n",cur,wasRead,instant,autoRead);fflush(seenLog);}
    if(readLog){fprintf(readLog,"page=%d count=%d start=%u auto=%d\n",cur,letters,now,autoRead);fflush(readLog);}
   }
   int visible=instant?letters:visibleLetters(now-textStart,settings.value[CFG_MSG],letters);
   if(visible!=letterLimit){letterLimit=visible;textDirty=1;}
   if(visible==letters&&!finishedAt){
    finishedAt=now;
    if(realProbe&&seenLog){fprintf(seenLog,"done=%d t=%u wait=%u\n",cur,now,autoWait(letters,settings.value[CFG_AUTO]));fflush(seenLog);}
    if(readLog){fprintf(readLog,"complete=%d elapsed=%u wait=%u\n",cur,now-textStart,autoWait(letters,settings.value[CFG_AUTO]));fflush(readLog);}
   }
  }else{
   letterLimit=1024;
   if(state!=1||title)reading=-1;
  }
  int snowActive=!title&&!screen&&state==1&&snowfall(pages+cur%64);
  int quiet=!dirty&&!textDirty&&!faceDirty&&!animated&&tick>duration&&fadeAt>=fadeFrames&&!capture&&!stageTest&&!checkStep&&state!=2&&!title;
  static U restSince;
  int restSlot=-1;
  if(restEnabled&&live==1&&animated==1&&!dirty&&!hidden&&!capture&&!stageTest&&!checkStep&&!screen&&!title&&quick<0&&
     state==1&&tick>duration&&fadeAt>=fadeFrames&&!pendingVoice&&!(audioReady&&Mix_Playing(0))){
   for(int i=0;i<5;i++)if(storyRig[i]&&sequence[i].next>=sequence[i].count)restSlot=i;
  }
  if(restSlot<0)restSince=0;
  else if(!restSince)restSince=now;
  U restAge=restSince?now-restSince:0;
  extern int nx_rest(int,float,unsigned,int);
  if(restAge>=500&&!faceDirty&&now-lastIdle<33){compositor.direct=wasDirect;SDL_Delay(2);continue;}
  int resume=restEnabled&&live==1&&animated==1&&!hidden&&!capture&&!stageTest&&!checkStep&&!screen&&!title&&quick<0&&state==1?speaker:-1;
  int easing=nx_rest(restAge>=500?restSlot:-1,(restAge-500.f)*.06f,now,resume);
  if(timing&&easing)fprintf(timing,"ease %d %u\n",cur+1,now);
  static U idleSince;
  int moving=!hidden&&!capture&&!stageTest&&!checkStep&&!screen&&!title&&quick<0&&state==1&&fadeAt>=fadeFrames&&canIdle();
  int idle=moving&&!dirty&&tick>duration;
  if(!moving){idleSince=0;idlePose=0;}
  if(quiet&&now-lastIdle<((idle||snowActive)?33u:66u)){compositor.direct=wasDirect;SDL_Delay(4);continue;}
  if(moving){
   if(!idleSince)idleSince=now;
   idleTime=now;idleGain=fminf(1.f,(now-idleSince)/420.f);idlePose=1;
  }
  lastIdle=now;
  // A timed move also owns its first frame. Input restores the CPU snapshot
  // on demand, so a non-wipe entrance need not round-trip through RAM.
  compositor.allowDirect=(!dirty||(!tick&&(sceneFx.blend||stepForwardFrame)))&&!capture&&!title&&!screen&&!hidden&&state==1&&tick<duration&&fadeAt>=fadeFrames;
  if(dirty&&!title&&!screen)compositor.revision++;
  if(idle)compositor.allowDirect=1;
  int refreshed=0;
  if(panelTest&&fes.active&&!(chartShots&&panelTest==8&&screen==GRAPH)){
   FILE *events=fopen(ROOT "systems.log","a");
   if(events&&screen==CONFIG){
    FSkinRow *r=configRow("tab[0]",1);
    fprintf(events,"config rows=%d tab0=%s:%d parent=%d\n",configSkin.count,r?r->file:"fallback",r?r->id[1]:-1,fes.num);
   }
   if(events&&slotLoaded)fprintf(events,"saveload rows=%d anchors=%d last=%d,%d date=%x newest=%d page=%d\n",slotSkin.count,slotAnchors,slotX[8],slotY[8],slotSkin.dateMask,newestSlot,slotPage);
   if(events&&basicLoaded)fprintf(events,"basic rows=%d\n",basicSkin.count);
   if(events){fprintf(events,"step=%d screen=%d focus=%d pending=%d pc=%u\n",panelTest,screen,formPos,pendingVar,pc);fclose(events);}
   if(++panelTest==9){
    panelTest=0;
    if(!chartShots){drawForm();panelShot("returned",formPos,0);}
   }
  }
  if(screen==GRAPH){if(dirty)drawChart(focus);}
  else if(state==2&&!screen){
   if(!reveal.enabled&&(dirty||layout.age>0))drawForm();
   if(resumeCapture){
    resumeCapture=0;
    FILE *systems=fopen(ROOT "systems.probe","rb");
    if(systems){fclose(systems);if(fes.active)panelTest=1;}
    panelShot("restored",0,0);
    if(fes.active){
     FILE *trace=fopen(ROOT "events.log","w");
     FILE *timeline=fopen(ROOT "timeline.probe","rb");
     if(timeline){
      fclose(timeline);
      for(int t=0;t<=60;t+=15){
       memset(pixels,0,sizeof pixels);drawNativeForm(t);panelShot("timeline",t,0);
      }
      int code=-1;
      int press=fInput(formPos,0,1,&code);
      if(press==2){
       memset(pixels,0,sizeof pixels);drawNativeForm(60);panelShot("pressed",formPos,0);
       int hold=fInput(formPos,0,1,&code);
       int release=fInput(formPos,0,0,&code);
       if(trace)fprintf(trace,"press=%d hold=%d release=%d exit=%d\n",press,hold,release,code);
      }
      int ok=fClick(formPos,1,&code);
      if(trace)fprintf(trace,"right exit=%d ok=%d\n",code,ok);
     }
     int original=formPos;
     for(int i=0;i<formCount;i++){
      formPos=i;layout.age=-1;drawForm();panelShot("event",i,0);
      int result=-1;int ok=fClick(i,0,&result);
      if(trace)fprintf(trace,"FES %s focus=%d exit=%d ok=%d\n",pendingForm,i,result,ok);
     }
     if(trace)fclose(trace);
     formPos=original;layout.age=0;drawForm();
    }
    FILE *out=fopen(ROOT "restored.log","w");
    if(out){fprintf(out,"%s %s %u var=%d options=%d visits=%d target=%d\n",curScene,pendingForm,pc,pendingVar,formCount,nums[129],nums[130]);fclose(out);}
   }
  }
  else if(screen){if(dirty)panel(pages,cur);}
  else if(dirty&&viewer){
   const char *key=viewer==1?"install":"uninst";
   texture(&preview,key);canvas(&preview);
   if(!preview.data)label("HG-3 unavailable",80,350);
   FILE *trace=fopen(ROOT "hg3.log",viewer==1?"w":"a");
   if(trace){fprintf(trace,"%s.hg3 %dx%d crc=%08lx\n",key,preview.w,preview.h,crc32(0,(Bytef*)preview.data,4*preview.w*preview.h));fclose(trace);}
  }else if(dirty&&title)titleScreen();
  else if(!snowActive&&!textDirty&&!idle&&!title&&!dirty&&faceDirty&&refreshFaces(pages+cur%64,faceDirty))refreshed=1;
  else if(!title&&(snowActive||textDirty||dirty||idle||faceDirty||animated||tick<=duration))render(&pages[cur%64],cur+1,cur==high?state:1);
  if(!genericUI&&title&&!viewer&&(!screen||screen==EXTRA)&&!capture){
   memcpy(pixels,titleBase,sizeof pixels);flakes(clockFrame++);
  }

  if(state!=2&&!title&&!screen&&!hidden&&!pages[cur%64].suppressMessage){
   static U restore[24][24];
   int x0=160+892*15/16,y0=718*15/16;
   if(!refreshed&&(snowActive||textDirty||dirty||idle||faceDirty||animated||tick<=duration)){
    for(int i=0;i<24;i++)memcpy(restore[i],pixels[y0+i]+x0,sizeof restore[i]);
   }else for(int i=0;i<24;i++)memcpy(pixels[y0+i]+x0,restore[i],sizeof restore[i]);
   recordingClick=1;layer("click",((now/66)%21),892,718);recordingClick=0;
  }
  if(capture&&step<11){
   if(step){
    screen=step;focus=0;
    if(step==LOG){
     state=advance(pages);started=1;
    }
    if(step==EXTRA){uiSound(0);systemVoice(6);}
    if(step==MUSIC)uiSound(1);
    if(step==CG)uiSound(2);
    if(step==10){
     render(pages,1,state);layer("click",0,892,718);
     Page copy={0};int num=0;
     const char *tmp=ROOT "ui-probe-roundtrip.tmp";
     int ok=state>0&&saveState(tmp,pages,1)&&loadState(tmp,&copy,&num)&&num==1&&!memcmp(&copy,pages,sizeof copy);
     remove(tmp);
     FILE *r=fopen(ROOT "roundtrip.txt","w");
     if(r){fprintf(r,"state=%d roundtrip=%d pc=%u",state,ok,pc);fclose(r);}
    }else{if(step==LOAD)slotPage=4;panel(pages,cur);slotPage=0;}
   }
   char path[150];snprintf(path,sizeof path,ROOT "ui%d.png",step);
   png_image im={.version=PNG_IMAGE_VERSION,.format=PNG_FORMAT_RGBA,.width=1280,.height=720};
   png_image_write_to_file(&im,path,0,pixels,0,NULL);
   FILE *a=fopen(ROOT "audio.txt","w");
   if(a){fprintf(a,"%d %s peak=%d se=%d%d%d channels=%d system=%d cache=%u",audioReady,lastBgm,SDL_AtomicGet(&audible),!!sounds[0],!!sounds[1],!!sounds[2],played,voicePlayed,used);fclose(a);}
   if(step==0){
    memcpy(frame,pixels,sizeof frame);transition(8,1);hot=1;choice=1;titleScreen();memcpy(pixels,titleBase,sizeof pixels);flakes(36);
    fadeAt=3;compose();
    png_image_write_to_file(&im,ROOT "hover-mid.png",0,frame,0,NULL);
    png_image_write_to_file(&im,ROOT "hover.png",0,pixels,0,NULL);
    choice=hot=0;fadeFrames=0;
    screen=EXTRA;titleScreen();transition(48,2);fadeAt=11;compose();
    png_image_write_to_file(&im,ROOT "slide-mid.png",0,frame,0,NULL);
    screen=0;titleScreen();memcpy(frame,pixels,sizeof frame);fadeFrames=0;
   }
   if(step==1){
    transition(46,3);fadeAt=14;compose();
    png_image_write_to_file(&im,ROOT "fade-mid.png",0,frame,0,NULL);fadeFrames=0;
   }
   if(++step==11){screen=0;capture=0;titleScreen();}
  }
  U drawEnd=(stageTest||timing)?SDL_GetTicks():0;
  if(fadeAt<fadeFrames){compose();displayed=frame;}else displayed=pixels;
  if(gpu){
   int verifyDirect=checkDirect&&compositor.direct&&(firstCheck||tick>=duration/2);
   if(verifyDirect){
    compositor.direct=compositor.allowDirect=compositor.enabled=0;
    render(pages+cur%64,cur+1,state);if(!pages[cur%64].suppressMessage)layer("click",(now/66)%21,892,718);
    compositor.enabled=compositor.direct=1;
   }
   if(!videoPresent(displayed,(stageTest&&cur==0&&dirty)||verifyDirect))break;
   if(verifyDirect)checkDirect=0;
  }else{
  u32 stride;u8 *out=framebufferBegin(&fb,&stride);
  if(stride==5120)memcpy(out,displayed,sizeof pixels);
  else for(int y=0;y<720;y++)memcpy(out+y*stride,displayed[y],5120);
  framebufferEnd(&fb);
  }
  if(!title&&!screen&&!hidden&&!galleryPlayback&&!stageTest&&!capture&&!timing&&state==1&&cur==high&&
     reading==cur&&letters&&letterLimit==letters&&fadeAt>=fadeFrames){
   seenLookup(activeKey,1);
  }
  if(seenDirty&&(!nextSeenSave||SDL_TICKS_PASSED(now,nextSeenSave)||state==2||title)){
   seenFlush();nextSeenSave=now+3000;
  }
  if(realProbe&&seenLog&&state==1&&reading==cur&&
     (stopProbe?stopPhase>=2:(seenTest=='T'||seenTest=='U')?spoken>=3:!wasRead)&&++seenStep==(stopProbe?8:2)){
    int ok=seenFlush();
    fprintf(seenLog,"stop=%d read=%d visible=%d count=%u flush=%d\n",cur,wasRead,letterLimit,seenCount,ok);
    fclose(seenLog);seenLog=NULL;
  }
  if(!realProbe&&seenLog&&(cur==2||(seenTest=='N'&&cur==1&&finishedAt&&SDL_GetTicks()-finishedAt>3500))&&state==1&&reading==cur){
   if(++seenStep==4){
    int ok=seenFlush();
    fprintf(seenLog,"stop=%d read=%d visible=%d count=%u flush=%d\n",cur,wasRead,letterLimit,seenCount,ok);
    fclose(seenLog);seenLog=NULL;
   }
  }
  if(chartProbeFrame>=0&&chartShots){
   U *out=chartShots+320*180*chartProbeFrame;
   for(int y=0;y<180;y++)for(int x=0;x<320;x++)out[y*320+x]=displayed[y*4][x*4]|0xff000000;
   if(++chartProbeFrame==36){
    png_image img={.version=PNG_IMAGE_VERSION,.format=PNG_FORMAT_RGBA,.width=320,.height=180*36};
    int saved=png_image_write_to_file(&img,ROOT "chart-frames.png",0,chartShots,0,NULL);
    free(chartShots);chartShots=NULL;
    FILE *log=fopen(ROOT "chart.log","w");
    if(log){fprintf(log,"depth=%d return=%d start=%d resume=%d focus=%d enabled=%d pc=%u frames=%d saved=%d\n",
      chartLevel,chartOK,chartTick,fes.live.clock,formPos,fes.live.obj[fes.index[formPos]].enabled,pc,chartProbeFrame,saved);fclose(log);}
   }
  }
  if(!screen&&!title){
   // Anchor timed gestures to the first presented image, before lookahead,
   // diagnostic writes or queue housekeeping can delay the next frame.
   if(stepForwardFrame){
    if(compositor.direct&&!sceneFx.start&&duration)syncLayers();
    actingStart=SDL_GetTicks();
   }
   startPageVoice();
  }
  if(timing&&rangeStart&&!title&&!screen){
   U t=SDL_GetTicks();
   if(snowActive||sceneFx.jobs.end){
    Overlay v=sampleOverlay(&pages[cur%64].overlay[5],&sceneFx.jobs.layer[5],tick,sceneFx.jobs.end);
    fprintf(timing,"layer page=%d tick=%d y=%d alpha=%d snow=%d time=%u\n",cur+1,tick,v.y,v.alpha,snowActive,t);
   }
   if(dirty){blendFrames=0;blendEnd=t;blendGap=0;flowFrames=flowDirect=flowMoving=0;flowStart=flowEnd=flowLast=t;flowGap=0;}
   if(holdMs>0&&restSlot>=0&&cur+1==rangeEnd){
    fprintf(timing,"rest %u %u %u %d\n",restAge,t-flowLast,actorDrawMs,(int)nx_variable(restSlot,"rig_eye"));
    static const U at[]={150,1500,2600,3500};
    if(shotCount<4&&restAge>=at[shotCount]){
     U *tmp=malloc(960*512*sizeof(U));
     if(tmp){
      for(int y=0;y<512;y++)memcpy(tmp+y*960,displayed[y]+160,960*sizeof(U));
      poseShots[shotCount++]=tmp;
     }
    }
   }
   if(lipX>=0&&live){
    static int lastLip[5],lastEye[5],lastKey[5];
    for(int slot=0;slot<5;slot++)if(storyRig[slot]){
     int shape=(int)nx_variable(slot,"rig_lip");
     FaceSequence *q=sequence+slot;
     int currentEye=(int)nx_variable(slot,"rig_eye");
     if(dirty||lastEye[slot]!=currentEye||lastKey[slot]!=q->next){
      fprintf(timing,"eye %d %d %d %d %d %u %d\n",cur+1,slot,q->next,currentEye,shape,t-flowStart,tick);
      lastEye[slot]=currentEye;lastKey[slot]=q->next;
     }
     if(q->count>1&&q->next>0&&shotKey[slot]!=q->next&&shotCount<4&&!compositor.direct&&
        t-flowStart>=(U)q->at[q->next-1]*1000/60+240&&tick>=sceneFx.blend){
      shotKey[slot]=q->next;
      U *bufShot=malloc(960*512*sizeof(U));
      if(bufShot){
       for(int y=0;y<512;y++)memcpy(bufShot+y*960,displayed[y]+160,960*sizeof(U));
       fprintf(timing,"pose %d %d %d %d %d %d %u\n",cur+1,shotCount,slot,q->next,currentEye,shape,t-flowStart);
       poseShots[shotCount++]=bufShot;
      }
     }
     if(dirty||lastLip[slot]!=shape){
      extern unsigned nx_cut_hits(void);
      if(slot==speaker)fprintf(timing,"raster %d %u %u %u %u\n",cur+1,t-flowStart,nx_cut_hits(),actorDrawMs,t-flowLast);
      fprintf(timing,"actor %d %d %d %d %d %u\n",cur+1,slot,speaker,shape,talk[slot],t-flowStart);
      lastLip[slot]=shape;
     }
    }
   }
   if(lipX>=0&&lipX<=1232&&lipY>=0&&lipY<=680&&speaker>=0&&storyRig[speaker]){
    U hash=0;
    for(int y=lipY;y<lipY+40;y++)hash=crc32(hash,(const unsigned char*)&displayed[y][lipX],48*4);
    fprintf(timing,"lip %d %u %d %08x %d %u %d\n",cur+1,t-voiceStart,talk[speaker],hash,!!Mix_Playing(0),lipPosition,voiceTracked);
   }
   if(!dirty&&(tick<=duration||t-flowLast>=80)){
    extern unsigned nx_pair_reuses(void);
    fprintf(timing,"cost %d %d %u %u %u %u %u %u %u\n",cur+1,tick,t-flowLast,drawBegin-flowLast,drawEnd-drawBegin,t-drawEnd,actorDrawMs,nx_warm_stat(6),nx_pair_reuses());
   }
   if(sceneFx.blend&&tick<=sceneFx.blend){blendFrames++;blendEnd=t;if(t-flowLast>blendGap)blendGap=t-flowLast;}
   flowFrames++;flowDirect+=!!compositor.direct;
   if(tick<=duration){flowMoving++;flowEnd=t;if(t-flowLast>flowGap)flowGap=t-flowLast;}
   flowLast=t;
   if(dirty){extern unsigned nx_return_hits(void);fprintf(timing,"return_hits %d %u actor_ms %u\n",cur+1,nx_return_hits(),actorMs);}
   if(dirty){extern int nx_face_rows(int);fprintf(timing,"face_rows %d %d %d %d %d\n",nx_face_rows(0),nx_face_rows(1),nx_face_rows(2),nx_face_rows(3),nx_face_rows(4));}
   if(dirty&&stageStamp>=drawBegin)fprintf(timing,"stage_ms=%u bar_ms=%u ink_ms=%u tail_ms=%u glyph_misses=%u\n",stageStamp-drawBegin,barStamp-stageStamp,inkStamp-barStamp,drawEnd-inkStamp,glyphMiss);
   if(dirty)fprintf(timing,"music_ms=%u voice_ms=%u music_hits=%u lip_index=%ld speaker=%d lip_samples=%u\n",musicMs,voiceMs,prefetch.musicHits,lipCount,speaker,(U)samples);
   if(dirty)fprintf(timing,"background_ms=%u layers_ms=%u lookups=%d bg_waits=%d mask=%s\n",backgroundMs,actorDrawMs,prefetch.requests,prefetch.joined,pages[cur%64].fx.mask);
  }
  if(timing&&dirty){
   U end=SDL_GetTicks();
   fprintf(timing,"page=%d prep=%u draw=%u submit=%u total=%u bg=%s cast=%d wait=%u bg_hits=%d voice_hits=%u warm_hits=%u\n",cur+1,preparedAt-pageAt,drawEnd-preparedAt,end-drawEnd,end-pageAt,pages[cur%64].bg,live,prefetch.waitMs,prefetch.hits,prefetch.voiceHits,warm.hits);
   fflush(timing);nextPress=end+800+((cur+1==rangeEnd||cur+1==holdPage)&&holdMs>0&&holdMs<=30000?holdMs:0)+(lipX>=0&&voiceChunk?voiceChunk->alen/176:0);
   if((!rangeStart&&cur>=23)||state!=1){fclose(timing);timing=NULL;}
  }
  if(dirty&&!title&&!screen&&state==1&&cur==high){lookAhead(&pages[cur%64]);predictCast(&pages[cur%64]);}
  if(stageTest&&cur==3){
   static int frames,mid,uniqueTicks,lastTick,largestGap;
   if(tick>lastTick){
    if(tick-lastTick>largestGap)largestGap=tick-lastTick;
    if(tick<duration)uniqueTicks++;
    lastTick=tick;
   }
   static U drawMs,presentMs;
   if(tick>0&&tick<duration){drawMs+=drawEnd-drawBegin;presentMs+=SDL_GetTicks()-drawEnd;}
   frames++;
   if(tick>0&&tick<duration)mid++;
   if(tick>=duration){
    FILE *f=fopen(ROOT "playback.log","w");
    if(f){fprintf(f,"frames=%d intermediate=%d duration=%d mask=%s bg=%s draw_ms=%u present_ms=%u glyph_misses=%u glyph_calls=%u gpu=%d requests=%d hits=%d joined=%d wait_ms=%u shader=%d wipes=%d direct=%d",frames,mid,duration,pages[cur].fx.mask,pages[cur].bg,drawMs,presentMs,glyphMiss,glyphClock,gpu,prefetch.requests,prefetch.hits,prefetch.joined,prefetch.waitMs,compositor.enabled,compositor.wipes,compositor.fastFrames);fprintf(f," atlas_hits=%u uploads=%u resets=%u",compositor.hits,compositor.uploads,compositor.resets);fprintf(f," unique_mid=%d max_step=%d readbacks=%u direct_scene=%u elapsed_ms=%u",uniqueTicks,largestGap,compositor.readbacks-initialReads,compositor.fastFrames-initialDirect,SDL_GetTicks()-sceneFx.start);fclose(f);}
    if(firstCheck){
     png_image shot={.version=PNG_IMAGE_VERSION,.format=PNG_FORMAT_RGBA,.width=1280,.height=720};
     png_image_write_to_file(&shot,ROOT "dialogue-end.png",0,pixels,0,NULL);
    }
    stageTest=0;
   }
  }
  if(capture&&!screen&&!title&&duration&&(tick==0||tick==duration/2||tick==duration)){
   FILE *trace=fopen(ROOT "animation.txt",tick==0?"w":"a");
   if(trace){fprintf(trace,"page=%d tick=%d/%d crc=%08lx\n",cur+1,tick,duration,crc32(0,(Bytef*)pixels,sizeof pixels));fclose(trace);}
  }
  if(!screen&&!title&&tick>=duration&&(animated||tick==duration)&&tick<100000000)tick++;
  if(dirty){
   FILE *log=fopen(ROOT "status.txt","w");
   if(log){fprintf(log,"test=%d page=%d pc=%u state=%d first=%x motion=%s fg=%s bg=%s voice=%s bgm=%s se=%s menu=%d choice=%d large=%d models=%d",test,cur+1,pc,state,pages[cur%64].text[0],pages[cur%64].motion[1],pages[cur%64].fg[1],pages[cur%64].bg,pages[cur%64].voice,pages[cur%64].bgm,pages[cur%64].se,title,choice,large,live);fclose(log);}
   dirty=0;
  }
  if(duration&&!sceneFx.start&&!screen&&!title){
   // Cold pipelines can finish long after Present returns. Start the animation
   // clock only once its first image is ready, without reading pixels back.
   if(compositor.direct&&!stepForwardFrame)syncLayers();
   sceneFx.start=stepForwardFrame?actingStart:SDL_GetTicks();
  }
 }
 seenFlush();fReset();galleryFlush();nx_drop_pending();nx_warm_stop();stopWarm();stopPrefetch();free(lipIndex);releaseReveal();audioQuit();
 if(alternateFont)FT_Done_Face(alternateFont);
 FT_Done_Face(primaryFont);FT_Done_FreeType(lib);if(systemFont.address)plExit();
 if(gpu)videoClose();else framebufferClose(&fb);return 0;
}






