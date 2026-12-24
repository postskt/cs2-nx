#pragma once
// Profile-local history. Snapshots alternate so a torn write leaves a valid copy.
#define SEEN_CAP 262144u
static uint64_t seenTable[SEEN_CAP];
static U seenCount,seenGeneration,seenDirty;
static uint64_t pageKey(const Page *p){
 uint64_t h=14695981039346656037ULL;
 const void *data[]={curScene,&pc,p->name,p->text};
 size_t lengths[]={strlen(curScene),sizeof pc,0,0};
 while(lengths[2]<sizeof p->name&&p->name[lengths[2]/4])lengths[2]+=4;
 while(lengths[3]<sizeof p->text&&p->text[lengths[3]/4])lengths[3]+=4;
 for(int i=0;i<4;i++){
  const unsigned char *b=data[i];
  h=(h^lengths[i])*1099511628211ULL;
  for(size_t j=0;j<lengths[i];j++)h=(h^b[j])*1099511628211ULL;
 }
 return h?h:1;
}
static int seenLookup(uint64_t key,int insert){
 if(!key)return 0;
 U i=(U)key&(SEEN_CAP-1);
 while(seenTable[i]){
  if(seenTable[i]==key)return 1;
  i=(i+1)&(SEEN_CAP-1);
 }
 if(insert&&seenCount<SEEN_CAP*3/4){seenTable[i]=key;seenCount++;seenDirty++;}
 return 0;
}
static const char *seenFile(U seq){return seq&1?ROOT "seen1.bin":ROOT "seen0.bin";}
static U seenCrc(U *hdr,uint64_t *data){
 return crc32(crc32(0,(Bytef*)hdr,12),(Bytef*)data,hdr[2]*8);
}
static void seenLoad(void){
 memset(seenTable,0,sizeof seenTable);seenCount=seenGeneration=seenDirty=0;
 for(int i=0;i<2;i++){
  FILE *f=fopen(seenFile(i),"rb");if(!f)continue;
  U h[4];uint64_t *data=NULL;
  if(fread(h,sizeof h,1,f)==1&&h[0]==0x314e4553&&h[1]>seenGeneration&&h[2]&&h[2]<=SEEN_CAP*3/4&&
     (data=malloc(h[2]*8))&&fread(data,8,h[2],f)==h[2]&&fgetc(f)==EOF&&seenCrc(h,data)==h[3]){
   memset(seenTable,0,sizeof seenTable);seenCount=0;
   for(U j=0;j<h[2];j++)seenLookup(data[j],1);
   seenGeneration=h[1];seenDirty=0;
  }
  free(data);fclose(f);
 }
}
static int seenFlush(void){
 if(!seenDirty)return 1;
 uint64_t *data=malloc(seenCount*8);if(!data)return 0;
 U h[]={0x314e4553,seenGeneration+1,seenCount,0},n=0;
 for(U i=0;i<SEEN_CAP;i++)if(seenTable[i])data[n++]=seenTable[i];
 h[3]=seenCrc(h,data);
 FILE *f=fopen(seenFile(h[1]),"wb");
 int ok=f&&fwrite(h,sizeof h,1,f)==1&&fwrite(data,8,n,f)==n;
 if(f&&fclose(f))ok=0;
 if(ok){seenGeneration=h[1];seenDirty=0;}
 free(data);return ok;
}
