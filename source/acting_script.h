// Transient script events, deliberately outside Page (save and backlog ABI).
// Consecutive assignments without a wait resolve to one visible pose.
enum { MaxFaceKeys=12 };
typedef struct {int at;char motion[256];} FaceKey;
typedef struct {int count,arcAt;FaceKey key[MaxFaceKeys];} ScriptTrack;
static ScriptTrack pendingTrack[5];
static int scriptAt;
static void captureActing(const Page *p,const char *cmd){
 int n;char op[16],arg[96];
 if(!strncmp(cmd,"wait ",5)){
  if(sscanf(cmd+5,"%d",&n)==1&&n>0&&n<=3600&&scriptAt<=3600-n)scriptAt+=n;
  return;
 }
 if(!strcmp(cmd,"mpl")){memset(pendingTrack,0,sizeof pendingTrack);return;}
 if(strncmp(cmd,"mpl ",4))return;
 int fields=sscanf(cmd,"%15s %d %95s",op,&n,arg);
 if(fields<2||(unsigned)n>=5)return;
 ScriptTrack *t=pendingTrack+n;
 if(fields==2){t->count=0;t->arcAt=0;return;}
 if(!strcmp(arg,"arc")){t->arcAt=scriptAt;return;}
 if(!strchr(arg,','))return;
 if(t->count&&t->key[t->count-1].at==scriptAt)t->count--;
 if(t->count==MaxFaceKeys)t->count=0;
 FaceKey *k=t->key+t->count++;k->at=scriptAt;strcpy(k->motion,p->motion[n]);
}
