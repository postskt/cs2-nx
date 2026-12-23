#include <math.h>
typedef struct {char key[48];int code,id,hot,time,start,end,x,y;} FormPart;
#include "panel_events.h"
static struct {
 char base[48],sound[48];
 int id,axis[2][32],site[16],shift[16],front,cancel,buttons,tags,pins,age;
 int writes,store[32][3];
 FormPart tag[32],pin[16],button[16];
} layout;
static int formIndex(int code){
 for(int i=0;i<formCount;i++)if(formValues[i]==code)return i;
 return -1;
}
static void readLayout(void){
 memset(&reveal,0,sizeof reveal);
 memset(&layout,0,sizeof layout);layout.cancel=-999;
 FILE *f=fopen(ROOT "forms.txt","rb");if(!f)return;
 int active=0;char line[256],key[64];
 while(fgets(line,sizeof line,f)){
  if(sscanf(line,"[%63[^]]",key)==1){active=!strcasecmp(key,pendingForm);continue;}
  if(!active)continue;
  const char *s=guard(line);if(!s||!*s)continue;
  revealRecord(s);
  int a,b,c;
  if(sscanf(s,"basevar %47s %d %d",key,&a,&b)==3&&(unsigned)a<1024){
   strcpy(layout.base,key);layout.id=nums[a]+b;
  }else if(sscanf(s,"enter %d %d",&a,&b)==2&&(unsigned)a<1024){
   nums[a]=b;
  }else if(sscanf(s,"store %d %d %d",&a,&b,&c)==3&&(unsigned)b<1024&&layout.writes<32){
   int *record=layout.store[layout.writes++];record[0]=a;record[1]=b;record[2]=c;
  }else if(sscanf(s,"axis %d %d %d",&a,&b,&c)==3){
   if((unsigned)a<2&&(unsigned)b<32)layout.axis[a][b]=c;
  }else if(sscanf(s,"site %d %d",&a,&b)==2){
   if((unsigned)a<16&&(unsigned)b<32)layout.site[a]=b;
  }else if(sscanf(s,"shift %d %d",&a,&b)==2){
   if((unsigned)a<16)layout.shift[a]=b;
  }else if(sscanf(s,"base %47s %d",layout.base,&layout.id)==2||
           sscanf(s,"sound %47s",layout.sound)==1||sscanf(s,"front %d",&layout.front)==1||
           sscanf(s,"cancel %d",&layout.cancel)==1)continue;
  else{
   FormPart p={0};
   if(sscanf(s,"%15s %d %47s %d %d %d %d %d %d %d",key,&p.code,p.key,&p.id,&p.hot,&p.time,&p.start,&p.end,&p.x,&p.y)<5)continue;
   if(!strcmp(key,"tag")&&layout.tags<32)layout.tag[layout.tags++]=p;
   if(!strcmp(key,"pin")&&layout.pins<16&&(unsigned)p.code<16)layout.pin[layout.pins++]=p;
   if(!strcmp(key,"button")&&layout.buttons<16)layout.button[layout.buttons++]=p;
  }
 }
 fclose(f);
 if(!layout.base[0])return;
 Sprite *bg=sprite(layout.base,layout.id);
 if(!bg||!bg->t.data){layout.base[0]=0;return;}
 for(int i=0;i<layout.buttons;i++){
  Sprite *v=sprite(layout.button[i].key,layout.button[i].id);
  if(!v||!v->t.data){layout.base[0]=0;layout.buttons=0;return;}
 }
 for(int i=0;i<layout.buttons&&formCount<16;i++){
  int code=layout.button[i].code;
  if(code>=-4&&code<0&&formIndex(code)<0)formValues[formCount++]=code;
 }
}
static void formMoveSound(void){
 static Mix_Chunk *clip;static char key[48];
 if(!audioReady)return;
 if(layout.sound[0]&&strcmp(key,layout.sound)){
  if(clip){Mix_HaltChannel(1);Mix_FreeChunk(clip);}
  clip=decodeSound(layout.sound);strcpy(key,layout.sound);
  if(clip)Mix_VolumeChunk(clip,32);
 }
 if(clip&&layout.sound[0])Mix_PlayChannel(1,clip,0);else uiSound(0);
}
static int drawLayout(void){
 if(!layout.base[0])return 0;
 layer(layout.base,layout.id,0,0);
 int code=formValues[formPos],site=(unsigned)code<16?layout.site[code]:-1;
 int moving=0;
 for(int i=0;i<layout.tags;i++){
  FormPart p=layout.tag[i];
  layer(p.key,p.code==site&&code<layout.pins?p.hot:p.id,0,0);
 }
 for(int pass=0;pass<2;pass++)for(int i=layout.pins-1;i>=0;i--){
  FormPart p=layout.pin[i];int j=p.code;
  if((j==layout.front)!=pass||formIndex(j)<0)continue;
  int loc=layout.site[j],x=layout.axis[0][loc]+layout.shift[j],y=layout.axis[1][loc];
  if(code==j&&layout.age>=0&&layout.age<p.time){
   float angle=(p.start+(p.end-p.start)*(float)layout.age/p.time)*0.017453293f;
   x+=lroundf(p.x*cosf(angle));y+=lroundf(p.y*sinf(angle));moving=1;
  }
  layer(p.key,j==code?p.hot:p.id,x,y);
 }
 for(int i=0;i<layout.buttons;i++){
  FormPart p=layout.button[i];
  if(reveal.enabled&&reveal.code==p.code){reveal.button=p;continue;}
  if(p.code<0||formIndex(p.code)>=0)layer(p.key,p.code==code?p.hot:p.id,p.x,p.y);
 }
 layout.age=moving?layout.age+1:-1;
 return 1;
}
