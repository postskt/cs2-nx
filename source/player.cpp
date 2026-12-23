#include <SDL_timer.h>
#include "emoterunner.h"
#include "EmoteSWRenderBackend.h"
#include <sstream>
#include <atomic>
#include <mutex>
#include <cmath>
#include "m2_profile.hpp"
using namespace emoteplayer;
static krkrsdl3::EmoteSWRenderBackend sw(false);
SDL_Renderer* TVPGetPrimarySDLRenderer(){return nullptr;}
namespace krkrsdl3 {iTVPRenderBackend* TVPGetRenderBackend(){return &sw;}}
static std::atomic<bool> autoBlink{true},syntheticIdle{false};
extern "C" void nx_idle(int enabled){syntheticIdle=enabled!=0;}
// Shared raster diagnostics and band dispatch. Cached meshes skip this lock.
static std::mutex rasterLock;
static unsigned frameMs,meshMs,cacheHit;
extern "C" void nx_blink(int on){autoBlink=on!=0;}
#include <fstream>
#include "shoulder.hpp"
struct RigPose {int base,half,shut,rest,open,mid,neutral;};
using RigTable=std::map<char,RigPose>;
static std::map<std::string,RigTable> tables;
extern "C" int nx_candidate(const char *root,const char fields[][64]){
 try{
  auto *m=m2::resolve(fields);
  if(!m)return 0;
  auto key=std::string(root)+m->path;
  auto [it,fresh]=tables.try_emplace(key);
  if(fresh){
   std::ifstream in(key+".poses"),rig(key+".rig");
   std::string row;
   while(rig&&std::getline(in,row)){
    std::istringstream line(row);RigPose a{};char c;
    if(!(line>>c>>a.base>>a.half>>a.shut>>a.rest>>a.open))continue;
    if(!(line>>a.mid)||a.mid<0||a.mid>100)a.mid=a.open;
    if(!(line>>a.neutral)||a.neutral<0||a.neutral>100)a.neutral=a.base;
    it->second[c]=a;
   }
  }
  return !it->second.empty();
 }catch(...){return 0;}
}
extern "C" int nx_supported(const char *root,const char fields[][64]){
 try{
  if(std::string(fields[2])!="0"||(std::string(fields[3])!="1"&&std::string(fields[3])!="0")||
     std::strlen(fields[4])!=1)return 0;
  for(int k=5;k<8;k++)if(*fields[k]&&std::strcmp(fields[k],"0"))return 0;
  if(!nx_candidate(root,fields))return 0;
  return tables.at(std::string(root)+m2::resolve(fields)->path).count(fields[4][0]);
 }catch(...){return 0;}
}
// Main-thread clean stage cache. Multi-actor entries share the existing RGB banks.
struct CastKey { float pose[5][3]; };
static CastKey castKeys[3],currentCast;
static bool castValid[3];
struct PoseFrame {
 unsigned rgb[720][960];
 int x,y;
 float eyes,lips,cheek;
 bool valid=false;
 void copy(unsigned *screen,bool save){
  for(int r=0;r<720;r++){
   auto row=screen+r*1280+160;
   if(save)std::memcpy(rgb[r],row,sizeof rgb[r]);
   else std::memcpy(row,rgb[r],sizeof rgb[r]);
  }
 }
};
static PoseFrame banks[2][3];
static PoseFrame *stills=banks[0];
static unsigned currentBg=0,preHits=0;
static const void *preparedOwner=nullptr;
extern "C" void nx_background(unsigned serial){currentBg=serial;for(auto &v:castValid)v=false;preparedOwner=nullptr;for(int i=0;i<3;i++)stills[i].valid=false;}

