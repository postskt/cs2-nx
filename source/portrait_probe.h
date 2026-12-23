static void testPortraits(void){
 FILE *flag=fopen(ROOT "portrait.probe","rb");if(!flag)return;fclose(flag);
 FILE *log=fopen(ROOT "portrait.log","w");if(!log)return;
 static Page p,old;
 int largeSeen=0,aliasSeen=0,instances=0,seen=0,shots=0,arc=0,pagesRead=0,missing=0,substitutes=0;
 for(int n=1;n<=2000;n++){
  int r=advance(&p);if(r!=1){fprintf(log,"stop=%d scene=%s pc=%u\n",r,curScene,pc);break;}
  pagesRead=n;
  int changed=portraitChanged(&p,&old),moving=0;
  for(int i=0;i<5;i++)if(p.arc[i][0])moving=p.arc[i][0];
  if(changed)prepareActors(&p);
  int reason=0;
  for(int i=0;i<5;i++)if(*p.motion[i]){
   instances++;
   if(!active[i])missing++;
   if(active[i]==2&&actors[i].substitute&&!aliasSeen){reason=1;aliasSeen=1;}
   if(changed&&!largeSeen&&active[i]==2){
    Sprite *v=sprite(actors[i].layer[0],-1);
    if(v&&v->xy[3]>2600){reason=1;largeSeen=1;}
   }
   if(active[i]==2&&actors[i].substitute)substitutes++;
   if(!strncasecmp(p.motion[i],old.motion[i],4))continue;
   if(*p.motion[i]&&!(seen&(1<<i)))reason=1;
   seen|=1<<i;
  }
  if(changed&&shots<6)reason=1;
  if(!arc&&moving&&live){reason=1;arc=1;}
  if(!live&&seen&&!(seen&32)){reason=1;seen|=32;}
  if(live>1&&!(seen&64)){reason=1;seen|=64;}
  if(changed&&live&&shots<20){
   static char names[12][6];int found=0;
   for(int j=0;j<5;j++)if(*p.motion[j]){
    for(int z=0;z<12;z++){
     if(!strncasecmp(names[z],p.motion[j],5))break;
     if(!names[z][0]){memcpy(names[z],p.motion[j],5);found=1;break;}
    }
   }
   if(found)reason=1;
  }
  if(reason&&shots<20){
   tick=0;stage(&p);
   fprintf(log,"p%d count=%d %s %s mask=%d,%d crc=%08lx",n,live,p.motion[1],p.motion[2],drawMask[1],drawMask[2],crc32(0,(Bytef*)pixels,sizeof pixels));
   png_image im={.version=PNG_IMAGE_VERSION,.format=PNG_FORMAT_RGBA,.width=1280,.height=720};
   char path[160];snprintf(path,sizeof path,ROOT "portrait-%02d.png",shots++);
   png_image_write_to_file(&im,path,0,pixels,0,NULL);
   if(moving){tick=moving/2;stage(&p);fprintf(log," mid=%08lx",crc32(0,(Bytef*)pixels,sizeof pixels));}
   fprintf(log,"\n");fflush(log);
  }
  old=p;
 }
 fprintf(log,"pages=%d instances=%d missing=%d substituted=%d shots=%d\n",pagesRead,instances,missing,substitutes,shots);
 fclose(log);
 for(int i=0;i<5;i++)nx_model(i,NULL,NULL,NULL);
 memset(active,0,sizeof active);live=animated=tick=0;
 memset(nums,0,sizeof nums);memset(strings,0,sizeof strings);answerForm(0);initVM();initNames();
}
