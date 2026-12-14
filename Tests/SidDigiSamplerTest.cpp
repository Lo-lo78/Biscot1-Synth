#include "../Source/SidNativeSession.h"
#include <iostream>
#include <cmath>
using namespace biscot;
int main() try {
 // Real 6510 program: init RTS, play writes a 64-step periodic 4-bit burst
 // at a fast rate. It repeats once per PAL frame. No external tune required.
 std::vector<std::uint8_t> sid(124,0);sid[0]='P';sid[1]='S';sid[2]='I';sid[3]='D';sid[5]=2;sid[7]=124;sid[8]=0x10;sid[10]=0x10;sid[12]=0x10;sid[13]=1;sid[15]=1;sid[17]=1;sid[119]=0x14;
 std::vector<std::uint8_t> code{0x60,0xa2,0x00,0xbd,0x20,0x10,0x8d,0x18,0xd4,0xa0,0x10,0x88,0xd0,0xfd,0xe8,0xe0,0x40,0xd0,0xf0,0x60};
 code.resize(32,0);for(int i=0;i<64;++i)code.push_back(std::uint8_t(std::lround(7.5+7.5*std::sin(i*.28))));sid.insert(sid.end(),code.begin(),code.end());
 auto session=std::make_unique<SidNativeSession>(sid,8000.);SidDigiCapture cap(session->systemClock());session->setDigiCapture(&cap);session->setScanRate(64.);
 for(int i=0;i<10;++i)if(!session->render(nullptr,nullptr,32,1))return 1;
 session->setDigiCapture(nullptr);auto captured=cap.take();
 std::cout<<"Captured "<<captured.size()<<" distinct bursts\n";
 if(captured.empty()||captured.size()>2)return 2;
 auto bank=std::make_unique<DigiBank>();if(appendDigiSample(*bank,captured.front(),"sample A")!=0)return 3;
 if(appendDigiSample(*bank,captured.front(),"duplicate")!=-1)return 4;
 auto other=captured.front();for(auto& x:other)x=-x;
 if(appendDigiSample(*bank,other,"sample B")!=1)return 5;
 DigiSampler preview;preview.preview(*bank,0);double audition=0.;for(int i=0;i<1000&&preview.active();++i){std::array<float,14> out{};preview.tick(*bank,44100.,1,out,false);audition=std::max(audition,std::abs(double(out[0])));}if(audition<.01)return 18;
 preview.preview(*bank,0);preview.preview(*bank,1);if(!preview.active())return 19;preview.stopPreview();if(preview.active())return 20;
 if(digiMappedSample(*bank,48)!=-1||!digiMap(*bank,0,48,46,50)||!digiMap(*bank,1,51,51,51))return 12;
 if(digiMappedSample(*bank,46)!=0||digiMappedSample(*bank,50)!=0||digiMappedSample(*bank,51)!=1)return 13;
 (*bank)[0].edit[6]=5;(*bank)[1].edit[0]=50;
 if((*bank)[0].edit[0]!=100||(*bank)[1].edit[6]!=0)return 6;
 DigiSampler sampler;sampler.noteOn(*bank,48,2,1);double peak=0;
 for(int i=0;i<1000&&sampler.active();++i){std::array<float,14> out{};sampler.tick(*bank,44100.,1,out,false);for(int c=0;c<10;++c)if(out[c]!=0)return 7;peak=std::max(peak,std::abs(double(out[10])));}
 if(peak<.01)return 8;
 sampler.reset();(*bank)[0].edit[1]=1;sampler.noteOn(*bank,48,2,1);
 for(int i=0;i<200;++i){std::array<float,14> out{};sampler.tick(*bank,44100.,1,out,false);for(float x:out)if(x!=0)return 9;}
 // Normal frame-rate volume envelope is not a sample.
 SidDigiCapture slow(985248);for(int i=0;i<100;++i)slow.write(i*19705,i%16);if(!slow.take().empty())return 10;
 // Sustained loop extends beyond natural sample duration; release exits loop.
 (*bank)[0].edit[1]=0;(*bank)[0].edit[16]=1;(*bank)[0].edit[17]=20;(*bank)[0].edit[18]=60;(*bank)[0].edit[15]=.02f;
 sampler.reset();sampler.noteOn(*bank,48,4,1);
 for(int i=0;i<10000;++i){std::array<float,14> out{};sampler.tick(*bank,44100.,1,out,false);}
 if(!sampler.active())return 14;
 sampler.noteOff(*bank,48,4);
 for(int i=0;i<20000&&sampler.active();++i){std::array<float,14> out{};sampler.tick(*bank,44100.,1,out,false);}
 if(sampler.active())return 15;
 // A library larger than the MIDI keyboard has independent mapping, including MIDI note zero.
 DigiBank all;for(int i=0;i<200;++i){DigiPCM pcm(512);for(int j=0;j<512;++j)pcm[size_t(j)]=std::int16_t(10000*std::cos((i+1)*j*3.141592653589793/512.)); if(appendDigiSample(all,std::move(pcm),"sample")!=i)return 16;}
 if(all.size()!=200||digiMappedSample(all,0)!=-1||!digiMap(all,199,0,0,0)||digiMappedSample(all,0)!=199)return 17;
 DigiSampler large;large.noteOn(all,0,4,1);if(!large.active())return 19;
 std::cout<<"D418 extraction, deduplication, unassigned bank, mapped key ranges, loop/release, exclusive output and mute OK\n";return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 11;}