static unsigned nextStill=0,stillHits=0;
extern "C" void nx_clear_stills(){
 preparedOwner=nullptr;for(int i=0;i<3;i++)stills[i].valid=false;
 nextStill=0;for(auto &v:castValid)v=false;
}
// A timed cut keeps two alternate mouth rasters; the third stays in target.
struct CutRaster {
 void *handle=nullptr;
 float eye=0,lip=0,cheek=0;
};
static unsigned cutHits;
extern "C" unsigned nx_cut_hits(){return cutHits;}
struct Player{
 CutRaster cut[2];
 krkrsdl3::EmoteSWRenderBackend sw{false};
 const RigTable *table=nullptr;
 Player(){file.textureBackend=&sw;}
 float cachedCheek=-1;bool reused=false;
 const RigPose *parts=nullptr;
 float blinkAmount=0;
 bool showedShut=false;
 ShoulderRig rig;
 emotefile file;
 emoteengine engine;
 emotelimit lim{};
 void *target=nullptr,*mask=nullptr;
 std::string key,mouth,expression,playing;
 std::map<std::string,std::string> expressions;
 std::vector<std::string> idle;
 std::map<std::string,float> defaults;
 Uint32 started=0;
 float lastFrame=0;
 const m2::Model *profile=nullptr;
 m2::Pattern pose;
 std::string selection;
 float blinkStart=-1,blinkWait=0,bridgeEnd=-1;
 Uint32 blinkSeed=1;
 int bridgeEye=-1;
 float nextWait(){
  blinkSeed=1664525u*blinkSeed+1013904223u;
  return std::max(0.f,pose.early+(pose.late-pose.early)*(blinkSeed>>8)/16777216.f);
 }
 void applyProfile(const char fields[][64]){
  std::string id;
  for(int j=2;j<8;j++){id+=fields[j];id+='|';}
  if(selection==id)return;
  for(const auto &v:pose.vars){
   std::string k=v.first+char(0);
   if(defaults.count(k))engine.setVariable(k,defaults.at(k));
  }
  if(!pose.lip.empty())engine.setVariable(pose.lip+char(0),0);
  if(table)parts=&table->at(fields[4][0]);
  if(!parts)rig.valid=false;
  selection=id;
  auto next=m2::resolvePattern(*profile,fields);
  if(next.speed!=pose.speed||next.early!=pose.early||next.late!=pose.late)blinkStart=-1;
  pose=std::move(next);
  bridgeEnd=-1;
  for(const auto &v:pose.vars)engine.setVariable(v.first+char(0),v.second);
 }
 bool canBlink() const {
  // Locked eye tracks (closed smiles and winks) override inherited timers.
  return pose.speed>0&&pose.lo!=pose.hi&&(!parts||parts->base!=parts->shut);
 }
 void drive(float tick,float envelope,bool realtime){
  blinkAmount=0;
  if(canBlink()){
   if(!autoBlink)blinkStart=-1;
   if(blinkStart<0||tick<blinkStart){
    blinkStart=tick;showedShut=false;
    // Explicit frame seeks remain reproducible for offline rendering.
    blinkWait=realtime?nextWait():(pose.early+pose.late)*.5f;
   }
   float phase=tick-blinkStart-blinkWait;
   // If a slow frame crossed the entire closed phase, show it once.
   // Ignore long suspensions and deterministic frame seeks.
   if(realtime&&parts&&autoBlink&&!showedShut&&phase>pose.speed*.675f&&phase<pose.speed+6.f){
    blinkStart=tick-blinkWait-pose.speed*.5f;
    phase=pose.speed*.5f;
   }
   if(phase>=pose.speed){
    showedShut=false;
    blinkStart=tick;
    blinkWait=realtime?nextWait():(pose.early+pose.late)*.5f;
    phase=-blinkWait;
   }
   float t=phase/pose.speed;
   float amount=autoBlink&&t>0?1-std::fabs(2*t-1):0;
   blinkAmount=amount;
   if(amount>.65f)showedShut=true;
   engine.setVariable(std::string("face_eye_open")+char(0),pose.lo+(pose.hi-pose.lo)*amount);
  }
  if(!pose.curve.empty()){
   float n=std::clamp(envelope,0.f,1.f)*(pose.curve.size()-1);
   size_t a=(size_t)n,b=std::min(a+1,pose.curve.size()-1);
   engine.setVariable(pose.lip+char(0),pose.curve[a]+(pose.curve[b]-pose.curve[a])*(n-a));
  }
 }
 void change(const char *expr){
  if(!playing.empty()){
   engine.stopTimeline(playing,true);
   for(auto *t:file._metadata->_timelineControl)if(playing==t->label.c_str())
    for(auto *v:t->variableList)if(defaults.count(v->label))
     file._metadata->_varList[v->label]=defaults.at(v->label);
  }
  expression=expr;playing.clear();
  auto it=expressions.find(expression);
  if(it!=expressions.end()){
   playing=it->second;engine.startTimeline(lastFrame,playing,true);
  }
 }
 int w=0,h=0;float low=0,high=1;
 // Preserve an actor-local raster across arc and slide position changes.
 bool parkRaster(int j){
  if(!rig.valid||cut[j].handle||w!=1024||h!=768)return false;
  auto next=sw.CreateTarget(w,h);
  if(!next)return false;
  cut[j]={target,rig.eye,rig.lip,cachedCheek};
  target=next;
  rig.valid=false;
  return true;
 }
 int faceTop=0,faceEnd=0,castTop=0;
 // Only the generated static4 rig has immutable body/accessory layers.
 // Include every alternative so switching to a smaller face erases old pixels.
 void indexFace(){
  if(!table||!rig.enabled||file.isMirror||w!=1024||h!=768)return;
  int top=h,end=0,seen=0;
  for(auto n:engine._mainmotion->layer){
   if(!n||!n->children.empty()||n->type||n->stencilType)return;
   if(!n->isParameterize)continue;
   if(n->parameterIdx<0||n->parameterIdx>2||n->frameList.empty())return;
   seen|=1<<n->parameterIdx;
   for(auto f:n->frameList){
    if(!f||f->angle||f->zy!=1||f->sy||f->oy||f->hasbp||f->hasccc)return;
    auto icon=file.findsourceByName(f->src);
    if(!icon||!(icon->height>0&&icon->height<=h))return;
    double y=f->coordY+lim.originY-icon->originY;
    if(!(y>=-h&&y<=h))return;
    top=std::min(top,int(std::floor(y))-2);
    end=std::max(end,int(std::ceil(y+icon->height))+2);
   }
  }
  if(seen==7&&top<end){faceTop=std::max(0,top);faceEnd=std::min(h,end);}
 }
 void clearCut(){
  for(auto &c:cut)if(c.handle){sw.DestroyTarget(c.handle);c=CutRaster{};}
 }
 ~Player(){clearCut();if(target)sw.DestroyTarget(target);if(mask)sw.DestroyTarget(mask);}
 bool load(const char *path,const char *config,const char *expr,bool parsed=false){
  key=path;expression=expr;
  if(!parsed&&!file.openPlain(path))return false;
  engine._mainfile=&file;
  std::string obj=file._metadata->chara.c_str(),motion=file._metadata->motion.c_str();
  if(profile){obj=profile->obj;motion=profile->motion;}
  else if(FILE *f=fopen(config,"r")){
   char line[512];
   while(fgets(line,sizeof line,f)){
    std::istringstream in(line);std::string k;in>>k;
    if(k=="base")in>>obj>>motion;
    if(k=="mouth")in>>mouth>>low>>high;
    if(k=="expression"){std::string id,name;if(in>>id>>name)expressions[id]=name;}
    if(k=="idle"){std::string name;if(in>>name)idle.push_back(name);}
   }fclose(f);
  }
  if(!file._objects.count(obj))obj.push_back(0);
  auto &motions=file._objects.at(obj)->motion;
  if(!motions.count(motion))motion.push_back(0);
  engine._mainmotion=motions.at(motion);
  auto s=file._screenSize;w=s.width;h=s.height;
  if(w<1||h<1||w>4096||h>4096||w*h>4194304)return false;
  lim={(float)s.originX,(float)s.originY,(float)w,(float)h,std::max(30.f,2*engine.getZMax())};
  // Apply stage offsets before clipping to the design canvas.
  if(profile&&w==1024&&h==768){lim.originX+=profile->x;lim.originY+=profile->y;}
  if(profile&&w==1024&&h==768)rig.load(key);
  indexFace();
  target=sw.CreateTarget(w,h);mask=sw.CreateTarget(w,h);
  defaults=file._metadata->_varList;
  for(const auto &name:idle)engine.startTimeline(0,name,true);
  started=SDL_GetTicks();change(expr);
  return target&&mask;
 }
 bool sampled=false;
 float sample[3]{};
 void evaluate(float tick,float lip){
  reused=false;
  bool realtime=tick<0;
  if(realtime)tick=(SDL_GetTicks()-started)*.06f;
  lastFrame=tick;
  if(autoBlink&&!profile)engine.updateEyeControl(tick,true);
  engine.updateTimelineControl(tick,true);
  if(profile)drive(tick,lip,realtime);
  if(!mouth.empty()){auto name=mouth;name.push_back(0);engine.setVariable(name,low+(high-low)*lip);}
  if(rig.enabled){
   rig.procedural=syntheticIdle.load();rig.animate(tick);
   std::string e="face_eye_open",m="face_talk";e.push_back(0);m.push_back(0);
   float eye=engine.getVariable(e),talk=engine.getVariable(m);
   if(parts){
    eye=blinkAmount>.65f?parts->shut:blinkAmount>.2f?parts->half:parts->base;
    if(realtime&&tick<bridgeEnd)eye=bridgeEye;
    talk=lip<0?parts->neutral:lip==0?parts->rest:lip<.75f?parts->mid:parts->open;
    engine.setVariable(std::string("rig_eye")+char(0),eye);
    engine.setVariable(std::string("rig_lip")+char(0),talk);
   }
   float cheek=engine.getVariable(std::string("face_cheek")+char(0));
   sample[0]=eye;sample[1]=talk;sample[2]=cheek;
  }
 }
 unsigned char* frame(float tick,float lip,int&pitch,unsigned *screen=nullptr,int x=0,int y=0){
  if(!sampled)evaluate(tick,lip);
  sampled=false;tick=lastFrame;
  if(rig.enabled){
   float eye=sample[0],talk=sample[1],cheek=sample[2];
   if(screen){
    for(int j=0;j<3;j++){
     auto &s=stills[j];
     if(s.valid&&(!preparedOwner||preparedOwner==this)&&s.x==x&&s.y==y&&s.eyes==eye&&s.lips==talk&&s.cheek==cheek){
      if(preparedOwner)preHits++;
      s.copy(screen,false);reused=true;stillHits++;return nullptr;
     }
    }
   }
   if(rig.valid&&rig.eye==eye&&rig.lip==talk&&cachedCheek==cheek){reused=true;return sw.LockTarget(target,pitch);}
   // Swap the complete software target, preserving the previous lip shape
   // without a full texture copy. Only the main thread consumes the cache.
   if(rig.valid)for(auto &c:cut)if(c.handle&&c.eye==eye&&c.lip==talk&&c.cheek==cheek){
    std::swap(target,c.handle);
    std::swap(rig.eye,c.eye);std::swap(rig.lip,c.lip);std::swap(cachedCheek,c.cheek);
    auto dst=sw.LockTarget(target,pitch);
    if(dst){rig.bounds(dst,pitch);reused=true;cutHits++;return dst;}
    rig.valid=false;break;
   }
   cachedCheek=cheek;
   rig.eye=eye;rig.lip=talk;
  }
  std::vector<emoteRender> list(1);
  list[0].type=3;
  list[0].attachMat=glm::ortho(-lim.originX,lim.width-lim.originX,lim.height-lim.originY,-lim.originY,lim.zMax,-lim.zMax);
  if(file.isMirror)list[0].attachMat=glm::scale(list[0].attachMat,glm::vec3(-1,1,1));
  std::lock_guard<std::mutex> guard(rasterLock);
  engine.progress(tick,list,lim);
  struct ResetRows{krkrsdl3::EmoteSWRenderBackend &backend;~ResetRows(){backend.rows={};}} reset{sw};
  if(parts&&rig.valid&&faceEnd>faceTop)sw.rows={target,faceTop,faceEnd};
  rig.valid=false;
  sw.SetTarget(mask);sw.ClearTarget(true);sw.SetTarget(target);sw.ClearTarget(true);
  engine.draw(&sw,target,lim,mask);
  auto pixels=sw.LockTarget(target,pitch);
  if(rig.enabled&&pixels){rig.bounds(pixels,pitch);rig.valid=true;}
  return pixels;
 }
};
static std::unique_ptr<Player> slots[5];
extern "C" int nx_face_rows(int i){
 return slots[i]?slots[i]->faceEnd-slots[i]->faceTop:0;
}
extern "C" int nx_rest(int slot,float age,unsigned now,int resume){
 int easing=0;
 for(int i=0;i<5;i++)if(slots[i]&&slots[i]->parts)
  {
   auto &r=slots[i]->rig;
   r.updateRest(i==slot?age:-1.f,now,i==resume);
   if(r.releasing)easing=1;
  }
 return easing;
}
// Page setup and timed rig changes invalidate every key. The caller guarantees
// fixed geometry, layer order and background for the lifetime of these entries.
// The clean stage already contains the current background. On a miss
// reuse the closest cached composition outside the changed face rows.
// Repaint every actor inside the strip in original order for occlusion.
static int rowStart=0,rowEnd=720;
extern "C" int nx_cast_begin(unsigned mask,const float *lip,unsigned *screen,int allowRows){
 rowStart=0;rowEnd=720;
 if(syntheticIdle.load()||preparedOwner)return 0;
 for(int i=0;i<5;i++)if(mask&(1u<<i)){
  auto &p=slots[i];
  if(!p||!p->parts||!p->rig.enabled||p->rig.manual||p->rig.rest>=0||p->rig.inertia())return 0;
 }
 currentCast={};
 try{
  for(int i=0;i<5;i++)if(mask&(1u<<i)){
   auto &p=*slots[i];p.evaluate(-1,lip[i]);
   std::memcpy(currentCast.pose[i],p.sample,sizeof p.sample);
  }
 }catch(...){return 0;}
 for(int j=0;j<3;j++)if(castValid[j]&&!std::memcmp(&castKeys[j],&currentCast,sizeof currentCast)){
  stills[j].copy(screen,false);stillHits++;return 2;
 }
 int best=-1;
 if(allowRows)for(int j=0;j<3;j++)if(castValid[j]){
  int lo=720,hi=0;
  for(int i=0;i<5;i++)if(mask&(1u<<i)){
   auto &p=*slots[i];
   if(p.faceTop>=p.faceEnd||p.rig.turn||p.rig.breath){lo=0;hi=720;break;}
   if(!std::memcmp(castKeys[j].pose[i],currentCast.pose[i],sizeof p.sample))continue;
   lo=std::min(lo,std::max(0,p.castTop+p.faceTop*15/16-2));
   hi=std::max(hi,std::min(720,p.castTop+p.faceEnd*15/16+3));
  }
  if(lo<hi&&hi-lo<rowEnd-rowStart){best=j;rowStart=lo;rowEnd=hi;}
 }
 if(best>=0){
  auto &s=stills[best];
  for(int r=0;r<720;r++)if(r<rowStart||r>=rowEnd)
   std::memcpy(screen+r*1280+160,s.rgb[r],sizeof s.rgb[r]);
 }
 for(int i=0;i<5;i++)if(mask&(1u<<i))slots[i]->sampled=true;
 return 1;
}
extern "C" void nx_cast_save(unsigned mask,unsigned *screen){
 for(int i=0;i<5;i++)if((mask&(1u<<i))&&!slots[i])return;
 unsigned j=nextStill++%3;
 stills[j].valid=false;stills[j].copy(screen,true);
 castKeys[j]=currentCast;castValid[j]=true;
}

