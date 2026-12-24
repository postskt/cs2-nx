static void storyProbe(void){
 FILE *in=fopen(ROOT "story.probe","r");if(!in)return;
 FILE *f=fopen(ROOT "story.log","w");if(!f){fclose(in);return;}
 static Page page;int n=0,goal,seconds;
 while(fscanf(in,"%d%d",&goal,&seconds)==2&&goal>n&&goal<10000){
  if(n==goal-1){lookAhead(&page);predictCast(&page);SDL_Delay(1200);}
  while(n<goal&&advance(&page)==1){
   n++;
   if(n==goal-1){
    if(!live&&!*page.motion[1]){tick=10000;render(&page,n,1);}
    lookAhead(&page);predictCast(&page);SDL_Delay(1200);}
  }
  if(n!=goal)break;
  warmCast(&page);U before=SDL_GetTicks();cue(&page,1,0);
  tick=10000;duration=0;
  int i=0;while(i<5&&!active[i])i++;
  if(i==5)continue;
  fprintf(f,"page=%d model=%s rig=%d active=%d keys=%d voice=%s samples=%u cue_ms=%u\n",n,page.motion[i],storyRig[i],active[i],sequence[i].count,page.voice,(unsigned)samples,(unsigned)(SDL_GetTicks()-before));fflush(f);
  U *shots=malloc(4*sizeof pixels);
  int count=0,frames=0,last=-1,closed=0,opened=0,seen=0;
  int priorEye=-1;
  U start=SDL_GetTicks(),worst=0;
  do{
   U now=SDL_GetTicks();advanceActing(now);updateFaces(now,audioReady&&Mix_Playing(0));
   render(&page,n,1);
   int deferred=pendingVoice;startPageVoice();
   if(!frames){
    fprintf(f,"model_ms=%u bg_ms=%u actor_draw_ms=%u first_ms=%u deferred=%d requests=%u hits=%u wait_ms=%u voice_hits=%u bg_hits=%d\n",actorMs,backgroundMs,actorDrawMs,SDL_GetTicks()-now,deferred,nx_warm_stat(0),nx_warm_stat(1),nx_warm_stat(2),prefetch.voiceHits,prefetch.hits);
    fprintf(f,"compose_ms=%u mesh_ms=%u cache=%u\n",nx_warm_stat(3),nx_warm_stat(4),nx_warm_stat(5));
    if(deferred)start=voiceStart;
   }
   U dt=SDL_GetTicks()-now;if(dt>worst)worst=dt;
   int code=sequence[i].next;
   int eyeKey=(int)nx_variable(i,"rig_eye");
   int eyeChange=eyeKey!=priorEye;
   if(eyeChange){
    fprintf(f,"eye_change_ms=%u eye=%d key=%d\n",frames?now-start:0,eyeKey,code);
    priorEye=eyeKey;
   }
   if(!deferred&&storyRig[i]&&speaker==i&&Mix_Playing(0)){
    if(talk[i])opened++;else closed++;
   }
   int sample=storyRig[i]&&speaker==i&&samples&&!(seen&(1<<talk[i]));
   if(shots&&count<4&&(sample||eyeChange||code!=last||(count==3&&frames&&now-start>=(U)seconds*1000-150))){
    seen|=1<<talk[i];
    memcpy(shots+count*1280*720,pixels,sizeof pixels);
    fprintf(f,"shot=%d elapsed=%u key=%d eye=%.0f lip=%.0f talk=%d draw_ms=%u\n",count,(unsigned)(frames?now-start:0),code,nx_variable(i,"rig_eye"),nx_variable(i,"rig_lip"),talk[i],(unsigned)dt);count++;last=code;
   }
   frames++;
  }while(storyRig[i]&&SDL_GetTicks()-start<(U)seconds*1000);
  fprintf(f,"frames=%d elapsed=%u worst_ms=%u voiced_open=%d voiced_rest=%d\n",frames,(unsigned)(SDL_GetTicks()-start),(unsigned)worst,opened,closed);fflush(f);
  for(int j=0;j<count;j++){memcpy(pixels,shots+j*1280*720,sizeof pixels);panelShot("story",n,j);}
  free(shots);audioStopVoice();
 }
 fclose(in);fprintf(f,"done=%d\n",n);fclose(f);
 for(int i=0;i<5;i++)nx_model(i,NULL,NULL,NULL);
 audioStopBgm();memset(storyRig,0,sizeof storyRig);memset(sequence,0,sizeof sequence);
 memset(active,0,sizeof active);memset(rig,0,sizeof rig);
 live=animated=tick=duration=0;speaker=-1;
 memset(nums,0,sizeof nums);memset(strings,0,sizeof strings);answerForm(0);initVM();initNames();
}
