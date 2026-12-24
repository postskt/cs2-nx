#include "source/runtime.h"
#include "source/read_history.h"
extern unsigned char *asset_bytes(const char *,U *);
#include "source/fes_vm.h"
#include <assert.h>
#include "source/history.h"
#include "source/fes_skin.h"
static int measure(const char *key,int frame,int *w,int *h){
 if(strcmp(key,"pic")||frame!=13)return 0;
 *w=155;*h=65;return 1;
}
int main(int argc,char **argv){
 if(argc==1){
  static Page line;
  strcpy(curScene,"test");pc=10;line.text[0]='A';
  uint64_t id=pageKey(&line);
  seenLoad();assert(!seenLookup(id,1)&&seenLookup(id,1)&&seenCount==1&&seenFlush());
  line.text[0]='B';assert(pageKey(&line)!=id);seenLookup(pageKey(&line),1);assert(seenFlush());
  seenLoad();assert(seenCount==2&&seenLookup(id,0));
  FILE *torn=fopen(seenFile(2),"wb");assert(torn);fclose(torn);
  seenLoad();assert(seenCount==1&&seenLookup(id,0)&&!seenLookup(pageKey(&line),0));
  line.text[0]='A';pc++;assert(pageKey(&line)!=id);
  configDefaults();assert(!maySkip(0)&&maySkip(1)&&!autoReady(1,0));
  assert(fSetting(&fes.live,"setconf 1 fullskip")&&fSetting(&fes.live,"setconf 0 waitpcm"));
  assert(fApplySettings(&fes.live)&&maySkip(0)&&autoReady(1,0)&&!autoReady(0,1));
  ruleSet(2,1);assert(!settings.value[CFG_CONTVOICE]&&ruleOn(2));
  configDefaults();pc=0;curScene[0]=0;
  puts("Read keys / deduplication / snapshot rollback / skip / waitpcm OK");
  History h;
  historyOpen(&h,69,69);assert(h.count==64&&h.top==60&&historyIndex(&h,63)==5);
  historyMove(&h,-4);assert(h.top==56&&h.selected==59);
  historyMove(&h,4);assert(h.top==60&&h.selected==63);
  for(int i=0;i<70;i++)historyMove(&h,-1);
  assert(!h.top&&!h.selected&&historyIndex(&h,0)==6);
  historyOpen(&h,7,69);historyMove(&h,4);
  assert(!h.top&&h.count==2&&h.selected==1&&historyIndex(&h,2)==-1);
  historyOpen(&h,0,0);historyMove(&h,-1);assert(!h.selected&&h.count==1);
  char alias[48];strcpy(strings[910],"test_log");
  assert(skinKey(alias,"$str910",7)&&!strcmp(alias,"test_log"));
  strcpy(strings[910],"../unsafe");assert(!skinKey(alias,"$str910",7));strings[910][0]=0;
  FTextStyle style={0};
  skinLayout(&style,"size 18 20 22 25 28");
  skinLayout(&style,"vcolor 123 244 255 0 0 0");
  skinLayout(&style,"vcolor 256 0 0");
  assert(style.n==5&&style.size[2]==22&&style.color[3]==0xfff47b&&style.mask==8);
  puts("History ring / page boundaries / FES atlas variable OK");
  FAnim t={0};int end=0;
  assert(fTrack(&t,"obj fade 30 0 255",10,&end));
  assert(fSample(t.pose.alpha,0,255)==0&&fSample(t.pose.alpha,25,255)==127.5f&&fSample(t.pose.alpha,40,0)==255);
  assert(fTrack(&t,"obj move 8 @-10 0",4,&end)&&fSample(t.pose.x,8,0)==5);
  assert(fTrack(&t,"obj arc 20 0 90 0 10",0,&end)&&fSample(t.pose.arcY,10,0)==45);
  assert(fTrack(&t,"obj wipe 60 testmask",5,&end)&&end==65);
  assert(fTrack(&t,"obj mrot 60 0 0 150",0,&end)&&fSample(t.pose.angle,30,0)==-75);
  assert(fTrack(&t,"obj mscale 40 100% 100%",0,&end)&&fSample(t.pose.sy,20,0)==.5f);
  assert(!fTrack(&t,"obj fade -1 0 255",0,&end));
  assert(fTrack(&t,"obj fade 10 255 0",40,&end));
  assert(fTrack(&t,"obj fade 10 0 200",60,&end));
  assert(fSample(fPose(&t,25)->alpha,25,0)==127.5f);
  assert(fSample(fPose(&t,45)->alpha,45,0)==127.5f);
  assert(fSample(fPose(&t,55)->alpha,55,1)==0);
  assert(fSample(fPose(&t,65)->alpha,65,0)==100);
  puts("FES animation tracks OK");
  nums[44]=7;
  assert(fLoad("./sample.fes")&&fes.num==1);
  static FSkin skin;
  char *parent=fes.text;
  assert(skinLoad(&skin,"./skin.fes")&&fes.text==parent&&fes.num==1);
  FSkinRow *r=skinFind(&skin,"tabs[1]");
  assert(r&&!strcmp(r->file,"atlas")&&r->id[0]==31&&r->id[1]==72);
  assert(skinFind(&skin,"bg")->id[3]==48);
  r=skinFind(&skin,"slots[0]");
  assert(r&&!strcmp(r->file,"bank")&&r->id[0]==10&&r->id[3]==13&&r->id[10]==20&&r->id[13]==23);
  assert(r->id[19]==39);
  const char *expr=skin.table[0][0];int valid=1;
  fes.trial.local[5]=2;fes.trial.local[12]=1;fes.trial.local[14]=9;
  assert(fCalc(&fes.trial,&expr,0,&valid)==1209&&valid&&!*expr);
  assert(!strcmp(r->anchor,"other")&&r->pos==1100&&!skinFind(&skin,"slots[1]"));
  assert(skin.dateMask==0x2001&&skin.datePos[0]==100&&skin.datePos[13]==151);
  assert(!skinLoad(&skin,"./absent.fes")&&fes.text==parent);
  puts("FES column order / inherited atlas / suspended parent OK");
  int result=-1;
  assert(fFocus(0)&&fClick(0,0,&result)&&result==42);
  assert(fes.trial.global[44]==42&&nums[44]==7);
  assert(fClick(0,1,&result)&&result==0&&nums[44]==7);
  assert(!fLoad("./cycle.fes"));
  assert(fLoad("./group.fes")&&fes.num==4);
  for(int i=0;i<4;i++){
   assert(fFocus(i)&&fes.live.obj[fes.index[i]].id==1);
   assert(fClick(i,0,&result)&&result==-(i+1));
   assert(!fes.live.exited);
  }
  assert(fLoad("./events.fes")&&fes.num==2);
  assert(fFocus(1)&&fClick(1,0,&result)&&result==71);
  assert(fInput(0,0,1,&result)==2&&fes.trial.local[8]==1);
  assert(fInput(0,0,1,&result)==2&&fes.live.local[8]==0);
  assert(!fInput(1,0,0,&result)&&fes.pressed);
  assert(fInput(0,0,0,&result)==1&&result==70&&!fes.pressed);
  assert(fClick(0,0,&result)&&result==70);
  assert(fClick(1,1,&result)&&result==99);
  assert(fes.live.local[8]==0);
  puts("FES indexed compound guards / press-release / right click OK");
  configDefaults();
  assert(fSetting(&fes.live,"setconf 63 vol_bgm")&&settings.value[CFG_BGM]==80);
  assert(fSetting(&fes.live,"getconf 33 vol_bgm")&&fes.live.global[33]==63);
  assert(fSetting(&fes.live,"m2_setconf eff_blink 0"));
  assert(fSetting(&fes.live,"m2_getconf eff_blink 70")&&!fes.live.local[70]);
  assert(fSetting(&fes.live,"setconf 0 play 3+25")&&fSetting(&fes.live,"getconf 77 play 28")&&!fes.live.global[77]);
  assert(!fSetting(&fes.live,"setconf 101 vol_bgm")&&!fSetting(&fes.live,"setconf 0 sysplay 3"));
  assert(!fSetting(&fes.live,"getconf 1024 vol_master")&&!fSetting(&fes.live,"setconf 1 missing"));
  assert(fApplySettings(&fes.live)&&settings.value[CFG_BGM]==63&&!settings.value[CFG_BLINK]);
  FILE *cfg=tmpfile();assert(cfg&&configWrite(cfg,1));rewind(cfg);
  int big=0;configDefaults();configRead(cfg,&big);fclose(cfg);
  assert(big&&settings.value[CFG_BGM]==63&&!settings.value[CFG_BLINK]&&!settings.value[CFG_PLAY+28]);
  int old[]={6,7,8,0,1,0};cfg=tmpfile();assert(cfg&&fwrite(old,sizeof old,1,cfg)==1);
  rewind(cfg);configDefaults();configRead(cfg,&big);fclose(cfg);
  assert(!big&&settings.value[CFG_BGM]==60&&settings.value[CFG_SE]==80&&settings.value[CFG_VOICE]==70);
  assert(settings.value[CFG_BLINK]&&!settings.value[CFG_LIP]);
  configDefaults();
  strcpy(voiceBank[0],"alpha");strcpy(voiceBank[1],"b");roleCount=2;
  settings.value[CFG_ROLE]=40;settings.value[CFG_PLAY+3]=0;settings.value[CFG_SYS+1]=0;
  assert(!roleGain("ALPHA_line",0,0)&&roleGain("alpha_system",1,0)==41);
  assert(!roleGain("b_sys",1,0)&&roleGain("b_story",0,0)==102);
  assert(roleGain("alpha_sample",1,1)==41&&roleGain("alphax_story",0,0)==102);
  cfg=tmpfile();assert(cfg&&configWrite(cfg,0));rewind(cfg);configDefaults();configRead(cfg,&big);fclose(cfg);
  assert(settings.value[CFG_ROLE]==40&&!settings.value[CFG_PLAY+3]&&!settings.value[CFG_SYS+1]);
  assert(fAssign(&fes.live,"\\30++")&&fes.live.local[30]==1);
  settings.value[otherVoice(0)]=0;
  assert(!roleGain("ZA_scene",0,0)&&roleGain("YA_scene",0,0)>0&&roleGain("ZANY_scene",0,0)>0);
  assert(fSetting(&fes.live,"setconf 7 autospd")&&fSetting(&fes.live,"getconf 55 autospd_b"));
  assert(fes.live.global[55]==18&&fSetting(&fes.live,"getconf 56 autospd_c")&&fes.live.global[56]==8);
  assert(fSetting(&fes.live,"setconf 0 messpd")&&!fSetting(&fes.live,"setconf 11 messpd"));
  assert(visibleLetters(0,0,18)==18&&visibleLetters(200,4,18)==4);
  assert(autoWait(30,4)>autoWait(30,2)&&autoWait(31,2)>autoWait(30,2));
  assert(fSetting(&fes.live,"setconf 1 fontweight"));
  assert(fSetting(&fes.live,"setconf 0 fshadow 0")&&fSetting(&fes.live,"setconf 1 fshadow 1"));
  assert(fAssign(&fes.live,"\\200 = 73 << 24")&&fSetting(&fes.live,"setconf \\200 wndcolor"));
  assert(fSetting(&fes.live,"getconf 89 wndcolor")&&fAssign(&fes.live,"\\92 = $89 >> 24"));
  assert(fes.live.local[92]==73&&!fAssign(&fes.live,"\\92 = 1 << 32"));
  assert(!fSetting(&fes.live,"setconf 1 fshadow 2")&&!fSetting(&fes.live,"setconf 101<<24 wndcolor"));
  assert(fApplySettings(&fes.live)&&settings.value[CFG_BOLD]&&!settings.value[CFG_OUTLINE]&&settings.value[CFG_SHADOW]);
  puts("FES typography / opacity byte / shift bounds OK");
  roleCount=0;
  puts("Role gain / dialogue mute / system mute / preview / restore OK");
  puts("FES settings / pending values / volume precision / legacy OK");
  fMeasure=measure;
  assert(fLoad("./geometry.fes")&&fes.live.global[39]==155&&fes.live.global[41]==65);
  FAnchor a=fes.live.obj[0].anchor;
  assert(a.valid&&a.x==77&&a.y==32);
  assert(!fGeometry(&fes.live,"btn getsize 39 1024",1,2,&a)&&fes.live.global[39]==155);
  assert(!fGeometry(&fes.live,"btn keypos 1 155 64",155,65,&a)&&a.x==77);
  puts("FES getsize / keypos / invalid slot / bounds OK");
  assert(fLoad("./strings.fes")&&!strcmp(fes.live.obj[0].file,"image"));
  assert(fClick(0,0,&result)&&result==2&&fes.trial.soundEvent==1);
  assert(!strcmp(fes.trial.soundKey,"clip_012")&&!strcmp(fes.trial.obj[0].file,"next_image"));
  assert(!strings[610][0]&&!strcmp(fes.live.obj[0].file,"image"));
  fCommitStrings(&fes.trial);assert(!strcmp(strings[610],"clip_012"));
  assert(!fClick(0,1,&result)&&!strcmp(strings[610],"clip_012"));
  assert(!fStrvar(&fes.trial,"strvar 610 %n 1")&&!fStrvar(&fes.trial,"strvar get 12 1024"));
  puts("FES strings / formatting / deferred sound / key validation OK");
  assert(fLoad("./parent.fes")&&fes.live.childResult==-1);
  assert(fes.live.global[502]==19&&fes.live.global[77]==2);
  int namedOK=1;
  assert(fCondition(&fes.live,"$(g_BASE+$g_INDEX)==VALUE",&namedOK)&&namedOK);
  assert(!fAssign(&fes.live,"$g_MISSING = 4")&&!fAssign(&fes.live,"$(g_BASE+525) = 4"));
  fes.live.clock=12;
  assert(fClick(0,0,&result)&&result==-4&&!fes.trial.obj[0].enabled);
  assert(!fChildReturn(-1)&&fes.live.clock==12);
  assert(fChildReturn(7)&&fes.live.local[20]==7&&fes.live.childResult==-1);
  assert(fes.live.obj[0].enabled&&fes.live.clock==13&&!fChildReturn(7));
  puts("FES child result / return label / endfes / parent clock OK");
  assert(fLoad("./compute.fes")&&fes.num==2);
  fes.live.clock=12;
  assert(fClick(1,0,&result)&&result==19&&fes.live.local[8]==0);
  assert(fClick(0,0,&result)&&result==1);
  assert(fAssign(&fes.live,"\\301=20")&&fAssign(&fes.live,"$7 = \\(300+\\5) - 2 * 3"));
  assert(fes.live.global[7]==14&&!fAssign(&fes.live,"$7 /= 0")&&fes.live.global[7]==14);
  assert(!fAssign(&fes.live,"$7 = \\(1023+\\5)")&&fes.live.global[7]==14);
  int condOK=1;
  assert(fCondition(&fes.live,"(1 || $(1024)) && !(0 && 1/0) && 10-2==2*(1+3)",&condOK)&&condOK);
  assert(!fCondition(&fes.live,"1 && $(1024)",&condOK)&&!condOK);
  condOK=1;assert(!fCondition(&fes.live,"1 || (5+)",&condOK)&&!condOK);
  assert(!fes.live.global[902]);
  puts("FES nested arithmetic / frame / indirect / rollback OK");
  assert(fRead("./chart.fes",1)&&fes.num==2);
  assert(fes.live.obj[0].frame[0]==121&&fes.live.obj[1].frame[1]==227);
  assert(fes.fadeIn==17&&fRun(&fes.live,"EXIT",0)&&fes.fadeOut==23);
  puts("FES VM / mounted archive / branches / event isolation / cycle OK");
 }
 for(int j=1;j<argc;j++){
  for(int day=1;day<=13;day++){
   nums[200]=2;nums[129]=day;nums[130]=day>8?3:1;nums[150]=8;nums[160]=9;nums[170]=8;
   if(!fLoad(argv[j])){printf("failure %d %s\n",fes.count,fes.count?fes.line[fes.failed]:"");return 1;}
   for(int i=0;i<fes.num;i++){
    int code;
    if(!fFocus(i)||!fClick(i,0,&code)){printf("event failed %s\n",fes.line[fes.failed]);return 1;}
    if(day==1||day==12)printf("day %d %s %d\n",day,fes.live.obj[fes.index[i]].name,code);
   }
  }
 }
 fReset();
}
