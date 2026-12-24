#pragma once
// Numeric settings shared by the FES VM and the host controls.
enum { CFG_MASTER,CFG_BGM,CFG_SE,CFG_VOICE,CFG_DUCK,CFG_BLINK,CFG_LIP,
       CFG_PLAY,CFG_SYS=CFG_PLAY+32,CFG_ROLE=CFG_SYS+3,CFG_MSG=CFG_ROLE+3,CFG_AUTO,CFG_BOLD,CFG_OUTLINE,CFG_SHADOW,CFG_OPACITY,CFG_FONT,CFG_FULLSKIP,CFG_STILLREAD,CFG_CONTVOICE,CFG_CONTAUTO,CFG_CONTSKIP,CFG_WAITPCM,CFG_TOTAL };
typedef struct {int value[CFG_TOTAL];} FOptions;
static FOptions settings;
static void configDefaults(void){
 for(int i=0;i<CFG_TOTAL;i++)settings.value[i]=i<5?80:1;
 settings.value[CFG_MASTER]=100;
 settings.value[CFG_FULLSKIP]=settings.value[CFG_CONTAUTO]=settings.value[CFG_CONTSKIP]=0;
 settings.value[CFG_BOLD]=settings.value[CFG_SHADOW]=settings.value[CFG_OPACITY]=settings.value[CFG_FONT]=0;
 for(int i=CFG_ROLE;i<CFG_MSG;i++)settings.value[i]=100;
 settings.value[CFG_MSG]=settings.value[CFG_AUTO]=4;
}
static int configValid(int i,int v){
 if(i>=CFG_BOLD)return i<CFG_TOTAL&&(unsigned)v<=(i==CFG_OPACITY?100:1);
 return (unsigned)i<CFG_TOTAL&&(unsigned)v<=(i>=CFG_MSG?10:i<5||i>=CFG_ROLE?100:1);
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
 FOptions extra=settings;unsigned tag;
 if(fread(&tag,4,1,f)!=1||tag!=0x31474643||fread(extra.value,sizeof(int),CFG_ROLE,f)!=CFG_ROLE)return;
 int levels[3];if(fread(levels,sizeof levels,1,f)==1)memcpy(extra.value+CFG_ROLE,levels,sizeof levels);
 int speed[2];if(fread(speed,sizeof speed,1,f)==1)memcpy(extra.value+CFG_MSG,speed,sizeof speed);
 int style[5];if(fread(style,sizeof style,1,f)==1)memcpy(extra.value+CFG_BOLD,style,sizeof style);
 int rules[6];if(fread(rules,sizeof rules,1,f)==1)memcpy(extra.value+CFG_FULLSKIP,rules,sizeof rules);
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

// A voice bank is identified by the prefix before the first underscore.
static char voiceBank[3][16];
static int roleCount;
static int voiceRole(const char *key){
 if(!key)return -1;
 size_t n=strcspn(key,"_");
 if(!n||!key[n])return -1;
 for(int i=0;i<roleCount;i++)if(strlen(voiceBank[i])==n&&!strncasecmp(key,voiceBank[i],n))return i;
 return -1;
}
static int otherVoice(int i){return CFG_PLAY+28-i;}
static int roleGain(const char *key,int system,int audition){
 int role=voiceRole(key),level=configLevel(CFG_VOICE);
 if(role<0){
  if(!system&&roleCount&&key&&key[0]&&key[1]&&key[2]=='_'&&isalpha((unsigned char)key[1])){
   int bank=toupper((unsigned char)key[0]);
   if((bank=='Z'||bank=='Y')&&!settings.value[otherVoice(bank=='Y')])return 0;
  }
  return level;
 }
 if(!audition&&!settings.value[(system?CFG_SYS:CFG_PLAY+3)+role])return 0;
 return (level*settings.value[CFG_ROLE+role]+50)/100;
}

// Approximate the native base and per-character intervals in tenths and hundredths.
static int autoBase(int v){return 4+v*2;}
static int autoChar(int v){return 1+v;}
static U autoWait(int count,int speed){
 return 100*autoBase(speed)+10*autoChar(speed)*count;
}
static int visibleLetters(U elapsed,int delay,int count){
 if(!delay)return count;
 U n=1+(unsigned long long)elapsed*60/(1000*delay);
 return n<(U)count?(int)n:count;
}

static int ruleOn(int i){return !!settings.value[CFG_FULLSKIP+i]^(i==2);}
static void ruleSet(int i,int on){settings.value[CFG_FULLSKIP+i]=!!on^(i==2);}
static int maySkip(int seen){return seen||settings.value[CFG_FULLSKIP];}
static int autoReady(int voice,int transition){return !transition&&(!voice||!settings.value[CFG_WAITPCM]);}
