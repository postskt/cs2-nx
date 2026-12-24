#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <strings.h>
#include <zlib.h>
#ifndef ROOT
#define ROOT "./"
#endif
typedef uint32_t U;
#include <stddef.h>
typedef struct {int x,y,placed,dim;} Placement;
typedef struct {Placement from;int move,curve,fade,first,last;} StageTrack;
typedef struct {int time;char mask[64];StageTrack track[5];} StageEffects;
typedef struct {char key[96];int from,to,ticks;U revision;} MusicBus;
typedef struct {long long sample[4];int elapsed[4];} AudioPosition;
static void (*capturePosition)(AudioPosition*,const MusicBus*);
static int saveCursor,restoreCursor=-1;
static AudioPosition restorePosition;
static int restoreMusic;
static void (*movieEvent)(const char *);
typedef struct {char key[64];int x,y,alpha;} Overlay;
typedef struct {char key[64];int count,speed,drift,alpha;} Snow;
typedef struct {U name[96],text[1024];char voice[96],bgm[96],se[96],motion[5][256],fg[5][96],bg[96];int expr[5],arc[5][5];Placement place[5];StageEffects fx;MusicBus bus[4];Overlay overlay[6];int suppressMessage;Snow snow[2];} Page;
static unsigned short cp[65536];
static U map[256][2],maps,pc,count,base,size;
static unsigned char *buf;
static int test;
static U get32(void *p){U x;memcpy(&x,p,4);return x;}
static int load(const char *archive,const char *key){
 FILE *f=fopen(archive,"rb");if(!f)return 0;
 unsigned char h[80];int ok=0;
 if(fread(h,1,8,f)!=8||memcmp(h,"KIF\0",4))goto done;
 U n=get32(h+4);if(n>100000)goto done;
 for(U i=0;i<n;i++){
  if(fread(h,1,72,f)!=72||!memcmp(h,"__key__",7))break;
  if(strncasecmp((char*)h,key,64))continue;
  U len=get32(h+68);
  if(fseek(f,get32(h+64),SEEK_SET)||fread(h,1,16,f)!=16||memcmp(h,"CatScene",8))break;
  U c=get32(h+8),u=get32(h+12);
  if(c>16000000||u<16||u>32000000||len!=16+c)break;
  unsigned char *z=malloc(c),*b=malloc(u);uLongf l=u;
  int valid=z&&b&&fread(z,1,c,f)==c&&uncompress(b,&l,z,c)==Z_OK&&l==u;
  free(z);if(!valid){free(b);break;}
  U a=get32(b+8),j=get32(b+12);
  if(get32(b)!=u-16||a>j||j>u-16||(j-a)%4||a%8||get32(b+4)!=a/8){free(b);break;}
  free(buf);buf=b;size=u;base=j+16;count=(j-a)/4;pc=0;ok=1;break;
 }
 done:fclose(f);return ok;
}
static char curScene[64];
static int genericUI;
static int scene(const char *key){
 int ok=0;
 FILE *list=fopen(ROOT "scripts.txt","r");
 if(list){
  char archive[96];
  while(!ok&&fscanf(list,"%95s",archive)==1)
   if(!strpbrk(archive,":/\\")&&!strstr(archive,".."))ok=load(archive,key);
  fclose(list);
 }else ok=test?load(ROOT "test.int",key):load(ROOT "UPDATE01.int",key)||load(ROOT "scene.int",key);
 if(ok){strncpy(curScene,key,63);curScene[63]=0;}
 return ok;
}
static int initVM(void){
 FILE *f=fopen(ROOT "mode","rb");if(!f)return 0;
 test=fgetc(f)=='T';fclose(f);
 f=fopen(ROOT "932.bin","rb");if(!f)return 0;
 size_t n=fread(cp,1,sizeof cp,f);fclose(f);if(n!=sizeof cp)return 0;
 f=fopen(ROOT "map.bin","rb");if(!f)return 0;
 maps=fread(map,8,256,f);fclose(f);char entry[64]="start.cst";
 f=fopen(ROOT "entry.txt","r");
 if(f){int ok=fscanf(f,"%63s",entry);fclose(f);if(ok!=1)return 0;}
 return scene(entry);
}
static void decode(const unsigned char*s,U *dst,int cap){
 while(*s&&cap-->1){
  U c=*s++;
  if(c==92&&*s=='n'){s++;c=10;goto emit;}
  if(c==92&&*s=='@'){s++;cap++;continue;}
  if(c==92&&*s=='$'){
   char *end;unsigned long v=strtoul((char*)s+1,&end,10);
   if(*end==';'&&v&&v<=0x10ffff){s=(unsigned char*)end+1;c=v;goto emit;}
  }
  if(((c>=129&&c<=159)||(c>=224&&c<=252))&&*s)c=c*256+*s++;
  c=cp[c];
  emit:for(U i=0;i<maps;i++)if(c==map[i][0]){c=map[i][1];break;}
  *dst++=c?c:0xfffd;
 }
 *dst=0;
}
static char pendingForm[64];
static int pendingVar=-1;
#include "acting_script.h"
#include "motion.h"
#include "gallery.h"
// Expand inline VM string references only in dialogue, after decoding
// multibyte text. Inserted strings are data and cannot expand recursively.
static void decodeLine(const unsigned char *src,U *dst,int cap){
 if(cap<=0)return;
 if(!strstr((const char*)src,"$str")){decode(src,dst,cap);return;}
 U line[1024];decode(src,line,1024);
 int out=0;
 for(int i=0;line[i]&&out<cap-1;){
  if(line[i]=='$'&&line[i+1]=='s'&&line[i+2]=='t'&&line[i+3]=='r'&&
     line[i+4]>='0'&&line[i+4]<='9'){
   int j=i+4,id=0;
   while(line[j]>='0'&&line[j]<='9'){
    if(id<1024)id=id*10+(int)line[j]-'0';
    j++;
   }
   if(id<1024){
    decode((const unsigned char*)strings[id],dst+out,cap-out);
    while(dst[out])out++;
    i=j;continue;
   }
  }
  dst[out++]=line[i++];
 }
 dst[out]=0;
}
static void answerForm(int v){
 if((unsigned)pendingVar<1024)nums[pendingVar]=v;
 pendingVar=-1;pendingForm[0]=0;
}
// Synchronous, non-interactive background helpers. Preserve the caller's
// buffer and cursor so lookahead and save positions stay in the parent.
// Reject unknown bodies atomically; never run a partial dialogue subroutine.
static int backgroundCall(Page *p,const char *arg){
 char key[64]={0},extra;
 if(sscanf(arg,"%59s %c",key,&extra)!=1||key[0]=='$')return 0;
 size_t n=strlen(key);
 if(n<4||strcasecmp(key+n-4,".cst"))strcat(key,".cst");
 unsigned char *parent=buf;U savedPc=pc,savedCount=count,savedBase=base,savedSize=size;
 char name[64];memcpy(name,curScene,sizeof name);
 buf=NULL;
 int ok=scene(key)&&count<=128;
 char result[sizeof p->bg]={0};
 for(U i=0;ok&&i<count;i++){
  U off=get32(buf+base-4*(count-i));
  if(size-base<3||off>size-base-3){ok=0;break;}
  const unsigned char *s=buf+base+off+2;
  if(!memchr(s,0,size-(s-buf))){ok=0;break;}
  if(s[-1]==2||s[-1]==3)continue;
  if(s[-1]!=48){ok=0;break;}
  const char *cmd=guard((const char*)s);
  if(!cmd){ok=0;break;}
  if(!*cmd||!strncmp(cmd,"cgreg ",6))continue;
  char value[96];int slot;
  if(sscanf(cmd,"bg %d %95s %c",&slot,value,&extra)!=2||slot!=0||value[0]=='$'){ok=0;break;}
  strcpy(result,value);
 }
 free(buf);buf=parent;pc=savedPc;count=savedCount;base=savedBase;size=savedSize;
 memcpy(curScene,name,sizeof name);
 if(ok&&result[0]){strcpy(p->bg,result);galleryMark('C',result);return 1;}
 return 0;
}
// Optional route trace covers intermediate scenes without a dialogue page.
static int traceRoute;
static U traceHash,traceJumps,traceIndirect;
static void startTrace(void){
 traceRoute=1;traceHash=traceJumps=traceIndirect=0;
}
static void endTrace(FILE *out){
 fprintf(out,"trace jumps=%u indirect=%u crc=%08x\n",traceJumps,traceIndirect,traceHash);
 traceRoute=0;
}
// Consume stops only in the advance that crossed them; they are not save state.
enum { StopContinuous=1,StopJump=2 };
static unsigned navigationStop;
static int navigationCommand(const char *cmd){
 if(!strcmp(cmd,"skipstop"))navigationStop|=StopContinuous|StopJump;
 else if(!strcmp(cmd,"jumpstop"))navigationStop|=StopJump;
 else return 0;
 return 1;
}
static int advance(Page *p){
 navigationStop=0;
 memset(effects,0,sizeof effects);memset(&queuedFx,0,sizeof queuedFx);
 memset(pendingTrack,0,sizeof pendingTrack);scriptAt=0;
 if(pendingVar>=0)return 2;
 p->voice[0]=p->se[0]=0;memset(p->arc,0,sizeof p->arc);memset(&p->fx,0,sizeof p->fx);p->name[0]=p->text[0]=0;
 for(int budget=10000;pc<count&&budget--;){
  U off=get32(buf+base-4*(count-pc));pc++;
  if(size-base<3||off>size-base-3)return -1;
  unsigned char *s=buf+base+off+2;
  if(!memchr(s,0,size-(s-buf)))return -1;
  switch(s[-1]){
   case 2:if(p->text[0])return 1;break;
   case 33:{
    int id;
    if(sscanf((char*)s,"$str%d",&id)==1&&(unsigned)id<1024)s=(unsigned char*)strings[id];
    decode(s,p->name,96);break;
   }
   case 32:{int i=0;while(p->text[i])i++;decodeLine(s,p->text+i,1024-i);break;}
   case 48:{
    const char *cmd=guard((char*)s);
    if(!cmd)return -1;
    if(!*cmd||navigationCommand(cmd))break;
    char form[64];int slot;
    if(sscanf(cmd,"fex sel %63s %d",form,&slot)==2){
     if((unsigned)slot>=1024)return -1;
     strcpy(pendingForm,form);pendingVar=slot;return 2;
    }
    if(!strncmp(cmd,"call ",5)){backgroundCall(p,cmd+5);break;}
    if(galleryPlayback&&!strncmp(cmd,"end_of_kaisou",13))return 0;
    if(movieEvent&&(!strncmp(cmd,"movie ",6)||!strncmp(cmd,"mov ",4)))movieEvent(strchr(cmd,' ')+1);
    command(p,cmd);galleryEvent(cmd,p);captureActing(p,cmd);char k[64];
    if(sscanf(cmd,"next %55s",k)==1){
     if(!strncmp(k,"$str",4)){
      if(traceRoute)traceIndirect++;
      char *end;long id=strtol(k+4,&end,10);
      if(end==k+4||*end||id<0||id>=1024||!*strings[id]||strlen(strings[id])>58)return -1;
      strcpy(k,strings[id]);
     }
     if(strlen(k)<4||strcasecmp(k+strlen(k)-4,".cst"))strcat(k,".cst");
     if(traceRoute){
      traceJumps++;
      traceHash=crc32(traceHash,(const Bytef*)curScene,strlen(curScene)+1);
      traceHash=crc32(traceHash,(const Bytef*)&pc,sizeof pc);
      traceHash=crc32(traceHash,(const Bytef*)k,strlen(k)+1);
     }
     if(!scene(k))return -1;
    }else if(!strncmp(cmd,"goto ",5))return -1;
   }
  }
 }
 if(pc<count)return -1;
 return p->text[0]?1:0;
}


