#include <png.h>
#include <math.h>
#include <SDL.h>
#include <SDL_mixer.h>
typedef struct {U *data;int w,h;char key[128];int prepared;} Texture;
static Texture backdrop,preview;
extern U *hg3(const char*,int*,int*);
extern U *hg3_frame(const char*,int,int*,int*);
extern unsigned char *asset_bytes(const char*,U*);
static int pathFor(char *path,const char *key,const char *ext);
#include "sound.h"
static int tick,duration,choice,large,started;
static int pathFor(char *path,const char *key,const char *ext){
 if(!*key||strlen(key)>120)return 0;
 for(const char *q=key;*q;q++)if(!isalnum((unsigned char)*q)&&*q!='_'&&*q!='-')return 0;
 snprintf(path,180,ROOT "%s.%s",key,ext);
 for(char *q=path;*q;q++)*q=tolower((unsigned char)*q);
 return 1;
}
#include "prefetch.h"
static int texture(Texture *t,const char *key){
 if(!strcmp(t->key,key))return !!t->data;
 free(t->data);memset(t,0,sizeof *t);
 char path[180];if(!pathFor(path,key,"hg3"))return 0;
 if(t==&backdrop&&takeBackground(t,key))return 1;
 t->data=hg3(path,&t->w,&t->h);
 if(t->data){strcpy(t->key,key);return 1;}
 if(!pathFor(path,key,"png"))return 0;
 strcpy(t->key,key);png_image im={.version=PNG_IMAGE_VERSION};
 if(!png_image_begin_read_from_file(&im,path))return 0;
 im.format=PNG_FORMAT_RGBA;
 if(im.width<=8192&&im.height<=8192&&im.width*im.height<=8388608){
  t->data=malloc(PNG_IMAGE_SIZE(im));
  if(t->data&&png_image_finish_read(&im,NULL,t->data,0,NULL)){t->w=im.width;t->h=im.height;}
  else{free(t->data);t->data=NULL;}
 }
 png_image_free(&im);return !!t->data;
}
static void paint(Texture *t,int x,int y,int w,int h,int sx,int sy,int sw,int sh){
 if(!t->data||sx<0||sy<0||sw<1||sh<1||sw>t->w-sx||sh>t->h-sy)return;
 for(int j=0;j<h;j++)for(int i=0;i<w;i++){
  U c=t->data[(sy+j*sh/h)*t->w+sx+i*sw/w];
  if(c>>24)blend(x+i,y+j,c,c>>24);
 }
}
static void canvas(Texture *t){
 if(t->prepared&&t->data){memcpy(pixels,t->data,sizeof pixels);return;}
 for(int y=0;y<720;y++)for(int x=0;x<1280;x++)pixels[y][x]=0xff28180e + (720-y)/32*0x010101;
 if(t->data){
  double z=fmin(1280./t->w,720./t->h);
  int w=t->w*z,h=t->h*z;paint(t,(1280-w)/2,(720-h)/2,w,h,0,0,t->w,t->h);
 }
}
static void text32(const char32_t *s,int x,int y,int pt,U c){
 U line[128]={0};for(int i=0;i<127&&s[i];i++)line[i]=s[i];draw(line,x,y,pt,c);
}
#include "ui.h"
extern int nx_profiles(const char*);
extern int nx_profile(int,const char*,const char [][64]);
extern int nx_model(int,const char*,const char*,const char*);
extern void nx_clear_stills(void);
extern void nx_draw_stage(int,float,float,U*,int,int,int,int,int);
extern void nx_draw(int,float,float,U*,int,int,int,int);
static int active[5],live,animated,drawMask[5];
static void prepareActors(Page *p);
static void prepareCast(Page *p,int fresh);
extern int nx_story_profile(int,const char*,const char [][64],const char [][64]);
#include "portrait.h"
extern void nx_blink(int);
extern void nx_idle(int);
extern int nx_supported(const char*,const char [][64]);
static int storyRig[5];
#include "acting.h"
static int storyReady(int i,char mf[][64]){
 if(!nx_supported(ROOT "story-rigs/",mf))return 0;
 ScriptTrack *t=pendingTrack+i;
 for(int j=0;j<t->count;j++){
  char key[8][64];parseMotionFields(t->key[j].motion,key);
  if(((strcasecmp(key[0],mf[0])||strcmp(key[1],mf[1]))&&t->count!=2)||!nx_supported(ROOT "story-rigs/",key))return 0;
 }
 return 1;
}
static U actorMs,backgroundMs,actorDrawMs;
static void startPageVoice(void){
 if(!pendingVoice)return;
 pendingVoice=0;
 if(voiceChunk&&beginVoiceChannel())
  actingStart=voiceStart=SDL_GetTicks();
}
static U musicMs,voiceMs;
static void cue(Page *p,int fresh,int fast){
 nx_blink(eyesOn);
 U t0=SDL_GetTicks();prepareCast(p,fresh);bindFaces(p);actorMs=SDL_GetTicks()-t0;
 t0=SDL_GetTicks();storyMusic(p->bus);musicMs=SDL_GetTicks()-t0;t0=SDL_GetTicks();
 loadLip((fast||speaker<0)?"":p->voice);
 if(fast)audioStopVoice();
 else if(*p->voice||!fresh||!settings.value[CFG_CONTVOICE]||!audioReady||!Mix_Playing(0))
  prepareVoice(p->voice,speaker>=0&&storyRig[speaker]);
 if(!fast&&*p->voice)pcmEnvelope();
 U now=SDL_GetTicks();voiceMs=now-t0;beginActing(p,now,fresh);
 for(int i=0;i<5;i++)trackExpression(i,now);
}
static void prepareActors(Page *p){prepareCast(p,0);}
static void prepareCast(Page *p,int fresh){
 if(fresh){
  extern void nx_return_pose(int,const char*,const char [][64]);
  for(int i=0;i<5;i++)if(p->motion[i][0]&&pendingTrack[i].count<=1){
   char fields[8][64]={{0}};
   parseMotionFields(p->motion[i],fields);
   if(storyReady(i,fields))nx_return_pose(i,ROOT "story-rigs/",fields);
  }
 }
 nx_drop_pending();nx_clear_stills();live=animated=0;char path[180],cfg[180];
 for(int i=0;i<5;i++){
  char mf[8][64]={{0}};
  int fields=p->motion[i][0]?parseMotionFields(p->motion[i],mf):0;
  const char *model=fields>0?mf[0]:"";
  const char *exp=fields>4?mf[4]:"";
  char first[8][64]={{0}};
  int pair=fresh&&pendingTrack[i].count==2;
  if(pair)parseMotionFields(pendingTrack[i].key[0].motion,first);
  storyRig[i]=*model&&storyReady(i,mf)&&nx_story_profile(i,ROOT "story-rigs/",mf,pair?first:NULL)==1;
  if(storyRig[i]){active[i]=1;resolvePortrait(i,p,mf);}
  else if(*model&&nx_profile(i,ROOT "psz/",mf)==1)active[i]=1;
  else active[i]=*model&&pathFor(path,model,"psb")&&pathFor(cfg,model,"cfg")?
    nx_model(i,path,cfg,exp):nx_model(i,NULL,NULL,NULL);
  if(active[i]<=0&&resolvePortrait(i,p,mf))active[i]=2;
  if(active[i]>0)live++;
  if(active[i]==1)animated++;
 }
}
#include "stage_fx.h"
