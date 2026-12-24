#pragma once
// Numeric settings shared by the FES VM and the host controls.
enum { CFG_MASTER,CFG_BGM,CFG_SE,CFG_VOICE,CFG_DUCK,CFG_BLINK,CFG_LIP,
       CFG_PLAY,CFG_SYS=CFG_PLAY+32,CFG_TOTAL=CFG_SYS+3 };
typedef struct {int value[CFG_TOTAL];} FOptions;
static FOptions settings;
static void configDefaults(void){
 for(int i=0;i<CFG_TOTAL;i++)settings.value[i]=i<5?80:1;
 settings.value[CFG_MASTER]=100;
}
static int configValid(int i,int v){
 return (unsigned)i<CFG_TOTAL&&(unsigned)v<=(i<5?100:1);
}
static int configLevel(int i){
 return (settings.value[i]*settings.value[CFG_MASTER]*128+5000)/10000;
}
static void configRead(FILE *f,int *largeText){
 int old[6]={0};
 size_t n=fread(old,sizeof(int),6,f);
 if(n<4)return;
 *largeText=!!old[3];
 int order[]={CFG_BGM,CFG_VOICE,CFG_SE};
 for(int i=0;i<3;i++)if((unsigned)old[i]<=10)settings.value[order[i]]=old[i]*10;
 settings.value[CFG_DUCK]=settings.value[CFG_BGM];
 if(n>=5)settings.value[CFG_BLINK]=!!old[4];
 if(n>=6)settings.value[CFG_LIP]=!!old[5];
 FOptions extra;unsigned tag;
 if(fread(&tag,4,1,f)!=1||tag!=0x31474643||fread(&extra,sizeof extra,1,f)!=1)return;
 for(int i=0;i<CFG_TOTAL;i++)if(!configValid(i,extra.value[i]))return;
 settings=extra;
}
static int configWrite(FILE *f,int largeText){
 const int *v=settings.value;
 int old[6]={(v[CFG_BGM]+5)/10,(v[CFG_VOICE]+5)/10,(v[CFG_SE]+5)/10,
              largeText,v[CFG_BLINK],v[CFG_LIP]};
 unsigned tag=0x31474643;
 return fwrite(old,sizeof old,1,f)==1&&fwrite(&tag,4,1,f)==1&&fwrite(&settings,sizeof settings,1,f)==1;
}
