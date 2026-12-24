#pragma once
#include "history.h"
static History history;
static FSkin logSkin;
static int logLoaded,logPlaying=-1;
static char logAtlas[48];
static int logSlide,logChunk,logMore;
static U logStart;
static void logMove(int delta){
 int old=history.top,selected=history.selected;
 historyMove(&history,delta);
 if(selected!=history.selected)logMore=logChunk=0;
 if(old!=history.top){logSlide=history.top-old;logStart=SDL_GetTicks();}
}
static void logOpen(int cur,int high){
 historyOpen(&history,cur,high);
 int extra=high>=63?0:63-high;
 if(extra>logPrior)extra=logPrior;
 history.first+=64-extra;history.count+=extra;
 history.selected=history.count-1;history.top=history.count>4?history.count-4:0;
 logPlaying=-1;logSlide=logChunk=logMore=0;
 const char *key=*strings[910]?strings[910]:"sys_log";
 char clean[48]={0};
 if(!skinKey(clean,key,strlen(key)))strcpy(clean,"sys_log");
 if(!logLoaded||strcmp(clean,logAtlas)){
  strcpy(logAtlas,clean);
  char saved[96];memcpy(saved,strings[910],96);strcpy(strings[910],clean);
  memset(&logSkin,0,sizeof logSkin);
  logLoaded=skinLoad(&logSkin,ROOT "log.fes")?1:-1;
  memcpy(strings[910],saved,96);
 }
}
static Sprite *logAsset(const char *name,int frame,int pos,const char **file,int *id){
 FSkinRow *r=logLoaded>0?skinFind(&logSkin,name):NULL;
 *file=*logAtlas?logAtlas:"sys_log";*id=frame;
 if(r&&pos&&*r->anchor){*file=r->anchor;*id=r->pos;}
 else if(r&&!pos&&*r->file&&(r->mask&1)){*file=r->file;*id=r->id[0];}
 Sprite *sp=sprite(*file,*id);
 return sp&&sp->t.data?sp:NULL;
}
static void logLayer(const char *name,int frame){
 const char *file;int id;
 if(logAsset(name,frame,0,&file,&id))layer(file,id,0,0);
}
static int logText(U *text,int x,int y,int width,int rows,int pt,U color,int chunk){
 FT_Set_Pixel_Sizes(face,0,pt);
 int n=0;
 for(int i=0;i<rows*(chunk+1)&&text[n];i++){
  U line[128]={0};int len=0,w=0;
  while(text[n]&&len<127&&text[n]!=10){
   CachedGlyph *g=lookupGlyph(text[n],pt);
   int adv=g?g->advance:pt;
   if(len&&w+adv>width)break;
   line[len++]=text[n++];w+=adv;
  }
  if(text[n]==10)n++;
  if(i<chunk*rows)continue;
  int baseline=y+(i%rows)*(pt+5);
  draw(line,x+1,baseline+1,pt,0x271405);
  draw(line,x,baseline+1,pt,0x271405);
  draw(line,x,baseline,pt,color);
  draw(line,x,baseline,pt,color);
 }
 return text[n]!=0;
}
static int logSize(FTextStyle *style,int preferred,int fallback){
 if(!style->n)return fallback;
 int i=preferred<style->n?preferred:style->n-1;
 return (style->size[i]*15+8)/16;
}
static void logDraw(Page *pages,int cur){
 if(!history.count)logOpen(cur,cur);
 logLayer("bg",0);logLayer("frame",10);logLayer("scrl_base",20);
 logLayer("btn[1]",501);logLayer("btn[2]",502);
 const char *file;int id;
 Sprite *track=logAsset("scrl",21,1,&file,&id);
 int x=track?track->xy[0]:925,y=track?track->xy[1]:162,h=track?track->t.h:503;
 int size=history.count<=4?h:h*4/history.count;
 if(size<52)size=52;
 U age=SDL_GetTicks()-logStart;
 if(age>=170)logSlide=0;
 float u=logSlide?age/170.f:1.f;
 float top=history.top-logSlide*(1-u)*(1-u);
 int off=history.count<=4?0:(int)((h-size)*top/(history.count-4));
 FSkinRow *bar=skinFind(&logSkin,"scrl");
 const char *atlas=bar&&*bar->file?bar->file:"sys_log_scroll";
 Sprite *body=sprite(atlas,0);
 if(body&&body->t.data&&size>42){
  paint(&body->t,160+(x+body->xy[0])*15/16,(y+off+20)*15/16,body->t.w*15/16,(size-40)*15/16,0,0,body->t.w,body->t.h);
  layer(atlas,1,x,y+off);layer(atlas,2,x,y+off+size-503);
  layer(atlas,3,x,y+off+size/2-318);
 }
 logClip=1;
 for(int row=(int)top;row<top+4;row++){
  int i=row-(int)top;if(i>3)i=3;
  int shift=lroundf((row-top-i)*152);
  int index=historyIndex(&history,row);
  if(index<0)break;
  Page *p=pages+index;
  char key[24];snprintf(key,sizeof key,"name[%d]",i);
  Sprite *name=logAsset(key,1100+i,1,&file,&id);
  int nx=name?name->xy[0]:66,ny=name?name->xy[1]:124+i*152;
  ny+=shift;
  int nw=name?name->t.w:180;
  FSkinRow *r=skinFind(&logSkin,"log");
  int base=r&&*r->anchor?r->pos:1000;
  Sprite *box=sprite(r&&*r->anchor?r->anchor:logAtlas,base+i);
  int tx=box&&box->t.data?box->xy[0]:246,ty=box&&box->t.data?box->xy[1]:124+152*i;
  ty+=shift;
  int width=box&&box->t.data?box->t.w:670;
  if(row==history.selected){
   snprintf(key,sizeof key,"line[%d]",i);
   // The opaque line frames are hit regions, not visible artwork.
   Sprite *hit=logAsset(key,1200+i,0,&file,&id);
   int l=hit?hit->xy[0]:nx,t=hit?hit->xy[1]+shift:ty;
   int w=hit?hit->t.w:nw+width,h=hit?hit->t.h:110;
   for(int v=t*15/16;v<(t+h)*15/16;v++)
    for(int u=l*15/16;u<(l+w)*15/16;u++)blend(160+u,v,0x602814,44);
   text32(U">",160+(nx-20)*15/16,ny*15/16+23,20,0xffffff);
  }
  FTextStyle *style=&logSkin.text,*speakerStyle=&logSkin.speaker;
  int state=(*p->voice?3:0)+(row==logPlaying?2:row==history.selected?1:0);
  U color=(style->mask&(1u<<state))?style->color[state]:state<3?0xffffff:state==3?0xfff47b:0x7171ff;
  U nameColor=speakerStyle->mask&1?speakerStyle->color[0]:0xffffff;
  int np=logSize(speakerStyle,0,20),pt=logSize(style,large?3:2,20);
  int rows=(box&&box->t.data?box->t.h:110)*15/16;
  rows=(rows+4)/(pt+5);if(rows<1)rows=1;if(rows>4)rows=4;
  logText(p->name,160+nx*15/16,ny*15/16+np+2,nw*15/16-6,1,np,nameColor,0);
  int more=logText(p->text,160+tx*15/16,ty*15/16+pt+2,width*15/16-12,rows,pt,color,row==history.selected?logChunk:0);
  if(row==history.selected){
   logMore=more;
   if(more||logChunk)text32(logChunk?(more?U"Y <   > X":U"Y <"):U"> X",160+nx*15/16,ny*15/16+83,16,0xffffff);
  }
  if(row==logPlaying)text32(U"PLAY",160+nx*15/16,ny*15/16+52,15,0xffffff);
 }
 logClip=0;
}
