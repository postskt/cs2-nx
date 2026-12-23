#pragma once
// Persistent collection is separate from the rollback VM. No index => no writes.
typedef struct {char key[64],kind;int slot;} GalleryEntry;
typedef struct {U magic,index,serial,bits[64],sum;} GalleryState;
static GalleryEntry catalog[2048];
static GalleryState collection;
static int galleryPlayback,entries,collectionDirty;
static char collectionDir[192];
static U gallerySum(GalleryState *v){return crc32(0,(const Bytef*)v,offsetof(GalleryState,sum));}
static int seenEntry(int i){return !!(collection.bits[i/32]&(1u<<(i%32)));}
static void collectEntry(int i){
 if(!seenEntry(i)){collection.bits[i/32]|=1u<<(i%32);collectionDirty=1;}
}
static int galleryInit(const char *dir){
 entries=collectionDirty=0;
 memset(&collection,0,sizeof collection);
 if(strlen(dir)>=sizeof collectionDir)return 0;
 strcpy(collectionDir,dir);
 FILE *f=fopen(ROOT "extra.index","rb");if(!f)return 0;
 char line[128],tail;int n=0;
 while(fgets(line,sizeof line,f)){
  if(n>=2048||sscanf(line,"%c %d %63s %c",&catalog[n].kind,&catalog[n].slot,catalog[n].key,&tail)!=3
     ||!strchr("CRAM",catalog[n].kind)||(unsigned)catalog[n].slot>=2048){fclose(f);return 0;}
  collection.index=crc32(collection.index,(Bytef*)line,strlen(line));n++;
 }
 int ok=feof(f)&&!ferror(f);fclose(f);if(!ok||!n)return 0;
 collection.magic=0x314c4147;
 for(int i=0;i<2;i++){
  char path[224];snprintf(path,sizeof path,"%scollection%d.bin",dir,i);
  f=fopen(path,"rb");if(!f)continue;
  GalleryState v;
  if(fread(&v,sizeof v,1,f)==1&&v.magic==collection.magic&&v.sum==gallerySum(&v)){
   if(v.index!=collection.index){fclose(f);return 0;}
   if(v.serial>collection.serial)collection=v;
  }
  fclose(f);
 }
 entries=n;return 1;
}
static int galleryFlush(void){
 if(!collectionDirty)return 1;
 GalleryState v=collection;v.serial++;v.sum=gallerySum(&v);
 char path[224];snprintf(path,sizeof path,"%scollection%d.bin",collectionDir,v.serial&1);
 FILE *f=fopen(path,"wb");if(!f)return 0;
 int ok=fwrite(&v,sizeof v,1,f)==1;
 if(fclose(f)||!ok)return 0;
 collection=v;collectionDirty=0;return 1;
}
static void galleryMark(char kind,const char *key){
 if(galleryPlayback||!*key)return;
 for(int i=0;i<entries;i++)if(catalog[i].kind==kind&&!strcasecmp(catalog[i].key,key))collectEntry(i);
}
static const char *galleryKey(char kind,int slot){
 for(int i=0;i<entries;i++)if(catalog[i].kind==kind&&catalog[i].slot==slot&&seenEntry(i))return catalog[i].key;
 return NULL;
}
static void galleryEvent(const char *cmd,Page *p){
 if(galleryPlayback||!entries)return;
 int id;
 if(!strncmp(cmd,"bgm ",4))galleryMark('M',p->bgm);
 else if(!strncmp(cmd,"bg ",3))galleryMark('C',p->bg);
 else if(!strncmp(cmd,"cgreg ",6)){char key[64];if(sscanf(cmd+6,"%63s",key)==1)galleryMark('C',key);}
 else if(sscanf(cmd,"end_of_kaisou %d",&id)==1&&id>0){
  for(int i=0;i<entries;i++)if(catalog[i].kind=='R'&&catalog[i].slot==id-1)collectEntry(i);
 }else if(sscanf(cmd,"#%d",&id)==1&&id>=861&&id<=863&&nums[id]){
  for(int i=0;i<entries;i++)if(catalog[i].kind=='A'&&catalog[i].slot/3==id-861)collectEntry(i);
 }
}
