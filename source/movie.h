#define PL_MPEG_IMPLEMENTATION
#include "pl_mpeg.h"
static PadState *moviePad;
static Framebuffer *movieFB;
static int movieGPU,movieDirty,movieQuit;
static U *movieRGBA;
static int movieLimit,movieSamples;
static SDL_AudioStream *movieStream;
static SDL_mutex *movieLock;
static void moviePCM(void *ctx,Uint8 *out,int n){
 memset(out,0,n);SDL_LockMutex(movieLock);
 SDL_AudioStreamGet(movieStream,out,n);SDL_UnlockMutex(movieLock);
}
static void movieAudio(plm_t *p,plm_samples_t *s,void *ctx){
 movieSamples+=s->count;
 SDL_LockMutex(movieLock);
 if(SDL_AudioStreamAvailable(movieStream)<44100*4)
  SDL_AudioStreamPut(movieStream,s->interleaved,s->count*2*sizeof(float));
 SDL_UnlockMutex(movieLock);
}
static void movieVideo(plm_t *p,plm_frame_t *frame,void *ctx){
 int w=frame->width,h=frame->height;if(w<=0||h<=0||w>1280||h>768)return;
 plm_frame_to_rgba(frame,(uint8_t*)movieRGBA,w*4);
 int dw=1280,dh=h*1280/w;if(dh>720){dh=720;dw=w*720/h;}
 int columns[1280];for(int x=0;x<dw;x++)columns[x]=x*w/dw;
 for(int y=0;y<dh;y++){
  U *dst=&pixels[(720-dh)/2+y][(1280-dw)/2];
  if(y&&y*h/dh==(y-1)*h/dh){memcpy(dst,dst-1280,dw*4);continue;}
  const U *src=movieRGBA+y*h/dh*w;
  for(int x=0;x<dw;x++)dst[x]=src[columns[x]]|0xff000000;
 }
 movieDirty=1;
}
static void playMovie(const char *arg){
 char key[96],path[180];
 if(sscanf(arg,"%95s",key)!=1)return;
 if(!strcmp(key,"play")||!strcmp(key,"0")){
  if(sscanf(arg,"%*s %95s",key)!=1)return;
 }
 char *dot=strrchr(key,'.');if(dot)*dot=0;
 if(movieQuit||!pathFor(path,key,"mpg"))return;
 plm_t *p=plm_create_with_filename(path);if(!p)return;
 if(!plm_has_headers(p)||plm_get_width(p)>1280||plm_get_height(p)>768||plm_get_width(p)<=0||plm_get_height(p)<=0||plm_get_framerate(p)<=0){plm_destroy(p);return;}
 movieRGBA=calloc(1280*768,4);if(!movieRGBA){plm_destroy(p);return;}
 movieSamples=0;storyEffects(1);audioStopVoice();audioStopBgm();memset(pixels,0,sizeof pixels);movieDirty=0;
 plm_set_video_decode_callback(p,movieVideo,NULL);
 if(audioReady&&plm_get_num_audio_streams(p)&&plm_get_samplerate(p)>0){
  movieLock=SDL_CreateMutex();
  if(movieLock)movieStream=SDL_NewAudioStream(AUDIO_F32SYS,2,plm_get_samplerate(p),AUDIO_S16SYS,2,44100);
 }
 if(movieStream){
  plm_set_audio_lead_time(p,.10);plm_set_audio_decode_callback(p,movieAudio,NULL);
  Mix_HookMusic(moviePCM,NULL);
 }else plm_set_audio_enabled(p,0);
 compositor.direct=0;
 U last=SDL_GetTicks(),lastFrame=last;int shown=0;
 while(!plm_has_ended(p)&&(!movieLimit||shown<movieLimit)){
  if(!appletMainLoop()){movieQuit=1;break;}
  padUpdate(moviePad);u64 down=padGetButtonsDown(moviePad);
  if(down&HidNpadButton_Plus){movieQuit=1;break;}
  if(down&(HidNpadButton_A|HidNpadButton_B|HidNpadButton_Minus))break;
  U now=SDL_GetTicks();if(now-lastFrame>4000)break;
  if(now==last){SDL_Delay(1);continue;}
  // Avoid decoding and discarding many frames during first-use shader compilation.
  U delta=now-last;
  double step=1.0/plm_get_framerate(p);
  plm_decode(p,fmin(delta*.001,step));last=now;
  if(!movieDirty){SDL_Delay(2);continue;}
  movieDirty=0;lastFrame=now;shown++;
  if(movieGPU){if(!videoPresent(pixels,0))break;}
  else{
   u32 stride;u8 *out=framebufferBegin(movieFB,&stride);
   for(int y=0;y<720;y++)memcpy(out+y*stride,pixels[y],1280*4);
   framebufferEnd(movieFB);
  }
 }
 if(movieStream){Mix_HookMusic(NULL,NULL);SDL_FreeAudioStream(movieStream);movieStream=NULL;}
 if(movieLock){SDL_DestroyMutex(movieLock);movieLock=NULL;}
 FILE *probe=fopen(ROOT "flow.probe","rb");
 if(probe||movieLimit){if(probe)fclose(probe);FILE *log=fopen(ROOT "movie.log","a");if(log){fprintf(log,"%s frames=%d audio=%d end=%d samples=%d width=%d height=%d\n",key,shown,plm_get_num_audio_streams(p),plm_has_ended(p),movieSamples,plm_get_width(p),plm_get_height(p));fclose(log);}}
 free(movieRGBA);plm_destroy(p);
}
