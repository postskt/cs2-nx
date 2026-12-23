extern int nx_shoulders(int,float,float,int);
static void shoulderProbe(void){
 FILE *in=fopen(ROOT "shoulder.probe","r");if(!in)return;
 FILE *log=fopen(ROOT "shoulder.log","w");if(!log){fclose(in);return;}
 char line[256],fields[8][64];int id=0;
 while(id<5&&fgets(line,sizeof line,in)){
  parseMotionFields(line,fields);
  if(nx_profile(0,ROOT "rig-test/",fields)!=1||!nx_shoulders(0,0,0,1)){fprintf(log,"failed %s",line);break;}
  float poses[][2]={{0,0},{1,0},{-1,0},{1,-1},{-1,1},{0,0}};
  for(int j=0;j<6;j++){
   nx_shoulders(0,poses[j][0],poses[j][1],1);
   for(int y=0;y<720;y++)for(int x=0;x<1280;x++)pixels[y][x]=0xffeddaca;
   nx_draw(0,0,0,&pixels[0][0],640,0,0,1);
   panelShot("shoulder",id,j);
  }
  for(int mode=0;mode<2;mode++){
   nx_shoulders(0,0,0,!mode);
   Uint64 begin=SDL_GetPerformanceCounter();
   for(int n=0;n<24;n++)nx_draw(0,n*5,0,&pixels[0][0],640,0,0,1);
   fprintf(log,"actor=%s mesh=%d mean_ms=%.3f\n",fields[0],mode,1000.*(SDL_GetPerformanceCounter()-begin)/SDL_GetPerformanceFrequency()/24);
   fflush(log);
  }
  nx_model(0,NULL,NULL,NULL);id++;
 }
 fprintf(log,"done=%d\n",id);fclose(log);fclose(in);
}
