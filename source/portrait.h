typedef struct {char name[56],body[40];int depth;char face[40],cheek[40];} Parts;
static Parts parts[256];
static int partCount;
typedef struct {char prefix[56],from,to;} Alias;
static Alias aliases[128];
static int aliasCount;
static void indexPortraits(void){
 FILE *f=fopen(ROOT "portraits.txt","r");if(!f)return;
 while(partCount<256){
  Parts *p=parts+partCount;
  if(fscanf(f,"%55s %39s %d %39s %39s",p->name,p->body,&p->depth,p->face,p->cheek)!=5)break;
  if(p->depth>=1&&p->depth<=6)partCount++;
 }
 fclose(f);
 f=fopen(ROOT "portrait-aliases.txt","r");if(!f)return;
 while(aliasCount<128){
  Alias *a=&aliases[aliasCount];
  if(fscanf(f,"%55s %c %c",a->prefix,&a->from,&a->to)!=3)break;
  aliasCount++;
 }
 fclose(f);
}
typedef struct {char layer[3][100];int substitute;} Portrait;
static Portrait actors[5];
static int resolveParts(Portrait *a,int i,Page *page,char mf[8][64]){
 memset(a,0,sizeof *a);
 for(int n=0;n<partCount;n++){
  Parts *p=parts+n;if(strcasecmp(mf[0],p->name))continue;
  char body=tolower((unsigned char)mf[1][0]),face=tolower((unsigned char)mf[4][0]),cheek=mf[3][0];
  if(!body||!strchr(p->body,body)){
   for(int j=0;j<aliasCount;j++){
    Alias *v=aliases+j;
    if(body==v->from&&!strncasecmp(p->name,v->prefix,strlen(v->prefix))&&strchr(p->body,v->to)){
     body=v->to;a->substitute=1;break;
    }
   }
   if(!a->substitute)return 0;
  }
  snprintf(a->layer[0],100,"%.55s_%c",p->name,body);
  if(cheek&&cheek!='0'&&strchr(p->cheek,cheek))snprintf(a->layer[1],100,"%.55s_%.*s%c",p->name,p->depth-1,"000000",cheek);
  if(!face||!strchr(p->face,face)){face='a';a->substitute=1;}
  snprintf(a->layer[2],100,"%.55s_%.*s%c",p->name,p->depth,"000000",face);
  return 1;
 }
 if(page->fg[i][0]&&!mf[0][0]){
  snprintf(a->layer[0],100,"%s",page->fg[i]);return 1;
 }
 return 0;
}
static int resolvePortrait(int i,Page *page,char mf[8][64]){
 return resolveParts(actors+i,i,page,mf);
}
typedef struct {int l,t,r,b;} StageRect;
static StageRect clip={160,0,1120,720},bounds[5];
static void expandFace(StageRect *r,int x,int y,int w,int h){
 if(w<=0||h<=0)return;
 if(!r->r){*r=(StageRect){x,y,x+w,y+h};return;}
 if(x<r->l)r->l=x;
 if(y<r->t)r->t=y;
 if(x+w>r->r)r->r=x+w;
 if(y+h>r->b)r->b=y+h;
}
static int partialStage;

#include "face.h"
#ifdef __SWITCH__
#include "idle.h"
#endif
static int drawPortrait(int i,int cx,int dx,int dy,int id){
 Portrait *a=actors+i;int mask=0;
 for(int k=0;k<3;k++){
  if(!*a->layer[k])continue;
  if(k==2&&rig[i]&&(fades[i].previous||eye[i]||talk[i]||(lipsOn&&i==speaker&&samples))){
   facePart(i,cx,dx,dy,0);facePart(i,cx,dx,dy,1);
   mask|=4;continue;
  }
  Sprite *s=sprite(a->layer[k],k==0&&!*a->layer[2]?id:-1);
  if(!s||!s->t.data)continue;
  int x=cx+(s->xy[0]-s->xy[2]/2+dx)*15/16,y=(s->xy[1]+dy)*15/16;
  if(s->xy[3]>2600)y-=(s->xy[3]-2600)/4;
  int w=s->t.w*15/16,h=s->t.h*15/16;
  if(h<1||w<1)continue;
  if(k==2)expandFace(bounds+i,x,y,w,h);
#ifdef __SWITCH__
  if(compositor.recording){
   recordLayer(s->t.key,s->id,s->t.data,s->t.w,s->t.h,x,y,w,h,k==0?bodyMotion(i,s,cx,dx,dy):0);
   mask|=1<<k;continue;
  }
#endif
  // Clip once and reuse horizontal samples across every row of a fallback sprite.
  int x0=x<clip.l?clip.l-x:0,x1=w<clip.r-x?w:clip.r-x;
  if(x1<=x0)continue;
  int columns[1280];
  for(int u=x0;u<x1;u++)columns[u-x0]=u*s->t.w/w;
  for(int v=y<clip.t?clip.t-y:0;v<h&&y+v<clip.b;v++){
   U *row=s->t.data+(v*s->t.h/h)*s->t.w;
   U *dst=pixels[y+v]+(x+x0);
   for(int u=0;u<x1-x0;u++){
    U c=row[columns[u]];
    if(c>>24==255)dst[u]=c;
    else if(c>>24)blend(x+x0+u,y+v,c,c>>24);
   }
  }
  mask|=1<<k;
 }
 return mask;
}

// CatSystem2 stores manga symbols as separate cropped HG3 canvases.
static int symbolKey(const Page *p,int i,char out[96]){
 const char *name=p->fg[i];
 size_t n=strlen(name);
 if(!*p->motion[i]||p->expr[i]<=0||n<6||strcasecmp(name+n-6,"maikon"))return 0;
 int len=snprintf(out,96,"%s_%d",name,p->expr[i]);
 return len>0&&len<96;
}
static int drawSymbol(const Page *p,int i,int cx,int dx,int dy){
 char key[96];if(!symbolKey(p,i,key))return 1;
 Sprite *s=sprite(key,-1);if(!s||!s->t.data)return 0;
 Texture *t=&s->t;
 int x=cx+(s->xy[0]-s->xy[2]/2+dx)*15/16,y=(s->xy[1]+dy)*15/16;
 if(s->xy[3]>2600)y-=(s->xy[3]-2600)/4;
 int w=t->w*15/16,h=t->h*15/16;
 if(w<=0||h<=0)return 0;
 if(compositor.recording)recordLayer(t->key,s->id,t->data,t->w,t->h,x,y,w,h,0);
 else paint(t,x,y,w,h,0,0,t->w,t->h);
 return 1;
}
