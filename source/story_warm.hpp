#pragma once
#include <atomic>
// One speculative model. Build one isolated CPU render target before the next cue.
// The main thread owns the path and joins before consuming or discarding it.
struct StoryWarm {
 std::string path;
 const m2::Model *model=nullptr;
 const RigTable *table=nullptr;
 char pose[8][64]{};
 SDL_Thread *worker=nullptr;
 std::unique_ptr<Player> ready;
 std::atomic<bool> done{false},consume{false};
 // The worker writes only the inactive bank, using a private background snapshot.
 PoseFrame *bank=nullptr;
 unsigned background[720][1280],scratch[720][1280],serial=0;
 int filled=0;
 unsigned hits=0,wait=0,requests=0;
 static int parse(void *ctx){
  auto &w=*static_cast<StoryWarm*>(ctx);
  try{
   auto p=std::make_unique<Player>();
   p->profile=w.model;p->table=w.table;
   if(p->load(w.path.c_str(),nullptr,"")&&p->rig.enabled){
    if(w.table->count(w.pose[4][0])){
     p->applyProfile(w.pose);
     int stride=0;
     for(float level:{0.f,1.f,.5f}){
      if(level>0&&(!w.bank||w.consume.load()))break;
      auto src=p->frame(0,level,stride);
      if(!src)break;
      if(w.bank&&!w.consume.load()){
       std::memcpy(w.scratch,w.background,sizeof w.scratch);
       p->rig.draw(src,stride,&w.scratch[0][0],160,0,true,false);
       auto &s=w.bank[w.filled++];
       s.copy(&w.scratch[0][0],true);
       s.x=160;s.y=0;s.eyes=p->rig.eye;s.lips=p->rig.lip;s.cheek=p->cachedCheek;s.valid=true;
      }
      p->sw.UnlockTarget(p->target);
      // Up to two spare targets for a predicted solo rig.
      if(w.bank&&w.filled>0&&w.filled<3&&!w.consume.load()&&p->parts)
       p->parkRaster(w.filled-1);
     }
    }
    w.ready=std::move(p);
   }
  }catch(...){}
  w.done.store(true);
  return 0;
 }
 void join(){consume.store(true);if(worker){SDL_WaitThread(worker,nullptr);worker=nullptr;}}
 void clear(){join();ready.reset();path.clear();}
 void request(const std::string &key,const m2::Model *m,const char fields[][64],const unsigned *bg,unsigned bgId){
  if(path==key||(worker&&!done.load()))return;
  clear();path=key;model=m;table=&tables.at(key);
  std::memcpy(pose,fields,sizeof pose);
  for(int j:{2,5,6,7})if(pose[j][0]=='?')std::strcpy(pose[j],"0");
  filled=0;bank=nullptr;serial=bgId;
  if(bg&&!syntheticIdle.load()){
   bank=stills==banks[0]?banks[1]:banks[0];
   for(int i=0;i<3;i++)bank[i].valid=false;
   std::memcpy(background,bg,sizeof background);
  }
  consume.store(false);done.store(false);
  worker=SDL_CreateThread(parse,"rig-cache",this);
  if(!worker)path.clear();else requests++;
 }
 std::unique_ptr<Player> take(const std::string &key){
  if(path!=key)return {};
  auto t=SDL_GetTicks();join();wait+=SDL_GetTicks()-t;
  path.clear();if(ready)hits++;
  if(ready&&filled&&serial==currentBg){
   stills=bank;nextStill=filled;preparedOwner=ready.get();
  }
  return std::move(ready);
 }
};
static StoryWarm storyWarm;
extern "C" int nx_warm(int slot,const char *root,const char fields[][64],const unsigned *bg,unsigned bgId){
 try{
  if((unsigned)slot>=5||!nx_candidate(root,fields))return 0;
  auto *m=m2::resolve(fields);
  if(slots[slot]&&slots[slot]->profile==m)return 1;
  auto path=std::string(root)+m->path;
  if(!m2::unavailable.count(path))storyWarm.request(path,m,fields,bg,bgId);
 }catch(...){}
 return 0;
}
extern "C" void nx_warm_stop(){storyWarm.clear();}
extern "C" unsigned nx_warm_stat(int key){
 return key==7?preHits:key==6?stillHits:key==3?frameMs:key==4?meshMs:key==5?cacheHit:key==0?storyWarm.requests:key==1?storyWarm.hits:storyWarm.wait;
}
