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
static int screen,focus,sub,quick=-1,vol[3]={8,8,8},notice;
static int eyesOn=1,lipsOn=1;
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
  text32(U"CAT SYSTEM 2    /    PREVIEW  0.9",148,208,18,0xbce6a2);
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
static int galleryGroup(int who,int page,int slot){
 static const int start[]={0,23,45,67},replay[]={0,6,13,19};
 if(screen==AFTER)return who*3+slot;
 const int *base=screen==CG?start:replay;
 int n=base[who]+page*(screen==CG?9:4)+slot;
 return n<base[who+1]?n:-1;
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
static void panel(Page *pages,int cur){
 for(int y=0;y<720;y++)for(int x=0;x<1280;x++)pixels[y][x]=0xff000000;
 if(screen==CG&&galleryView.data){canvas(&galleryView);return;}
 if(screen==EXTRA){titleScreen();return;}
 if(screen==CONFIG){
  int tab=focus==0?0:1;
  configPart("bg",tab,"sys_config",tab);
  if(!tab)configPart("bgAdd",0,"sys_config_add",0);
  for(int i=0;i<3;i++){
   char key[24];snprintf(key,sizeof key,"tab[%d]",i);
   configPart(key,i==tab,"sys_config",100+i+(i==tab?100:0));
   snprintf(key,sizeof key,"sys[%d]",i);
   configPart(key,0,"sys_config",106+i);
  }
  if(tab){
   const int ypos[]={330,513,422};
   for(int i=0;i<3;i++){
    int y=ypos[i],v=vol[i];
    layer("sys_config_gage",focus==i+1?1:0,52+v*23,y-11);
    if(v==10)layer("sys_config_num01",1,307,y-10);
    layer("sys_config_num01",v%10,320,y-10);
    layer("sys_config_num01",0,333,y-10);
    if(focus==i+1)text32(U">",190,y*15/16+6,16,0x227d17);
   }
  }else basicSettings();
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
  layer("sys_log",0,0,0);layer("sys_log",20,0,0);
  for(int i=0;i<4;i++){
   int n=cur-focus/4*4-i;if(n<0||cur-n>63)break;
   Page *p=pages+n%64;int y=146+i*142;
   if(i==focus%4)for(int a=221;a<1018;a++)for(int b=y-30;b<y+73;b++)blend(a,b,0xffffff,42);
   draw(p->name,230,y,19,0xffffff);
   U line[100]={0};int j=0;
   for(int r=0;r<3&&p->text[j];r++){
    int l=0;while(l<28&&p->text[j]&&p->text[j]!=10)line[l++]=p->text[j++];
    if(p->text[j]==10)j++;
    line[l]=0;draw(line,400,y+r*28,21,0xffffff);
   }
  }
 }else if(screen==MUSIC){
  layer("ex_music",0,0,0);
  for(int i=0;i<5;i++)layer("ex_music",3000+i+100*(i==2),0,0);
  for(int i=0;i<20;i++){
   layer("ex_music",(i==focus?1100:1000)+i,0,0);
   Sprite *v=sprite("ex_music",(i==focus?1100:1000)+i);
   if(entries&&!galleryKey('M',i)&&v&&v->t.data)
    for(int y=0;y<v->t.h*15/16;y++)for(int x=0;x<v->t.w*15/16;x++)
     blend(160+v->xy[0]*15/16+x,v->xy[1]*15/16+y,0xffffff,i==focus?90:175);
  }
 }else{
  const char *key=screen==CG?"ex_cgmode":screen==REPLAY?"ex_replaymode":"ex_aftermode";
  layer(key,0,0,0);
  for(int i=0;i<5;i++)layer(key,3000+i+100*(i==(screen==CG?0:screen==REPLAY?1:3)),0,0);
  if(screen!=AFTER)for(int i=0;i<(screen==CG?3:2);i++)layer(key,2000+i+100*(i==cgPage),0,0);
  for(int i=0;i<3;i++)layer(key,(focus==i?1100:1000)+i,0,0);
  const char *thumb=screen==CG?"ex_cgmode_thumbnail":screen==REPLAY?"ex_replaymode_thumbnail":"ex_aftermode_thumbnail";
  for(int i=0;i<(screen==CG?9:screen==REPLAY?4:3);i++){
   Sprite *pos=sprite(key,5000+i);
   if(!pos||!pos->t.data)continue;
   int x=pos->xy[0],y=pos->xy[1],n=galleryGroup(focus,cgPage,i);
   if(n<0)continue;
   int open=galleryKey(screen==CG?'C':screen==REPLAY?'R':'A',n)!=NULL;
   int frame=screen==CG?1000+focus*100+cgPage*9+i:n+1;
   if(gallerySlot==i)frame+=screen==CG?1000:100;
   layer(thumb,open?frame:0,x,y);
   if(i==gallerySlot&&!open)text32(U">",160+x*15/16+5,y*15/16+24,19,0xab4176);
  }
 }
}

static void options(int write){
 int values[6]={vol[0],vol[1],vol[2],large,eyesOn,lipsOn};
 FILE *f=fopen(ROOT "ui.cfg",write?"wb":"rb");if(!f)return;
 if(write)fwrite(values,sizeof values,1,f);
 else if(fread(values,sizeof(int),6,f)>=4){
  eyesOn=!!values[4];lipsOn=!!values[5];
  for(int i=0;i<3;i++)if((unsigned)values[i]<=10)vol[i]=values[i];
  large=!!values[3];
  SDL_AtomicSet(&gain,vol[0]*128/10);
  if(audioReady){Mix_Volume(0,vol[1]*128/10);Mix_Volume(1,vol[2]*128/10);}
 }
 fclose(f);
}
