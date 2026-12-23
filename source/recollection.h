#pragma once
// Keep ownership of the suspended script buffer. Returning needs no disk IO.
typedef struct {
 Page history[64];
 unsigned char *script;
 U pos,num,offset,len;
 int variables[1024],cur,high,state,started,menu,who,entry;
 char values[1024][96],name[64];
} SuspendedStory;
static SuspendedStory *suspended;
static int beginCollectionScene(Page *pages,const char *key){
 if(!key||suspended||pendingVar>=0)return 0;
 SuspendedStory *s=malloc(sizeof *s);if(!s)return 0;
 s->script=buf;s->pos=pc;s->num=count;s->offset=base;s->len=size;
 strcpy(s->name,curScene);buf=NULL;
 if(!scene(key)){buf=s->script;free(s);return 0;}
 memcpy(s->variables,nums,sizeof nums);memcpy(s->values,strings,sizeof strings);
 memcpy(s->history,pages,sizeof s->history);
 memset(nums,0,sizeof nums);memset(strings,0,sizeof strings);initNames();
 memset(pages,0,sizeof s->history);suspended=s;galleryPlayback=1;
 return 1;
}
static void endCollectionScene(Page *pages){
 SuspendedStory *s=suspended;if(!s)return;
 free(buf);buf=s->script;pc=s->pos;count=s->num;base=s->offset;size=s->len;
 strcpy(curScene,s->name);pendingVar=-1;pendingForm[0]=0;
 memcpy(nums,s->variables,sizeof nums);memcpy(strings,s->values,sizeof strings);
 memcpy(pages,s->history,sizeof s->history);
 free(s);suspended=NULL;galleryPlayback=0;
}
