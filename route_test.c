// Compile with gcc -O2 route_test.c -lz. Run in an isolated profile.
#include "source/runtime.h"
static void movie(const char *s){printf("movie %.48s\n",s);}
static int allowed(int v){
 FILE *f=fopen("choices.txt","rb");if(!f)return 0;
 char line[512],key[64];int code,found=0;
 while(fgets(line,sizeof line,f)){
  const char *s=guard(line);
  if(s&&sscanf(s,"%63s %d",key,&code)==2&&!strcasecmp(key,pendingForm)&&code==v){found=1;break;}
 }
 fclose(f);return found;
}
// Mirror the profile's automatic panel response without consuming a choice.
static int automaticPanel(void){
 FILE *f=fopen("forms.txt","rb");if(!f)return 0;
 int active=0,slot=-1,value=0,reply=0,code=0;
 char line[256],key[64];
 while(fgets(line,sizeof line,f)){
  if(sscanf(line,"[%63[^]]",key)==1){active=!strcasecmp(key,pendingForm);continue;}
  if(!active)continue;
  const char *s=guard(line);if(!s||!*s)continue;
  int a,b,c,d;
  if(sscanf(s,"intro %d %d %d %d",&a,&b,&c,&d)==4){
   code=a;slot=b;value=c;reply=d;
  }else if((sscanf(s,"set %d %d",&a,&b)==2||sscanf(s,"enter %d %d",&a,&b)==2)&&(unsigned)a<1024)nums[a]=b;
 }
 fclose(f);
 if((unsigned)slot>=1024||!allowed(code))return 0;
 nums[slot]=value;answerForm(reply);return 1;
}
static int checks,questions;
static int checkpoint(const char *path,Page *p,int number){
 static SavePayload expected;
 memcpy(expected.values,nums,sizeof nums);memcpy(expected.text,strings,sizeof strings);
 expected.page=*p;U at=pc;char sceneName[64],form[64];
 strcpy(sceneName,curScene);strcpy(form,pendingForm);int slot=pendingVar;
 if(!saveState(path,p,number))return 0;
 resetStoryVars();memset(p,0,sizeof *p);
 // Force a real scene reload, not just a cursor rewind.
 if(!initVM())return 0;
 int got=0;
 if(!loadState(path,p,&got)||got!=number||pc!=at||strcmp(curScene,sceneName)||
    memcmp(p,&expected.page,sizeof *p)||memcmp(nums,expected.values,sizeof nums)||
    memcmp(strings,expected.text,sizeof strings))return 0;
 if(number<0){
  Page resumed=*p;
  if(!pc)return 0;
  pc--;
  if(advance(&resumed)!=2||pc!=at||slot!=pendingVar||strcmp(form,pendingForm))return 0;
  questions++;
 }
 checks++;return 1;
}
static void recordAssets(FILE *f,const Page *p){
 if(!f)return;
 fprintf(f,"%s %u %s|%s|%s|%s\n",curScene,pc,p->bg,p->voice,p->fx.mask,p->se);
}
int main(int argc,char **argv){
 const char *path=argc>=2?argv[1]:NULL;
 if(path){
  char suffix[256];
  if(strlen(path)>240)return 5;
  for(int i=0;i<3;i++){
   snprintf(suffix,sizeof suffix,"%s%s",path,i==0?"":i==1?".bak":".tmp");
   FILE *old=fopen(suffix,"rb");if(old){fclose(old);return 5;}
  }
 }
 FILE *assets=argc==3?fopen(argv[2],"wx"):NULL;
 if(argc==3&&!assets)return 6;
 char line[512];int run=0,failed=0;
 readCompletion();memset(unlocked,0,sizeof unlocked);movieEvent=movie;
 while(fgets(line,sizeof line,stdin)){
  static Page p;memset(&p,0,sizeof p);
  resetStoryVars();
  if(!initVM())return 2;
  char last[64]={0};int after=0;
  startTrace();char *pos=line;int r=-1,n=0,q=0,panels=0;
  while(n<50000&&q<64){
   r=advance(&p);if(r<=0)break;
   if(path&&(r==2||after||strcmp(curScene,last))){
    if(!checkpoint(path,&p,r==2?-(n+1):n+1)){
     fprintf(stderr,"restore mismatch at run=%d page=%d %s:%u\n",run+1,n,curScene,pc);
     return 4;
    }
    strcpy(last,curScene);after=r==2;
   }
   if(r==1){recordAssets(assets,&p);n++;continue;}
   if(automaticPanel()){if(++panels>64){r=-3;break;}continue;}
   char *end;long v=strtol(pos,&end,10);
   if(end==pos||!allowed(v)){printf("invalid %s at %d\n",pendingForm,q);r=-2;break;}
   pos=end;answerForm(v);q++;
  }
  endTrace(stdout);
  printf("run=%d result=%d pages=%d choices=%d scene=%s pc=%u/%u\n",++run,r,n,q,curScene,pc,count);
  if(r||pc!=count)failed++;
  else finishStory(0);
 }
 if(path)fprintf(stderr,"restored=%d forms=%d\n",checks,questions);
 if(assets&&fclose(assets))return 6;
 return failed||!run;
}
