#pragma once
// Optional S2V3 trailer. Only log data is restored into unused ring slots.
typedef struct {U name[96],text[1024];char voice[96];} LogRecord;
static int logPrior;
static int logWrite(FILE *f,const Page *ring,int cur){
 if(!ring||cur<0)return 1;
 int n=cur>=63?63:cur+logPrior;if(n>63)n=63;
 if(!n)return 1;
 uLong bytes=n*sizeof(LogRecord);uLongf len=compressBound(bytes);
 LogRecord *rows=malloc(bytes);Bytef *packed=malloc(len);
 if(!rows||!packed){free(rows);free(packed);return 0;}
 for(int i=0;i<n;i++){
  const Page *p=ring+((cur%64+64-n+i)%64);
  memcpy(rows[i].name,p->name,sizeof p->name);
  memcpy(rows[i].text,p->text,sizeof p->text);
  memcpy(rows[i].voice,p->voice,sizeof p->voice);
 }
 int ok=compress2(packed,&len,(Bytef*)rows,bytes,1)==Z_OK;
 U head[]={0x31474f4c,n,len,crc32(0,(Bytef*)rows,bytes)};
 ok=ok&&fwrite(head,sizeof head,1,f)==1&&fwrite(packed,len,1,f)==1;
 free(rows);free(packed);return ok;
}
static LogRecord *logRead(FILE *f,int *n){
 U h[4];*n=0;
 if(fread(h,sizeof h,1,f)!=1||h[0]!=0x31474f4c||!h[1]||h[1]>63)return NULL;
 uLongf bytes=h[1]*sizeof(LogRecord);
 if(!h[2]||h[2]>compressBound(bytes))return NULL;
 Bytef *packed=malloc(h[2]);LogRecord *rows=malloc(bytes);
 int ok=packed&&rows&&fread(packed,h[2],1,f)==1&&
  uncompress((Bytef*)rows,&bytes,packed,h[2])==Z_OK&&bytes==h[1]*sizeof(LogRecord)&&
  crc32(0,(Bytef*)rows,bytes)==h[3];
 free(packed);
 for(U i=0;ok&&i<h[1];i++)if(rows[i].name[95]||rows[i].text[1023]||rows[i].voice[95])ok=0;
 if(!ok){free(rows);return NULL;}
 *n=h[1];return rows;
}
