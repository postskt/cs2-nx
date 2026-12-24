// Per-pose HG3 canvas coordinates and optional PCM speaker bindings.
typedef struct {
 char model[56],voice[32];int height,seam,slope,pivot;
 char blinkable[40],shut,closed,open;
} FaceRig;
static FaceRig rigs[128],*rig[5];
static int rigCount,eye[5],talk[5],speaker=-1;
static unsigned char mouth[3600];static size_t samples;

typedef struct {char half,shut,rest,open;} ExpressionPose;
static ExpressionPose poses[256];
typedef struct {char body[100],face[100],previous;U start;int mix;} ExpressionFade;
static ExpressionFade fades[5];
static char faceCode(int i){
 const char *s=actors[i].layer[2];return *s?s[strlen(s)-1]:0;
}
static void trackExpression(int i,U now){
 ExpressionFade *f=fades+i;Portrait *a=actors+i;
 if(active[i]!=2||!rig[i]||!*a->layer[2]){memset(f,0,sizeof *f);return;}
 if(!strcmp(f->face,a->layer[2])&&!strcmp(f->body,a->layer[0]))return;
 size_t n=strlen(a->layer[2]);
 int same=!strcmp(f->body,a->layer[0])&&strlen(f->face)==n&&!strncmp(f->face,a->layer[2],n-1);
 f->previous=same?f->face[n-1]:0;f->start=now;f->mix=same?0:256;
 strcpy(f->body,a->layer[0]);strcpy(f->face,a->layer[2]);
}
static void readRigs(void){
 FILE *cfg=fopen(ROOT "face-motion.txt","r");
 if(cfg){
  char group[40];ExpressionPose p;
  while(fscanf(cfg,"%39s %c %c %c %c",group,&p.half,&p.shut,&p.rest,&p.open)==5)
   for(char *k=group;*k;k++)poses[(unsigned char)*k]=p;
  fclose(cfg);
 }
 FILE *f=fopen(ROOT "face-rig.txt","r");if(!f)return;
 while(rigCount<128){
  FaceRig *r=rigs+rigCount;
  if(fscanf(f,"%55s %31s %d %d %d %d %39s %c %c %c",r->model,r->voice,&r->height,&r->seam,&r->slope,&r->pivot,r->blinkable,&r->shut,&r->closed,&r->open)!=10)break;
  if(r->height>0&&r->height<=8192&&r->seam>0&&r->seam<r->height&&r->pivot>=0&&r->pivot<8192&&r->slope>=-100&&r->slope<=100)rigCount++;
 }
 fclose(f);
}
typedef struct {char name[96];U offset,count;} LipTrack;
// Keep the sorted directory resident, not the per-line envelope payload.
static LipTrack *lipIndex;
static long lipCount;
static void initLipIndex(void){
 FILE *f=fopen(ROOT "mouth.idx","rb");
 if(!f)return;
 long bytes=fseek(f,0,SEEK_END)?-1:ftell(f);
 if(bytes>0&&bytes<=4*1024*1024&&bytes%sizeof(LipTrack)==0&&!fseek(f,0,SEEK_SET)){
  LipTrack *items=malloc(bytes);
  if(items&&fread(items,1,bytes,f)==(size_t)bytes){
   lipIndex=items;lipCount=bytes/sizeof(LipTrack);
  }else free(items);
 }
 fclose(f);
}
static int loadLip(const char *key){
 samples=0;if(!*key)return 0;
 FILE *f=lipIndex?NULL:fopen(ROOT "mouth.idx","rb");
 if(lipIndex||f){
  long lo=0,hi=lipCount;
  if(f&&!fseek(f,0,SEEK_END)){long bytes=ftell(f);if(bytes>0)hi=bytes/sizeof(LipTrack);}
  while(lo<hi){
   long mid=(lo+hi)/2;LipTrack rec;
   if(lipIndex)rec=lipIndex[mid];
   else if(fseek(f,mid*sizeof rec,SEEK_SET)||fread(&rec,sizeof rec,1,f)!=1)break;
   int cmp=strncasecmp(key,rec.name,sizeof rec.name);
   if(cmp<0)hi=mid;
   else if(cmp>0)lo=mid+1;
   else{
    FILE *data=fopen(ROOT "mouth.bin","rb");
    if(data){
     if(rec.count<=sizeof mouth&&!fseek(data,rec.offset,SEEK_SET)&&fread(mouth,1,rec.count,data)==rec.count){
      samples=rec.count;
      for(size_t j=0;j<samples;j++)mouth[j]=mouth[j]>=2?255:mouth[j]?128:0;
     }
     fclose(data);
    }
    break;
   }
  }
  if(f)fclose(f);
 }
 if(samples)return 2;
 char path[180];if(pathFor(path,key,"lip")&&(f=fopen(path,"rb"))){
  samples=fread(mouth,1,sizeof mouth,f);fclose(f);
 }
 return samples!=0;
}
static void bindFaces(Page *p){
 speaker=-1;int only=-1,count=0;
 for(int i=0;i<5;i++){
  eye[i]=talk[i]=0;rig[i]=NULL;
  if(active[i]<=0)continue;
  only=i;count++;
  for(int j=0;j<rigCount;j++){
   FaceRig *r=rigs+j;
   if(strncasecmp(p->motion[i],r->model,strlen(r->model)))continue;
   rig[i]=r;
   if(!strncasecmp(p->voice,r->voice,strlen(r->voice)))speaker=i;
   break;
  }
 }
 if(speaker<0&&count==1&&!rig[only]&&active[only]==1)speaker=only;
}
// Mix_QuickLoad_RAW receives signed 16-bit stereo at 44100 Hz.
static void pcmEnvelope(void){
 if(speaker<0||!voiceChunk||!voiceChunk->abuf)return;
 // Preserve authored pauses and partial openings. Within sustained vowels,
 // use 50ms energy windows to soften quieter syllables without adding closures.
 if(samples){
  const Sint16 *pcm=(const Sint16*)voiceChunk->abuf;
  unsigned total=voiceChunk->alen/sizeof(Sint16);
  for(size_t a=0;a<samples;){
   if(mouth[a]<=170){a++;continue;}
   size_t b=a+1;
   while(b<samples&&mouth[b]>170)b++;
   if(b-a>=12){
    uint64_t energy[1200]={0},peak=0;
    for(size_t j=a;j<b;j+=3){
     unsigned end=(j+3<b?j+3:b)*1470;if(end>total)end=total;
     uint64_t sum=0;
     for(unsigned k=j*1470;k<end;k+=8)sum+=(int)pcm[k]*pcm[k];
     unsigned count=(end>j*1470)?(end-j*1470+7)/8:0;
     if(count){energy[(j-a)/3]=sum/count;if(sum/count>peak)peak=sum/count;}
    }
    for(size_t j=a;j<b&&j*1470<total;j++)
     if(energy[(j-a)/3]*8<peak)mouth[j]=128;
   }
   a=b;
  }
  // Continue only beyond the exported track. Retain authored silent intervals.
  if(samples>=sizeof mouth||samples*1470>=total)return;
 }
 const Sint16 *pcm=(const Sint16*)voiceChunk->abuf;
 U total=voiceChunk->alen/sizeof(Sint16);
 for(U i=samples*1470;i<total&&samples<sizeof mouth;i+=1470){
  uint64_t energy=0;U end=i+1470<total?i+1470:total;
  for(U j=i;j<end;j+=2)energy+=(int)pcm[j]*pcm[j];
  U frames=(end-i+1)/2;
  mouth[samples++]=energy>frames*850u*850u?255:energy>frames*190u*190u?128:0;
 }
}
static U lipPosition;
static int updateFaceTrack(U now,int playing,U pos){
 lipPosition=pos;
 int dirty=0;
 for(int i=0;i<5;i++){
  ExpressionFade *f=fades+i;
  if(f->previous){
   U elapsed=now-f->start;
   int a=elapsed>=150?256:(int)(elapsed*256/150);
   int value=a*a*(768-2*a)/65536;
   if(value!=f->mix)dirty|=1<<i;
   f->mix=value;if(a==256)f->previous=0;
  }
  int m=0,b=0;
  if(lipsOn&&i==speaker&&playing&&pos<samples){
   // Preserve short pauses and weak syllables. Ease a direct 0/2 jump
   // over one 60 Hz sample, without carrying a peak into the next phoneme.
   int level=mouth[pos],prev=pos?mouth[pos-1]:0;
   m=level>170?2:level>30?1:0;
   if((m==2&&prev<=30)||(!m&&prev>170))m=1;
  }
  if(eyesOn&&rig[i]&&active[i]==2&&*actors[i].layer[2]){
   char code=faceCode(i);ExpressionPose p=poses[(unsigned char)code];
   U clock=now+i*853u,period=3410u+277u*i;
   U phase=clock%period,delay=((clock/period)*719u)%950u;
   int t=(int)phase-1800-(int)delay;
   if(p.shut?p.shut!='-':strchr(rig[i]->blinkable,code)!=NULL){
    if(t>=0&&t<84)b=1;
    else if(p.half&&p.half!='-'&&t>=-50&&t<144)b=2;
   }
  }
  if(eye[i]!=b||talk[i]!=m)dirty|=1<<i;
  eye[i]=b;talk[i]=m;
 }
 return dirty;
}
static int updateFaces(U now,int playing){
 return updateFaceTrack(now,playing,(U)(((uint64_t)(now-voiceStart)*60)/1000));
}
static int updatePlayingFaces(U now,int playing){
 if(!playing||!voiceTracked)return updateFaces(now,playing);
 // Centre the cursor in the current 2048-frame mixer block.
 int frames=SDL_AtomicGet(&mixedFrames);
 // A registered mixer effect can remain silent on a stalled audio backend.
 // Allow normal buffer latency, then follow the same LPB clock as untracked
 // playback. Resume sample timing immediately when the mixer starts.
 if(frames==0&&now-voiceStart>=250&&!Mix_Paused(0))return updateFaces(now,1);
 return updateFaceTrack(now,frames>0,frames>1024?(frames-1024)/735:0);
}
// Keep each expression's HG-3 crop origin. Interpolate in canvas coordinates.
typedef struct {Sprite *s;int x,y,w,h;} FaceImage;
static FaceImage faceImage(int i,int cx,int dx,int dy,char code){
 char key[100];strcpy(key,actors[i].layer[2]);key[strlen(key)-1]=code;
 Sprite *s=sprite(key,-1);
 if(!s||!s->t.data)s=sprite(actors[i].layer[2],-1);
 if(!s||!s->t.data)return (FaceImage){0};
 int H=s->xy[3];
 return (FaceImage){s,cx+(s->xy[0]-s->xy[2]/2+dx)*15/16,
  (s->xy[1]+dy)*15/16-(H>2600?(H-2600)/4:0),s->t.w*15/16,s->t.h*15/16};
}
static U facePixel(FaceImage a,int x,int y,int half,int cut){
 x-=a.x;y-=a.y;
 if((unsigned)x>=a.w||(unsigned)y>=a.h)return 0;
 if(half)y=a.h-1-(a.h-1-y)*3/2;
 if(y<0||(half&&a.y+y<cut))return 0;
 Texture *t=&a.s->t;
 return t->data[y*t->h/a.h*t->w+x*t->w/a.w];
}
static char posePart(int i,char base,int lower){
 ExpressionPose p=poses[(unsigned char)base];
 if(!lower){
  if(eye[i]==2&&p.half&&p.half!='-')return p.half;
  if(eye[i]==1&&p.shut!='-')return p.shut?p.shut:rig[i]->shut;
 }else if(lipsOn&&i==speaker&&samples){
  if(talk[i])return p.open?p.open:rig[i]->open;
  return p.rest?p.rest:rig[i]->closed;
 }
 return base;
}
static void facePart(int i,int cx,int dx,int dy,int lower){
 ExpressionFade *f=fades+i;FaceRig *r=rig[i];
 char code=posePart(i,faceCode(i),lower);
 FaceImage a=faceImage(i,cx,dx,dy,code);
 if(!a.s||!a.w||!a.h)return;
 FaceImage b=a;
 if(f->previous)b=faceImage(i,cx,dx,dy,posePart(i,f->previous,lower));
 if(!b.s)b=a;
 // Mouth contours cannot be crossfaded without showing two separate lines.
 if(lower&&a.s!=b.s){if(f->mix<128)a=b;else b=a;}
 int x0=a.x<b.x?a.x:b.x,x1=a.x+a.w>b.x+b.w?a.x+a.w:b.x+b.w;
 int y0=a.y<b.y?a.y:b.y,y1=a.y+a.h>b.y+b.h?a.y+a.h:b.y+b.h;
 expandFace(bounds+i,x0,y0,x1-x0,y1-y0);
 if(x0<clip.l)x0=clip.l;
 if(x1>clip.r)x1=clip.r;
 if(y0<clip.t)y0=clip.t;
 if(y1>clip.b)y1=clip.b;
 int H=a.s->xy[3],half=lower&&talk[i]==1;
#ifdef __SWITCH__
 if(compositor.recording){
  // Paired upper-face sprites keep their own crop coordinates. The shader
  // blends coverage once, including pixels present in just one crop.
  if(a.s!=b.s)recordLayer(b.s->t.key,b.s->id,b.s->t.data,b.s->t.w,b.s->t.h,b.x,b.y,b.w,b.h,9);
  recordLayer(a.s->t.key,a.s->id,a.s->t.data,a.s->t.w,a.s->t.h,a.x,a.y,a.w,a.h,a.s!=b.s?10+f->mix:(lower?2+half:1));
  if(compositor.failed)return;
 }
#endif
 for(int x=x0;x<x1;x++){
  int sx=(x-cx)*16/15+a.s->xy[2]/2-dx;
  int seam=r->seam*H/r->height+(sx-r->pivot*H/r->height)*r->slope/100;
  int cut=(seam+dy)*15/16-(H>2600?(H-2600)/4:0);
#ifdef __SWITCH__
  if(compositor.recording){
   packet.cuts[compositor.count-1][x-160]=cut;continue;
  }
#endif
  int lo=lower&&cut>y0?cut:y0,hi=!lower&&cut<y1?cut:y1;
  for(int y=lo;y<hi;y++){
   U c=facePixel(a,x,y,half,cut);
   if(a.s==b.s){if(c>>24)blend(x,y,c,c>>24);continue;}
   U d=facePixel(b,x,y,half,cut);
   int w=(c>>24)*f->mix,v=(d>>24)*(256-f->mix);
   if(!w&&!v)continue;
   unsigned char *dst=(unsigned char*)&pixels[y][x];
   for(int k=0;k<3;k++)
    dst[k]=(dst[k]*(65280-w-v)+((c>>(8*k))&255)*w+((d>>(8*k))&255)*v+32640)/65280;
  }
 }
}
