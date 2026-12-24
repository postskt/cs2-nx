#ifdef __aarch64__
#include <arm_neon.h>
#endif
// Keep exact matches authoritative. Some scripts pad numeric mask suffixes
// more than the corresponding archive filenames.
static Sprite *wipeSprite(const char *key){
 if(!*key)return NULL;
 Sprite *s=sprite(key,0);
 if(s&&s->t.data)return s;
 const char *suffix=strrchr(key,'_');
 if(!suffix||strlen(key)>=64)return NULL;
 suffix++;
 if(strspn(suffix,"0123456789")!=strlen(suffix))return NULL;
 while(suffix[0]=='0'&&suffix[1]){
  char alt[64];int prefix=(int)(strrchr(key,'_')+1-key);
  memcpy(alt,key,prefix);strcpy(alt+prefix,++suffix);
  s=sprite(alt,0);if(s&&s->t.data)return s;
 }
 return NULL;
}
// Constant opacity, same 8-bit truncation as mixPixel. Stage rows are opaque.
static inline void fadeRow(U *dst,const U *src,int n,int alpha){
 if(alpha<=0){memcpy(dst,src,n*sizeof(U));return;}
 if(alpha>=256)return;
 int x=0;
#ifdef __aarch64__
 uint8x8_t a=vdup_n_u8(alpha),b=vdup_n_u8(256-alpha);
 for(;x+4<=n;x+=4){
  uint8x16_t l=vreinterpretq_u8_u32(vld1q_u32(src+x)),r=vreinterpretq_u8_u32(vld1q_u32(dst+x));
  uint16x8_t lo=vmlal_u8(vmull_u8(vget_low_u8(l),b),vget_low_u8(r),a);
  uint16x8_t hi=vmlal_u8(vmull_u8(vget_high_u8(l),b),vget_high_u8(r),a);
  vst1q_u32(dst+x,vreinterpretq_u32_u8(vcombine_u8(vshrn_n_u16(lo,8),vshrn_n_u16(hi,8))));
 }
#endif
 for(;x<n;x++)dst[x]=mixPixel(src[x],dst[x],alpha);
}
// Capture the stage before dialogue, HUD and shortcuts are composited.
static struct {
 LayerJobs jobs;
 Portrait old[5];
 Placement pos[5];
 int center[5],id[5],out[5],blend,staticScene,ready;
 U start;
} sceneFx;
static unsigned char wipeMap[720][960],lowMask[720][15],highMask[720][15];
static U cleanStage[720][960],underActor[720][960];
static void storeStage(U dst[720][960]){
 for(int y=0;y<720;y++)memcpy(dst[y],pixels[y]+160,960*sizeof(U));
}
static int actorCenter(Placement a,int fallback){
 return a.placed?640+a.x*15/16:fallback;
}
static void arcOffset(int *a,int at,int *x,int *y){
 if(!a[0])return;
 double from=a[1]*0.01745329252;
 double angle=from+(a[2]-a[1])*0.01745329252*(at<a[0]?at:a[0])/a[0];
 *x+=lround(a[3]*(cos(angle)-cos(from)));
 *y+=lround(a[4]*(sin(angle)-sin(from)));
}
static int hasOverlay(const Page *p){
 if(tick<sceneFx.jobs.end)return 1;
 for(int i=0;i<6;i++)if(p->overlay[i].key[0]&&p->overlay[i].alpha)return 1;
 return 0;
}
static void drawOverlays(const Page *p){
 for(int i=0;i<6;i++){
  Overlay pose=sampleOverlay(p->overlay+i,sceneFx.jobs.layer+i,tick,sceneFx.jobs.end);
  const Overlay *o=&pose;if(!*o->key||!o->alpha)continue;
  U pixel;Sprite solid,*sp;
  int color=overlayColor(o->key,&pixel);
  if(color){
   memset(&solid,0,sizeof solid);sp=&solid;
   sp->t.data=&pixel;sp->t.w=sp->t.h=1;strcpy(sp->t.key,o->key);
  }else sp=sprite(o->key,-1);
  if(!sp||!sp->t.data)continue;
  int x=(sp->xy[0]+o->x)*15/16,y=(sp->xy[1]+o->y)*15/16;
  Texture *t=&sp->t;int w=t->w*15/16,h=t->h*15/16;
  if(color){w=960;h=720;}
  if(w<1||h<1)continue;
#ifdef __SWITCH__
  if(compositor.recording){
   U first=compositor.count;
   recordLayer(sp->t.key,sp->id,t->data,t->w,t->h,x+160,y,w,h,0);
   endActor(first,o->alpha);
   continue;
  }
#endif
  int left=x<0?-x:0,right=w<960-x?w:960-x;
  if(left>=right)continue;
  int col[960];
  for(int u=left;u<right;u++)col[u-left]=u*t->w/w;
  for(int j=y<0?-y:0;j<h&&y+j<720;j++){
   const U *row=t->data+(j*t->h/h)*t->w;
   U *dst=pixels[y+j]+(160+x+left);
   int u=0;
#ifdef __aarch64__
   // Keep the two rounding stages identical to the scalar compositor.
   uint8x8_t opacity=vdup_n_u8(o->alpha);
   for(;u+8<=right-left;u+=8){
    U src[8];
    for(int k=0;k<8;k++)src[k]=row[col[u+k]];
    uint8x8x4_t fg=vld4_u8((const uint8_t*)src);
    uint8x8x4_t bg=vld4_u8((const uint8_t*)(dst+u));
    uint8x8_t a=fg.val[3];
    for(int k=0;k<3;k++){
     uint8x8_t old=bg.val[k];
     uint16x8_t sum=vmlal_u8(vmull_u8(old,vmvn_u8(a)),fg.val[k],a);
     uint8x8_t mix=vshrn_n_u16(vaddq_u16(vaddq_u16(sum,vdupq_n_u16(1)),vshrq_n_u16(sum,8)),8);
     if(o->alpha<255){
      uint16x8_t base=vmlsl_u8(vshll_n_u8(old,8),old,opacity);
      mix=vshrn_n_u16(vmlal_u8(base,mix,opacity),8);
     }
     bg.val[k]=mix;
    }
    if(o->alpha==255)bg.val[3]=vorr_u8(bg.val[3],vceq_u8(a,vdup_n_u8(255)));
    vst4_u8((uint8_t*)(dst+u),bg);
   }
#endif
   for(;u<right-left;u++){
    U c=row[col[u]],a=c>>24;
    if(!a)continue;
    if(a==255&&o->alpha==255){dst[u]=c;continue;}
    U base=dst[u],out=base&0xff000000;
    for(int shift=0;shift<24;shift+=8){
     U old=(base>>shift)&255;
     U mixed=(old*(255-a)+((c>>shift)&255)*a)/255;
     if(o->alpha<255)mixed=(old*(256-o->alpha)+mixed*o->alpha)>>8;
     out|=mixed<<shift;
    }
    dst[u]=out;
   }
  }
 }
}
static void stage(Page *p);
static void rememberFor(Page *old,Page *next){
 memset(&sceneFx,0,sizeof sceneFx);
 int j=0;
 for(int i=0;i<5;i++)if(active[i]>0){
  sceneFx.center[i]=actorCenter(old->place[i],160+960*(++j)/(live+1));
  if(active[i]==2||storyRig[i])sceneFx.old[i]=actors[i];
  sceneFx.pos[i]=old->place[i];sceneFx.id[i]=old->expr[i];
 }
 // Mirror planStage: a manual track on the same background never
 // reads cleanStage. Identical static casts cannot start a blend either.
 if(next&&!strcmp(next->bg,old->bg)){
  for(int i=0;i<5;i++)if(next->fx.track[i].move||next->fx.track[i].fade)return;
  if(!portraitChanged(old,next)&&!memcmp(old->overlay,next->overlay,sizeof old->overlay))return;
 }
 tick=duration;stage(old);storeStage(cleanStage);
}
#ifndef __SWITCH__
static void rememberStage(Page *old){rememberFor(old,NULL);}
#endif
static void planStage(Page *old,Page *p){
 compositor.revision++;
 sceneFx.jobs=queuedFx;duration=queuedFx.end;tick=0;
 int changed=strcmp(old->bg,p->bg)!=0,manual=0;
#ifdef __SWITCH__
 unsigned bridgeMask=0;
#endif
 for(int i=0;i<5;i++){
  StageTrack *f=p->fx.track+i;

#ifdef __SWITCH__
  if(!changed&&storyRig[i]&&*old->motion[i]&&!f->move&&!f->fade&&(sequence[i].count||strcmp(old->motion[i],p->motion[i])))bridgeMask|=1u<<i;
#endif
  if(f->fade>duration)duration=f->fade;
  if(f->move>duration)duration=f->move;
  if(p->arc[i][0]+sequence[i].arcAt>duration)duration=p->arc[i][0]+sequence[i].arcAt;
  if(f->fade||f->move)manual=1;
  if(f->fade&&!active[i]&&sceneFx.old[i].layer[0][0])sceneFx.out[i]=1;
  if((!!active[i]!=!!sceneFx.center[i])||((active[i]==2||storyRig[i])&&strcmp(sceneFx.old[i].layer[0],actors[i].layer[0])))changed=1;
 }
 if(memcmp(old->overlay,p->overlay,sizeof p->overlay))changed=1;
 if(queuedFx.end)manual=1;
 if(changed&&(!manual||strcmp(old->bg,p->bg))){
  sceneFx.blend=p->fx.time?p->fx.time:18;
  if(sceneFx.blend>duration)duration=sceneFx.blend;
 }
 // In a multi-actor crossfade the prior image already supplies the
 // outgoing eyes. At tick zero the incoming image has zero coverage.
 // Prime its real expression instead of caching an invisible half-blink.
#ifdef __SWITCH__
 if(!sceneFx.blend||live<=1)for(int i=0;i<5;i++){
  if(bridgeMask&(1u<<i)){
   extern void nx_page_bridge(int,const char [][64]);
   char fields[8][64];parseMotionFields(old->motion[i],fields);
   // beginActing already selected key zero. The VM holds the final
   // expression, which may be identical to the previous page.
   nx_page_bridge(i,fields);
  }
 }
#endif
 sceneFx.staticScene=sceneFx.blend&&!live&&!manual;
 sceneFx.start=0;
}
static U scaled[720][1280],bgSerial;
extern void nx_background(U);
static void drawStageLayers(Page *p){
 U stamp=SDL_GetTicks();

 static int valid;
 memset(bounds,0,sizeof bounds);
 if(partialStage){
  for(int y=clip.t;y<clip.b;y++)memcpy(pixels[y]+clip.l,scaled[y]+clip.l,(clip.r-clip.l)*sizeof(U));
 }else if(valid&&!strcmp(backdrop.key,p->bg)){
  if(!compositor.recording||!compositor.allowDirect)memcpy(pixels,scaled,sizeof scaled);
 }
 else{
  texture(&backdrop,p->bg);canvas(&backdrop);
  if(!strcmp(p->bg,"bg_white"))memset(pixels,255,sizeof pixels);
  if(!strcmp(p->bg,"bg_black"))memset(pixels,0,sizeof pixels);
  memcpy(scaled,pixels,sizeof scaled);valid=1;nx_background(++bgSerial);
 }
 if(compositor.recording&&(!compositor.hasBG||strcmp(compositor.background,p->bg))){
  syncLayers();
  for(int y=0;y<720;y++){
   memcpy(compositor.data+SceneBG+y*960,scaled[y]+160,3840);
   memcpy(compositor.data+SceneCuts+y*320,scaled[y],640);
   memcpy(compositor.data+SceneCuts+y*320+160,scaled[y]+1120,640);
  }
  strcpy(compositor.background,p->bg);compositor.hasBG=1;
 }
 backgroundMs=SDL_GetTicks()-stamp;stamp=SDL_GetTicks();
 int j=0;memset(drawMask,0,sizeof drawMask);
#ifdef __SWITCH__
 extern int nx_cast_begin(unsigned,const float*,U*,int);
 extern void nx_cast_save(unsigned,U*);
 unsigned castMask=0;int faceRows=1;
 if(live>1&&live==animated&&!partialStage&&!compositor.recording){
  float lip[5]={0};
  for(int i=0;i<5;i++){
   // Once motion settles, the symbol has the same lifetime and transform
   // as its actor. Store it with that actor, preserving occlusion order.
   if(sceneFx.out[i]){castMask=0;break;}
   if(!active[i])continue;
   if(!storyRig[i]||p->place[i].dim||tick<p->fx.track[i].move||tick<p->fx.track[i].fade||
      (p->arc[i][0]&&tick<sequence[i].arcAt+p->arc[i][0])){castMask=0;break;}
   char sym[96];if(symbolKey(p,i,sym))faceRows=0;
   castMask|=1u<<i;
   lip[i]=(!lipsOn||speaker!=i||!samples)?-1.f:talk[i]*.5f;
  }
  if(hasOverlay(p))castMask=0;
  if(castMask){
   int hit=nx_cast_begin(castMask,lip,&pixels[0][0],faceRows);
   if(hit==2){actorDrawMs=SDL_GetTicks()-stamp;return;}
   if(!hit)castMask=0;
  }
 }
#endif
 for(int i=0;i<5;i++){
  StageTrack *f=p->fx.track+i;
  int exiting=sceneFx.out[i]&&tick<f->fade;
  if(!active[i]&&!exiting)continue;
  Placement a=exiting?sceneFx.pos[i]:p->place[i];
  int fallback=exiting?sceneFx.center[i]:160+960*(++j)/(live+1);
  int cx=actorCenter(a,fallback),dx=0,dy=a.y;
  if(tick<f->move){
   double u=(double)tick/f->move;
   if(f->curve==1)u=u*u;
   else if(f->curve==2)u=1-(1-u)*(1-u);
   else if(f->curve==3)u=u*u*(3-2*u);
   int x0=actorCenter(f->from,fallback);
   cx=lround(x0+(cx-x0)*u);dy=lround(f->from.y+(dy-f->from.y)*u);
  }
  if(p->arc[i][0]&&f->fade&&f->first==0&&!a.placed){
   int ex=0,ey=0;arcOffset(p->arc[i],p->arc[i][0],&ex,&ey);dx-=ex;dy-=ey;
  }
  arcOffset(p->arc[i],tick>sequence[i].arcAt?tick-sequence[i].arcAt:0,&dx,&dy);
  int alpha=255-a.dim;
  if(tick<f->fade)alpha=f->first+(f->last-f->first)*tick/f->fade;
  if(alpha<=0)continue;
  U first=compositor.count;
  if(!compositor.recording&&alpha<255)storeStage(underActor);
  if(exiting){
   Portrait saved=actors[i];actors[i]=sceneFx.old[i];
   drawPortrait(i,cx,dx,dy,sceneFx.id[i]);actors[i]=saved;
  }else if(active[i]==2)drawMask[i]=drawPortrait(i,cx,dx,dy,p->expr[i]);
  else nx_draw_stage(i,-1.f,storyRig[i]&&(!lipsOn||speaker!=i||!samples)?-1.f:talk[i]*0.5f,&pixels[0][0],cx,dx,dy,live,storyRig[i]&&!partialStage&&!sceneFx.out[0]&&!sceneFx.out[1]&&!sceneFx.out[2]&&!sceneFx.out[3]&&!sceneFx.out[4]);
  if(!exiting&&!drawSymbol(p,i,cx,dx,dy)){
#ifdef __SWITCH__
   castMask=0; // Never cache a frame missing a requested symbol.
#endif
  }
  if(compositor.recording){endActor(first,alpha);continue;}
  if(alpha<255)for(int y=0;y<720;y++)fadeRow(pixels[y]+160,underActor[y],960,alpha);
 }
#ifdef __SWITCH__
 if(castMask)nx_cast_save(castMask,&pixels[0][0]);
#endif
 if(hasOverlay(p))drawOverlays(p);
 actorDrawMs=SDL_GetTicks()-stamp;
}
static void stage(Page *p){
 int blending=tick<sceneFx.blend;
 int use=compositor.enabled&&!animated&&(live||blending||tick<sceneFx.jobs.end);
 for(int i=0;i<5;i++){
  if(sceneFx.out[i]&&tick<p->fx.track[i].fade&&compositor.enabled&&!animated)use=1;

 }
 // At rest the CPU needs a snapshot. Avoid a GPU fence and full readback
 // for flat layers that can be drawn directly from resident sprites.
 if((!blending&&!compositor.allowDirect&&!idlePose&&tick>=duration)||
    (hasOverlay(p)&&!blending&&tick>=sceneFx.jobs.end))use=0;
#ifndef __SWITCH__
 if(hasOverlay(p))use=0;
#endif
 static int masked;
 if(blending){
  if(!tick){
   Sprite *m=wipeSprite(p->fx.mask);
   masked=m&&m->t.data;
   if(masked)for(int y=0;y<720;y++){
    U *row=m->t.data+y*m->t.h/720*m->t.w;
    for(int b=0;b<15;b++){
     int lo=255,hi=0;
     for(int x=b*64;x<b*64+64;x++){
      int v=row[x*m->t.w/960]&255;
      wipeMap[y][x]=v;lo=v<lo?v:lo;hi=v>hi?v:hi;
     }
     lowMask[y][b]=lo;highMask[y][b]=hi;
    }
   }
  }
  if(!tick&&compositor.enabled){
   syncLayers();
   memcpy(compositor.data+ScenePrior,cleanStage,sizeof cleanStage);
   if(masked)memcpy(compositor.data+SceneMask,wipeMap,sizeof wipeMap);
  }
 }
 if(use){
  U resident=compositor.entries;
  beginLayers();drawStageLayers(p);compositor.recording=0;
  if(compositor.full&&resident){
   // Repack once at a safe boundary. Oversize scenes use CPU rendering.
   syncLayers();compositor.entries=0;compositor.cursor=SceneAtlas;compositor.resets++;
   beginLayers();drawStageLayers(p);compositor.recording=0;
  }
  if(compositor.full){syncLayers();compositor.entries=0;compositor.cursor=SceneAtlas;}
  if(!compositor.failed){
   compositeScene(blending?tick*256/sceneFx.blend:256,blending&&masked);
   return;
  }
  compositor.rejected++;
 }
 if(!sceneFx.staticScene||!sceneFx.ready||tick>=sceneFx.blend){
  drawStageLayers(p);
  if(sceneFx.staticScene&&tick<sceneFx.blend){
   storeStage(underActor);sceneFx.ready=1;
  }
 }
 if(tick<sceneFx.blend){
  int k=tick*256/sceneFx.blend;
  // Compute the mask ramp once per luminance value, not once per pixel.
  int ramp[256];
  for(int v=0;v<256;v++){
   int a=4*(k*320/256-v);ramp[v]=a<0?0:a>256?256:a;
  }
  for(int y=0;y<720;y++){
   unsigned char *row=masked?wipeMap[y]:NULL;
   U *to=sceneFx.staticScene?underActor[y]:pixels[y]+160;
   U *dst=pixels[y]+160,*src=cleanStage[y];
   if(!row&&to==dst){fadeRow(dst,src,960,k);continue;}
   for(int b=0;b<15;b++){
    int start=b*64;
    if(row&&!ramp[lowMask[y][b]]){memcpy(dst+start,src+start,256);continue;}
    if(row&&ramp[highMask[y][b]]==256){
     if(to!=dst)memcpy(dst+start,to+start,256);
     continue;
    }
    for(int x=start;x<start+64;x++)dst[x]=mixPixel(src[x],to[x],row?ramp[row[x]]:k);
   }
  }
 }
}
static int refreshFaces(Page *p,int changed){
 if(hasOverlay(p)||!changed||animated||tick<=duration||strcmp(p->bg,backdrop.key))return 0;
 StageRect area={0};int j=0;
 for(int i=0;i<5;i++)if(active[i]>0){
  Placement a=p->place[i];
  if(a.dim||active[i]!=2||fades[i].previous)return 0;
  int cx=actorCenter(a,160+960*(++j)/(live+1));
  if(!(changed&(1<<i)))continue;
  if(!rig[i]||!*actors[i].layer[2]||!bounds[i].r)return 0;
  StageRect old=bounds[i];expandFace(&area,old.l,old.t,old.r-old.l,old.b-old.t);
  int dx=0,dy=a.y;
  arcOffset(p->arc[i],tick>sequence[i].arcAt?tick-sequence[i].arcAt:0,&dx,&dy);
  for(int k=0;k<2;k++){
   FaceImage im=faceImage(i,cx,dx,dy,posePart(i,faceCode(i),k));
   if(!im.s)return 0;
   expandFace(&area,im.x,im.y,im.w,im.h);
  }
 }
 if(area.l<160||area.r>1120||area.t<0||area.b>512||!area.r)return 0;
 clip=area;partialStage=1;
 drawStageLayers(p);
 partialStage=0;clip=(StageRect){160,0,1120,720};
 return 1;
}
