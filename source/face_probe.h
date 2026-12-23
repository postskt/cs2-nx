static void faceProbe(void){
 FILE *f=fopen(ROOT "face.probe","rb");if(!f)return;fclose(f);
 f=fopen(ROOT "face.log","w");if(!f)return;
 int wasEye=eyesOn,wasLip=lipsOn;eyesOn=lipsOn=1;
 static Page page;int pairs=0,voices=0,tracks=0;
 for(int n=1;n<=1500&&pairs!=6;n++){
  if(advance(&page)!=1)break;
  if(!*page.voice)continue;
  voices++;int kind=loadLip(page.voice);tracks+=kind==2;
  if(!kind)continue;
  int count=0;for(int i=0;i<5;i++)count+=!!page.motion[i][0];
  if(count<2)continue;
  prepareActors(&page);bindFaces(&page);
  if(speaker<0||!rig[speaker]||pairs&(1<<speaker))continue;
  int actor=speaker;
  const char *face=actors[actor].layer[2];
  if(!*face||!strchr(rig[actor]->blinkable,face[strlen(face)-1]))continue;
  tick=601;duration=0;stage(&page);
  int hits=0,errors=0;
  for(int test=0;test<6;test++){
   talk[actor]=test%3;eye[actor]=test/3;
   if(refreshFaces(&page,1<<actor)){
    hits++;U sum=crc32(0,(Bytef*)pixels,sizeof pixels);
    stage(&page);if(sum!=crc32(0,(Bytef*)pixels,sizeof pixels))errors++;
   }else stage(&page);
  }
  fprintf(f,"region checks=%d mismatches=%d\n",hits,errors);
  talk[actor]=eye[actor]=0;tick=0;stage(&page);
  audioPlayVoice(page.voice);
  U changes=0,frames=0,wrong=0,blinks=0;
  int prev=0;
  while(audioReady&&Mix_Playing(0)&&SDL_GetTicks()-voiceStart<7000){
   U now=SDL_GetTicks();
   if(updateFaces(now,1))stage(&page);
   if(talk[actor]!=prev){changes++;prev=talk[actor];}
   if(eye[actor])blinks++;
   if(talk[actor==1?2:1])wrong++;
   frames++;SDL_Delay(10);
  }
  updateFaces(SDL_GetTicks(),0);
  fprintf(f,"live samples=%u changes=%u other=%u end=%d blinks=%u\n",frames,changes,wrong,talk[actor],blinks);
  audioStopVoice();audioPlayVoice(page.voice);
  fprintf(f,"page=%d speaker=%d key=%s samples=%u mixer=%d\n",n,actor,page.voice,(unsigned)samples,audioReady&&Mix_Playing(0));
  for(int mode=0;mode<4;mode++){
   memset(eye,0,sizeof eye);memset(talk,0,sizeof talk);
   if(mode==3)updateFaces(1810-actor*853,0);
   else if(mode){
    for(U j=0;j<samples;j++){
     updateFaces(voiceStart+(j*1000+59)/60,1);
     if(talk[actor]==mode)break;
    }
    memset(eye,0,sizeof eye);
   }
   stage(&page);
   char path[160];snprintf(path,sizeof path,ROOT "face-%d-%d.png",actor,mode);
   png_image im={.version=PNG_IMAGE_VERSION,.format=PNG_FORMAT_RGBA,.width=1280,.height=720};
   png_image_write_to_file(&im,path,0,pixels,0,NULL);
   fprintf(f,"mode=%d eye=%d mouth=%d other=%d\n",mode,eye[actor],talk[actor],talk[actor==1?2:1]);fflush(f);
  }
  // Exercise intermediate eyelids and expression interpolation on both actors.
  char *suffix=actors[actor].layer[2]+strlen(face)-1;
  char original=*suffix;
  *suffix='a';trackExpression(actor,0);
  for(int m=0;m<6;m++){
   if(m==3){*suffix='c';trackExpression(actor,5000);}
   U times[]={1680,1770,1810,5000,5075,5150};
   updateFaces(m<3?times[m]-actor*853:times[m],0);
   for(int j=0;j<5;j++)if(m>=3||j!=actor)eye[j]=0;
   stage(&page);
   panelShot("expression",actor,m);
   fprintf(f,"pose=%c original=%c eye=%d mix=%d crc=%08lx\n",*suffix,original,eye[actor],fades[actor].mix,crc32(0,(Bytef*)pixels,sizeof pixels));
  }
  *suffix=original;memset(fades,0,sizeof fades);
  eyesOn=lipsOn=0;updateFaces(1810-actor*853,1);
  fprintf(f,"disabled=%d ",eye[actor]+talk[actor]);
  samples=0;pcmEnvelope();int peak=0;
  for(size_t q=0;q<samples;q++)if(mouth[q]>peak)peak=mouth[q];
  fprintf(f,"pcm=%u peak=%d\n",(unsigned)samples,peak);
  eyesOn=lipsOn=1;
  pairs|=1<<actor;
  if(pairs==6)break;
 }
 fprintf(f,"done voices=%d lpb=%d mask=%d\n",voices,tracks,pairs);fclose(f);
 eyesOn=wasEye;lipsOn=wasLip;audioStopVoice();memset(nums,0,sizeof nums);memset(strings,0,sizeof strings);answerForm(0);initVM();initNames();
 memset(active,0,sizeof active);speaker=-1;live=animated=0;samples=0;
}
