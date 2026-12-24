extern U *hg3_region(const char*,int,int*,int*,int*);
typedef struct {Texture t;int id,xy[4];U age;} Sprite;
static Sprite sprites[96];
static U serial,used;
#ifdef __SWITCH__
#include "warm.h"
#endif
static Sprite *sprite(const char *key,int id){
 Sprite *s=sprites;
 for(int i=0;i<96;i++){
  Sprite *v=sprites+i;
  if(v->age&&v->id==id&&!strcmp(key,v->t.key)){v->age=++serial;return v;}
  if(v->age<s->age)s=v;
 }
 char path[180];if(!pathFor(path,key,"hg3"))return NULL;
 used-=s->t.w*s->t.h*4;free(s->t.data);memset(s,0,sizeof *s);
#ifdef __SWITCH__
 if(!takeWarm(s,key,id))
#endif
 s->t.data=hg3_region(path,id,&s->t.w,&s->t.h,s->xy);
 strcpy(s->t.key,key);s->id=id;s->age=++serial;used+=s->t.w*s->t.h*4;
 while(used>32*1024*1024){
  Sprite *old=NULL;
  for(int i=0;i<96;i++)if(sprites[i].t.data&&(!old||sprites[i].age<old->age))old=sprites+i;
  if(!old||old==s)break;
  used-=old->t.w*old->t.h*4;free(old->t.data);memset(old,0,sizeof *old);
 }
 return s;
}
static void layer(const char *key,int id,int dx,int dy){
 Sprite *s=sprite(key,id);if(!s||!s->t.data)return;
 Texture *t=&s->t;int x=dx+s->xy[0],y=dy+s->xy[1];
 paint(t,160+x*15/16,y*15/16,(x+t->w)*15/16-x*15/16,(y+t->h)*15/16-y*15/16,0,0,t->w,t->h);
}

