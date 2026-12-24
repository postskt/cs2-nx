#include "source/runtime.h"
#include <assert.h>
int main(void){
 static Page page,loaded;
 assert(initVM());
 assert(advance(&page)==1&&page.text[0]=='W');
 assert(advance(&page)==1&&page.text[0]=='P');
 command(&page,"bgm 0 main");
 command(&page,"bgm 1 rain");
 command(&page,"bgm 1 fade 60 100 25");
 assert(!strcmp(page.bus[0].key,"main")&&page.bus[1].ticks==60&&page.bus[1].to==25);
 nums[399]=71;strcpy(strings[200],"abc");
 assert(saveState("test.bin",&page,2));
 assert(advance(&page)==1&&page.text[0]=='E');
 int num=0;
 assert(loadState("test.bin",&loaded,&num)&&num==2&&loaded.text[0]=='P');
 assert(!strcmp(loaded.bus[1].key,"rain")&&loaded.bus[1].to==25&&nums[399]==71&&!strcmp(strings[200],"abc"));
 static Page ring[64];
 for(int i=0;i<70;i++){
  ring[i%64]=loaded;ring[i%64].text[0]=100+i;
  snprintf(ring[i%64].voice,96,"voice%d",i);
 }
 assert(saveWithLog("history.bin",ring+5,70,ring,69));
 memset(ring,0,sizeof ring);
 assert(loadWithLog("history.bin",ring,&num,ring)&&logPrior==63);
 assert(ring[0].text[0]==169&&ring[1].text[0]==106&&!strcmp(ring[63].voice,"voice68"));
 assert(saveWithLog("again.bin",ring,1,ring,0));
 assert(loadWithLog("again.bin",ring,&num,ring)&&logPrior==63&&ring[1].text[0]==106);
 FILE *bad=fopen("again.bin","rb+");assert(bad);
 fseek(bad,-1,SEEK_END);int v0=fgetc(bad);fseek(bad,-1,SEEK_END);fputc(v0^1,bad);fclose(bad);
 assert(loadWithLog("again.bin",ring,&num,ring)&&!logPrior&&ring[0].text[0]==169);
 assert(loadWithLog("test.bin",&loaded,&num,ring)&&!logPrior);
 puts("History save / wrap / re-save / damaged trailer / legacy OK");
 assert(advance(&loaded)==1&&loaded.text[0]=='E');
 assert(advance(&loaded)==1&&loaded.text[0]=='E');
 assert(advance(&loaded)==0);
 U oldpc=pc;
 FILE *f=fopen("test.bin","rb+");assert(f);fseek(f,-1,SEEK_END);int byte=fgetc(f);fseek(f,-1,SEEK_END);fputc(byte^1,f);fclose(f);
 assert(!loadState("test.bin",&loaded,&num)&&pc==oldpc);
 for(int v=1;v<=2;v++){
  U magic=v==1?0x31563253:0x32563253,n=2;
  f=fopen("legacy.bin","wb");assert(f);
  fwrite(&magic,4,1,f);fwrite(curScene,64,1,f);fwrite(&pc,4,1,f);fwrite(&n,4,1,f);
  fwrite(nums,sizeof nums,1,f);fwrite(strings,sizeof strings,1,f);
  fwrite(&page,v==1?offsetof(Page,place):offsetof(Page,bus),1,f);fclose(f);
  assert(loadState("legacy.bin",&loaded,&num)&&!strcmp(loaded.bus[0].key,"rain"));
  assert(saveState("legacy.bin",&loaded,num)&&loadState("legacy.bin",&loaded,&num));
 }
 puts("CST / 4-bus / S2V1+2 migration / S2V3 CRC / end OK");
}
