// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidOfflineRender.h"
#include "../Source/SidWavWriter.h"
#include "../Source/SidAiffWriter.h"
#include <chrono>
#include <iostream>
int main(int argc,char** argv) try {
 if(argc!=2)return 1;
 std::ifstream in(argv[1],std::ios::binary);std::vector<uint8_t> data((std::istreambuf_iterator<char>(in)),{});if(data.empty())return 2;
 const auto dir=std::filesystem::temp_directory_path()/("biscot-playlist-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 if(!std::filesystem::create_directory(dir))return 3;
 struct Cleanup{std::filesystem::path p;~Cleanup(){std::error_code e;std::filesystem::remove_all(p,e);}} cleanup{dir};
 constexpr int rate=44100,start=rate/4,end=rate,keep=end-start,total=keep*2;
 biscot::SidWavWriter wav(dir/"playlist.wav",rate,total);biscot::SidAiffWriter aiff(dir/"playlist.aiff",rate,total);
 std::array<float,256> l{},r{};biscot::SidOfflineRender::AudioBlock audio{};
 for(int bus:{1,6}){
  biscot::SidMixSnapshot p{};for(size_t i=0;i<p.size();++i)p[i]=biscot::sidPlayerParameters[i].initial;
  for(unsigned i=0;i<5;++i)p[biscot::sidOutputFirst+i]=float(bus);
  auto render=std::make_unique<biscot::SidOfflineRender>(data,rate,0,p,120,false);double energy=0;
  for(int pos=0;pos<end;){const int n=std::min(256,(pos<start?start:end)-pos);if(!render->renderBuses(audio,n))return 4;
   if(pos>=start){for(int i=0;i<n;++i){l[i]=audio[2*bus][i];r[i]=audio[2*bus+1][i];energy+=l[i]*l[i]+r[i]*r[i];for(int c=0;c<14;++c)if(c!=2*bus&&c!=2*bus+1&&std::abs(audio[c][i])>1e-6)return 5;}wav.write(l.data(),r.data(),n);aiff.write(l.data(),r.data(),n);}pos+=n;
  }if(energy<.001)return 6;
 }
 wav.finish();aiff.finish();if(std::filesystem::file_size(dir/"playlist.wav")!=56+total*8||std::filesystem::file_size(dir/"playlist.aiff")!=54+total*6)return 7;
 {biscot::SidWavWriter large(dir/"large.wav",rate,600000000);}
 std::ifstream h(dir/"large.wav",std::ios::binary);char tag[4];h.read(tag,4);if(std::string(tag,4)!="RF64")return 8;h.close();
 std::cout<<"Two trimmed tracks, independent output routing, WAV/AIFF concatenation and RF64 header OK\n";return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 9;}