static U titleBase[720][1280];
static int played;
static void uiSound(int n){
 static const char *keys[]={"se_2s_e066","se245","se114"};
 if(!audioReady)return;
 if(!sounds[n])sounds[n]=decodeSound(keys[n]);
 if(sounds[n])Mix_VolumeChunk(sounds[n],n?96:24);
 if(sounds[n]&&Mix_PlayChannel(1,sounds[n],0)==1)played|=1<<n;
}
enum {PLAY,CONFIG,SAVE,LOAD,LOG,EXTRA,MUSIC,CG,REPLAY,AFTER,GRAPH};
static int hidden;
static int screen,focus,sub,quick=-1,notice;
#define eyesOn (settings.value[CFG_BLINK])
#define lipsOn (settings.value[CFG_LIP])
#include "fes_vm.h"
#include "fes_draw.h"
#include "fes_skin.h"
static FSkin configSkin,basicSkin;
static int configLoaded,basicLoaded;
static FSkinRow *skinSprite(FSkin *skin,int *loaded,const char *path,const char *name,int id){
 if(!genericUI)return NULL;
 if(!*loaded)*loaded=skinLoad(skin,path)?1:-1;
 FSkinRow *r=*loaded>0?skinFind(skin,name):NULL;
 if(!r||!*r->file||(unsigned)id>=16||!(r->mask&(1u<<id)))return NULL;
 Sprite *sp=sprite(r->file,r->id[id]);
 return sp&&sp->t.data?r:NULL;
}
static FSkinRow *configRow(const char *name,int id){
 return skinSprite(&configSkin,&configLoaded,ROOT "config.fes",name,id);
}
static void basicPart(const char *name,int state,int id){
 FSkinRow *r=skinSprite(&basicSkin,&basicLoaded,ROOT "config_basic.fes",name,state);
 if(r)layer(r->file,r->id[state],0,0);
 else layer("sys_config_basic",id,0,0);
}
static void configPart(const char *name,int state,const char *fallback,int id){
 FSkinRow *r=configRow(name,state);
 if(r)layer(r->file,r->id[state],0,0);
 else layer(fallback,id,0,0);
}
static FSkin slotSkin;
static int slotLoaded,slotAnchors,slotX[9],slotY[9];
static FSkinRow *slotRow(const char *name,int state){
 return skinSprite(&slotSkin,&slotLoaded,ROOT "saveload.fes",name,state);
}
static void slotPart(const char *key,int state,int fallback){
 FSkinRow *r=slotRow(key,state);
 if(r)layer(r->file,r->id[state],0,0);
 else layer("sl_base",fallback,0,0);
}
static void slotImage(const char *key,const char *fallback,int id,int x,int y){
 FSkinRow *r=genericUI&&slotLoaded>0?skinFind(&slotSkin,key):NULL;
 Sprite *sp=r&&*r->file?sprite(r->file,id):NULL;
 layer(sp&&sp->t.data?r->file:fallback,id,x,y);
}
static void slotLayout(void){
 if(slotAnchors||!genericUI||slotLoaded<=0)return;
 slotAnchors=-1;
 for(int i=0;i<9;i++){
  char key[24];snprintf(key,sizeof key,"data[%d]",i);
  FSkinRow *r=skinFind(&slotSkin,key);
  if(!r||!*r->anchor)return;
  Sprite *s=sprite(r->anchor,r->pos);
  if(!s||!s->t.data||s->xy[0]+s->t.w>1024||s->xy[1]+s->t.h>768)return;
  slotX[i]=s->xy[0];slotY[i]=s->xy[1];
  for(int j=0;j<i;j++)if(slotX[i]==slotX[j]&&slotY[i]==slotY[j])return;
 }
 slotAnchors=9;
}
#include "effects.h"
#include "title_vm.h"
static void titleScreen(void){
 if(menuVM.ready){drawScriptMenu(screen==EXTRA,screen==EXTRA?focus:choice,hot);return;}
 if(genericUI){
  for(int y=0;y<720;y++)for(int x=0;x<1280;x++)pixels[y][x]=0xff28190f+(y/45)*0x010101;
  text32(U"CS2 NX",144,164,56,0xfafafa);
  text32(U"CAT SYSTEM 2    /    PREVIEW  0.13",148,208,18,0xbce6a2);
  const char32_t *items[]={U"Start / Continue",quickExists?U"Quick load":U"Quick load  (empty)",large?U"Text size   Large":U"Text size   Normal",U"Exit"};
  for(int i=0;i<4;i++){
   int y=306+i*65;
   if(choice==i)text32(U">",148,y,28,0xbce6a2);
   text32(items[i],200,y,28,choice==i?0xbce6a2:0xffffff);
  }
  text32(U"A  Advance     B  Back     L  Save     ZL  Load     -  Menu     +  Exit",148,640,20,0xdacac0);
  memcpy(titleBase,pixels,sizeof pixels);return;
 }
 audioPlayBgm("bgm01");
 for(int y=0;y<720;y++)for(int x=0;x<1280;x++)pixels[y][x]=0xff000000;
 layer("titlepe",1,0,0);layer("title",20,0,0);layer("title",30,0,0);
 for(int y=494;y<720;y++)for(int x=160;x<1120;x++)blend(x,y,0xffffff,(y-494)*145/226);
 for(int i=40;i<=59;i++)layer("title",i,0,0);
 layer("titlepe",0,0,0);
 for(int y=0;y<720;y++)memcpy(strip[y],pixels[y]+896,sizeof strip[y]);
 int extra=screen==EXTRA;
 for(int i=0;i<5;i++)layer("title",(extra?110+i:i==4?109:100+i)+(hot&&(extra?focus:choice)==i?100:0),0,0);
 if(extra)layer("title",119,0,0);
 memcpy(titleBase,pixels,sizeof pixels);flakes(0);
}
static void slotPath(char *path,int i){snprintf(path,128,ROOT "slot%02d.bin",i+1);}
#include "slot_ops.h"
static int newestSlot=-2;
static void slotStart(void){
 if(!genericUI||!slotRow("bg",screen==LOAD))return;
 if(newestSlot==-2){
  newestSlot=-1;char best[20]={0};
  for(int i=0;i<90;i++){
   char path[128],name[160],date[20]={0};slotPath(path,i);
   snprintf(name,sizeof name,"%s.ui",path);
   FILE *f=fopen(name,"rb");if(!f)continue;
   int valid=fread(date,1,19,f)==19;fclose(f);
   if(!valid||date[4]!='/'||date[10]!=' '||strcmp(date,best)<=0)continue;
   f=fopen(path,"rb");if(!f)continue;
   U num=0;if(!fseek(f,72,SEEK_SET))fread(&num,4,1,f);fclose(f);
   if(num){strcpy(best,date);newestSlot=i;}
  }
 }
 if(newestSlot>=0)slotPage=newestSlot/9;
}

