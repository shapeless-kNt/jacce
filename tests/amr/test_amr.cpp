#include "AmrPlayer.h"
#include <cassert>
#include <vector>
int main(){
 using jacce::audio::AmrPlayer;
 std::vector<uint8_t> data={'#','!','A','M','R','\n'};
 unsigned type=0;
 for(unsigned bytes:{13,14,16,18,20,21,27,32,6}){
  data.push_back((type++<<3)|4);
  data.insert(data.end(),bytes-1,0);
 }
 for(unsigned chunk=1;chunk<=data.size();++chunk){
  AmrPlayer player;
  unsigned count=0;
  auto sink=[&](const int16_t*,unsigned frames,unsigned channels,unsigned rate){
   ++count;return frames==160&&channels==1&&rate==8000;
  };
  for(unsigned i=0;i<data.size();i+=chunk)
   assert(player.push(data.data()+i,std::min<unsigned>(chunk,data.size()-i),sink));
  assert(count==9&&player.done());
 }
 auto sink=[](const int16_t*,unsigned,unsigned,unsigned){return true;};
 AmrPlayer shortFrame,invalid,reserved;
 assert(shortFrame.push(data.data(),data.size()-1,sink)&&!shortFrame.done());
 assert(!invalid.push(data.data()+1,5,sink));
 data[6]=0x4c;
 assert(!reserved.push(data.data(),data.size(),sink));
}
