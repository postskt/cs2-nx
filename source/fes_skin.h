#pragma once
// Named sprite tables. A row can inherit its atlas from a parent array.
typedef struct {char name[48],file[48];char anchor[48];int pos,id[24];unsigned mask;} FSkinRow;
typedef struct {int size[5],n;U color[6],mask;} FTextStyle;
static void skinLayout(FTextStyle *style,const char *args){
 int a,b,c,d,e;
 int n=sscanf(args,"size %d %d %d %d %d",&a,&b,&c,&d,&e);
 if(n>0){
  int sizes[5]={a,n>1?b:0,n>2?c:0,n>3?d:0,n>4?e:0};
  for(int j=0;j<n;j++)if(sizes[j]<8||sizes[j]>42)return;
  memcpy(style->size,sizes,sizeof sizes);style->n=n;return;
 }
 char key[16];
 if(sscanf(args,"%15s %d %d %d",key,&a,&b,&c)!=4||(unsigned)a>255||(unsigned)b>255||(unsigned)c>255)return;
 const char *keys[]={"color","acolor","pcolor","vcolor","vacolor","vpcolor"};
 for(int i=0;i<6;i++)if(!strcmp(keys[i],key)){
  style->mask|=1u<<i;style->color[i]=a|(b<<8)|(c<<16);break;
 }
}
typedef struct {int group[3],capacity;char table[20][2][64];FTextStyle text,speaker;FSkinRow row[128];int count,datePos[14],dateMask;char dateFont[48];} FSkin;
static FSkinRow *skinFind(FSkin *skin,const char *name){
 for(int i=0;i<skin->count;i++)if(!strcmp(skin->row[i].name,name))return skin->row+i;
 return NULL;
}
static int skinKey(char *out,const char *p,size_t n){
 const char *valid="abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-";
 if(n>4&&!strncmp(p,"$str",4)){
  char *end;long i=strtol(p+4,&end,10);
  if(end!=p+n||i<0||i>=1024)return 0;
  p=strings[i];n=strlen(p);
 }
 if(!n||n>=48||strspn(p,valid)!=n)return 0;
 memcpy(out,p,n);out[n]=0;return 1;
}
static int skinParse(FSkin *skin){
 memset(skin,0,sizeof *skin);
 int cols[24],n=0;
 for(int i=0;i<fes.count;i++){
  const char *p=fes.line[i];
  if(*p=='#'){
   n=0;
   if(strncmp(p,"#OBJECT ",8))continue;
   p+=8;
   while(*(p=ws(p))){
    if(n==24){n=0;break;}
    size_t len=strcspn(p," \t");
    int col=-1;
    if(len==4&&!strncmp(p,"FILE",4))col=24;
    else if(len==4&&!strncmp(p,"POS2",4))col=25;
    else if((len==4||len==5)&&!strncmp(p,"ID.",3)&&isdigit((unsigned char)p[3])){
     char *end;long id=strtol(p+3,&end,10);
     if(end==p+len&&id<24)col=id;
    }
    cols[n++]=col;
    p+=len;
   }
   continue;
  }
  if(!strncmp(p,"log layout ",11))skinLayout(&skin->text,p+11);
  if(!strncmp(p,"name layout ",12))skinLayout(&skin->speaker,p+12);
  if(!strncmp(p,"data ptype NUM_O2 ",18)){
   int id,div;char font[48],field;
   if(sscanf(p+18,"%d %47s DATE_%c:%d",&id,font,&field,&div)==4&&(unsigned)id<65536&&field){
    const char *fields="YMDHNS",*at=strchr(fields,field);
    int place=div==1?0:div==10?1:div==100?2:div==1000?3:-1;
    if(at&&place>=0&&place<(at==fields?4:2)&&(!skin->dateMask||!strcmp(font,skin->dateFont))){
     int k=3+2*(at-fields)-place;
     strcpy(skin->dateFont,font);skin->datePos[k]=id;skin->dateMask|=1<<k;
    }
   }
  }
  int who,value,used=0;
  if(sscanf(p,"\\14 = %d%n",&value,&used)==1&&used&&!p[used]&&value>0&&value<=9)
   skin->capacity=value;
  used=0;
  if(i+2<fes.count&&sscanf(p,"if (\\5==%d)%n",&who,&used)==1&&used&&!p[used]&&(unsigned)who<3&&
     !strcmp(fes.line[i+2],"endif")&&sscanf(fes.line[i+1],"\\11 = %d%n",&value,&used)==1&&
     !fes.line[i+1][used]&&value>0&&value<=64)skin->group[who]=value;
  int item,state;char expr[64],extra;
  if(sscanf(p,"thumbnail[%d] settbl %d %63s %c",&item,&state,expr,&extra)==3&&
     (unsigned)item<20&&(state==1||state==2))
   strcpy(skin->table[item][state-1],expr);
  if(!n)continue;
  FSkinRow r={0};
  size_t len=strcspn(p," \t");if(!len||len>=sizeof r.name)continue;
  memcpy(r.name,p,len);p+=len;
  for(int j=0;j<n;j++){
   p=ws(p);len=strcspn(p," \t");
   if(!len)break;
   if(cols[j]==25){
    const char *sep=memchr(p,':',len);size_t k=sep?(size_t)(sep-p):0;
    if(k&&k<sizeof r.anchor&&k+1<len&&p[k]==':'){
     char *end;long id=strtol(p+k+1,&end,10);
     if(end==p+len&&id>=0&&id<=65535){if(skinKey(r.anchor,p,k))r.pos=id;}
    }
   }else if(cols[j]==24){
    if(!skinKey(r.file,p,len))break;
   }else if(cols[j]>=0){
    char *end;long v=strtol(p,&end,10);
    if(end==p+len&&v>=0&&v<=65535){r.id[cols[j]]=v;r.mask|=1u<<cols[j];}
   }
   p+=len;
  }
  if(!*r.file&&!r.mask&&!*r.anchor)continue;
  FSkinRow *old=skinFind(skin,r.name);
  if(old){
   if(*r.file)strcpy(old->file,r.file);
   if(*r.anchor){strcpy(old->anchor,r.anchor);old->pos=r.pos;}
   for(int k=0;k<24;k++)if(r.mask&(1u<<k))old->id[k]=r.id[k];
   old->mask|=r.mask;continue;
  }
  if(skin->count==128)return 0;
  skin->row[skin->count++]=r;
 }
 for(int i=0;i<skin->count;i++){
  FSkinRow *r=skin->row+i;
  const char *sub=strchr(r->name,'[');
  if(*r->file||!sub)continue;
  char parent[48]={0};memcpy(parent,r->name,sub-r->name);
  FSkinRow *base=skinFind(skin,parent);
  if(base)strcpy(r->file,base->file);
 }
 return skin->count>0;
}
static int skinLoad(FSkin *skin,const char *path){
 // Keep the caller's pending click and its source buffer intact.
 FVM *parent=malloc(sizeof *parent);if(!parent)return 0;
 *parent=fes;memset(&fes,0,sizeof fes);
 int ok=fSource(path)&&skinParse(skin);
 fReset();fes=*parent;free(parent);return ok;
}
