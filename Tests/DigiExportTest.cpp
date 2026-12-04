// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/DigiInstrumentExport.h"
#include "../Source/SidAiffWriter.h"
#include <iostream>
using namespace biscot;
int main(int argc,char** argv){
 namespace dx=biscot::digiexport;DigiBank b;
 for(int n=0;n<3;++n){DigiSample s;s.name="Digi & " + std::to_string(n);DigiPCM pcm(2205);for(size_t i=0;i<pcm.size();++i)pcm[i]=int16_t(20000*std::sin(double(i)*.1));pcm[0]=100+n;pcm.back()=200+n;s.pcm=std::make_shared<const DigiPCM>(pcm);b.push_back(std::move(s));}
 digiMap(b,0,60,58,62);digiMap(b,1,65,61,67);b[0].edit[3]=-50;b[0].edit[7]=10;b[0].edit[8]=90;b[0].edit[9]=1;b[0].edit[16]=1;b[0].edit[17]=20;b[0].edit[18]=70;b[0].edit[11]=.1f;b[0].edit[15]=.2f;b[1].edit[4]=2;b[1].edit[5]=20;b[1].edit[0]=50;
 auto p=dx::prepare(b,100);if(p.pcm.size()!=2||p.zones.size()!=2||p.zones[1].low!=63||p.zones[1].high!=67||p.zones[0].root!=60||p.zones[0].loopMode!=2||p.zones[1].tune!=220)return 1;
 if(p.pcm[0].front()!=(*b[0].pcm)[1984]||p.zones[0].loopStart>=p.zones[0].loopEnd||p.roots[1]!=65)return 2;
 auto sf2=dx::sf2(p,7,9);if(sf2.size()<100||std::string(sf2.begin(),sf2.begin()+4)!="RIFF")return 3;
 const auto sfz=dx::sfz(p);if(sfz.find("loop_sustain")==std::string::npos||sfz.find("lokey=63 hikey=67")==std::string::npos||sfz.find("transpose=2 tune=20")==std::string::npos)return 4;
 const auto raw=dx::wave(*b[2].pcm);if(raw.size()!=44+2*b[2].pcm->size())return 5;
 if(argc==2){const auto dir=std::filesystem::path(argv[1]);std::filesystem::create_directories(dir/"Samples");dx::write(dir/"test.sf2",sf2);std::ofstream(dir/"test.sfz")<<sfz;dx::lsfx(dir/"test.lsfx-instrument",p);for(size_t i=0;i<p.pcm.size();++i)dx::write(dir/"Samples"/dx::filename(i),dx::wave(p.pcm[i]));dx::write(dir/"raw.wav",raw);
  SidAiffWriter a(dir/"test.aiff",44100,2205);std::vector<float> l(2205),r(2205);for(size_t i=0;i<l.size();++i){l[i]=(*b[2].pcm)[i]/32768.f;r[i]=-l[i];}a.write(l.data(),r.data(),int(l.size()));a.finish();}
 // Sparse marks become one PCM and one export zone, in list order.
 DigiBank joined;for(int i=0;i<4;++i){DigiSample item;item.name="Source "+std::to_string(i);item.pcm=std::make_shared<const DigiPCM>(DigiPCM{int16_t(i*10+1),int16_t(i*10+2)});joined.push_back(item);}
 const auto first=joined[0].pcm,third=joined[2].pcm;const int combined=digiConcatenate(joined,{0,2,3},60,59,61);
 if(combined!=4||joined[0].pcm!=first||joined[2].pcm!=third||*joined[4].pcm!=DigiPCM{1,2,21,22,31,32}||digiMappedSample(joined,60)!=combined)return 6;
 const auto instrument=dx::prepare(joined,100);if(instrument.pcm.size()!=1||instrument.zones.size()!=1||instrument.pcm[0]!=*joined[4].pcm)return 7;
 if(digiConcatenate(joined,{0,2},60,60,60)!=-3||joined.size()!=5)return 8;
 auto copy=joined;if(digiConcatenate(copy,{0,4},60,59,61)!=5||copy[4].low!=-1||copy[4].pcm!=joined[4].pcm||digiMappedSample(copy,60)!=5)return 9;
 std::cout<<"Digi export: assigned zones, overlap, reverse, trim, loop, tune, SF2/SFZ/LSFX/WAV and AIFF passed\n";
}
