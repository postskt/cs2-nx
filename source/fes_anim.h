#pragma once
#include <math.h>
typedef struct {int start,len;float a,b;} FCurve;
typedef struct {
 FCurve alpha,x,y,angle,sx,sy,arc,wipe;
 int rx,ry,loop;
 char mask[48];
} FAnim;
static float fTween(float a,float b,int dt,int len){
 if(len<=0||dt>=len)return b;
 return dt<=0?a:a+(b-a)*((float)dt/len);
}
static float fSample(FCurve c,int tick,float fallback){
 return c.start||c.len?fTween(c.a,c.b,tick-c.start,c.len):fallback;
}
static int fTrack(FAnim *t,const char *line,int now,int *end){
 char op[24],key[48];int n,a,b,c,d;
 if(sscanf(line,"%*s %23s",op)!=1)return 0;
 int count=sscanf(line,"%*s %*s %d %d %d %d %d",&n,&a,&b,&c,&d);
 if(count<1||n<1||n>3600)return 0;
 if(!strcmp(op,"fade")&&count==3&&(unsigned)a<=255&&(unsigned)b<=255)t->alpha=(FCurve){now,n,a,b};
 else if(!strcmp(op,"arc")&&count==5&&fabs((double)c)<=4096&&fabs((double)d)<=4096){
  t->arc=(FCurve){now,n,a,b};t->rx=c;t->ry=d;
 }else if(!strcmp(op,"move")&&sscanf(line,"%*s move %*d @%d %d",&a,&b)==2){
  t->x=(FCurve){now,n,-(float)a,0};t->y=(FCurve){now,n,-(float)b,0};
 }else if((!strcmp(op,"mrot")||!strcmp(op,"mcrot"))&&count>=3){
  t->loop=!strcmp(op,"mcrot");
  float from=t->loop?a:count==4?-(float)c:-(float)b;
  t->angle=(FCurve){now,n,from,t->loop?b:0};
 }else if(!strcmp(op,"mscale")&&sscanf(line,"%*s mscale %*d %d%% %d%%",&a,&b)==2&&(unsigned)a<=400&&(unsigned)b<=400){
  t->sx=(FCurve){now,n,t->sx.a,a*.01f};t->sy=(FCurve){now,n,t->sy.a,b*.01f};
 }else if(!strcmp(op,"wipe")&&sscanf(line,"%*s wipe %*d %47s",key)==1){
  strcpy(t->mask,key);t->wipe=(FCurve){now,n,0,255};
 }else return 0;
 if(now+n>*end)*end=now+n;
 return 1;
}
