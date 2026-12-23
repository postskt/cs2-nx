/* One linear atlas, shared with the compute queue. No sprite pointers survive
   a draw. Offsets and layer records are in 32-bit words. */
#include "composite_blob.h"
enum { ScenePixels=960*720, SceneBG=256, ScenePrior=SceneBG+ScenePixels,
 SceneMask=ScenePrior+ScenePixels, SceneCuts=SceneMask+ScenePixels/4,
 SceneAtlas=SceneCuts+320*720, SceneWords=8*1024*1024 };
typedef struct {
 U params[256],cuts[20][960],icons[208][960],text[208][960],click[48][64];
} ScenePacket;
static ScenePacket packet;
static struct {
 DkMemBlock descriptors,code,input,output,control;DkShader shader;DkCmdList dispatch,fast[VIDEO_SLOTS];
 int allowDirect,direct,inFlight,fastFrames,lastSlot;
 U revision,overlayRevision,uploaded[VIDEO_SLOTS],readbacks;
 U *data,params[256],cursor,count;
 struct {char key[128];int id;U offset,w,h;} cache[128];
 U entries,hits,uploads,resets;int full;
 int enabled,recording,failed,actors,wipes,runs,rejected;
 char background[128];int hasBG;
} compositor;
static void compositorClose(void){
 if(compositor.descriptors)dkMemBlockDestroy(compositor.descriptors);
 if(compositor.control)dkMemBlockDestroy(compositor.control);
 if(compositor.output)dkMemBlockDestroy(compositor.output);
 if(compositor.input)dkMemBlockDestroy(compositor.input);
 if(compositor.code)dkMemBlockDestroy(compositor.code);
 memset(&compositor,0,sizeof compositor);
}
static void compositorInit(void){
 FILE *flag=fopen(ROOT "cpu.stage","rb");if(flag){fclose(flag);return;}
 compositor.code=videoMemory(sizeof compositeCode+DK_SHADER_CODE_UNUSABLE_SIZE,DkMemBlockFlags_Code|DkMemBlockFlags_CpuUncached);
 if(!compositor.code)return;
 memcpy(dkMemBlockGetCpuAddr(compositor.code),compositeCode,sizeof compositeCode);
 DkShaderMaker sm;dkShaderMakerDefaults(&sm,compositor.code,0);
 dkShaderInitialize(&compositor.shader,&sm);
 if(!dkShaderIsValid(&compositor.shader))return;
 compositor.input=videoMemory(SceneWords*4,DkMemBlockFlags_CpuUncached);
 compositor.control=videoMemory(sizeof packet*VIDEO_SLOTS,DkMemBlockFlags_CpuUncached);
 compositor.output=videoMemory(sizeof pixels,DkMemBlockFlags_CpuUncached);
 if(!compositor.input||!compositor.output||!compositor.control)return;
 compositor.descriptors=videoMemory(4096,DkMemBlockFlags_CpuUncached);
 if(!compositor.descriptors)return;
 DkImageDescriptor *desc=dkMemBlockGetCpuAddr(compositor.descriptors);
 for(int i=0;i<VIDEO_SLOTS;i++){
  DkImageView view;dkImageViewDefaults(&view,&video.image[i]);
  dkImageDescriptorInitialize(desc+i,&view,true,false);
 }
 compositor.data=dkMemBlockGetCpuAddr(compositor.input);
 for(int i=-1;i<VIDEO_SLOTS;i++){
 DkGpuAddr target=dkMemBlockGetGpuAddr(compositor.output);
 dkCmdBufBindImageDescriptorSet(video.cmd,dkMemBlockGetGpuAddr(compositor.descriptors),VIDEO_SLOTS);
 dkCmdBufBindImage(video.cmd,DkStage_Compute,0,dkMakeImageHandle(i<0?0:i));
 const DkShader *sh=&compositor.shader;
 dkCmdBufBindShaders(video.cmd,DkStageFlag_Compute,&sh,1);
 dkCmdBufBindStorageBuffer(video.cmd,DkStage_Compute,0,dkMemBlockGetGpuAddr(compositor.input),SceneWords*4);
 dkCmdBufBindStorageBuffer(video.cmd,DkStage_Compute,1,target,sizeof pixels);
 dkCmdBufBindStorageBuffer(video.cmd,DkStage_Compute,2,dkMemBlockGetGpuAddr(compositor.control)+(i<0?0:i)*sizeof packet,sizeof packet);
 dkCmdBufDispatchCompute(video.cmd,80,90,1);
 dkCmdBufBarrier(video.cmd,DkBarrier_Primitives,0);
 if(i<0)compositor.dispatch=dkCmdBufFinishList(video.cmd);
 else compositor.fast[i]=dkCmdBufFinishList(video.cmd);
 }
 // Prime the compute pipeline offscreen during CPU-side startup. No swapchain
 // image is written (control[3] == 0). Fence before the first atlas update.
 U *ctl=dkMemBlockGetCpuAddr(compositor.control);
 memset(ctl,0,4*sizeof(U));ctl[1]=256;
 memset(compositor.data+SceneBG,0,ScenePixels*sizeof(U));
 memset(compositor.data+SceneCuts,0,320*720*sizeof(U));
 dkQueueSubmitCommands(video.queue,compositor.dispatch);
 compositor.enabled=1;
}
static void syncLayers(void){
 if(compositor.inFlight){
  // Only the last submitted reader of the shared atlas must finish.
  int slot=compositor.lastSlot;
  if(dkFenceWait(&video.fence[slot],-1)!=DkResult_Success)dkQueueWaitIdle(video.queue);
  video.busy[slot]=0;compositor.inFlight=0;
 }
}
static void uploadMotion(u8 *dst){
 memcpy(dst,packet.params,sizeof packet.params);
 // Only split faces read seam coordinates. Body, blush and whole-face
 // layers need just their descriptors, regardless of sprite size.
 for(U i=0;i<compositor.count;i++)if((packet.params[16+10*i+9]&&packet.params[16+10*i+9]<4)||packet.params[16+10*i+9]>=10)
  memcpy(dst+offsetof(ScenePacket,cuts)+i*sizeof packet.cuts[0],packet.cuts[i],sizeof packet.cuts[0]);
}
static void uploadPacket(int slot){
 u8 *dst=(u8*)dkMemBlockGetCpuAddr(compositor.control)+slot*sizeof packet;
 if(!compositor.revision||compositor.uploaded[slot]!=compositor.revision){
  memcpy(dst,&packet,sizeof packet);compositor.uploaded[slot]=compositor.revision;
 }else{
  // Position and face split data change during a motion. The dialogue and
  // command bar remain fixed until the next full redraw.
  uploadMotion(dst);
  memcpy(dst+offsetof(ScenePacket,click),packet.click,sizeof packet.click);
 }
}
static void beginLayers(void){
 compositor.recording=1;compositor.count=0;if(!compositor.cursor)compositor.cursor=SceneAtlas;compositor.full=0;compositor.failed=0;
}
static void recordLayer(const char *key,int id,const U *data,int sw,int sh,int x,int y,int w,int h,int mode){
 if(compositor.failed)return;
 if(compositor.count>=20||sw<=0||sh<=0||strlen(key)>=128){compositor.failed=1;return;}
 // Atlas residency follows source identity, independent of draw order.
 U i=compositor.count++,offset=0;
 for(U j=0;j<compositor.entries;j++){
  if(compositor.cache[j].id==id&&compositor.cache[j].w==(U)sw&&compositor.cache[j].h==(U)sh&&!strcmp(compositor.cache[j].key,key)){
   offset=compositor.cache[j].offset;compositor.hits++;break;
  }
 }
 if(!offset){
  if(compositor.entries>=128||(U)sw>(SceneWords-compositor.cursor)/(U)sh){
   compositor.full=compositor.failed=1;return;
  }
  // Append only. Existing GPU readers never touch this range.
  U j=compositor.entries++;
  offset=compositor.cursor;compositor.cursor+=sw*sh;
  memcpy(compositor.data+offset,data,sw*sh*4);
  strcpy(compositor.cache[j].key,key);compositor.cache[j].id=id;compositor.cache[j].offset=offset;
  compositor.cache[j].w=sw;compositor.cache[j].h=sh;compositor.uploads++;
 }
 U desc[10]={offset,x-160,y,w,h,sw,sh,0,255,mode};
 memcpy(compositor.params+16+10*i,desc,sizeof desc);
}
static void endActor(U first,int alpha){
 if(compositor.count==first)return;
 compositor.params[16+10*first+7]=1;
 compositor.params[16+10*(compositor.count-1)+8]=alpha;
}
static void compositeScene(int k,int mask){
 compositor.params[0]=compositor.count;compositor.params[1]=k;compositor.params[2]=mask;
 compositor.actors+=!!compositor.count;compositor.wipes+=mask&&k<256;compositor.runs++;
 compositor.direct=compositor.allowDirect;
 compositor.params[3]=compositor.direct;
 memcpy(packet.params,compositor.params,sizeof packet.params);
 if(compositor.direct){
  if(!compositor.revision||compositor.overlayRevision!=compositor.revision){
   compositor.overlayRevision=compositor.revision;
   memset(packet.icons,0,sizeof packet.icons);memset(packet.text,0,sizeof packet.text);
  }
  memset(packet.click,0,sizeof packet.click);
  return;
 }
 compositor.readbacks++;
 syncLayers();
 uploadMotion(dkMemBlockGetCpuAddr(compositor.control));
 dkQueueSubmitCommands(video.queue,compositor.dispatch);dkQueueWaitIdle(video.queue);
 U *out=dkMemBlockGetCpuAddr(compositor.output);
 for(int y=0;y<720;y++)memcpy(pixels[y]+160,out+y*1280+160,3840);

}
