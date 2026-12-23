#pragma once
#include <SDL.h>
// Single submitting thread. The worker only reads the prepared mesh and
// writes disjoint scanline bands. All renderer calls stay on the caller.
struct MeshWorker {
 SDL_sem *ready=SDL_CreateSemaphore(0),*done=SDL_CreateSemaphore(0);
 void (*run)(void*)=nullptr;
 void *job=nullptr;
 SDL_Thread *thread=nullptr;
 bool parallel=true;
 static int loop(void *ptr){
  auto &w=*static_cast<MeshWorker*>(ptr);
  while(SDL_SemWait(w.ready)==0){
   if(!w.run)break;
   w.run(w.job);
   SDL_SemPost(w.done);
  }
  return 0;
 }
 template<class F> void submit(F &fn){
  if(parallel&&ready&&done&&!thread)thread=SDL_CreateThread(loop,"mesh",this);
  if(!parallel||!thread){fn(0,1);return;}
  run=[](void *p){(*static_cast<F*>(p))(1,2);};
  job=&fn;
  SDL_SemPost(ready);
  fn(0,2);
  SDL_SemWait(done);
 }
 ~MeshWorker(){
  if(thread){run=nullptr;SDL_SemPost(ready);SDL_WaitThread(thread,nullptr);}
  if(ready)SDL_DestroySemaphore(ready);
  if(done)SDL_DestroySemaphore(done);
 }
};
inline MeshWorker &meshWorker(){static MeshWorker w;return w;}
