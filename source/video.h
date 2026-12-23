#include <png.h>
#include <deko3d.h>
enum { VIDEO_SLOTS=3 };
static struct {
 DkDevice dev;DkQueue queue;DkSwapchain swap;
 DkMemBlock images,upload,commands;
 DkCmdBuf cmd;DkImage image[VIDEO_SLOTS];DkCmdList copy[VIDEO_SLOTS];
 DkFence fence[VIDEO_SLOTS];int busy[VIDEO_SLOTS];
} video;
static DkMemBlock videoMemory(U bytes,U flags){
 DkMemBlockMaker m;dkMemBlockMakerDefaults(&m,video.dev,(bytes+4095)&~4095u);
 m.flags=flags|DkMemBlockFlags_GpuCached;
 return dkMemBlockCreate(&m);
}
#include "compositor.h"
static void videoClose(void){
 if(video.queue)dkQueueWaitIdle(video.queue);
 if(video.swap)dkSwapchainDestroy(video.swap);
 if(video.cmd)dkCmdBufDestroy(video.cmd);
 if(video.queue)dkQueueDestroy(video.queue);
 compositorClose();
 if(video.commands)dkMemBlockDestroy(video.commands);
 if(video.images)dkMemBlockDestroy(video.images);
 if(video.upload)dkMemBlockDestroy(video.upload);
 if(video.dev)dkDeviceDestroy(video.dev);
 memset(&video,0,sizeof video);
}
static int videoInit(void){
 DkDeviceMaker device;dkDeviceMakerDefaults(&device);
 video.dev=dkDeviceCreate(&device);if(!video.dev)return 0;
 DkQueueMaker q;dkQueueMakerDefaults(&q,video.dev);q.flags=DkQueueFlags_Graphics|DkQueueFlags_Compute|DkQueueFlags_DisableZcull;
 video.queue=dkQueueCreate(&q);if(!video.queue)goto failed;
 DkImageLayoutMaker l;dkImageLayoutMakerDefaults(&l,video.dev);
 l.format=DkImageFormat_RGBA8_Unorm;l.dimensions[0]=1280;l.dimensions[1]=720;
 l.flags=DkImageFlags_UsagePresent|DkImageFlags_UsageLoadStore|DkImageFlags_Usage2DEngine;
 DkImageLayout layout;dkImageLayoutInitialize(&layout,&l);
 U align=dkImageLayoutGetAlignment(&layout);
 U size=(dkImageLayoutGetSize(&layout)+align-1)&~(align-1);
 video.images=videoMemory(size*VIDEO_SLOTS,DkMemBlockFlags_Image);
 video.upload=videoMemory(sizeof pixels*VIDEO_SLOTS,DkMemBlockFlags_CpuUncached);
 video.commands=videoMemory(65536,DkMemBlockFlags_CpuUncached);
 if(!video.images||!video.upload||!video.commands)goto failed;
 DkCmdBufMaker c;dkCmdBufMakerDefaults(&c,video.dev);
 video.cmd=dkCmdBufCreate(&c);if(!video.cmd)goto failed;
 dkCmdBufAddMemory(video.cmd,video.commands,0,65536);
 const DkImage *targets[VIDEO_SLOTS];
 for(int i=0;i<VIDEO_SLOTS;i++){
  dkImageInitialize(&video.image[i],&layout,video.images,i*size);
  targets[i]=&video.image[i];
  DkImageView view;dkImageViewDefaults(&view,targets[i]);
  DkCopyBuf src={dkMemBlockGetGpuAddr(video.upload)+i*sizeof pixels,0,0};
  DkImageRect rect={0,0,0,1280,720,1};
  dkCmdBufCopyBufferToImage(video.cmd,&src,&view,&rect,0);
  video.copy[i]=dkCmdBufFinishList(video.cmd);
 }
 DkSwapchainMaker m;dkSwapchainMakerDefaults(&m,video.dev,nwindowGetDefault(),targets,VIDEO_SLOTS);
 video.swap=dkSwapchainCreate(&m);if(video.swap){compositorInit();return 1;}
failed:videoClose();return 0;
}
static int videoPresent(U src[][1280],int verify){
 int slot=dkQueueAcquireImage(video.queue,video.swap);
 if((unsigned)slot>=VIDEO_SLOTS)return 0;
 if(video.busy[slot]&&dkFenceWait(&video.fence[slot],-1)!=DkResult_Success)return 0;
 if(compositor.inFlight&&slot==compositor.lastSlot)compositor.inFlight=0;
 if(compositor.direct){
  uploadPacket(slot);
  dkQueueSubmitCommands(video.queue,compositor.fast[slot]);
  compositor.fastFrames++;compositor.lastSlot=slot;compositor.inFlight=1;
 }else memcpy((u8*)dkMemBlockGetCpuAddr(video.upload)+slot*sizeof pixels,src,sizeof pixels);
 if(!compositor.direct)dkQueueSubmitCommands(video.queue,video.copy[slot]);
 dkQueueSignalFence(video.queue,&video.fence[slot],true);video.busy[slot]=1;
 if(verify){
  dkQueueWaitIdle(video.queue);
  DkMemBlock check=videoMemory(sizeof pixels,DkMemBlockFlags_CpuUncached);
  if(check){
   DkImageView view;dkImageViewDefaults(&view,&video.image[slot]);
   DkCopyBuf dst={dkMemBlockGetGpuAddr(check),0,0};
   DkImageRect rect={0,0,0,1280,720,1};
   dkCmdBufCopyImageToBuffer(video.cmd,&view,&rect,&dst,0);
   dkQueueSubmitCommands(video.queue,dkCmdBufFinishList(video.cmd));dkQueueWaitIdle(video.queue);
   FILE *f=fopen(compositor.direct?ROOT "direct.log":ROOT "gpu.log","w");
   if(f){
    U *a=dkMemBlockGetCpuAddr(check),*b=&src[0][0];int diff=0,rgb=0;
    for(int i=0;i<1280*720;i++){
     if(a[i]!=b[i])diff++;
     if((a[i]^b[i])&0xffffff){if(rgb<16)fprintf(f,"%d,%d %08x %08x\n",i%1280,i/1280,a[i],b[i]);rgb++;}
    }
    fprintf(f,"slot=%d diff=%d rgb=%d center=%08x vs %08x\n",slot,diff,rgb,a[360*1280+640],b[360*1280+640]);fclose(f);
    png_image im={.version=PNG_IMAGE_VERSION,.format=PNG_FORMAT_RGBA,.width=1280,.height=720};
    png_image_write_to_file(&im,compositor.direct?ROOT "direct.png":ROOT "gpu-check.png",0,a,0,NULL);
   }
   dkMemBlockDestroy(check);
  }
 }
 dkQueuePresentImage(video.queue,video.swap,slot);return 1;
}