static Texture galleryView;
static int gallerySlot;
static FSkin *extraSkin(void);
static int groupSize(int who){
 static const int defaults[2][3]={{23,22,22},{6,7,6}};
 if(screen==AFTER)return 3;
 FSkin *s=extraSkin();int limit=screen==CG?27:8;
 if(s&&s->capacity==(screen==CG?9:4)){
  for(int i=0;i<3;i++)if(!s->group[i]||s->group[i]>limit)return defaults[screen==REPLAY][who];
  return s->group[who];
 }
 return defaults[screen==REPLAY][who];
}
static int groupPages(int who){
 int n=screen==CG?9:screen==REPLAY?4:3;
 return (groupSize(who)+n-1)/n;
}
static int galleryGroup(int who,int page,int slot){
 if((unsigned)who>=3||page<0||page>=groupPages(who))return -1;
 int n=page*(screen==CG?9:screen==REPLAY?4:3)+slot;
 if(n>=groupSize(who))return -1;
 for(int i=0;i<who;i++)n+=groupSize(i);
 return n;
}
static void galleryBrowse(int direction){
 int group=galleryGroup(focus,cgPage,gallerySlot),start=-1;
 if(group<0||!entries)return;
 for(int i=0;i<entries;i++)if(!strcmp(galleryView.key,catalog[i].key)){start=i;break;}
 for(int j=1;j<=entries;j++){
  int i=(start+j*direction+entries*2)%entries;
  if(catalog[i].kind=='C'&&catalog[i].slot==group&&seenEntry(i)&&texture(&galleryView,catalog[i].key))return;
 }
}
static struct {int op,src,ask,yes,occupied;} manage;
static void slotReset(void){memset(&manage,0,sizeof manage);}
static void slotOverlay(void){
 if(!manage.ask&&!manage.op)return;
 char msg[96];int dst=slotPage*9+focus;
 const char *verb=manage.op==SLOT_DELETE?"DELETE":manage.op==SLOT_MOVE?(manage.occupied?"SWAP":"MOVE"):"COPY";
 if(!manage.ask){
  snprintf(msg,sizeof msg,"%s  %02d  >  %02d    A: SELECT    B: CANCEL",verb,manage.src+1,dst+1);
  label(msg,427,631);return;
 }
 int type=manage.op==SLOT_DELETE?3:manage.op==SLOT_MOVE?2:6;
 Sprite *sp=sprite("conf",0);
 int art=sp&&sp->t.data&&(manage.op!=SLOT_COPY||manage.occupied);
 if(art){
  int ids[]={100+type,50,51,60,61};
  for(int i=0;i<5;i++){sp=sprite("conf",ids[i]);if(!sp||!sp->t.data)art=0;}
 }
 if(art){
  layer("conf",0,0,0);layer("conf",100+type,0,0);
  layer("conf",manage.yes?60:50,0,0);layer("conf",manage.yes?51:61,0,0);
 }
 if(!manage.op)snprintf(msg,sizeof msg,"OVERWRITE  %02d",dst+1);
 else if(manage.op==SLOT_DELETE)snprintf(msg,sizeof msg,"DELETE  %02d",manage.src+1);
 else snprintf(msg,sizeof msg,"%s  %02d  >  %02d%s",verb,manage.src+1,dst+1,manage.op==SLOT_COPY&&manage.occupied?"  OVERWRITE":"");
 if(!art){
  for(int y=282;y<408;y++)for(int x=386;x<894;x++)blend(x,y,0x71421c,234);
  label(msg,444,332);
  label(manage.yes?"< YES >          NO":"   YES         < NO >",515,380);
 }else label(msg,465,631);
}
#include "log_view.h"
#include "extra_view.h"
// Evaluate the test callback in isolation; only cache the resolved keys.
static char roleClips[3][3][48];
static int roleSample;
static void voiceMenuInit(void){
 roleCount=roleSample=0;
 FVM *parent=malloc(sizeof *parent);if(!parent)return;
 *parent=fes;memset(&fes,0,sizeof fes);
 if(fSource(ROOT "config_sound.fes")&&fLabel("test.PUSH_L")>=0){
  for(int i=0;i<fes.count&&fes.soundCount<48;i++)
   if(sscanf(fes.line[i],"SOUND %47s",fes.soundNames[fes.soundCount])==1)fes.soundCount++;
  for(int i=0;i<3;i++){
   FState *s=&fes.live;memset(s,0,sizeof *s);
   s->n=1;s->current=0;s->childResult=-1;
   snprintf(s->obj[0].name,48,"test[%d]",i);
   int ok=1;
   for(int j=0;j<3;j++){
    fes.steps=0;s->soundEvent=0;s->soundKey[0]=0;
    if(!fRun(s,"test.PUSH_L",0)||s->soundEvent!=1||!s->soundKey[0]){ok=0;break;}
    const char *key=s->soundKey;size_t len=strcspn(key,"_");
    if(!len||!key[len]||len>=sizeof voiceBank[i]||voiceRole(key)>=0){ok=0;break;}
    if(!j){memcpy(voiceBank[i],key,len);voiceBank[i][len]=0;}
    if(strlen(voiceBank[i])!=len||strncasecmp(voiceBank[i],key,len)){ok=0;break;}
    strcpy(roleClips[i][j],key);
   }
   if(!ok)break;
   roleCount++;
  }
 }
 fReset();fes=*parent;free(parent);
}
static int previewRole(int i){
 if((U)i>=(U)roleCount)return 0;
 const char *key=roleClips[i][roleSample];roleSample=(roleSample+1)%3;
 return playSystemClip(key,1);
}
static void rolePanel(void){
 const char *atlas="sys_config_sound";
 for(int i=0;i<roleCount;i++){
  int active=focus==6+i,base=301+i*10;
  for(int j=0;j<2;j++){
   int on=settings.value[(j?CFG_SYS:CFG_PLAY+3)+i];
   layer(atlas,base+j*2+100*on,0,0);
   layer(atlas,base+j*2+1+100*!on,0,0);
  }
  layer(atlas,base+4+100*active,0,0);
  Sprite *rail=sprite(atlas,350+i);
  if(!rail||!rail->t.data)continue;
  int v=settings.value[CFG_ROLE+i],x=rail->xy[0],y=rail->xy[1],w=rail->t.w;
  layer("sys_config_gage",active,x+(w-23)*v/100,y);
  for(int d=0;d<3;d++){
   Sprite *digit=sprite(atlas,1050+i*10+d);
   if(digit&&digit->t.data)layer("sys_config_num01",v%10,digit->xy[0],digit->xy[1]);
   v/=10;if(!v)break;
  }
 }
}
static int ruleStart(void){return 6+roleCount+(roleCount?2:0);}
static void panel(Page *pages,int cur){
 for(int y=0;y<720;y++)for(int x=0;x<1280;x++)pixels[y][x]=0xff000000;
 if(screen==CG&&galleryView.data){canvas(&galleryView);return;}
 if(screen==EXTRA){titleScreen();return;}
 if(screen==CONFIG){
  int tab=focus>0&&focus<ruleStart();
  configPart("bg",tab,"sys_config",tab);
  if(!tab)configPart("bgAdd",0,"sys_config_add",0);
  for(int i=0;i<3;i++){
   char key[24];snprintf(key,sizeof key,"tab[%d]",i);
   configPart(key,i==tab,"sys_config",100+i+(i==tab?100:0));
   snprintf(key,sizeof key,"sys[%d]",i);
   configPart(key,0,"sys_config",106+i);
  }
  if(tab){
   const int ypos[]={239,330,422,513,605};
   for(int i=0;i<5;i++){
    int y=ypos[i],v=settings.value[i],x=52,range=230;
    Sprite *rail=sprite("sys_config_sound",150+i);
    if(rail&&rail->t.data&&rail->t.w>24){
     x=rail->xy[0];y=rail->xy[1]+rail->t.h/2;
     range=rail->t.w-23;
    }
    layer("sys_config_gage",focus==i+1?1:0,x+(v*range+50)/100,y-11);
    if(v==100)layer("sys_config_num01",1,307,y-10);
    if(v>=10)layer("sys_config_num01",v/10%10,320,y-10);
    layer("sys_config_num01",v%10,333,y-10);
    if(focus==i+1)text32(U">",190,y*15/16+6,16,0x227d17);
   }
   rolePanel();
   if(roleCount)for(int i=0;i<2;i++){
    int on=settings.value[otherVoice(i)],id=331+10*i;
    layer("sys_config_sound",id+100*on,0,0);
    layer("sys_config_sound",id+1+100*!on,0,0);
    if(focus==6+roleCount+i)text32(U">",821,482+i*107,16,0x227d17);
   }
  }else{
   basicSettings();
   if(focus>=ruleStart()){
    Sprite *b=sprite("sys_config_basic",100+2*(focus-ruleStart()));
    if(b&&b->t.data)text32(U">",160+(b->xy[0]-13)*15/16,(b->xy[1]+18)*15/16,16,0x227d17);
   }
  }
 }else if(screen==SAVE||screen==LOAD){
  int load=screen==LOAD,base=load?10:0;
  slotPart("bg",load,load);
  slotLayout();
  for(int i=0;i<10;i++){
   char key[24];snprintf(key,sizeof key,"page[%d]",i);
   slotPart(key,2*load+(slotPage==i),100+100*load+i+20*(slotPage==i));
  }
  for(int i=0;i<5;i++)if(i!=3){
   char key[24];snprintf(key,sizeof key,"sysbtn[%d]",i);
   int state=manage.op&&i<3?(manage.op==i+1?3:1):0;
   slotPart(key,10*load+state,150+100*load+i);
  }
  for(int i=0;i<9;i++){
   int x=slotAnchors==9?slotX[i]:38+i%3*317;
   int y=slotAnchors==9?slotY[i]:135+i/3*168,index=slotPage*9+i;
   char path[128];slotPath(path,index);FILE *f=fopen(path,"rb");U num=0;
   if(f){fseek(f,72,SEEK_SET);fread(&num,4,1,f);fclose(f);}
   slotImage("data","sl_panel",base+!!num,x,y);
   if((hot||manage.op)&&focus==i)slotImage("data","sl_panel",base+2,x,y);
   slotImage("data","sl_panel",base+3,x,y);
   int number=index+1;
   if(number>=10)slotImage("font_panelno","sys_saveload_no",100*load+number/10,x+210,y+26);
   slotImage("font_panelno","sys_saveload_no",100*load+number%10,x+(number<10?210:226),y+26);
   if(num){
    if(slotSkin.dateMask==0x3fff)slotImage("data","sl_panel",base+4,x,y);
    showPreview(path,x,y);
    if(index==newestSlot)slotImage("data","sl_panel",39,x,y);
    char key[24];snprintf(key,sizeof key,"clip[%d]",i);
    FSkinRow *r=slotRow(key,load);if(r)layer(r->file,r->id[load],0,0);
   }
  }
  if(manage.op||manage.ask)slotOverlay();
  else if(notice)label(notice==1?"SAVED":notice==4?"DONE":"UNAVAILABLE",530,631);
  else label("X: COPY    Y: MOVE    ZR: DELETE",442,631);
 }else if(screen==LOG){
  logDraw(pages,cur);
 }else if(screen>=MUSIC&&screen<=AFTER)extraPanel();
}

