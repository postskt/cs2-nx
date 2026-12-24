#include "source/runtime.h"
#include <assert.h>
int main(void){
 static Page page,loaded;
 assert(initVM());
 FILE *flags=fopen("clear-flags.txt","w");assert(flags);
 fputs("17\n-1\n1024\n",flags);fclose(flags);
 readCompletion();nums[17]=nums[18]=1;assert(finishStory(0));
 resetStoryVars();assert(nums[17]&&!nums[18]);
 resetStoryVars();readCompletion();resetStoryVars();assert(!nums[17]);
 nums[17]=nums[18]=1;assert(finishStory(1));
 memset(nums,0,sizeof nums);readCompletion();assert(nums[17]&&!nums[18]);
 remove("clear-17.flag");remove("clear-flags.txt");readCompletion();resetStoryVars();
 assert(!navigationCommand("jumpstopper"));
 assert(navigationCommand("jumpstop")&&navigationStop==StopJump);
 assert(navigationCommand("skipstop")&&navigationStop==(StopContinuous|StopJump));
 assert(advance(&page)==1&&page.text[0]=='W'&&!navigationStop);
 assert(advance(&page)==1&&page.text[0]=='P');
 command(&page,"se 0 test");command(&page,"se 1 loop rain 0 35");
 assert(!strcmp(effects[0].key,"test")&&effects[1].loop&&effects[1].gain==36);
 command(&page,"se 0 end 30");assert(effects[0].action<0&&effects[1].action==1);
 command(&page,"se 1 vol 0");assert(effects[1].gain==1);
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
 // Write the exact previous payload size and checksum before exercising migration.
 for(int v=3;v<=4;v++){
 if(v==4)command(&page,"eg 4 legacy");
 U magic=v==3?0x33563253:0x34563253,n=2,script=crc32(0,buf,size);int cursor=-1;
 AudioPosition pos={0};size_t oldBytes=v==3?offsetof(Page,overlay):offsetof(Page,snow);
 U sum=crc32(0,(Bytef*)&page,oldBytes);
 sum=crc32(sum,(Bytef*)nums,sizeof nums);sum=crc32(sum,(Bytef*)strings,sizeof strings);
 sum=crc32(sum,(Bytef*)curScene,64);sum=crc32(sum,(Bytef*)&pc,4);sum=crc32(sum,(Bytef*)&n,4);
 sum=crc32(sum,(Bytef*)&cursor,4);sum=crc32(sum,(Bytef*)&pos,sizeof pos);
 f=fopen("prev.bin","wb");assert(f);
 fwrite(&magic,4,1,f);fwrite(curScene,64,1,f);fwrite(&pc,4,1,f);fwrite(&n,4,1,f);
 fwrite(nums,sizeof nums,1,f);fwrite(strings,sizeof strings,1,f);fwrite(&page,oldBytes,1,f);
 fwrite(&cursor,4,1,f);fwrite(&pos,sizeof pos,1,f);fwrite(&script,4,1,f);fwrite(&sum,4,1,f);fclose(f);
 assert(loadState("prev.bin",&loaded,&num)&&!loaded.overlay[5].key[0]&&!loaded.suppressMessage);
 assert(!loaded.snow[0].count&&!loaded.snow[1].count);
 if(v==4)assert(!strcmp(loaded.overlay[4].key,"legacy"));
 }
 command(&page,"eg 5 note");command(&page,"eg 5 pos -7 34");command(&page,"forcemesdel 1");
 assert(saveState("v5.bin",&page,2)&&loadState("v5.bin",&loaded,&num));
 assert(loaded.suppressMessage&&loaded.overlay[5].x==-7&&loaded.overlay[5].y==34&&!strcmp(loaded.overlay[5].key,"note"));
 command(&loaded,"eg 5");command(&loaded,"forcemesdel 0");
 assert(!loaded.overlay[5].key[0]&&!loaded.suppressMessage);
 memset(&queuedFx,0,sizeof queuedFx);
 command(&loaded,"eg 5 note");command(&loaded,"eg 5 pos 0 600");command(&loaded,"eg 5 amove3 30 0 -570 0");
 assert(loaded.overlay[5].y==30&&queuedFx.end==30);
 assert(sampleOverlay(loaded.overlay+5,queuedFx.layer+5,15,30).y==315);
 memset(&queuedFx,0,sizeof queuedFx);
 command(&loaded,"eg 5 arc 10 20 0 0 -30");command(&loaded,"wait");
 command(&loaded,"eg 5 arc 40 30 0 0 120");command(&loaded,"eg 5 fade 30 255 0");
 command(&loaded,"wait");command(&loaded,"eg 5");
 assert(queuedFx.end==50&&queuedFx.layer[5].fade.start==10);
 Overlay pose=sampleOverlay(loaded.overlay+5,queuedFx.layer+5,25,50);
 assert(pose.key[0]&&pose.alpha==128);
 assert(!sampleOverlay(loaded.overlay+5,queuedFx.layer+5,50,50).key[0]);
 command(&loaded,"particle2 0 snow flakes 50 5000 -2500");
 assert(saveState("weather.bin",&loaded,2)&&loadState("weather.bin",&page,&num));
 assert(page.snow[0].count==50&&page.snow[0].drift==-2500);
 command(&page,"particle2 0 stop");assert(!page.snow[0].count);
 U pixel=0;
 assert(overlayColor("$55ab12ef",&pixel)&&pixel==0x55ef12ab);
 assert(!overlayColor("$ff00z000",&pixel));
 command(&page,"eg");command(&page,"eg 2 blend 200");command(&page,"eg 2 effect");
 command(&page,"eg 1 $55ffffff");
 assert(page.overlay[2].alpha==200&&!strcmp(page.overlay[1].key,"$55ffffff"));
 command(&page,"eg 2 blend 0");assert(!page.overlay[2].alpha);
 command(&page,"eg");command(&page,"eg 2 next");assert(page.overlay[2].alpha==255);
 command(&page,"eg 1 $ff000000");command(&page,"eg 1 m2fade 60 255 0");
 assert(!page.overlay[1].alpha&&queuedFx.layer[1].fade.ticks==60);
 puts("CST / 4-bus / legacy migration / overlay motion / snow OK");
}
