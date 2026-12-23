// Index is generated from the original profile chain by compile_m2.py.
#include <fstream>
#include <set>
#include <algorithm>
namespace m2 {
struct Pattern{
 std::map<std::string,float> vars;
 std::string lip;
 std::vector<float> curve;
 float lo=0,hi=0,speed=0,early=0,late=0;
};
struct Model{
 std::string path,obj,motion,dif;
 int x=0,y=0;
};
static std::map<std::pair<std::string,std::string>,Model> models;
static std::map<std::tuple<std::string,int,std::string>,Pattern> patterns;
static std::set<std::string> unavailable;
static std::string lower(std::string s){
 for(char &c:s)if(c>='A'&&c<='Z')c+='a'-'A';
 return s;
}
static bool read(const char *path){
 std::ifstream input(path);if(!input)return false;
 std::string line;
 while(std::getline(input,line)){
  std::istringstream in(line);std::string type,id,code;
  if(!(in>>type>>id))continue;
  if(type=="model"){
   Model m;
   if(in>>code>>m.path>>m.obj>>m.motion>>m.dif>>m.x>>m.y &&
      m.path.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-.")==std::string::npos)
    models[{lower(id),code}]=m;
  }else{
   int group;if(!(in>>group>>code)||group<1||group>6)continue;
   auto &p=patterns[{id,group,code}];
   if(type=="var"){std::string k;float v;if(in>>k>>v)p.vars[k]=v;}
   if(type=="blink")in>>p.lo>>p.hi>>p.speed>>p.early>>p.late;
   if(type=="lip"){float v;in>>p.lip;while(in>>v)p.curve.push_back(v);}
  }
 }
 return !models.empty();
}
static const Model *resolve(const char fields[][64]){
 auto it=models.find({lower(fields[0]),fields[1]});
 return it==models.end()?nullptr:&it->second;
}
static Pattern resolvePattern(const Model &m,const char fields[][64]){
 Pattern result;
 for(int g=1;g<=6;g++){
  auto it=patterns.find({m.dif,g,fields[g+1]});if(it==patterns.end())continue;
  auto &p=it->second;
  for(auto &v:p.vars)result.vars[v.first]=v.second;
  if(p.speed>0){result.lo=p.lo;result.hi=p.hi;result.speed=p.speed;result.early=p.early;result.late=p.late;}
  if(!p.curve.empty()){result.lip=p.lip;result.curve=p.curve;}
 }
 return result;
}
}
