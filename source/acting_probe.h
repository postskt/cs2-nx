static void actingProbe(void){
 FILE *f=fopen(ROOT "acting.probe","rb");if(!f)return;fclose(f);
 f=fopen(ROOT "acting.log","w");if(!f)return;
 static Page p;int cases=0;
 for(int n=1;n<1500&&cases<4;n++){
  if(advance(&p)!=1)break;
  int candidate=0;
  for(int i=0;i<5;i++)candidate|=pendingTrack[i].count>1;
  if(!candidate)continue;
  prepareActors(&p);bindFaces(&p);loadLip(p.voice);
  memset(fades,0,sizeof fades);beginActing(&p,1000,1);voiceStart=1000;
  for(int i=0;i<5;i++)trackExpression(i,1000);
  for(int i=0;i<5;i++){
   FaceSequence *q=sequence+i;if(q->count<2)continue;
   cases++;fprintf(f,"page=%d actor=%d samples=%u arc=%d delay=%d\n",n,i,(U)samples,p.arc[i][0],q->arcAt);
   for(int k=0;k<q->count;k++){
    tick=q->at[k]+10;U now=1000+(tick*1000+59)/60;
    advanceActing(now);updateFaces(now,1);
    updateFaces(now+151,1);
    stage(&p);panelShot("acting",n,k);
    fprintf(f,"tick=%d expected=%c actual=%c eye=%d mouth=%d layers=%d\n",tick,q->code[k],faceCode(i),eye[i],talk[i],drawMask[i]);fflush(f);
   }
   if(q->arcAt){
    tick=q->arcAt+p.arc[i][0]/2;stage(&p);panelShot("acting",n,90);
    tick=q->arcAt+p.arc[i][0];stage(&p);panelShot("acting",n,91);
   }
   break;
  }
 }
 fprintf(f,"done=%d\n",cases);fclose(f);
 memset(sequence,0,sizeof sequence);memset(fades,0,sizeof fades);memset(active,0,sizeof active);memset(rig,0,sizeof rig);
 memset(eye,0,sizeof eye);memset(talk,0,sizeof talk);live=animated=tick=duration=0;speaker=-1;samples=0;
 memset(nums,0,sizeof nums);memset(strings,0,sizeof strings);answerForm(0);initVM();initNames();
}
