#include "shoulder_probe.h"
#include "inertia_probe.h"
static void rigProbe(void){
 inertiaProbe();
 shoulderProbe();
 FILE *f=fopen(ROOT "rig.probe","rb");if(!f)return;
 char cmd[256];if(!fgets(cmd,sizeof cmd,f)){fclose(f);return;}char voice[96]={0};fscanf(f,"%95s",voice);fclose(f);
 char fields[8][64];parseMotionFields(cmd,fields);
 f=fopen(ROOT "rig.log","w");if(!f)return;
 U sums[7]={0};int ok=1;
 for(int j=0;j<7;j++){
  strcpy(fields[4],j==1?"g":"a");
  strcpy(fields[3],j==6?"0":"1");
  int loaded=nx_profile(0,ROOT "rig-test/",fields);
  fprintf(f,"loaded=%d pose=%s\n",loaded,fields[4]);fflush(f);
  nx_shoulders(0,0,0,1);
  if(!loaded){ok=0;break;}
  for(int y=0;y<720;y++)for(int x=0;x<1280;x++)pixels[y][x]=0xffeddaca;
  nx_draw(0,j<3?j:(j<=4?311:331),j==4||j==5,&pixels[0][0],640,0,0,1);
  sums[j]=crc32(0,(Bytef*)pixels,sizeof pixels);
  fprintf(f,"eye=%.2f talk=%.2f cheek=%.2f crc=%08x\n",nx_variable(0,"face_eye_open"),nx_variable(0,"face_talk"),nx_variable(0,"face_cheek"),sums[j]);fflush(f);
  panelShot("rig",0,j);
 }
 if(ok&&*voice){
  int oldSpeaker=speaker; speaker=0;
  int track=loadLip(voice); audioPlayVoice(voice); pcmEnvelope();
  int opened=0,closed=0,changes=0,last=-1;
  fprintf(f,"voice=%s track=%d samples=%u\n",voice,track,(unsigned)samples);
  while(voiceChunk&&Mix_Playing(0)&&SDL_GetTicks()-voiceStart<12000){
   U now=SDL_GetTicks();updateFaces(now,1);
   if(talk[0]!=last){
    last=talk[0];changes++;
    for(int y=0;y<720;y++)for(int x=0;x<1280;x++)pixels[y][x]=0xffeddaca;
    nx_draw(0,(now-voiceStart)*.06f,last*.5f,&pixels[0][0],640,0,0,1);
    double v=nx_variable(0,"face_talk");
    fprintf(f,"ms=%u level=%d talk=%.2f\n",(unsigned)(now-voiceStart),last,v);
    if(v>=2&&!opened){panelShot("speech",0,1);opened=1;}
    if(v==0&&opened&&!closed){panelShot("speech",0,0);closed=1;}
   }
   SDL_Delay(8);
  }
  audioStopVoice();updateFaces(SDL_GetTicks(),0);samples=0;speaker=oldSpeaker;
  fprintf(f,"changes=%d open=%d closed=%d\n",changes,opened,closed);
  ok=opened&&closed&&changes>=3;
 }
 nx_model(0,NULL,NULL,NULL);
 fprintf(f,"pass=%d\n",ok&&sums[0]==sums[2]&&sums[0]!=sums[1]&&sums[1]==sums[3]&&sums[4]!=sums[3]&&sums[5]!=sums[0]&&sums[6]!=sums[0]);fclose(f);
}
