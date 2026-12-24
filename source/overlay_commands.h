#include <math.h>
// The VM stores settled state in Page. Jobs are transient and copied at presentation.
typedef struct {int start,ticks,x,y,dx,dy,curve,arc[5];} OverlayMove;
typedef struct {int start,ticks,from,to;} LayerFade;
typedef struct {
 Overlay image;
 OverlayMove moves[6];
 int count,pendingBlend;
 LayerFade fade;
} OverlayTrack;
typedef struct {OverlayTrack layer[6];LayerFade snow[2];Snow flakes[2];int cursor,end;} LayerJobs;
static LayerJobs queuedFx;
static void scheduleEnd(int ticks){
 int end=queuedFx.cursor+ticks;
 if(end>queuedFx.end)queuedFx.end=end;
}
static int readFade(LayerFade *f,const char *args){
 int t,a,b;
 if(sscanf(args,"%d %d %d",&t,&a,&b)!=3||t<1||t>1800||(unsigned)a>255||(unsigned)b>255)return 0;
 *f=(LayerFade){queuedFx.cursor,t,a,b};scheduleEnd(t);return 1;
}
static void snowCommand(Page *p,const char *s){
 int id,n=0;char op[24];
 if(sscanf(s,"%d %23s %n",&id,op,&n)!=2||(unsigned)id>=2)return;
 Snow *v=p->snow+id;
 if(!strcmp(op,"stop")){memset(v,0,sizeof *v);return;}
 if(!strcmp(op,"fade")){
  if(v->count&&readFade(queuedFx.snow+id,s+n)){
   queuedFx.flakes[id]=*v;v->alpha=queuedFx.snow[id].to;
  }
  return;
 }
 Snow next={0};
 if(!strcmp(op,"snow")&&sscanf(s+n,"%63s %d %d %d",next.key,&next.count,&next.speed,&next.drift)==4&&
    next.count>0&&next.count<=128&&(unsigned)next.speed<=20000&&next.drift>=-20000&&next.drift<=20000){
  next.alpha=255;*v=next;queuedFx.snow[id].ticks=0;
 }
}
static int overlayColor(const char *key,U *pixel){
 if(*key!='$'||strlen(key)!=9||strspn(key+1,"0123456789abcdefABCDEF")!=8)return 0;
 U v=(U)strtoul(key+1,NULL,16);
 *pixel=(v&0xff00ff00u)|((v&255)<<16)|((v>>16)&255);
 return 1;
}
static void overlayCommand(Page *p,const char *s){
 s=ws(s);
 if(!*s){for(int j=0;j<6;j++)queuedFx.layer[j].pendingBlend=0;memset(p->overlay,0,sizeof p->overlay);return;}
 if(!isdigit((unsigned char)*s))return;
 int id,off=0;char op[64]={0};
 int n=sscanf(s,"%d %63s %n",&id,op,&off);
 if(n<1||(unsigned)id>=6)return;
 Overlay *o=p->overlay+id;OverlayTrack *track=queuedFx.layer+id;
 if(n==1){track->pendingBlend=0;memset(o,0,sizeof *o);return;}
 s+=off;
 if(!strcmp(op,"pos")){
  int x,y;if(sscanf(s,"%d%d",&x,&y)==2&&x>=-8192&&x<=8192&&y>=-8192&&y<=8192){o->x=x;o->y=y;}
  return;
 }
 if(!strcmp(op,"fade")||!strcmp(op,"m2fade")){
  if(*o->key&&readFade(&track->fade,s)){track->image=*o;o->alpha=track->fade.to;}
  return;
 }
 if(!strcmp(op,"stop"))return;
 if(!strcmp(op,"blend")){
  int a;
  if(sscanf(s,"%d",&a)==1&&(unsigned)a<=255){
   if(*o->key)o->alpha=a;
   track->pendingBlend=a+1;
  }
  return;
 }
 int arc=!strcmp(op,"arc");
 if(arc||!strcmp(op,"m2move")||!strcmp(op,"move")||!strncmp(op,"amove",5)){
  if(!*o->key||track->count>=6)return;
  OverlayMove m={.start=queuedFx.cursor,.x=o->x,.y=o->y};
  char x[64],y[64];
  int fields=sscanf(s,"%d %63s %63s",&m.ticks,x,y);
  if(fields<2||m.ticks<1||m.ticks>1800)return;
  if(arc){
   int *v=m.arc;v[0]=m.ticks;
   if(sscanf(s,"%*d%d%d%d%d",v+1,v+2,v+3,v+4)!=4)return;
   for(int i=1;i<=4;i++)if(v[i]<-8192||v[i]>8192)return;
   double a=v[1]*.01745329252,b=v[2]*.01745329252;
   m.dx=(int)lround((cos(b)-cos(a))*v[3]);m.dy=(int)lround((sin(b)-sin(a))*v[4]);
  }else{
   int tx,ty=o->y;
   if(!stageArg(x,o->x,&tx)||(fields>=3&&!stageArg(y,o->y,&ty)))return;
   if(!strncmp(op,"amove",5)){
    m.curve=atoi(op+5);m.dx=tx;m.dy=fields>=3?ty:0;
   }else{m.dx=tx-o->x;m.dy=ty-o->y;}
  }
  if(abs(o->x+m.dx)>8192||abs(o->y+m.dy)>8192)return;
  track->image=*o;track->moves[track->count++]=m;scheduleEnd(m.ticks);
  o->x+=m.dx;o->y+=m.dy;return;
 }
 int blend=track->pendingBlend;U pixel;
 memset(o,0,sizeof *o);memset(track,0,sizeof *track);
 if(strchr(op,',')||(*op=='$'&&!overlayColor(op,&pixel)))return;
 strcpy(o->key,op);o->alpha=blend?blend-1:255;
}
static int layerOpacity(const LayerFade *f,int t){
 if(t<=f->start)return f->from;
 if(t>=f->start+f->ticks)return f->to;
 return f->from+(f->to-f->from)*(t-f->start)/f->ticks;
}
static Overlay sampleOverlay(const Overlay *settled,const OverlayTrack *track,int t,int end){
 if(t>=end||(!track->count&&!track->fade.ticks))return *settled;
 Overlay o=track->image;
 for(int i=0;i<track->count;i++){
  const OverlayMove *m=track->moves+i;
  if(i&&t<m->start)break;
  double u=t<=m->start?0:t>=m->start+m->ticks?1:(double)(t-m->start)/m->ticks;
  if(m->arc[0]){
   double a=m->arc[1]*.01745329252,b=a+(m->arc[2]-m->arc[1])*.01745329252*u;
   o.x=m->x+lround((cos(b)-cos(a))*m->arc[3]);
   o.y=m->y+lround((sin(b)-sin(a))*m->arc[4]);
  }else{
   if(m->curve==3)u=u*u*(3-2*u);
   o.x=m->x+lround(m->dx*u);o.y=m->y+lround(m->dy*u);
  }
 }
 if(track->fade.ticks)o.alpha=layerOpacity(&track->fade,t);
 return o;
}