static int ducking;
static void applyMix(void){
 int bg=settings.value[CFG_BGM],duck=settings.value[CFG_DUCK];
 SDL_AtomicSet(&gain,configLevel(ducking&&duck<bg?CFG_DUCK:CFG_BGM));
 if(audioReady){
  Mix_Volume(0,roleGain(lastVoice,0,0));Mix_Volume(1,configLevel(CFG_SE));refreshEffects();Mix_Volume(2,roleGain(systemKey,1,auditioning));
 }
}
static void options(int write){
 if(!write)configDefaults();
 FILE *f=fopen(ROOT "ui.cfg",write?"wb":"rb");
 if(f){
  if(write)configWrite(f,large);else configRead(f,&large);
  fclose(f);
 }
 applyMix();
}

// Run sound callbacks in a private VM. Resolve slider locals from the page
// instead of assuming a particular game's local variable numbers.
static int soundForm(int values[5],int write){
 FVM *parent=malloc(sizeof *parent);if(!parent)return 0;
 *parent=fes;memset(&fes,0,sizeof fes);
 int slots[5]={-1,-1,-1,-1,-1},ok=fSource(ROOT "config_sound.fes");
 for(int i=0;ok&&i<fes.count;i++){
  int index,local;char tail;
  if(sscanf(fes.line[i],"vol[%d] pos \\%d %c",&index,&local,&tail)!=2||(U)index>=5)continue;
  if((U)local>=1024||(slots[index]>=0&&slots[index]!=local))ok=0;
  else slots[index]=local;
 }
 for(int i=0;i<5;i++){
  if(slots[i]<0)ok=0;
  for(int j=0;j<i;j++)if(slots[j]==slots[i])ok=0;
 }
 FState *s=&fes.live;s->current=s->right=s->childResult=-1;
 memcpy(s->global,nums,sizeof nums);
 if(ok)ok=fRun(s,"GETCONF",0)&&!s->exited&&!s->modified;
 if(ok&&write){
  for(int i=0;i<5;i++)s->local[slots[i]]=values[i];
  ok=fRun(s,"SETCONF_VOL",0)&&!s->exited&&s->modified==31;
  if(ok)fApplySettings(s);
 }else if(ok){
  for(int i=0;i<5;i++)values[i]=s->local[slots[i]];
 }
 fReset();fes=*parent;free(parent);return ok;
}

