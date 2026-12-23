static void panelShot(const char *key,int run,int step){
 char path[160];snprintf(path,sizeof path,ROOT "panel-%s-%d-%d.png",key,run,step);
 for(int y=0;y<720;y++)for(int x=0;x<1280;x++)pixels[y][x]|=0xff000000;
 png_image im={.version=PNG_IMAGE_VERSION,.format=PNG_FORMAT_RGBA,.width=1280,.height=720};
 png_image_write_to_file(&im,path,0,pixels,0,NULL);
}
static void chartProbe(FILE *log,int run,int step){
 if(!readChart()){fprintf(log,"chart unavailable\n");return;}
 int i=run%chart.count;
 drawChart(i);panelShot("chart",run,step);playChart(i);
 fprintf(log,"chart %s id=%d focus=%d voice=%s channel=%d\n",chart.key,chart.id[i],i,lastVoice,audioReady&&Mix_Playing(0));
 audioStopVoice();
}
static void revealProbe(FILE *log,int run){
 beginReveal();
 if(!reveal.enabled){fprintf(log,"reveal unavailable\n");return;}
 for(int i=0;i<10;i++){
  drawReveal(reveal.end[i]-reveal.length[i]/2);
  if((!run&&i>=3)||i==4)panelShot("intro",run,i);
 }
 fprintf(log,"intro %s ticks=%d cue=%s decoded=%d mask=%d\n",reveal.actor,reveal.end[9],reveal.cue,!!reveal.clip,sprite(reveal.mask,0)&&sprite(reveal.mask,0)->t.data);
 finishReveal();
}

// Opt-in replay of a pending choice. Only navigate the panel, never write a slot.
static u64 panelCheck(int *step,int state){
 static int frames,phase=-1,shots;
 if(state!=2){*step=0;return 0;}
 if(reveal.enabled){
  if(reveal.phase>=0&&reveal.phase!=phase){phase=reveal.phase;shots|=1<<phase;}
  frames++;return 0;
 }
 if(fadeAt<fadeFrames)return 0;
 switch((*step)++){
 case 1:
  if(formIndex(-4)!=formCount-1||formPos!=0){*step=0;return 0;}
  return HidNpadButton_Left;
 case 2:
  if(formValues[formPos]!=-4){*step=0;return 0;}
  return HidNpadButton_A;
 case 3:
  if(screen!=GRAPH){*step=0;return 0;}
  return HidNpadButton_Right;
 case 4:return HidNpadButton_A;
 case 5:{
  panelShot("live",0,focus);
  FILE *f=fopen(ROOT "resume.log","w");
  if(f){fprintf(f,"frames=%d phases=%x focus=%d voice=%s playing=%d\n",frames,shots,focus,lastVoice,audioReady&&Mix_Playing(0));fclose(f);}
  return HidNpadButton_B;
 }
 default:{
  FILE *f=fopen(ROOT "resume.log","a");
  if(f){fprintf(f,"return=%s screen=%d state=%d\n",pendingForm,screen,state);fclose(f);}
  *step=0;return 0;
 }
 }
}
