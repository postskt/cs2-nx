#pragma once
// Named sprite tables. A row can inherit its atlas from a parent array.
typedef struct {char name[48],file[48];int id[4];unsigned mask;} FSkinRow;
typedef struct {FSkinRow row[128];int count;} FSkin;
static FSkinRow *skinFind(FSkin *skin,const char *name){
 for(int i=0;i<skin->count;i++)if(!strcmp(skin->row[i].name,name))return skin->row+i;
 return NULL;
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
    cols[n++]=len==4&&!strncmp(p,"FILE",4)?4:
      len==4&&!strncmp(p,"ID.",3)&&p[3]>='0'&&p[3]<='3'?p[3]-'0':-1;
    p+=len;
   }
   continue;
  }
  if(!n)continue;
  FSkinRow r={0};
  size_t len=strcspn(p," \t");if(!len||len>=sizeof r.name)continue;
  memcpy(r.name,p,len);p+=len;
  for(int j=0;j<n;j++){
   p=ws(p);len=strcspn(p," \t");
   if(!len)break;
   if(cols[j]==4){
    if(len>=sizeof r.file||strspn(p,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=len)break;
    memcpy(r.file,p,len);
   }else if(cols[j]>=0){
    char *end;long v=strtol(p,&end,10);
    if(end==p+len&&v>=0&&v<=65535){r.id[cols[j]]=v;r.mask|=1u<<cols[j];}
   }
   p+=len;
  }
  if(!*r.file&&!r.mask)continue;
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
