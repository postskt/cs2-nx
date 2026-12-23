#pragma once
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <stdexcept>
#include <vector>
#include <memory>
#include <cstdint>
#include <cassert>
using tjs_uint16=uint16_t;using tjs_int64=int64_t;using tjs_int32=int32_t;using tjs_uint32=uint32_t;using tjs_int8=int8_t;using tjs_uint8=uint8_t;using tjs_real=double;
#include "psbtypes.h"
#define TVPConsoleLog(...) ((void)0)
#define KRKRNS_LOG(...) ((void)0)
#define KrkrNSPerfScope
#define perfTextureInit(...) ((void)0)
constexpr int TVPMaxThreadNum=1;
inline int TVPGetThreadNum(){return 1;}
inline void TVPBeginThreadTask(int){}
inline void TVPEndThreadTask(){}
template<class F,class T>void TVPExecThreadTask(F f,T p){f(p);}
class tTJSBinaryStream{
 std::vector<uint8_t> data;size_t pos=0;
public:
 tTJSBinaryStream(const uint8_t*p,size_t n):data(p,p+n){}
 explicit tTJSBinaryStream(FILE*f){
  fseek(f,0,SEEK_END);long n=ftell(f);rewind(f);
  if(n<40||n>128*1024*1024)throw std::runtime_error("size");
  data.resize(n);ReadFile(f);
 }
 void ReadFile(FILE*f){if(fread(data.data(),1,data.size(),f)!=data.size())throw std::runtime_error("read");}
 size_t GetPosition(){return pos;}
 size_t GetSize(){return data.size();}
 void SetPosition(size_t p){if(p>data.size())throw std::runtime_error("offset");pos=p;}
 void ReadBuffer(void*p,size_t n){if(n>data.size()-pos)throw std::runtime_error("length");memcpy(p,data.data()+pos,n);pos+=n;}
 size_t Read(void*p,size_t n){if(pos==data.size())return 0;ReadBuffer(p,n);return n;}
 uint8_t ReadI8LE(){uint8_t b;ReadBuffer(&b,1);return b;}
};
namespace PSB{
inline void parsePSBArray(std::vector<uint32_t>*out,int w,tTJSBinaryStream*f){
 uint32_t n=0;if(w<1||w>4)throw std::runtime_error("count");
 f->ReadBuffer(&n,w);int stride=f->ReadI8LE()-12;
 if(stride<1||stride>4||n>2000000||n*stride>f->GetSize()-f->GetPosition())throw std::runtime_error("array");
 out->assign(n,0);for(auto &v:*out)f->ReadBuffer(&v,stride);
}
}
inline void krkrsdl2_prof_emote_mesh(){}
