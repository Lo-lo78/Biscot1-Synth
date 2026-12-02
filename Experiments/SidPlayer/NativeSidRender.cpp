// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../../Source/SidNativeSession.h"
#include <fstream>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <stdexcept>
static void le(std::ostream& out,unsigned n,unsigned bytes){for(unsigned i=0;i<bytes;++i)out.put(char((n>>(8*i))&255));}
int main(int argc,char** argv)try{
 if(argc<3||argc>5){std::cerr<<"Usage: NativeSidRender input.sid output.wav [seconds 1..600] [subsong]\n";return 2;}
 unsigned sec=argc>=4?std::stoul(argv[3]):15,song=argc>=5?std::stoul(argv[4]):0;
 if(!sec||sec>600||song>256)throw std::runtime_error("Invalid duration or song");
 const auto size=std::filesystem::file_size(argv[1]);if(size<4||size>1024*1024)throw std::runtime_error("Invalid SID size");
 std::ifstream in(argv[1],std::ios::binary);std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(in)),{});
 if(data.size()!=size)throw std::runtime_error("Cannot read SID");
 const std::string magic(data.begin(),data.begin()+4);if(magic!="PSID"&&magic!="RSID")throw std::runtime_error("Not a SID file");
 biscot::SidNativeSession session(std::move(data),44100,song);
 if(std::filesystem::exists(argv[2]))throw std::runtime_error("Output exists");
 std::ofstream out(argv[2],std::ios::binary);if(!out)throw std::runtime_error("Cannot create WAV");
 unsigned frames=sec*44100;out.write("RIFF",4);le(out,36+frames*2,4);out.write("WAVEfmt ",8);le(out,16,4);le(out,1,2);le(out,1,2);le(out,44100,4);le(out,88200,4);le(out,2,2);le(out,16,2);out.write("data",4);le(out,frames*2,4);
 std::array<float,256> block{};double energy=0;
 while(frames){unsigned n=std::min(frames,unsigned(block.size()));if(!session.render(block.data(),nullptr,int(n),1.f))throw std::runtime_error("C64 playback failed");for(unsigned i=0;i<n;++i){const auto x=block[i];energy+=x*x;le(out,static_cast<std::uint16_t>(std::lround(std::clamp(x,-1.f,1.f)*32767)),2);}frames-=n;}
 if(!out)throw std::runtime_error("WAV write error");std::cout<<"Native Biscot1 audio rendered; energy="<<energy<<'\n';
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
