static void profileProbe(void){
 FILE *f=fopen(ROOT "profile.probe","rb");if(!f)return;fclose(f);
 f=fopen(ROOT "profile.log","w");if(!f)return;
 char fields[8][64];parseMotionFields("stMizu01,f,0,1,g,,0,",fields);
 int ok=1;
 for(int j=0;j<4;j++){
  fields[4][0]=j?'a':'g';
  int loaded=nx_profile(0,ROOT "profile-test/",fields);
  int frame[]={0,1,310,320};float lip[]={0,1,.5f,0};
  memset(pixels,0,sizeof pixels);
  if(loaded)nx_draw(0,frame[j],lip[j],&pixels[0][0],640,0,0,1);
  int x0=1280,y0=720,total=0;
  for(int y=0;y<720;y++)for(int x=0;x<1280;x++)if(pixels[y][x]){
   if(x<x0)x0=x;
   if(y<y0)y0=y;
   total++;
  }
  double eye=nx_variable(0,"face_eye_open"),cheek=nx_variable(0,"face_cheek"),mouth=nx_variable(0,"face_mouth"),talk=nx_variable(0,"face_talk");
  fprintf(f,"loaded=%d frame=%d code=%s eye=%.2f cheek=%.2f mouth=%.2f talk=%.2f pixels=%d at=%d,%d\n",loaded,frame[j],fields[4],eye,cheek,mouth,talk,total,x0,y0);fflush(f);
  if(!loaded||!total||eye!=(j==0?20:j==2?15:0)||cheek!=0||mouth!=(j?0:24)||talk!=(j==1?5:j==2?2:0))ok=0;
 }
 if(ok){
  static Page page;
  strcpy(page.motion[0],"stMizu01,f,0,1,a,,0,");
  active[0]=1;pendingTrack[0].count=2;
  strcpy(pendingTrack[0].key[0].motion,"stMizu01,f,0,1,g,,0,");
  strcpy(pendingTrack[0].key[1].motion,page.motion[0]);pendingTrack[0].key[1].at=60;
  beginActing(&page,1000,1);advanceActing(1999);double from=nx_variable(0,"face_mouth");
  advanceActing(2000);double to=nx_variable(0,"face_mouth");
  fprintf(f,"timed mouth=%.0f -> %.0f\n",from,to);ok=from==24&&to==0;
  active[0]=0;memset(sequence,0,sizeof sequence);memset(pendingTrack,0,sizeof pendingTrack);
 }
 nx_model(0,NULL,NULL,NULL);fprintf(f,"pass=%d\n",ok);fclose(f);
}
