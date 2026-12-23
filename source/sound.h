#include <vorbis/vorbisfile.h>
typedef struct {unsigned char *buf;size_t len,pos;OggVorbis_File vf;SDL_AudioStream *stream;} Decoder;
static Decoder music;
static Mix_Chunk *sounds[3],*voiceChunk;
static int audioReady;
static char lastVoice[96],lastBgm[96];
static SDL_atomic_t audible;
static size_t memRead(void *dst,size_t size,size_t count,void *src){
 Decoder *d=src;if(!size)return 0;
 size_t max=(d->len-d->pos)/size;if(count>max)count=max;
 memcpy(dst,d->buf+d->pos,count*size);d->pos+=count*size;return count;
}
static int memSeek(void *src,ogg_int64_t off,int whence){
 Decoder *d=src;ogg_int64_t base=whence==SEEK_SET?0:whence==SEEK_END?d->len:d->pos;
 if(off< -base||off>(ogg_int64_t)d->len-base)return -1;
 d->pos=base+off;return 0;
}
static long memTell(void *src){return ((Decoder*)src)->pos;}
static void closeDecoder(Decoder *d){
 if(d->stream)SDL_FreeAudioStream(d->stream);
 if(d->buf){ov_clear(&d->vf);free(d->buf);}
 memset(d,0,sizeof *d);
}
static int openDecoder(Decoder *d,const char *key){
 char path[180];if(!pathFor(path,key,"ogg"))return 0;
 U size;d->buf=asset_bytes(path,&size);d->len=size;
 if(!d->buf)return 0;
 ov_callbacks cb={memRead,memSeek,NULL,memTell};
 if(ov_open_callbacks(d,&d->vf,NULL,0,cb)<0){free(d->buf);d->buf=NULL;return 0;}
 vorbis_info *info=ov_info(&d->vf,-1);
 if(info&&info->channels<=2)d->stream=SDL_NewAudioStream(AUDIO_S16SYS,info->channels,info->rate,AUDIO_S16SYS,2,44100);
 if(!d->stream){closeDecoder(d);return 0;}
 return 1;
}
static int pump(Decoder *d){
 char pcm[8192];int section;
 long n=ov_read(&d->vf,pcm,sizeof pcm,0,2,1,&section);
 return n>0&&SDL_AudioStreamPut(d->stream,pcm,n)==0;
}
static SDL_atomic_t gain={102};
static void musicCallback(void *data,Uint8 *out,int len){
 Decoder *d=data;memset(out,0,len);
 int loops=0;
 while(SDL_AudioStreamAvailable(d->stream)<len&&!loops){
  if(!pump(d)){if(ov_pcm_seek(&d->vf,0)||!pump(d))loops++;}
 }
 int n=SDL_AudioStreamGet(d->stream,out,len);
 Sint16 *v=(Sint16*)out;int peak=0,level=SDL_AtomicGet(&gain);
 for(int i=0;i<n/2;i++){v[i]=v[i]*level/128;if(abs(v[i])>peak)peak=abs(v[i]);}
 if(peak>64)SDL_AtomicSet(&audible,peak);
}
static Mix_Chunk *decodeSound(const char *key){
 Decoder d={0};if(!openDecoder(&d,key))return NULL;
 while(SDL_AudioStreamAvailable(d.stream)<16777216&&pump(&d)){}
 SDL_AudioStreamFlush(d.stream);int size=SDL_AudioStreamAvailable(d.stream);
 Uint8 *data=size>0?SDL_malloc(size):NULL;Mix_Chunk *c=NULL;
 if(data&&SDL_AudioStreamGet(d.stream,data,size)==size)c=Mix_QuickLoad_RAW(data,size);
 if(c)c->allocated=1;else SDL_free(data);
 closeDecoder(&d);return c;
}
static void audioInit(void){
 audioReady=SDL_Init(SDL_INIT_AUDIO)==0&&Mix_OpenAudio(44100,AUDIO_S16SYS,2,2048)==0;
 if(audioReady)Mix_Volume(-1,102);
}
static void audioStopBgm(void){
 if(audioReady)Mix_HookMusic(NULL,NULL);
 closeDecoder(&music);lastBgm[0]=0;
}
static void audioPlayBgm(const char *key){
 if(!audioReady||!strcasecmp(key,lastBgm))return;
 audioStopBgm();
 if(*key&&openDecoder(&music,key)){
  snprintf(lastBgm,sizeof lastBgm,"%s",key);
  Mix_HookMusic(musicCallback,&music);
 }
}
// Channel zero is dedicated to speech. Count stereo S16 frames even through pauses.
static SDL_atomic_t mixedFrames;
static int voiceTracked;
static void SDLCALL voiceMeter(int channel,void *stream,int bytes,void *ctx){
 (void)channel;(void)stream;(void)ctx;
 SDL_AtomicAdd(&mixedFrames,bytes/4);
}
static int beginVoiceChannel(void){
 SDL_AtomicSet(&mixedFrames,0);
 voiceTracked=Mix_RegisterEffect(0,voiceMeter,NULL,NULL);
 if(Mix_PlayChannel(0,voiceChunk,0)==0)return 1;
 if(voiceTracked)Mix_UnregisterEffect(0,voiceMeter);
 voiceTracked=0;return 0;
}
static int pendingVoice;
static void audioStopVoice(void){
 pendingVoice=0;voiceTracked=0;
 if(audioReady)Mix_HaltChannel(0);
 if(voiceChunk)Mix_FreeChunk(voiceChunk);
 voiceChunk=NULL;lastVoice[0]=0;
}
static U voiceStart;
static Mix_Chunk *takeVoice(const char *key);
static void prepareVoice(const char *key,int defer){
 if(!audioReady||!strcasecmp(key,lastVoice))return;
 audioStopVoice();
 if(*key&&(voiceChunk=takeVoice(key))){
  snprintf(lastVoice,sizeof lastVoice,"%s",key);pendingVoice=defer;
  if(!defer&&beginVoiceChannel())voiceStart=SDL_GetTicks();
 }
}
static void audioPlayVoice(const char *key){prepareVoice(key,0);}
static void audioQuit(void){
 audioStopVoice();audioStopBgm();
 if(audioReady){
  Mix_HaltChannel(1);for(int i=0;i<3;i++)if(sounds[i])Mix_FreeChunk(sounds[i]);
  Mix_CloseAudio();audioReady=0;
 }
}
