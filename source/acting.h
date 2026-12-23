// Only replay faces that resolve to the same rig, body and cheek layers.
// The VM retains the final pose so skips and loads never replay stale events.
typedef struct {int count,next,at[MaxFaceKeys],arcAt;char code[MaxFaceKeys];} FaceSequence;
static FaceSequence sequence[5];
static U actingStart;
#ifdef __SWITCH__
extern int nx_pose(int,const char [][64],int);
extern void nx_drop_pending(void);
extern void nx_prefill_cut(int);
extern int nx_switch_pose(int,const char*,const char [][64],int);
static ScriptTrack nativeTrack[5];
static int driveNativePose(int i,int k){
 char fields[8][64];parseMotionFields(nativeTrack[i].key[k].motion,fields);
 if(nx_pose(i,fields,k?2:1))return 1;
 return storyRig[i]&&nativeTrack[i].count==2&&nx_switch_pose(i,ROOT "story-rigs/",fields,k);
}
#endif
static void setFaceKey(int i,char code){
 char *s=actors[i].layer[2];if(*s)s[strlen(s)-1]=code;
}
static void beginActing(Page *p,U now,int fresh){
 memset(sequence,0,sizeof sequence);actingStart=now;
 if(!fresh)return;
 for(int i=0;i<5;i++){
  ScriptTrack *t=pendingTrack+i;
  // A timed gesture may follow a single pose. Keep the script delay
  // even when there is no second expression key to replay.
  if(t->count==1&&p->arc[i][0]&&t->arcAt>t->key[0].at)
   sequence[i].arcAt=t->arcAt-t->key[0].at;
#ifdef __SWITCH__
  if(active[i]==1&&t->count>1){
   FaceSequence q={0};int origin=t->key[0].at;
   for(int j=0;j<t->count;j++){
    char fields[8][64];parseMotionFields(t->key[j].motion,fields);
    if(!nx_pose(i,fields,0)&&!(storyRig[i]&&t->count==2&&j==0)){q.count=0;break;}
    q.at[q.count++]=t->key[j].at-origin;
   }
   if(q.count>1){
    nativeTrack[i]=*t;q.next=1;
    if(p->arc[i][0]&&t->arcAt>origin)q.arcAt=t->arcAt-origin;
    if(driveNativePose(i,0))sequence[i]=q;
   }
   continue;
  }
#endif
  if(active[i]!=2||!rig[i]||!faceCode(i)||t->count<2)continue;
  FaceSequence q={0};Portrait *a=actors+i;
  for(int j=0;j<t->count;j++){
   char mf[8][64];Portrait b;parseMotionFields(t->key[j].motion,mf);
   if(!resolveParts(&b,i,p,mf)||!b.layer[2][0]||strcmp(a->layer[0],b.layer[0])||
      strcmp(a->layer[1],b.layer[1])){q.count=0;continue;}
   char code=b.layer[2][strlen(b.layer[2])-1];
   if(q.count&&q.code[q.count-1]==code)continue;
   q.at[q.count]=t->key[j].at;q.code[q.count++]=code;
   queueWarm(b.layer[2],-1);
  }
  if(q.count<2||q.code[q.count-1]!=faceCode(i))continue;
  int origin=q.at[0];
  for(int j=0;j<q.count;j++)q.at[j]-=origin;
  if(p->arc[i][0]&&t->arcAt>origin)q.arcAt=t->arcAt-origin;
  q.next=1;sequence[i]=q;setFaceKey(i,q.code[0]);
 }
}
static int advanceActingFrame(U now,U age){
 int dirty=0;
 for(int i=0;i<5;i++){
  FaceSequence *q=sequence+i;
#ifdef __SWITCH__
  if(q->count==2&&q->next==1&&storyRig[i]&&age>=36&&age+45<(U)q->at[1])
   nx_prefill_cut(i);
#endif
  if(q->next>=q->count||age<(U)q->at[q->next])continue;
  while(q->next<q->count&&age>=(U)q->at[q->next])q->next++;
#ifdef __SWITCH__
  if(active[i]==1){driveNativePose(i,q->next-1);dirty|=1<<i;continue;}
#endif
  setFaceKey(i,q->code[q->next-1]);trackExpression(i,now);dirty|=1<<i;
 }
 return dirty;
}

static int advanceActing(U now){
 return advanceActingFrame(now,(uint64_t)(now-actingStart)*60/1000);
}
