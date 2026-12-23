// Optional cold-cache benchmark. Run before other probes and normal VM playback.
static void castProbe(void){
 FILE *f=fopen(ROOT "cast.probe","rb");if(!f)return;fclose(f);
 f=fopen(ROOT "cast.log","w");if(!f)return;
 static Page p,old;int cases=0,which[3];U sums[3];
 for(int n=1;n<2001&&cases<3;n++){
  old=p;if(advance(&p)!=1)break;
  if(!portraitChanged(&old,&p))continue;
  int actorsHere=0;for(int i=0;i<5;i++)actorsHere+=!!(*p.motion[i]||*p.fg[i]);
  if(actorsHere<2)continue;
  prepareActors(&p);bindFaces(&p);if(animated||live<2)continue;
  tick=duration=600;stage(&p);
  U ref=0;
  for(int pass=0;pass<3;pass++){
   for(int i=0;i<96;i++)free(sprites[i].t.data);
   memset(sprites,0,sizeof sprites);used=0;
   U hits=warm.hits,start=SDL_GetTicks();
   if(pass)warmCast(&p);
   if(pass==2&&warm.thread){
    SDL_LockMutex(warm.lock);
    while(oldestWarm(WQueued)||oldestWarm(WBusy))
     if(SDL_CondWaitTimeout(warm.changed,warm.lock,2000))break;
    SDL_UnlockMutex(warm.lock);
   }
   U begin=SDL_GetTicks();stage(&p);U end=SDL_GetTicks();
   U sum=crc32(0,(Bytef*)pixels,sizeof pixels);if(!pass)ref=sum;
   fprintf(f,"page=%d actors=%d mode=%d preload_ms=%u render_ms=%u hits=%u crc=%08x match=%d\n",n,live,pass,begin-start,end-begin,warm.hits-hits,sum,ref==sum);
   fflush(f);
  }
  which[cases]=n;sums[cases++]=ref;
 }
 // Replay from the actual preceding page. No future layer names are supplied.
 memset(nums,0,sizeof nums);memset(strings,0,sizeof strings);answerForm(0);initVM();initNames();
 memset(&p,0,sizeof p);
 for(int n=1,k=0;k<cases&&n<=which[k];n++){
  if(n!=which[k]){if(advance(&p)!=1)break;continue;}
  for(int i=0;i<96;i++)free(sprites[i].t.data);
  memset(sprites,0,sizeof sprites);used=0;
  U hits=warm.hits;predictCast(&p);SDL_Delay(800);
  if(advance(&p)!=1)break;
  U begin=SDL_GetTicks();warmCast(&p);prepareActors(&p);bindFaces(&p);stage(&p);
  U end=SDL_GetTicks(),sum=crc32(0,(Bytef*)pixels,sizeof pixels);
  fprintf(f,"prediction page=%d dwell_ms=800 prepare_render_ms=%u hits=%u match=%d\n",n,end-begin,warm.hits-hits,sum==sums[k]);
  k++;
 }
 if(warm.thread)SDL_LockMutex(warm.lock);
 U peak=warm.peak;
 if(warm.thread)SDL_UnlockMutex(warm.lock);
 fprintf(f,"cases=%d issued=%u hits=%u joins=%u stolen=%u peak=%u\n",cases,warm.issued,warm.hits,warm.joins,warm.stolen,peak);fclose(f);
 memset(active,0,sizeof active);memset(rig,0,sizeof rig);live=animated=tick=duration=0;speaker=-1;
 memset(nums,0,sizeof nums);memset(strings,0,sizeof strings);answerForm(0);initVM();initNames();
}
