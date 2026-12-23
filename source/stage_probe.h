static void stageProbe(void){
 FILE *flag=fopen(ROOT "stage.probe","rb");if(!flag)return;fclose(flag);
 FILE *f=fopen(ROOT "stage.log","w");if(!f)return;
 static Page p,old;int seen=0;
 for(int n=1;n<1090&&seen!=31;n++){
  old=p;if(advance(&p)!=1)break;
  StageTrack *t=p.fx.track+1;
  int type=*p.fx.mask&&*old.bg&&strcmp(old.bg,p.bg)?0:
   t->move&&*p.motion[1]?1:
   t->fade&&!*p.motion[1]&&*old.motion[1]&&t->last==0?2:
   t->fade&&*p.motion[1]&&t->last==255&&p.arc[1][0]?3:
   !*old.motion[1]&&*p.motion[1]&&p.fx.time?4:-1;
  if(type<0||(seen&(1<<type)))continue;
  seen|=1<<type;
  prepareActors(&old);bindFaces(&old);duration=600;rememberFor(&old,&p);
  prepareActors(&p);bindFaces(&p);planStage(&old,&p);
  fprintf(f,"type=%d page=%d bg=%s->%s mask=%s actor=%s time=%d arc=%d,%d fade=%d,%d move=%d,%d out=%d\n",
   type,n,old.bg,p.bg,p.fx.mask,p.motion[1],duration,p.arc[1][0],p.arc[1][3],t->first,t->last,t->from.y,p.place[1].y,sceneFx.out[1]);
  for(int j=0;j<3;j++){
   tick=duration*j/2;stage(&p);panelShot("stage",type,j);
   fprintf(f," %d:%08lx",tick,crc32(0,(Bytef*)pixels,sizeof pixels));
  }
  fprintf(f,"\n");fflush(f);
 }
 fprintf(f,"GPU enabled=%d runs=%d actor=%d wipes=%d rejected=%d\n",compositor.enabled,compositor.runs,compositor.actors,compositor.wipes,compositor.rejected);
 fprintf(f,"done=%d\n",seen);fclose(f);
 memset(&sceneFx,0,sizeof sceneFx);memset(active,0,sizeof active);memset(rig,0,sizeof rig);
 live=animated=tick=duration=0;speaker=-1;
 memset(nums,0,sizeof nums);memset(strings,0,sizeof strings);answerForm(0);initVM();initNames();
}