#include "story_warm.hpp"
extern "C" int nx_profiles(const char *path){return m2::read(path)?(int)m2::models.size():0;}
extern "C" int nx_profile(int i,const char *root,const char fields[][64]){
 if((unsigned)i>=5)return 0;
 try{
  auto *m=m2::resolve(fields);if(!m)return 0;
  std::string path=std::string(root)+m->path;
  if(m2::unavailable.count(path))return 0;
  if(!slots[i]||slots[i]->profile!=m||slots[i]->key!=path){
   slots[i].reset();
   auto p=storyWarm.take(path);
   if(!p){
    p=std::make_unique<Player>();p->profile=m;
    auto it=tables.find(path);if(it!=tables.end())p->table=&it->second;
    if(!p->load(path.c_str(),nullptr,"")){m2::unavailable.insert(path);return 0;}
   }
   p->started=SDL_GetTicks();p->blinkSeed=p->started^(0x9e3779b9u*(i+1));p->blinkStart=-1;p->rig.prev=-1;
   slots[i]=std::move(p);
  }
  if(tables.count(path)&&!slots[i]->rig.enabled){slots[i].reset();return 0;}
  slots[i]->applyProfile(fields);return 1;
 }catch(...){slots[i].reset();return 0;}
}
// Keep the VM's final rig ready for the timed cut. No file I/O at the cut.
static std::unique_ptr<Player> pendingFinal[5];
// Only pendingFinal is touched by the worker. Always join before a swap,
 // a seek, or shutdown. One job per page bounds additional storage to 6 MiB.