static int configHit(const char *atlas,int frame,int x,int y){
 Sprite *s=sprite(atlas,frame);
 return s&&s->t.data&&x>=s->xy[0]&&y>=s->xy[1]&&x<s->xy[0]+s->t.w&&y<s->xy[1]+s->t.h;
}
static void volumeSet(int slot,int v){
 settings.value[slot]=v<0?0:v>100?100:v;
 if(slot==CFG_DUCK&&v>settings.value[CFG_BGM])settings.value[CFG_BGM]=settings.value[slot];
 if(slot==CFG_BGM&&v<settings.value[CFG_DUCK])settings.value[CFG_DUCK]=settings.value[slot];
 applyMix();
}
static int configDrag=-1;
static int configPoint(int x,int y,int first){
 const char *sound="sys_config_sound",*basic="sys_config_basic";
 if(first){
  configDrag=-1;
  if(focus>=ruleStart())focus=0;
  if(configHit("sys_config",106,x,y))return 2;
  for(int i=0;i<2;i++)if(configHit("sys_config",100+i,x,y)){focus=i;return 1;}
  if(!focus){
   for(int i=0;i<12;i++)if(configHit(basic,100+i,x,y)){
    ruleSet(i/2,!(i&1));return 1;
   }
   if(configHit(basic,810,x,y)){settings.value[CFG_FONT]^=1;selectFont();return 1;}
   for(int i=0;i<6;i++)if(configHit(basic,500+i,x,y)){
    settings.value[CFG_BOLD+i/2]=!(i&1);return 1;
   }
  }
  if(focus){
   for(int i=0;i<roleCount;i++)for(int j=0;j<5;j++){
    if(!configHit(sound,301+10*i+j,x,y))continue;
    focus=6+i;
    if(j==4)previewRole(i);
    else settings.value[(j<2?CFG_PLAY+3:CFG_SYS)+i]=!(j&1);
    applyMix();return 1;
   }
   if(roleCount)for(int i=0;i<2;i++)for(int j=0;j<2;j++){
    if(!configHit(sound,331+10*i+j,x,y))continue;
    focus=6+roleCount+i;settings.value[otherVoice(i)]=!j;applyMix();return 1;
   }
  }else for(int i=0;i<2;i++)for(int j=0;j<2;j++){
   if(configHit(basic,1120-20*i+100*j,x,y)){settings.value[CFG_BLINK+i]=!j;return 1;}
  }
  for(int i=0;i<(focus?5+roleCount:3);i++){
   int id=!focus?700+i:i<5?150+i:350+i-5;
   if(configHit(focus?sound:basic,id,x,y)){
    configDrag=!focus?(i==2?CFG_OPACITY:CFG_MSG+i):i<5?i:CFG_ROLE+i-5;
    if(focus)focus=i+1;
    break;
   }
  }
 }
 int slot=configDrag;if(slot<0)return 0;
 int speed=slot>=CFG_MSG;
 int id=slot==CFG_OPACITY?702:speed?700+slot-CFG_MSG:slot<5?150+slot:350+slot-CFG_ROLE;
 Sprite *s=sprite(speed?basic:sound,id);
 if(!s||!s->t.data||s->t.w<=23)return 0;
 int span=s->t.w-23,at=x-s->xy[0]-11;
 at=at<0?0:at>span?span:at;
 if(slot==CFG_OPACITY)settings.value[slot]=(at*100+span/2)/span;
 else if(speed)settings.value[slot]=10-(at*10+span/2)/span;
 else volumeSet(slot,(at*100+span/2)/span);
 return 1;
}
