#include "source/runtime.h"
extern unsigned char *asset_bytes(const char *,U *);
#include "source/fes_vm.h"
typedef struct {U *data;int w,h;} Texture;
typedef struct {Texture t;int xy[4];} Sprite;
static Sprite *sprite(const char *s,int f){static Sprite sp;sp.t.data=(void*)&sp;return &sp;}
static U pixels[720][1280],titleBase[720][1280];
#define layer(...) ((void)0)
#define blend(...) ((void)0)
#define SDL_GetTicks() 0
#include <math.h>
#define animatedLayer(...) ((void)0)
#include "source/title_vm.h"
int main(void){
 menuLoad();
 printf("ready=%d intro=%d frames=%d,%d bg=%s:%d snow=%d\n",menuVM.ready,menuVM.intro,menuVM.end[0],menuVM.end[1],menuVM.back.file,menuVM.back.normal,menuVM.snow);
 for(int j=0;j<2;j++)for(int i=0;i<menuVM.count[j];i++){
  MenuTrack t=menuVM.button[j][i];
  printf("%s start=%d dx=%d action=%d\n",t.name,t.start,t.dx,t.action);
 }
 return !menuVM.ready;
}
