// Optional regeneration with Warren v2 on disk. Build on the host, never on the board.
// c++ -std=c++11 -Isrc tools/pack_tools_banner.cpp -o /tmp/pack && /tmp/pack > src/deck_art.h
#include "warren_art.h"
#include <cassert>
#include <cstdio>
#include <algorithm>
#include <vector>
using namespace warrenart;
using std::vector;
using std::min;

static vector<int> unpack(const uint8_t* p,int size) {
  vector<int> d;
  while(int(d.size())<size){
    int b=*p++, len=(b>>5)+1;
    if(len==8) len+=*p++;
    d.insert(d.end(),len,b&31);
  }
  assert(int(d.size())==size);
  return d;
}

static void encode(vector<int>& dest, const vector<int>& line) {
  for(size_t x=0; x<line.size(); ) {
    int i=line[x],n=1;
    while(x+n<line.size() && line[x+n]==i && n<263)n++;
    dest.push_back(i|(min(n-1,7)<<5));
    if(n>=8) dest.push_back(n-8);
    x+=n;
  }
}

template<class List> static void array(const char* type,const char* name,const List& a) {
  printf("static const %s %s[] = {",type,name);
  int i=0;
  for(auto b:a){ if(i++%32==0) printf("\n  "); printf("%d,",int(b)); }
  puts("\n};");
}

int main(){
  puts("// Generated from the RabbitMesh Warren v2 portraits and nine backgrounds.\n#pragma once\n#include <stdint.h>\nnamespace rmtools { namespace bannerart {");
  const auto src=unpack(rabbit,RW*RH);
  vector<int> face;
  for(int y=0;y<70;y++){
    vector<int> row;
    for(int x=0;x<58;x++){
      const int ix=(x*RW+RW/2)/58,iy=(y*RW+RW/2)/58;
      row.push_back(src[iy*RW+ix]);
    }
    encode(face,row);
  }
  vector<int> city, offsets;
  for(int id=0;id<9;id++){
    offsets.push_back(city.size());
    const auto bg=unpack(scenes[id],SW*SH);
    for(int y=0;y<36;y++){
      vector<int> row;
      for(int x=0;x<160;x++){
        int ix=x<100 ? x : min(159,x+9);
        int iy=y*2+3;
        if(id==0){
          iy=8+(3*y+1)/2;
          if(x>=100){ ix=131+(x-122)*3/2; if(ix>159)ix=60-x+141; }
        }
        // Keep the interior dark and constant under the type.
        row.push_back(x>=47 && x<=100 ? 0 : bg[iy*SW+ix]);
      }
      encode(city,row);
    }
  }
  assert(city.size()<65536);
  array("uint8_t","face",face);
  array("uint16_t","outfit",colors);
  array("uint8_t","city",city);
  array("uint16_t","offsets",offsets);
  array("uint16_t","sky",scenery);
  puts("} }");
  fprintf(stderr,"Banner payload %zu bytes\n",face.size()+city.size()+sizeof colors+sizeof scenery+2*offsets.size());
}
