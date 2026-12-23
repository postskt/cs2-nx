static void idleProbe(void){
 FILE *f=fopen(ROOT "idle.probe","rb");if(!f)return;fclose(f);
 f=fopen(ROOT "idle.log","w");if(!f)return;
 static Page p;int seen=0;
 for(int n=1;n<=1200&&seen!=3;n++){
  if(advance(&p)!=1)break;
  int count=0;for(int i=0;i<5;i++)count+=!!*p.motion[i];
  int kind=count==1?1:count>1?2:0;
  if(!kind||(seen&kind))continue;
  prepareActors(&p);bindFaces(&p);if(!canIdle())continue;
  seen|=kind;tick=601;duration=0;
  for(int j=0;j<4;j++){
   idlePose=j!=0;idleGain=j>1;idleTime=j==3?2100:0;
   stage(&p);panelShot("idle",kind,j);
   fprintf(f,"page=%d actors=%d test=%d crc=%08lx layers=%u\n",n,live,j,crc32(0,(Bytef*)pixels,sizeof pixels),compositor.count);fflush(f);
  }
  // Compare a frozen body and a changing face with the independent CPU path.
  int who=0;while(who<5&&(!rig[who]||!faceCode(who)))who++;
  if(who<5){
   char saved=faceCode(who);int enabled=compositor.enabled;
   setFaceKey(who,'c');fades[who].previous='a';fades[who].mix=128;
   idlePose=0;stage(&p);U gpu=crc32(0,(Bytef*)pixels,sizeof pixels);
   compositor.enabled=0;stage(&p);U cpu=crc32(0,(Bytef*)pixels,sizeof pixels);
   compositor.enabled=enabled;
   fprintf(f,"fade actor=%d gpu=%08x cpu=%08x match=%d\n",who,gpu,cpu,gpu==cpu);
   idlePose=1;idleGain=1;idleTime=4100;
   for(int j=0;j<3;j++){
    fades[who].mix=j*128;stage(&p);panelShot("sway",kind,j);
    fprintf(f,"mix=%d layers=%u rejected=%d\n",j*128,compositor.count,compositor.rejected);
   }
   setFaceKey(who,saved);memset(fades,0,sizeof fades);
   Placement pos=p.place[who];float peak=0;
   for(int j=0;j<=42;j++){
    idleTime+=25;p.place[who].y=pos.y+(j<8?j*4:32);stage(&p);
    peak=fmaxf(peak,fabsf(hair[who].offset));
   }
   fprintf(f,"motion peak=%.4f settled=%.4f\n",peak,hair[who].offset);
   p.place[who]=pos;memset(hair,0,sizeof hair);idlePose=0;
  }
 }
 fprintf(f,"done=%d\n",seen);fclose(f);idlePose=0;
 memset(active,0,sizeof active);memset(rig,0,sizeof rig);live=animated=tick=duration=0;speaker=-1;
 memset(nums,0,sizeof nums);memset(strings,0,sizeof strings);answerForm(0);initVM();initNames();
}
