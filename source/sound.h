#include "fes_config.h"
#include <vorbis/vorbisfile.h>
typedef struct {unsigned char *buf;size_t len,pos;OggVorbis_File vf;SDL_AudioStream *stream;} Decoder;
typedef struct {Decoder d;MusicBus spec;ogg_int64_t start,end;int elapsed,length;U loops;} Track;
static Track tracks[4];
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
static unsigned char *takeMusicBytes(const char *key,U *size);
static int openDecoder(Decoder *d,const char *key,int music){
 char path[180];if(!pathFor(path,key,"ogg"))return 0;
 U size=0;d->buf=music?takeMusicBytes(key,&size):NULL;
 if(!d->buf)d->buf=asset_bytes(path,&size);
 d->len=size;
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
static SDL_atomic_t gain={102},albumOnce,albumEnd;
static int albumDraining; // callback-owned while the hook is installed
static void musicCallback(void *data,Uint8 *out,int len){
 memset(out,0,len);
 int level=SDL_AtomicGet(&gain),peak=0;
 for(int k=0;k<4;k++){
  Track *t=tracks+k;Decoder *d=&t->d;
  if(!d->stream||(!t->spec.to&&t->elapsed>=t->length))continue;
  for(int off=0;off<len;){
   Sint16 tmp[2048];int want=len-off;if(want>sizeof tmp)want=sizeof tmp;
   for(int tries=0;SDL_AudioStreamAvailable(d->stream)<want&&tries<64;tries++){
    ogg_int64_t left=t->end-ov_pcm_tell(&d->vf);
    if(left<=0&&k==0&&SDL_AtomicGet(&albumOnce)){
     if(!albumDraining){SDL_AudioStreamFlush(d->stream);albumDraining=1;}
     break;
    }
    if(left<=0){if(ov_pcm_seek(&d->vf,t->start))break;left=t->end-t->start;t->loops++;}
    char pcm[8192];int stride=ov_info(&d->vf,-1)->channels*2;
    if(left<=0)break;
    int n=ov_read(&d->vf,pcm,left>8192/stride?8192:(int)left*stride,0,2,1,NULL);
    if(n<=0||SDL_AudioStreamPut(d->stream,pcm,n))break;
   }
   int n=SDL_AudioStreamGet(d->stream,tmp,want);
   if(n<=0){
    if(!k&&albumDraining&&SDL_AtomicGet(&albumOnce))SDL_AtomicSet(&albumEnd,1);
    break;
   }
   Sint16 *v=(Sint16*)(out+off);
   for(int i=0;i<n/2;i++){
    int g=t->spec.to;
    if(t->elapsed<t->length){
     g=t->spec.from+(int)((long long)(g-t->spec.from)*t->elapsed/t->length);
     if(i&1)t->elapsed++;
    }
    int mix=v[i]+tmp[i]*level*g/12800;
    v[i]=mix>32767?32767:mix< -32768?-32768:mix;
    if(abs(v[i])>peak)peak=abs(v[i]);
   }
   off+=n;
  }
 }
 if(peak>64)SDL_AtomicSet(&audible,peak);
}
static Mix_Chunk *decodeSound(const char *key){
 Decoder d={0};if(!openDecoder(&d,key,0))return NULL;
 while(SDL_AudioStreamAvailable(d.stream)<16777216&&pump(&d)){}
 SDL_AudioStreamFlush(d.stream);int size=SDL_AudioStreamAvailable(d.stream);
 Uint8 *data=size>0?SDL_malloc(size):NULL;Mix_Chunk *c=NULL;
 if(data&&SDL_AudioStreamGet(d.stream,data,size)==size)c=Mix_QuickLoad_RAW(data,size);
 if(c)c->allocated=1;else SDL_free(data);
 closeDecoder(&d);return c;
}
static void saveMusicPosition(AudioPosition *pos,const MusicBus *bus){
 if(!audioReady)return;
 Mix_HookMusic(NULL,NULL);
 for(int i=0;i<4;i++){
  Track *t=tracks+i;
  if(!t->d.stream||memcmp(bus+i,&t->spec,sizeof t->spec))continue;
  long long queued=(long long)SDL_AudioStreamAvailable(t->d.stream)*ov_info(&t->d.vf,0)->rate/176400;
  pos->sample[i]=ov_pcm_tell(&t->d.vf)-queued;
  pos->elapsed[i]=t->elapsed;
 }
 Mix_HookMusic(musicCallback,NULL);
}
static void audioInit(void){
 capturePosition=saveMusicPosition;
 audioReady=SDL_Init(SDL_INIT_AUDIO)==0&&Mix_OpenAudio(44100,AUDIO_S16SYS,2,2048)==0;
 if(audioReady){Mix_AllocateChannels(SE_BASE+SE_LANES);Mix_Volume(-1,102);}
}
static void audioStopBgm(void){
 if(audioReady)Mix_HookMusic(NULL,NULL);
 for(int i=0;i<4;i++)closeDecoder(&tracks[i].d);
 albumDraining=0;SDL_AtomicSet(&albumOnce,0);SDL_AtomicSet(&albumEnd,0);
 memset(tracks,0,sizeof tracks);lastBgm[0]=0;
}
static long long loopTag(vorbis_comment *c,const char *name){
 const char *v=vorbis_comment_query(c,(char*)name,0);return v?strtoll(v,NULL,10):0;
}
static void syncMusic(const MusicBus *bus){
 if(!audioReady)return;
 int changed=0;
 for(int i=0;i<4;i++)if(memcmp(&tracks[i].spec,bus+i,sizeof *bus))changed=1;
 if(!changed)return;
 Mix_HookMusic(NULL,NULL);lastBgm[0]=0;
 for(int i=0;i<4;i++){
  Track *t=tracks+i;const MusicBus *v=bus+i;
  if(!memcmp(&t->spec,v,sizeof *v))continue;
  if(strcasecmp(t->spec.key,v->key)){
   closeDecoder(&t->d);t->loops=0;
   if(*v->key&&openDecoder(&t->d,v->key,1)){
    vorbis_comment *c=ov_comment(&t->d.vf,0);
    long long total=ov_pcm_total(&t->d.vf,-1),start=loopTag(c,"LOOPSTART"),end=loopTag(c,"LOOPEND"),len=loopTag(c,"LOOPLENGTH");
    t->start=start>=0&&start<total?start:0;
    if(!end&&len>0&&len<=total-t->start)end=t->start+len;
    t->end=end>t->start&&end<=total?end:total;
   }
  }
  t->spec=*v;t->elapsed=0;t->length=v->ticks*735;
 }
 Mix_HookMusic(musicCallback,NULL);
}
static void storyMusic(const MusicBus *bus){
 if(!restoreMusic){syncMusic(bus);return;}
 restoreMusic=0;audioStopBgm();syncMusic(bus);if(!audioReady)return;
 Mix_HookMusic(NULL,NULL);
 for(int i=0;i<4;i++){
  Track *t=tracks+i;long long pos=restorePosition.sample[i];
  if(!t->d.stream)continue;
  if(pos>0&&pos<t->end)ov_pcm_seek(&t->d.vf,pos);
  if((unsigned)restorePosition.elapsed[i]<=(unsigned)t->length)t->elapsed=restorePosition.elapsed[i];
 }
 Mix_HookMusic(musicCallback,NULL);
}
static void audioPlayBgm(const char *key){
 if(!audioReady||(*key&&!strcasecmp(key,lastBgm)))return;
 MusicBus bus[4]={0};snprintf(bus->key,sizeof bus->key,"%s",key);bus->from=bus->to=100;
 syncMusic(bus);strcpy(lastBgm,bus->key);
}
// Channel zero is dedicated to speech. Count stereo S16 frames even through pauses.
static SDL_atomic_t mixedFrames;
static int voiceTracked;
static void SDLCALL voiceMeter(int channel,void *stream,int bytes,void *ctx){
 (void)channel;(void)stream;(void)ctx;
 SDL_AtomicAdd(&mixedFrames,bytes/4);
}
static int beginVoiceChannel(void){
 Mix_Volume(0,roleGain(lastVoice,0,0));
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
 if(*key&&roleGain(key,0,0)&&(voiceChunk=takeVoice(key))){
  snprintf(lastVoice,sizeof lastVoice,"%s",key);pendingVoice=defer;
  if(!defer&&beginVoiceChannel())voiceStart=SDL_GetTicks();
 }
}
static void audioPlayVoice(const char *key){prepareVoice(key,0);}
static Mix_Chunk *effectClips[SE_LANES];
static int effectLevels[SE_LANES];
static void refreshEffects(void){
 for(int i=0;i<SE_LANES;i++)
  Mix_Volume(SE_BASE+i,configLevel(CFG_SE)*(effectLevels[i]?effectLevels[i]-1:100)/100);
}
static unsigned storyEffects(int stop){
 if(!audioReady)return 0;
 unsigned played=0;
 for(int i=0;i<SE_LANES;i++){
  EffectCue *e=effects+i;int ch=SE_BASE+i;
  if(stop||e->gain)effectLevels[i]=stop?0:e->gain;
  if(!stop&&!e->action)continue;
  Mix_HaltChannel(ch);
  if(effectClips[i])Mix_FreeChunk(effectClips[i]);
  effectClips[i]=NULL;
  if(stop||e->action<0)continue;
  effectClips[i]=decodeSound(e->key);
  if(effectClips[i]){
   Mix_Volume(ch,configLevel(CFG_SE)*(effectLevels[i]?effectLevels[i]-1:100)/100);
   if(Mix_PlayChannel(ch,effectClips[i],e->loop?-1:0)==ch)played|=1u<<i;
  }
 }
 refreshEffects();return played;
}
static void audioQuit(void){
 storyEffects(1);
 audioStopVoice();audioStopBgm();
 if(audioReady){
  Mix_HaltChannel(1);for(int i=0;i<3;i++)if(sounds[i])Mix_FreeChunk(sounds[i]);
  Mix_CloseAudio();audioReady=0;
 }
}
