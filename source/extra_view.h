#pragma once
typedef struct {FSkin skin;int loaded;} ExtraLayout;
static ExtraLayout extraLayout[4];
static const char *extraKeys[]={"ex_music","ex_cgmode","ex_replaymode","ex_aftermode"};
static FSkin *extraSkin(void){
 if(!genericUI||screen<MUSIC||screen>AFTER)return NULL;
 ExtraLayout *v=extraLayout+screen-MUSIC;
 if(!v->loaded){
  char path[180];
  v->loaded=pathFor(path,extraKeys[screen-MUSIC],"fes")&&skinLoad(&v->skin,path)?1:-1;
 }
 return v->loaded>0?&v->skin:NULL;
}
static FSkinRow *extraRow(FSkin *skin,const char *group,int index){
 if(!skin)return NULL;
 if(index<0)return skinFind(skin,group);
 char key[64];snprintf(key,sizeof key,"%s[%d]",group,index);
 return skinFind(skin,key);
}
static Sprite *extraPart(FSkin *skin,const char *group,int i,int state,int fallback){
 FSkinRow *r=extraRow(skin,group,i);
 const char *key=extraKeys[screen-MUSIC];int id=fallback;
 if(r&&*r->file&&(r->mask&(1u<<state))){
  Sprite *sp=sprite(r->file,r->id[state]);
  if(sp&&sp->t.data){key=r->file;id=r->id[state];}
 }
 layer(key,id,0,0);
 return sprite(key,id);
}
static int extraFrame(FSkin *skin,int i,int selected,int group,int fallback){
 if(!skin||(unsigned)i>=20)return fallback;
 const char *q=skin->table[i][selected];
 if(!*q)return fallback;
 // Bind the layout's character, page, first catalog index and capacity.
 static FState vars;
 vars.local[5]=focus;vars.local[12]=cgPage;vars.local[13]=group-i;
 vars.local[14]=screen==CG?9:screen==REPLAY?4:3;
 int ok=1,id=fCalc(&vars,&q,0,&ok);
 return ok&&!*q&&id>0&&id<=65535?id:fallback;
}
static int extraTrack=-1;
static int extraMode(int page){
 static const int modes[]={CG,REPLAY,MUSIC,AFTER};
 return modes[(page+4)%4];
}
static int extraTab(void){
 return screen==CG?0:screen==REPLAY?1:screen==MUSIC?2:3;
}
static void extraSwitch(int delta){
 screen=extraMode(extraTab()+delta);
 focus=cgPage=gallerySlot=0;
}
static void extraVolume(FSkin *skin){
 FSkinRow *r=extraRow(skin,"bgm_vol",-1);
 Sprite *pos=r&&*r->anchor?sprite(r->anchor,r->pos):sprite("ex_music",5500);
 if(pos&&pos->t.data){
  int x=pos->xy[0],y=pos->xy[1],w=pos->t.w;
  const char *atlas=r&&*r->file?r->file:"ex_music_slider";
  Sprite *knob=sprite(atlas,0);
  if(knob&&knob->t.data)layer(atlas,0,x+(w-knob->t.w)*vol[0]/10,y);
 }
 int level=vol[0]*10;
 for(int i=0;i<3;i++){
  r=extraRow(skin,"num",i);
  pos=r&&*r->anchor?sprite(r->anchor,r->pos):sprite("ex_music",5501+i);
  if(pos&&pos->t.data)layer(r&&*r->file?r->file:"ex_music_number",level%10,pos->xy[0],pos->xy[1]);
  level/=10;if(!level)break;
 }
 if((unsigned)extraTrack<20&&(!entries||galleryKey('M',extraTrack)))
  extraPart(skin,"musciTitlePanel",-1,extraTrack,2000+extraTrack);
}
static void extraPanel(void){
 FSkin *skin=extraSkin();
 const char *key=extraKeys[screen-MUSIC];
 int mode=extraTab();
 extraPart(skin,"bg",-1,0,0);
 for(int i=0;i<5;i++)extraPart(skin,"sysButton",i,i==mode,(screen==MUSIC?3007:3000)+i);
 if(screen==MUSIC){
  for(int i=0;i<7;i++)extraPart(skin,"btn",i,0,3000+i);
  extraVolume(skin);
  for(int i=0;i<20;i++){
   Sprite *v=extraPart(skin,"thumbnail",i,i==focus,(i==focus?1100:1000)+i);
   if(entries&&!galleryKey('M',i)&&v&&v->t.data)
    for(int y=0;y<v->t.h*15/16;y++)for(int x=0;x<v->t.w*15/16;x++)
     blend(160+v->xy[0]*15/16+x,v->xy[1]*15/16+y,0xffffff,i==focus?90:175);
  }
  return;
 }
 if(screen!=AFTER)for(int i=0;i<(screen==CG?3:2);i++)
  extraPart(skin,"pageButton",i,i==cgPage,2000+i+100*(i==cgPage));
 for(int i=0;i<3;i++)extraPart(skin,"charButton",i,focus==i,(focus==i?1100:1000)+i);
 const char *thumb=screen==CG?"ex_cgmode_thumbnail":screen==REPLAY?"ex_replaymode_thumbnail":"ex_aftermode_thumbnail";
 for(int i=0;i<(screen==CG?9:screen==REPLAY?4:3);i++){
  int n=galleryGroup(focus,cgPage,i);if(n<0)continue;
  FSkinRow *r=extraRow(skin,"thumbnail",i);
  Sprite *pos=r&&*r->anchor?sprite(r->anchor,r->pos):NULL;
  if(!pos||!pos->t.data)pos=sprite(key,5000+i);
  if(!pos||!pos->t.data)continue;
  int x=pos->xy[0],y=pos->xy[1],selected=gallerySlot==i;
  int open=galleryKey(screen==CG?'C':screen==REPLAY?'R':'A',n)!=NULL;
  int fallback=screen==CG?1000+focus*100+cgPage*9+i:n+1;
  if(selected)fallback+=screen==CG?1000:100;
  int id=open?extraFrame(skin,i,selected,n,fallback):0;
  const char *atlas=r&&*r->file?r->file:thumb;
  Sprite *sp=sprite(atlas,id);
  if(sp&&sp->t.data)layer(atlas,id,x,y);
  else layer(thumb,open?fallback:0,x,y);
  if(selected&&!open)text32(U">",160+x*15/16+5,y*15/16+24,19,0xab4176);
 }
}
