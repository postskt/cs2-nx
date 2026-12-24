// The worker owns at most one speculative decode and never touches the VM or sprite LRU.
static struct {
 SDL_Thread *thread;SDL_mutex *lock;SDL_sem *wake;SDL_cond *done;
 char want[128],busy[128];Texture ready;
 char voiceWant[96],voiceBusy[96],voiceKey[96];Mix_Chunk *voice;U voiceHits;
 char musicWant[96],musicBusy[96],musicKey[96];unsigned char *music;U musicSize,musicHits;
 int stop,requests,hits,decoded,joined;U waitMs;
} prefetch;
// Build the exact opaque stage canvas privately. The worker never writes
// framebuffer pixels, UI overlays or the live backdrop.
static void scaleAhead(Texture *t){
 if(!t->data||t->w<=0||t->h<=0||(size_t)t->w*t->h>2097152)return;
 U *out=malloc(1280*720*sizeof(U));if(!out)return;
 double z=fmin(1280./t->w,720./t->h);
 int w=t->w*z,h=t->h*z,l=(1280-w)/2,top=(720-h)/2;
 int mapX[1280];
 for(int x=0;x<w;x++)mapX[x]=x*t->w/w;
 for(int y=0;y<720;y++){
  U *dst=out+y*1280;U fill=0xff28180e + (720-y)/32*0x010101;
  int j=y-top;
  if((unsigned)j>=(unsigned)h){for(int x=0;x<1280;x++)dst[x]=fill;continue;}
  const U *src=t->data+(j*t->h/h)*t->w;
  for(int x=0;x<l;x++)dst[x]=fill;
  for(int x=l+w;x<1280;x++)dst[x]=fill;
  for(int x=0;x<w;x++){
   U c=src[mapX[x]],a=c>>24;
   if(a==255){dst[x+l]=c;continue;}
   U v=0xff000000;
   for(int b=0;b<24;b+=8)v|=((((fill>>b)&255)*(255-a)+((c>>b)&255)*a)/255)<<b;
   dst[x+l]=v;
  }
 }
 free(t->data);t->data=out;t->w=1280;t->h=720;t->prepared=1;
}
static int backgroundWorker(void *unused){
 (void)unused;
 for(;;){
  SDL_SemWait(prefetch.wake);SDL_LockMutex(prefetch.lock);
  if(prefetch.stop){SDL_UnlockMutex(prefetch.lock);return 0;}
  // Background and dialogue share one decoder thread. Each type has
  // one pending request and one owned result. Only the main thread plays it.
  if(!*prefetch.want&&*prefetch.voiceWant){
   char key[96];strcpy(key,prefetch.voiceWant);prefetch.voiceWant[0]=0;
   strcpy(prefetch.voiceBusy,key);SDL_UnlockMutex(prefetch.lock);
   Mix_Chunk *chunk=decodeSound(key);
   SDL_LockMutex(prefetch.lock);prefetch.voiceBusy[0]=0;
   if(chunk&&chunk->alen<=4*1024*1024&&!*prefetch.voiceWant){
    if(prefetch.voice)Mix_FreeChunk(prefetch.voice);
    prefetch.voice=chunk;strcpy(prefetch.voiceKey,key);
   }else if(chunk)Mix_FreeChunk(chunk);
   SDL_CondBroadcast(prefetch.done);SDL_UnlockMutex(prefetch.lock);continue;
  }
  if(!*prefetch.want&&*prefetch.musicWant){
   char key[96],path[180];U size=0;
   strcpy(key,prefetch.musicWant);prefetch.musicWant[0]=0;
   strcpy(prefetch.musicBusy,key);SDL_UnlockMutex(prefetch.lock);
   unsigned char *data=pathFor(path,key,"ogg")?asset_bytes(path,&size):NULL;
   SDL_LockMutex(prefetch.lock);prefetch.musicBusy[0]=0;
   if(data&&size&&size<=12*1024*1024&&!*prefetch.musicWant){
    free(prefetch.music);prefetch.music=data;prefetch.musicSize=size;
    strcpy(prefetch.musicKey,key);
   }else free(data);
   SDL_UnlockMutex(prefetch.lock);continue;
  }
  Texture t={0};strcpy(t.key,prefetch.want);prefetch.want[0]=0;
  strcpy(prefetch.busy,t.key);SDL_UnlockMutex(prefetch.lock);
  char path[180];
  if(pathFor(path,t.key,"hg3"))t.data=hg3(path,&t.w,&t.h);
  scaleAhead(&t);
  SDL_LockMutex(prefetch.lock);prefetch.busy[0]=0;
  if(t.data&&t.w*t.h<=2097152&&!prefetch.want[0]){
   free(prefetch.ready.data);prefetch.ready=t;prefetch.decoded++;
  }else free(t.data);
  SDL_CondBroadcast(prefetch.done);
  SDL_UnlockMutex(prefetch.lock);
 }
}
static void startPrefetch(void){
 prefetch.lock=SDL_CreateMutex();prefetch.wake=SDL_CreateSemaphore(0);prefetch.done=SDL_CreateCond();
 if(prefetch.lock&&prefetch.wake&&prefetch.done)prefetch.thread=SDL_CreateThread(backgroundWorker,"stage-cache",NULL);
}
static void stopPrefetch(void){
 if(prefetch.thread){
  SDL_LockMutex(prefetch.lock);prefetch.stop=1;SDL_UnlockMutex(prefetch.lock);
  SDL_SemPost(prefetch.wake);SDL_WaitThread(prefetch.thread,NULL);
 }
 free(prefetch.ready.data);free(prefetch.music);
 if(prefetch.voice)Mix_FreeChunk(prefetch.voice);
 if(prefetch.lock)SDL_DestroyMutex(prefetch.lock);
 if(prefetch.done)SDL_DestroyCond(prefetch.done);
 if(prefetch.wake)SDL_DestroySemaphore(prefetch.wake);
}
static int takeBackground(Texture *dst,const char *key){
 if(!prefetch.thread)return 0;
 SDL_LockMutex(prefetch.lock);
 // Join a matching decode instead of allocating the same image twice.
 U start=SDL_GetTicks();int joined=0;
 while(*key&&(!strcasecmp(prefetch.busy,key)||!strcasecmp(prefetch.want,key))){
  U elapsed=SDL_GetTicks()-start;if(elapsed>=1000)break;
  joined=1;
  if(SDL_CondWaitTimeout(prefetch.done,prefetch.lock,1000-elapsed)!=0)break;
 }
 if(joined){prefetch.joined++;prefetch.waitMs+=SDL_GetTicks()-start;}
 int hit=prefetch.ready.data&&!strcasecmp(prefetch.ready.key,key);
 if(hit){*dst=prefetch.ready;memset(&prefetch.ready,0,sizeof prefetch.ready);prefetch.hits++;}
 SDL_UnlockMutex(prefetch.lock);return hit;
}
static Mix_Chunk *takeVoice(const char *key){
 Mix_Chunk *v=NULL;
 if(prefetch.thread){
  SDL_LockMutex(prefetch.lock);
  U start=SDL_GetTicks();
  while(!strcasecmp(key,prefetch.voiceBusy)){
   U age=SDL_GetTicks()-start;
   if(age>=500||SDL_CondWaitTimeout(prefetch.done,prefetch.lock,500-age))break;
  }
  if(prefetch.voice&&!strcasecmp(key,prefetch.voiceKey)){
   v=prefetch.voice;prefetch.voice=NULL;prefetch.voiceKey[0]=0;prefetch.voiceHits++;
  }
  SDL_UnlockMutex(prefetch.lock);
 }
 return v?v:decodeSound(key);
}
// Transfer ownership only on a hit. Never block audio startup on speculative I/O.
static unsigned char *takeMusicBytes(const char *key,U *size){
 if(!prefetch.thread)return NULL;
 unsigned char *data=NULL;
 SDL_LockMutex(prefetch.lock);
 if(prefetch.music&&!strcasecmp(key,prefetch.musicKey)){
  data=prefetch.music;*size=prefetch.musicSize;prefetch.music=NULL;
  prefetch.musicKey[0]=0;prefetch.musicHits++;
 }
 SDL_UnlockMutex(prefetch.lock);return data;
}
static void lookAhead(const Page *p){
 int bg=0,voice=0,music=0;
 if(!prefetch.thread||!buf||base>size||pc>=count)return;
 for(U j=pc;j<count&&j-pc<256;j++){
  U off=get32(buf+base-4*(count-j));if(size-base<3||off>size-base-3)break;
  const unsigned char *s=buf+base+off+2;
  if(s[-1]!=48)continue;
  if(!memchr(s,0,size-(s-buf)))break;
  const char *cmd=(const char*)s;
  if(!strncmp(cmd,"next ",5)||!strncmp(cmd,"fex ",4)||!strncmp(cmd,"goto ",5))break;
  char key[96],path[180];
  if(!voice&&audioReady&&sscanf(cmd,"pcm %95s",key)==1&&pathFor(path,key,"ogg")&&strcasecmp(key,p->voice)){
   voice=1;SDL_LockMutex(prefetch.lock);
   if(strcasecmp(prefetch.voiceKey,key)&&strcasecmp(prefetch.voiceBusy,key)&&strcasecmp(prefetch.voiceWant,key)){
    int post=!*prefetch.voiceWant;strcpy(prefetch.voiceWant,key);
    if(post)SDL_SemPost(prefetch.wake);
   }
   SDL_UnlockMutex(prefetch.lock);
  }
  if(!music&&audioReady&&!strncmp(cmd,"bgm ",4)){
   const char *q=ws(cmd+4);int lane=0;
   if(isdigit((unsigned char)*q)){char *end;lane=strtol(q,&end,10);q=end;}
   if((unsigned)lane<4&&sscanf(q,"%95s",key)==1&&!isdigit((unsigned char)*key)&&
      strcasecmp(key,"end")&&strcasecmp(key,"stop")&&strcasecmp(key,"fade")&&
      strcasecmp(key,"vol")&&strcasecmp(key,p->bus[lane].key)&&pathFor(path,key,"ogg")){
    music=1;SDL_LockMutex(prefetch.lock);
    if(strcasecmp(prefetch.musicKey,key)&&strcasecmp(prefetch.musicBusy,key)&&strcasecmp(prefetch.musicWant,key)){
     int post=!*prefetch.musicWant;strcpy(prefetch.musicWant,key);
     if(post)SDL_SemPost(prefetch.wake);
    }
    SDL_UnlockMutex(prefetch.lock);
   }
  }
  if(voice&&bg&&music)break;
  if(bg||sscanf(cmd,"bg 0 %95s",key)!=1||!strcasecmp(key,p->bg)||
    !strcasecmp(key,"bg_white")||!strcasecmp(key,"bg_black")||
    (strncasecmp(key,"bg",2)&&strncasecmp(key,"ev_",3))||!pathFor(path,key,"hg3"))continue;
  SDL_LockMutex(prefetch.lock);
  if(strcasecmp(prefetch.ready.key,key)&&strcasecmp(prefetch.busy,key)&&strcasecmp(prefetch.want,key)){
   int post=!prefetch.want[0];strcpy(prefetch.want,key);prefetch.requests++;
   if(post)SDL_SemPost(prefetch.wake);
  }
  SDL_UnlockMutex(prefetch.lock);bg=1;
 }
}