static SDL_Thread *cutWorker;
static int cutSlot=-1;
static std::atomic<bool> stopCut{false};
static int warmCut(void *arg){
 auto &p=*static_cast<Player*>(arg);
 try{
  const float levels[]={.5f,1.f,0.f};
  for(int j=0;j<3&&!stopCut.load();j++){
   int pitch=0;
   auto src=p.frame(0,levels[j],pitch);
   if(!src)break;
   p.sw.UnlockTarget(p.target);
   if(j<2&&!stopCut.load()&&!p.parkRaster(j))break;
  }
 }catch(...){p.rig.valid=false;}
 p.blinkStart=-1;p.showedShut=false;
 return 0;
}
static void finishCut(){
 if(cutWorker){stopCut.store(true);SDL_WaitThread(cutWorker,nullptr);cutWorker=nullptr;}
}
extern "C" void nx_prefill_cut(int i){
 if(cutSlot>=0||(unsigned)i>=5||syntheticIdle.load())return;
 auto &p=pendingFinal[i];
 if(!p||!p->parts||!p->rig.enabled||p->rig.manual||p->w!=1024||p->h!=768)return;
 p->clearCut();
 cutSlot=i;stopCut.store(false);
 cutWorker=SDL_CreateThread(warmCut,"pose-cut",p.get());
}
// At a completed two-model cut, pendingFinal holds the outgoing player.
// Reclaim it before page cleanup, only for an immediate, unambiguous return.
static unsigned returnedRigs;
extern "C" unsigned nx_return_hits(){return returnedRigs;}
extern "C" void nx_return_pose(int i,const char *root,const char fields[][64]){
 if((unsigned)i>=5||!pendingFinal[i]||syntheticIdle.load())return;
 finishCut();
 auto &old=pendingFinal[i];
 if(!old->table||!old->parts||!old->rig.enabled||old->rig.manual||old->faceEnd<=old->faceTop)return;
 try{
  auto m=m2::resolve(fields);
  if(!m||old->profile!=m||old->key!=std::string(root)+m->path||
     !slots[i]||slots[i]->profile==m||!old->table->count(fields[4][0]))return;
  // Keep the immutable layers and valid raster. Normal profile binding
  // below will select the incoming expression and refresh changed rows.
  old->selection.clear();old->sampled=false;old->reused=false;
  old->blinkAmount=0;old->showedShut=false;old->blinkStart=-1;
  old->bridgeEnd=-1;old->bridgeEye=-1;old->lastFrame=0;
  old->started=SDL_GetTicks();old->blinkSeed=old->started^(0x9e3779b9u*(i+1));
  auto &r=old->rig;
  r.setRest(-1);r.prev=-1;r.turn=r.breath=r.lastTurn=r.lastBreath=0;
  for(int j=0;j<r.nz;j++)r.zones[j].offset=r.zones[j].velocity=0;
  slots[i].swap(old);
  returnedRigs++;
 }catch(...){}
}
extern "C" void nx_drop_pending(){
 finishCut();
 for(auto &p:slots)if(p)p->clearCut();
 cutSlot=-1;
 for(auto &p:pendingFinal)p.reset();
}
// For a timed pair the existing slot may already be the starting model.
// Park it until beginActing selects key zero. Never reuse a different file.
static unsigned pairReuses;
extern "C" unsigned nx_pair_reuses(){return pairReuses;}
extern "C" int nx_story_profile(int i,const char *root,const char final[][64],const char first[][64]){
 if((unsigned)i>=5)return 0;
 if(first&&slots[i]&&slots[i]->table&&slots[i]->rig.enabled){
  auto m=m2::resolve(first);
  if(m&&m!=m2::resolve(final)&&slots[i]->profile==m&&slots[i]->key==std::string(root)+m->path)
   pendingFinal[i]=std::move(slots[i]);
 }
 int ok=nx_profile(i,root,final);
 if(!ok)pendingFinal[i].reset();
 return ok;
}
extern "C" int nx_switch_pose(int i,const char *root,const char fields[][64],int finalKey){
 if((unsigned)i>=5)return 0;
 nx_clear_stills();
 auto &saved=pendingFinal[i];
 if(finalKey){
  if(i==cutSlot)finishCut();
  if(!saved||saved->profile!=m2::resolve(fields))return 0;
  // Release the outgoing textures at page setup, outside the timed cut.
  slots[i].swap(saved);
  slots[i]->started=SDL_GetTicks();
  return 1;
 }
 slots[i].swap(saved);
 if(slots[i])pairReuses++;
 if(nx_profile(i,root,fields)==1)return 1;
 slots[i]=std::move(saved);
 return 0;
}
// Only ordinary page advances call this. Do not replay old poses during loads.
extern "C" void nx_page_bridge(int i,const char old[][64]){
 if((unsigned)i>=5||!slots[i])return;
 auto &p=*slots[i];
 if(!p.table||!p.parts||p.profile!=m2::resolve(old)||!old[4][0])return;
 auto it=p.table->find(old[4][0]);if(it==p.table->end())return;
 auto &from=it->second;
 bool closed=from.shut==from.base,closing=p.parts->shut==p.parts->base;
 if(closed==closing||from.base==p.parts->base)return;
 const auto &open=closed?*p.parts:from;
 if(open.half==open.base||open.half==open.shut||(!closed&&p.blinkAmount>.65f))return;
 p.bridgeEye=open.half;
 p.bridgeEnd=(SDL_GetTicks()-p.started)*.06f+4.f;
}
extern "C" int nx_pose(int i,const char fields[][64],int apply){
 if((unsigned)i>=5||!slots[i]||!slots[i]->profile)return 0;
 try{
  if(slots[i]->profile!=m2::resolve(fields))return 0;
  if(apply){
   auto &p=*slots[i];
   auto old=p.parts;
   bool wasOpen=p.canBlink();
   p.applyProfile(fields);
   // Bridge only scheduled open/closed changes, never initial loads or seeks.
   if(apply==2&&old&&p.parts&&wasOpen!=p.canBlink()){
    auto open=wasOpen?old:p.parts;
    if(open->half!=open->base&&open->half!=open->shut&&(!wasOpen||p.blinkAmount<.65f)){
     p.bridgeEye=open->half;
     p.bridgeEnd=(SDL_GetTicks()-p.started)*.06f+4.f;
    }
   }
  }
  return 1;
 }catch(...){return 0;}
}
extern "C" int nx_model(int i,const char*path,const char*config,const char*expr){
 if((unsigned)i>=5)return 0;
 if(path&&slots[i]&&slots[i]->key==path){
  try{if(slots[i]->expression!=expr)slots[i]->change(expr);return 1;}
  catch(...){slots[i].reset();return -1;}
 }
 slots[i].reset();if(!path)return 0;
 try{auto p=std::make_unique<Player>();if(!p->load(path,config,expr))return 0;
 slots[i]=std::move(p);return 1;}catch(...){return -1;}
}
extern "C" void nx_draw_stage(int i,float frame,float lip,unsigned *dest,int cx,int dx,int dy,int count,int cache){
 if(!slots[i])return;
 try{auto &p=*slots[i];int stride=0;auto start=SDL_GetTicks();int x=cx-480+dx*15/16,y=dy*15/16;
 cache=cache&&p.rig.rest<0&&count==1&&p.parts&&p.rig.enabled&&!p.rig.manual&&!syntheticIdle.load()&&!p.rig.inertia();
 bool cast=count>1&&p.sampled;
 if(cast)p.castTop=y;
 auto src=p.frame(frame,lip,stride,cache?dest:nullptr,x,y);
 frameMs=SDL_GetTicks()-start;cacheHit=p.reused;start=SDL_GetTicks();
 if(!src){meshMs=0;return;}
 double scale=std::min(680./p.h,1220./(count*p.w));int w=p.w*scale,h=p.h*scale;
 int left=std::clamp(cx-w/2+dx,0,1280-w),top=std::clamp(700-h+dy,0,720-h);
 if(p.profile&&p.w==1024&&p.h==768){w=960;h=720;left=cx-w/2+dx;top=dy;}
 else if(p.profile){left+=std::lround(p.profile->x*.9375);top+=std::lround(p.profile->y*.9375);}
 if(p.parts){left=cx-480+dx*15/16;top=dy*15/16;}
 if(p.rig.enabled&&(p.parts||!p.rig.manual||p.rig.turn||p.rig.breath||p.rig.inertia()))p.rig.draw(src,stride,dest,left,top,p.parts!=nullptr,true,cast?rowStart:0,cast?rowEnd:720);
 else for(int y=std::max(0,-top);y<h&&top+y<720;y++)for(int x=std::max(0,-left);x<w&&left+x<1280;x++){
  auto a=src+(y*p.h/h)*stride+4*(x*p.w/w);
  auto b=(unsigned char*)(dest+(top+y)*1280+left+x);
  for(int j=0;j<3;j++)b[j]=(a[j]*a[3]+b[j]*(255-a[3]))/255;
 }
 if(cache&&(!preparedOwner||preparedOwner==&p)){
  auto &s=stills[nextStill++%3];s.x=x;s.y=y;s.eyes=p.rig.eye;s.lips=p.rig.lip;s.cheek=p.cachedCheek;
  s.copy(dest,true);s.valid=true;
 }
 p.sw.UnlockTarget(p.target);meshMs=SDL_GetTicks()-start;
 }catch(...){slots[i].reset();}
}


extern "C" double nx_variable(int i,const char *name){
 if(!slots[i])return -1;
 std::string k(name);k.push_back(0);
 return slots[i]->engine.getVariable(k);
}

extern "C" int nx_shoulders(int i,float breath,float turn,int manual){
 if((unsigned)i>=5||!slots[i]||!slots[i]->rig.enabled)return 0;
 auto &r=slots[i]->rig;r.manual=manual;r.breath=std::clamp(breath,-1.f,1.f);r.turn=std::clamp(turn,-1.f,1.f);
 return 1;
}

extern "C" void nx_parallel(int on){meshWorker().parallel=on!=0;}

extern "C" void nx_draw(int i,float frame,float lip,unsigned *dest,int cx,int dx,int dy,int count){
 nx_draw_stage(i,frame,lip,dest,cx,dx,dy,count,0);
}
