// Single producer (render thread), single decoder. Only the render thread touches
// sprites[], the script, and GPU memory. Ready pixels move into the sprite LRU.
// Retain a large decoded body plus its face layers until the render thread takes it.
enum { WarmSlots=15, WarmLimit=24*1024*1024, WQueued=1,WBusy,WReady };
typedef struct {Sprite sprite;U order;int state;} WarmJob;
static struct {
 SDL_mutex *lock;SDL_cond *changed;SDL_Thread *thread;
 WarmJob jobs[WarmSlots];int stop;U issued,hits,bytes,peak,joins,stolen;
} warm;
static WarmJob *oldestWarm(int state){
 WarmJob *v=NULL;
 for(int i=0;i<WarmSlots;i++){
  WarmJob *j=warm.jobs+i;
  if(j->state==state&&(!v||j->order<v->order))v=j;
 }
 return v;
}
static void discardWarm(WarmJob *j){
 if(j->state==WReady){
  warm.bytes-=j->sprite.t.w*j->sprite.t.h*4;
  free(j->sprite.t.data);
 }
 memset(j,0,sizeof *j);
}
static int decodeWarm(void *arg){
 (void)arg;SDL_LockMutex(warm.lock);
 while(!warm.stop){
  WarmJob *j=oldestWarm(WQueued);
  if(!j){SDL_CondWait(warm.changed,warm.lock);continue;}
  j->state=WBusy;Sprite s=j->sprite;
  SDL_UnlockMutex(warm.lock);
  char path[180];
  if(pathFor(path,s.t.key,"hg3"))s.t.data=hg3_region(path,s.id,&s.t.w,&s.t.h,s.xy);
  SDL_LockMutex(warm.lock);
  uint64_t bytes=(uint64_t)s.t.w*s.t.h*4;
  if(s.t.data&&bytes&&bytes<=WarmLimit){
   while(warm.bytes+bytes>WarmLimit)discardWarm(oldestWarm(WReady));
   j->sprite=s;j->state=WReady;warm.bytes+=bytes;
   if(warm.bytes>warm.peak)warm.peak=warm.bytes;
  }else{free(s.t.data);discardWarm(j);}
  SDL_CondBroadcast(warm.changed);
 }
 SDL_UnlockMutex(warm.lock);return 0;
}
static void startWarm(void){
 warm.lock=SDL_CreateMutex();warm.changed=SDL_CreateCond();
 if(warm.lock&&warm.changed)warm.thread=SDL_CreateThread(decodeWarm,"portrait-cache",NULL);
}
static void stopWarm(void){
 if(warm.thread){
  SDL_LockMutex(warm.lock);warm.stop=1;SDL_CondBroadcast(warm.changed);SDL_UnlockMutex(warm.lock);
  SDL_WaitThread(warm.thread,NULL);
 }
 for(int i=0;i<WarmSlots;i++)discardWarm(warm.jobs+i);
 if(warm.changed)SDL_DestroyCond(warm.changed);
 if(warm.lock)SDL_DestroyMutex(warm.lock);
}
static WarmJob *findWarm(const char *key,int id){
 for(int i=0;i<WarmSlots;i++){
  WarmJob *j=warm.jobs+i;
  if(j->state&&j->sprite.id==id&&!strcmp(j->sprite.t.key,key))return j;
 }
 return NULL;
}
static void queueWarm(const char *key,int id){
 if(!warm.thread||!*key||strlen(key)>=128)return;
 for(int i=0;i<96;i++)if(sprites[i].age&&sprites[i].id==id&&!strcmp(key,sprites[i].t.key))return;
 SDL_LockMutex(warm.lock);
 if(!findWarm(key,id)){
  WarmJob *j=oldestWarm(0);
  if(!j)j=oldestWarm(WReady);
  if(j){
   discardWarm(j);strcpy(j->sprite.t.key,key);j->sprite.id=id;
   j->order=++warm.issued;j->state=WQueued;SDL_CondSignal(warm.changed);
  }
 }
 SDL_UnlockMutex(warm.lock);
}
static int takeWarm(Sprite *dst,const char *key,int id){
 if(!warm.thread)return 0;
 SDL_LockMutex(warm.lock);
 WarmJob *j=findWarm(key,id);int hit=0;
 if(j&&j->state==WBusy){
  warm.joins++;
  while(j->state==WBusy)if(SDL_CondWaitTimeout(warm.changed,warm.lock,500)!=0)break;
 }
 if(j&&j->state==WReady){
  *dst=j->sprite;j->sprite.t.data=NULL;discardWarm(j);warm.hits++;hit=1;
 }else if(j&&j->state==WQueued){discardWarm(j);warm.stolen++;}
 SDL_UnlockMutex(warm.lock);return hit;
}
