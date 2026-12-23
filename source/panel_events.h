/* A conditional, voice-enabled panel. All item ids and variable slots come
   from the active profile. */
static struct {
 char key[48],voice[16][48];
 int count,id[16],delta[16];
} chart;
static int readChart(void){
 memset(&chart,0,sizeof chart);
 FILE *f=fopen(ROOT "forms.txt","rb");if(!f)return 0;
 int active=0;char line[256],name[64];
 while(fgets(line,sizeof line,f)){
  if(sscanf(line,"[%63[^]]",name)==1){active=!strcmp(name,"graph");continue;}
  if(!active)continue;
  const char *s=guard(line);if(!s||!*s)continue;
  int i,b,v,d;
  if(sscanf(s,"base %47s",chart.key)==1)continue;
  if(sscanf(s,"item %d %d %d %d",&i,&b,&v,&d)==4&&(unsigned)i<16&&(unsigned)v<1024){
   chart.id[i]=b+nums[v];chart.delta[i]=d;
   if(chart.count<=i)chart.count=i+1;
  }
  if(sscanf(s,"voice %d %47s",&i,name)==2&&(unsigned)i<16)strcpy(chart.voice[i],name);
 }
 fclose(f);
 if(!chart.count||!chart.key[0])return 0;
 Sprite *s=sprite(chart.key,0);return s&&s->t.data;
}
static void drawChart(int index){
 memset(pixels,0,sizeof pixels);layer(chart.key,0,0,0);
 for(int i=0;i<chart.count;i++)layer(chart.key,chart.id[i]+(i==index?chart.delta[i]:0),0,0);
}
static void playChart(int index){
 audioStopVoice();audioPlayVoice(chart.voice[index]);
}

typedef struct {
 int enabled,code,slot,value,reply,x,y,dx,dy,variant,length[10],end[10],phase;
 U start;
 char actor[48],mask[48],cue[48];
 FormPart button;
 Mix_Chunk *clip;
} Reveal;
static Reveal reveal;
static void revealRecord(const char *s){
 Reveal *r=&reveal;int i,v;
 if(sscanf(s,"intro %d %d %d %d",&r->code,&r->slot,&r->value,&r->reply)==4)
  r->enabled=(unsigned)r->slot<1024;
 else if(sscanf(s,"set %d %d",&i,&v)==2&&(unsigned)i<1024)nums[i]=v;
 else if(sscanf(s,"actor %47s %d %d",r->actor,&r->x,&r->y)==3||
         sscanf(s,"variant %d",&r->variant)==1||sscanf(s,"mask %47s",r->mask)==1||
         sscanf(s,"cue %47s",r->cue)==1||sscanf(s,"travel %d %d",&r->dx,&r->dy)==2)return;
 else if(!strncmp(s,"times ",6)){
  const char *t=s+6;int total=0;
  for(i=0;i<10;i++){
   char *tail;long n=strtol(t,&tail,10);if(n<1||n>3600){r->enabled=0;break;}
   r->length[i]=n;r->end[i]=total+=n;t=tail;
  }
 }
}
