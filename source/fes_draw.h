#pragma once
static void animatedLayer(const char *file,int id,int x,int y,const FAnim *track,int tick){
 const FPose *t=fPose(track,tick);
 int alpha=lroundf(fSample(t->alpha,tick,255));
 if(alpha<=0)return;
 int angleTime=tick;
 if(t->loop&&t->angle.len&&tick>=t->angle.start)angleTime=t->angle.start+(tick-t->angle.start)%t->angle.len;
 float angle=fSample(t->angle,angleTime,0)*.017453293f;
 float sx=fSample(t->sx,tick,1),sy=fSample(t->sy,tick,1);
 if(sx<.001f||sy<.001f)return;
 float arc=fSample(t->arc,tick,0)*.017453293f;
 x+=lroundf(fSample(t->x,tick,0)+(cosf(arc)-cosf(t->arc.b*.017453293f))*t->rx);
 arc=fSample(t->arcY,tick,0)*.017453293f;
 y+=lroundf(fSample(t->y,tick,0)+(sinf(arc)-sinf(t->arcY.b*.017453293f))*t->ry);
 int wipe=lroundf(fSample(t->wipe,tick,255));
 if(wipe<=0)return;
 if(!angle&&sx==1&&sy==1&&alpha==255&&wipe==255){layer(file,id,x,y);return;}
 Sprite *sp=sprite(file,id);if(!sp||!sp->t.data)return;
 int w=sp->t.w,h=sp->t.h;
 float cx=160+(x+sp->xy[0]+w*.5f)*.9375f,cy=(y+sp->xy[1]+h*.5f)*.9375f;
 float co=cosf(angle),si=sinf(angle);
 float rw=(fabsf(co)*w*sx+fabsf(si)*h*sy)*.46875f;
 float rh=(fabsf(si)*w*sx+fabsf(co)*h*sy)*.46875f;
 Sprite *m=wipe<255?sprite(t->mask,0):NULL;
 // A solid white wipe is a uniform dissolve.
 if(m&&m->t.data&&m->t.data[0]==0xffffffff){
  int n=m->t.w*m->t.h,i=1;
  while(i<n&&m->t.data[i]==0xffffffff)i++;
  if(i==n)m=NULL;
 }
 if(!sp->t.data)return;
 int x0=fmaxf(160,floorf(cx-rw)),x1=fminf(1120,ceilf(cx+rw));
 int y0=fmaxf(0,floorf(cy-rh)),y1=fminf(720,ceilf(cy+rh));
 float ix=1/(.9375f*sx),iy=1/(.9375f*sy);
 for(int j=y0;j<y1;j++)for(int i=x0;i<x1;i++){
  float dx=i+.5f-cx,dy=j+.5f-cy;
  int u=floorf((co*dx+si*dy)*ix+w*.5f),v=floorf((co*dy-si*dx)*iy+h*.5f);
  if((unsigned)u>=w||(unsigned)v>=h)continue;
  U c=sp->t.data[v*w+u];int a=(c>>24)*alpha/255;
  if(wipe<255){
   int level=wipe;
   if(m&&m->t.data){
    int k=m->t.data[(j*m->t.h/720)*m->t.w+(i-160)*m->t.w/960]&255;
    level=(wipe*287/255-k)*8;level=level<0?0:level>255?255:level;
   }
   a=a*level/255;
  }
  if(a)blend(i,j,c,a);
 }
}
