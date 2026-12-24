#pragma once
#include <math.h>
typedef struct {int start,len;float a,b;} FCurve;
typedef struct {
 FCurve alpha,x,y,angle,sx,sy,arc,arcY,wipe;
 int rx,ry,loop;
 char mask[48];
} FPose;
typedef struct {
 FPose pose,prev[8];
 int at[8],count;
} FAnim;
static const FPose *fPose(const FAnim *a,int tick){
 for(int i=0;i<a->count;i++)if(tick<a->at[i])return a->prev+i;
 return &a->pose;
}
static void fPrune(FAnim *a,int tick){
 int n=0;
 while(n<a->count&&a->at[n]<=tick)n++;
 if(!n)return;
 a->count-=n;
 memmove(a->prev,a->prev+n,a->count*sizeof *a->prev);
 memmove(a->at,a->at+n,a->count*sizeof *a->at);
}
static float fTween(float a,float b,int dt,int len){
 if(len<=0||dt>=len)return b;
 return dt<=0?a:a+(b-a)*((float)dt/len);
}
static float fSample(FCurve c,int tick,float fallback){
 return c.start||c.len?fTween(c.a,c.b,tick-c.start,c.len):fallback;
}
static int fParseTrack(FPose *t,const char *line,int now,int *end){
 char op[24],key[48];int n,a,b,c,d;
 if(sscanf(line,"%*s %23s",op)!=1)return 0;
 int count=sscanf(line,"%*s %*s %d %d %d %d %d",&n,&a,&b,&c,&d);
 if(count<1||n<1||n>3600)return 0;
 if(!strcmp(op,"fade")&&count==3&&(unsigned)a<=255&&(unsigned)b<=255)t->alpha=(FCurve){now,n,a,b};
 else if(!strcmp(op,"arc")&&count==5&&fabs((double)c)<=4096&&fabs((double)d)<=4096){
  if(c){t->arc=(FCurve){now,n,a,b};t->rx=c;}
  if(d){t->arcY=(FCurve){now,n,a,b};t->ry=d;}
 }else if(!strcmp(op,"move")&&sscanf(line,"%*s move %*d @%d %d",&a,&b)==2){
  t->x=(FCurve){now,n,-(float)a,0};t->y=(FCurve){now,n,-(float)b,0};
 }else if((!strcmp(op,"mrot")||!strcmp(op,"mcrot"))&&count>=3){
  t->loop=!strcmp(op,"mcrot");
  float from=t->loop?a:count==4?-(float)c:-(float)b;
  t->angle=(FCurve){now,n,from,t->loop?b:0};
 }else if(!strcmp(op,"mscale")&&sscanf(line,"%*s mscale %*d %d%% %d%%",&a,&b)==2&&(unsigned)a<=400&&(unsigned)b<=400){
  t->sx=(FCurve){now,n,fSample(t->sx,now,t->sx.a),a*.01f};t->sy=(FCurve){now,n,fSample(t->sy,now,t->sy.a),b*.01f};
 }else if(!strcmp(op,"wipe")&&sscanf(line,"%*s wipe %*d %47s",key)==1){
  strcpy(t->mask,key);t->wipe=(FCurve){now,n,0,255};
 }else return 0;
 if(now+n>*end)*end=now+n;
 return 1;
}

// Insert a barrier only when an existing channel would be overwritten.
static int fTrack(FAnim *a,const char *line,int now,int *end){
 FPose old=a->pose,next=old;
 int finish=*end;
 if(!fParseTrack(&next,line,now,&finish))return 0;
 #define REPLACED(k) (old.k.len&&next.k.start==now&&old.k.start<now)
 int replace=REPLACED(alpha)||REPLACED(x)||REPLACED(angle)||REPLACED(sx)||REPLACED(arc)||REPLACED(arcY)||REPLACED(wipe);
 #undef REPLACED
 if(replace&&(!a->count||a->at[a->count-1]!=now)){
  if(a->count>=8|| (a->count&&now<a->at[a->count-1]))return 0;
  a->at[a->count]=now;a->prev[a->count++]=old;
 }
 a->pose=next;*end=finish;return 1;
}
