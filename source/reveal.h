// A panel reveal uses one cached backdrop and a pair of masked sprite layers.
static void revealLayer(const char *key,int id,int dx,int dy,int opacity,Texture *mask,int edge,int inverse){
 Sprite *s=sprite(key,id);if(!s||!s->t.data||opacity<=0)return;
 Texture *t=&s->t;int x0=(dx+s->xy[0])*15/16+160,y0=(dy+s->xy[1])*15/16;
 int w=t->w*15/16,h=t->h*15/16;
 for(int j=0;j<h;j++)for(int i=0;i<w;i++){
  int x=x0+i,y=y0+j;if(x<160||x>=1120||(unsigned)y>=720)continue;
  U c=t->data[j*t->h/h*t->w+i*t->w/w];int a=(c>>24)*opacity/255;
  if(!a)continue;
  if(edge>=0){
   int m=mask&&mask->data?(mask->data[y*mask->h/720*mask->w+(x-160)*mask->w/960]&255):128;
   int f=edge*287/255-m;f=f<0?0:f>32?32:f;
   a=a*(inverse?32-f:f)/32;
  }
  blend(x,y,c,a);
 }
}
static void beginReveal(void){
 Reveal *r=&reveal;
 if(!r->enabled||!r->actor[0]||!r->end[9]||formIndex(r->code)<0){r->enabled=0;return;}
 layout.age=-1;memset(pixels,0,sizeof pixels);drawLayout();
 if(!r->button.key[0]){r->enabled=0;return;}
 memcpy(previous,pixels,sizeof previous);fadeFrames=0;
 sprite(r->actor,r->variant);sprite(r->actor,2);sprite(r->actor,3);
 sprite(r->mask,0);sprite(r->button.key,r->button.id);
 if(audioReady)r->clip=decodeSound(r->cue);
 r->start=SDL_GetTicks();r->phase=-1;
}
static void drawReveal(int time){
 Reveal *r=&reveal;int step=0;
 while(step<9&&time>=r->end[step])step++;
 int u=255-(r->end[step]-time)*255/r->length[step];
 if(u>255)u=255;
 if(r->clip){
  if((r->phase<3&&step>=3)||(r->phase<7&&step>=7)){
   Mix_VolumeChunk(r->clip,step>=7?96:128);Mix_PlayChannel(1,r->clip,0);
  }
  if(step==9)Mix_VolumeChunk(r->clip,96*(255-u)/255);
 }
 r->phase=step;
 int white=step==0?0:step==1?192*u/255:step==9?192*(255-u)/255:192;
 for(int y=0;y<720;y++)for(int x=160;x<1120;x++)
  pixels[y][x]=step==0?mixPixel(0,previous[y][x],u):mixPixel(previous[y][x],0xffffff,white);
 if(step==3)revealLayer(r->actor,r->variant,r->x,r->y,u/2,NULL,-1,0);
 if(step==4||step==5){
  Sprite *m=sprite(r->mask,0);Texture *mask=m?&m->t:NULL;
  revealLayer(r->actor,step==4?r->variant:2,r->x,r->y,step==4?128:255,mask,u,1);
  revealLayer(r->actor,step==4?2:3,r->x,r->y,255,mask,u,0);
 }
 if(step==6)revealLayer(r->actor,3,r->x,r->y,255-u,NULL,-1,0);
 if(step>=6){
  float a=(step==8?u:step==9?255:0)*1.57079633f/255;
  int dx=lroundf(r->dx*(1-sinf(a))),dy=lroundf(r->dy*cosf(a));
  revealLayer(r->button.key,r->button.id,dx,dy,step==6?u:255,NULL,-1,0);
 }
}
static void releaseReveal(void){
 if(reveal.clip){Mix_HaltChannel(1);Mix_FreeChunk(reveal.clip);reveal.clip=NULL;}
 reveal.enabled=0;
}
static void finishReveal(void){
 releaseReveal();nums[reveal.slot]=reveal.value;answerForm(reveal.reply);
}
