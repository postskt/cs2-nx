// Offline playback check with the same MPEG decoder and callbacks as the runtime.
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <math.h>
#define PL_MPEG_IMPLEMENTATION
#include "source/pl_mpeg.h"
static int frames,samples;
static uint8_t *rgba;
static void video(plm_t *p,plm_frame_t *f,void *ctx){
 if(!f->width||!f->height||f->width>1280||f->height>768)exit(3);
 if(!frames)plm_frame_to_rgba(f,rgba,f->width*4);
 frames++;
}
static void audio(plm_t *p,plm_samples_t *s,void *ctx){samples+=s->count;}
int main(int argc,char **argv){
 int failed=0;rgba=malloc(1280*768*4);if(!rgba||argc<2)return 2;
 for(int i=1;i<argc;i++){
  plm_t *p=plm_create_with_filename(argv[i]);
  if(!p||!plm_has_headers(p))return 2;
  frames=samples=0;
  int w=plm_get_width(p),h=plm_get_height(p),hz=plm_get_samplerate(p);
  double fps=plm_get_framerate(p);if(fps<=0)return 3;
  plm_set_video_decode_callback(p,video,NULL);
  if(hz>0)plm_set_audio_decode_callback(p,audio,NULL);else plm_set_audio_enabled(p,0);
  int stalled=0;
  while(!plm_has_ended(p)&&stalled<120){
   int old=frames;plm_decode(p,1.0/fps);
   stalled=frames==old?stalled+1:0;
  }
  printf("%s %dx%d frames=%d fps=%.3f rate=%d audio=%.3fs video=%.3fs eof=%d\n",argv[i],w,h,frames,fps,hz,hz?samples/(double)hz:0,frames/fps,plm_has_ended(p));fflush(stdout);
  failed|=!frames||!plm_has_ended(p)||(plm_get_num_audio_streams(p)&&!samples);
  plm_destroy(p);
 }
 free(rgba);return failed;
}
