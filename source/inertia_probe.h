extern void nx_parallel(int);
static void inertiaProbe(void){
 FILE *in=fopen(ROOT "inertia.probe","r");if(!in)return;
 FILE *f=fopen(ROOT "inertia.log","w");if(!f){fclose(in);return;}
 char line[256],fields[8][64];int id=0;
 for(;id<2;id++){
  if(!fgets(line,sizeof line,in))break;
  parseMotionFields(line,fields);
  if(nx_profile(id,ROOT "rig-test/",fields)!=1||!nx_shoulders(id,0,0,1))break;
 }
 fclose(in);
 if(id==2){
  nx_idle(1);
  float ticks[]={0,4,8,12,60,60};
  for(int j=0;j<6;j++){
   nx_parallel(j!=4);
   for(int y=0;y<720;y++)for(int x=0;x<1280;x++)pixels[y][x]=0xffeddaca;
   for(int i=0;i<2;i++){
    float a=i?1:-1;
    nx_shoulders(i,j?1:-1,j?a:-a,1);
    nx_draw(i,ticks[j],0,&pixels[0][0],i?900:350,0,0,2);
   }
   panelShot("inertia",0,j);
   fprintf(f,"shot=%d crc=%08x\n",j,crc32(0,(Bytef*)pixels,sizeof pixels));fflush(f);
  }
  for(int i=0;i<2;i++){
   nx_shoulders(i,-1,0,1);
   nx_draw(i,64,0,&pixels[0][0],i?900:350,0,0,2);
  }
  for(int y=0;y<720;y++)for(int x=0;x<1280;x++)pixels[y][x]=0xffeddaca;
  for(int i=0;i<2;i++){
   nx_shoulders(i,1,0,1);
   nx_draw(i,68,0,&pixels[0][0],i?900:350,0,0,2);
  }
  panelShot("inertia",0,6);
  for(int pass=0;pass<4;pass++){
   int mode=pass==0||pass==3;
   nx_parallel(mode);
   for(int i=0;i<2;i++)nx_shoulders(i,0,0,0);
   Uint64 total=0;
   for(int n=-2;n<24;n++){
    Uint64 start=SDL_GetPerformanceCounter();
    for(int i=0;i<2;i++)nx_draw(i,80+n*4+i*30,0,&pixels[0][0],i?900:350,0,0,2);
    if(n>=0)total+=SDL_GetPerformanceCounter()-start;
   }
   fprintf(f,"pair parallel=%d mean_ms=%.3f\n",mode,1000.*total/SDL_GetPerformanceFrequency()/24);fflush(f);
  }
 }
 nx_idle(idleEnabled);
 for(int i=0;i<2;i++)nx_model(i,NULL,NULL,NULL);
 fprintf(f,"done=%d\n",id);fclose(f);
}
