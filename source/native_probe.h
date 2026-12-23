extern double nx_variable(int,const char*);
static void nativeProbe(void){
 FILE *f=fopen(ROOT "native.probe","r");if(!f)return;fclose(f);
 f=fopen(ROOT "native.log","w");if(!f)return;
 const char *path=ROOT "native_test.psb",*cfg=ROOT "native_test.cfg";
 int ok=nx_model(0,path,cfg,"g")==1;
 fprintf(f,"loaded=%d\n",ok);fflush(f);
 int times[]={0,5,13,21,37,42,45},breath[]={0,5,13,5,5,10,13},faceVal[]={0,5,3,1,7,0,3};
 for(int j=0;j<7&&ok;j++){
  if(j==5||j==6)ok=nx_model(0,path,cfg,j==5?"":"g")==1;
  memset(pixels,0,sizeof pixels);nx_draw(0,times[j],.5f,&pixels[0][0],640,0,0,1);
  double a=nx_variable(0,"breath"),b=nx_variable(0,"face"),c=nx_variable(0,"mouth");
  int count=0;for(int y=0;y<720;y++)for(int x=0;x<1280;x++)count+=!!pixels[y][x];
  fprintf(f,"frame=%d breath=%.2f face=%.2f mouth=%.2f pixels=%d\n",times[j],a,b,c,count);
  if(!count||fabs(a-breath[j])>.001||fabs(b-faceVal[j])>.001||fabs(c-.5)>.001)ok=0;
 }
 nx_model(0,NULL,NULL,NULL);fprintf(f,"pass=%d\n",ok);fclose(f);
}
