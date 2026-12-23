static int formCount,formPos,formValues[16];
static U formLabels[16][80];
#include "form_layout.h"
#include "reveal.h"
#include "panel_probe.h"
static int readForm(void){
 formCount=formPos=0;
 FILE *f=fopen(ROOT "choices.txt","rb");if(!f)return 0;
 char line[512];
 while(formCount<16&&fgets(line,sizeof line,f)){
  const char *s=guard(line);char key[64];int code,off=0;
  if(!s||sscanf(s,"%63s %d %n",key,&code,&off)!=2||!off||strcasecmp(key,pendingForm))continue;
  line[strcspn(line,"\r\n")]=0;
  decode((const unsigned char*)s+off,formLabels[formCount],80);
  formValues[formCount++]=code;
 }
 fclose(f);if(formCount)readLayout();return formCount;
}
static int openForm(void){
 audioStopVoice();
 if(!readForm()){answerForm(0);return -1;}
 if(reveal.enabled)beginReveal();
 if(!reveal.enabled)transition(18,0);
 return 2;
}
static int resumePage(const Page *page,int num){
 pendingVar=-1;pendingForm[0]=0;
 if(num>=0)return 1;
 if(!pc)return -1;
 Page resume=*page;pc--;
 int result=advance(&resume)==2?openForm():-1;
 if(result==2&&(unsigned)restoreCursor<(unsigned)formCount)formPos=restoreCursor;
 restoreCursor=-1;return result;
}
static void drawForm(void){
 memset(pixels,0,sizeof pixels);
 if(drawLayout())return;
 layer("titlepe",2,0,0);
 int first=(formPos/6)*6;
 for(int j=first;j<formCount&&j<first+6;j++){
  int y=105+74*(j-first),selected=j==formPos;
  for(int v=0;v<59;v++)for(int u=0;u<472;u++)
   blend(404+u,y+v,selected?0x985621:0xffffff,235);
  draw(formLabels[j],470,y+40,27,selected?0xffffff:0x704127);
  if(selected)text32(U">",426,y+40,27,0xffffff);
 }
 label("A  SELECT",886,661);
}
static void routeProbe(void){
 FILE *f=fopen(ROOT "routes.probe","rb");if(!f)return;
 FILE *out=fopen(ROOT "routes.log","w");if(!out){fclose(f);return;}
 char line[256];int run=0;
 while(fgets(line,sizeof line,f)&&run<12){
  static Page p;memset(&p,0,sizeof p);memset(nums,0,sizeof nums);memset(strings,0,sizeof strings);
  answerForm(0);if(!initVM())break;initNames();
  char *cursor=line;int n=0,questions=0,r=-1;
  while(n<50000&&questions<64){
   r=advance(&p);if(r<=0)break;
   if(r==1){n++;continue;}
   if(!readForm()){r=-2;break;}
   if(reveal.enabled){
    chartProbe(out,run,1);revealProbe(out,run);continue;
   }
   if(!questions)chartProbe(out,run,0);
   char *end;long v=strtol(cursor,&end,10);
   if(end==cursor){r=-3;break;}cursor=end;
   for(formPos=0;formPos<formCount&&formValues[formPos]!=v;formPos++){}
   if(formPos>=formCount){r=-4;break;}
   int options=formCount;
   while(options&&formValues[options-1]<0)options--;
   if((!run&&(!questions||options==4))||options==2){
    layout.age=100;drawForm();
    for(int y=0;y<720;y++)for(int x=0;x<1280;x++)pixels[y][x]|=0xff000000;
    char path[128];snprintf(path,sizeof path,ROOT "route-%d-%d.png",options,run);
    png_image im={.version=PNG_IMAGE_VERSION,.format=PNG_FORMAT_RGBA,.width=1280,.height=720};
    png_image_write_to_file(&im,path,0,pixels,0,NULL);
   }
   answerForm(formValues[formPos]);questions++;
  }
  if(run<3)chartProbe(out,run,2);
  fprintf(out,"run=%d result=%d pages=%d choices=%d scene=%s pc=%u/%u\n",++run,r,n,questions,curScene,pc,count);fflush(out);
 }
 fclose(f);fclose(out);
 answerForm(0);memset(nums,0,sizeof nums);memset(strings,0,sizeof strings);initVM();initNames();
}
