#include "emotefile.h"
#include <zlib.h>
extern "C" uint8_t* asset_bytes(const char*,uint32_t*);
// Plain PSB 2/3/4 and zlib-wrapped PSZ container support.
bool emoteplayer::emotefile::openPlain(const char* path){
 if(filePtr)return false;
 uint32_t n=0;
 std::unique_ptr<uint8_t,decltype(&free)> bytes(asset_bytes(path,&n),free);
 auto sig=bytes.get();
 if(!sig||n<16)return false;
 if(!memcmp(sig,"PSZ\0",4)){
  uint32_t csize=0,usize=0;
  memcpy(&csize,sig+4,4);
  memcpy(&usize,sig+8,4);
  if(csize>n-16||usize<40||usize>128*1024*1024)return false;
  uint8_t *raw=(uint8_t*)malloc(usize);
  if(!raw)return false;
  uLongf outLen=usize;
  if(uncompress(raw,&outLen,sig+16,csize)!=Z_OK||outLen!=usize){free(raw);return false;}
  bytes.reset(raw);
  sig=raw;
  n=usize;
 }
 if(n<40||memcmp(sig,"PSB\0",4)||sig[4]<2||sig[4]>4||sig[5]||sig[6]||sig[7])return false;
 filePtr=new tTJSBinaryStream(sig,n);
 bytes.reset();
 filePtr->ReadBuffer(&_header,40);
 auto table=[&](uint32_t pos,std::vector<uint32_t>&v){
  filePtr->SetPosition(pos);readListInfo(&v);
 };
 table(_header.offsetNames,charset);readListInfo(&namesData);readListInfo(&nameIndexes);
 for(uint32_t leaf:nameIndexes){
  std::string key;
  for(uint32_t i=namesData.at(leaf);i;){
   uint32_t parent=namesData.at(i),ch=i-charset.at(parent);
   if(!ch||ch>255||key.size()>1024)return false;
   key.push_back((char)ch);i=parent;
  }
  std::reverse(key.begin(),key.end());namesCache.push_back(key);
 }
 table(_header.offsetStrings,stringsOffset);
 table(_header.offsetChunkOffsets,chunkOffsets);table(_header.offsetChunkLengths,chunkLengths);
 if(chunkLengths.size()!=chunkOffsets.size())return false;
 for(size_t i=0;i<chunkOffsets.size();i++)
  if(uint64_t(_header.offsetChunkData)+chunkOffsets[i]+chunkLengths[i]>GetSize())return false;
 for(auto i:stringsOffset)if(uint64_t(_header.offsetStringsData)+i>=GetSize())return false;
 std::map<std::string,uint32_t> root;
 if(!parseObject(root,_header.offsetEntries)||!root.count("object")||!root.count("metadata")||!root.count("source")||!root.count("screenSize"))return false;
 return GenerateAniTree();
}
