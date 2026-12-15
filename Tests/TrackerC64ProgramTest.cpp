#include "../Source/TrackerC64Song.h"
#include "../Source/TrackerC64Session.h"
#include <iostream>
#include <stdexcept>
using namespace biscot;
using namespace biscot::c64tracker;
static void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
int main(){try{
 auto b=initialBank();auto& p=b.at(0);p.length=4;
 p.cells(0,0)={{1,60},{2004,2},{2008,2},{2009,4},{2010,10},{2011,3},{2007,2048}};
 p.cells(1,0)={{1,64}};p.cells(2,0)={{1,67}};p.cells(3,0)={{1,72}};
 TrackerSong s;s.laneLengths={1,1,1};auto& e=s.atStep(0,0);e.insert(1);e.values[1]=0;e.values[6]=4;
 TrackerSong second=s;second.lanes[0][0].insert(3);second.lanes[0][0].values[3]=12;
 for(bool dual:{false,true})for(bool ntsc:{false,true}){
  Config c;c.dual=dual;c.ntsc=ntsc;c.model8580=false;c.second8580=true;c.title="Native test";
  auto out=compileSong(c,b,{&s,&second});check(out.fits(),"RAM");auto sid=out.sid();auto prg=out.prg();
  check(sid[5]==(dual?3:2)&&sid[0x7a]==(dual?0x42:0),"PSID header");
  check(prg[0]==1&&prg[1]==8&&out.monitor.used==out.image.size(),"PRG and RAM accounting");
  Session sess(std::move(out),44100);std::vector<float> l(44100),r(44100);
  for(size_t at=0;at<l.size();at+=128)check(sess.render(l.data()+at,r.data()+at,int(std::min<size_t>(128,l.size()-at))),"reSIDfp rendering");
  double energy=0,stereo=0;for(size_t i=0;i<l.size();++i){energy+=std::abs(l[i]);stereo+=std::abs(l[i]-r[i]);}
  check(sess.peakObserved.load()>0,"Observed CPU peak");check(energy>1.,"audible 6510 output");check(dual?stereo>1.:stereo==0.,"stereo routing");
  std::cout<<(dual?"Dual":"Single")<<" "<<(ntsc?"NTSC":"PAL")<<" RAM "<<sess.program.monitor.used<<" CPU peak "<<sess.program.monitor.cpuPeak(c)<<" energy "<<energy<<"\n";
 }
 // Independent Pattern banks: slot 0 may contain different musical data
 // on each chip, and a copied Pattern must not share mutable cells.
 auto b2=b;Config dualCfg;dualCfg.dual=true;
 auto shared=compileSong(dualCfg,b,{&s,&s});
 auto cloned=compileSong(dualCfg,{&b,&b2},{&s,&s});
 check(shared.image==cloned.image,"legacy shared-bank migration");
 b2.at(0).cells(0,0)[0].value=72;
 check(b.at(0).view(0,0)[0].value==60,"independent Pattern copy");
 auto distinct=compileSong(dualCfg,{&b,&b2},{&s,&s});
 auto firstRegister=[&](unsigned reg){const auto off=distinct.recordAddresses[0]-loadAddress;for(unsigned i=0;i<distinct.image[off];++i){if(distinct.image[off+1+2*i]==reg)return unsigned(distinct.image[off+2+2*i]);}return 0u;};
 check((firstRegister(0)|(firstRegister(1)<<8))==frequency(60,dualCfg),"SID 1 own Pattern frequency");
 check((firstRegister(32)|(firstRegister(33)<<8))==frequency(72,dualCfg),"SID 2 own Pattern frequency");
 b2.at(7)=b2.at(0);b2.at(7).cells(0,0)[0].value=55;
 check(b2.at(0).view(0,0)[0].value==72,"independent copied destination slot");
 std::cout<<"Independent SID Pattern banks passed\n";
 // A real hardware LFO destination must change the emitted writes, not just metadata.
 auto plain=compileSong(Config{},b,{&s,&second});
 p.cells(0,2)={{1123,4},{1124,0},{1133,12}};
 auto mod=compileSong(Config{},b,{&s,&second});check(mod.image!=plain.image,"LFO register writes");
 check(parameter(2003)==nullptr&&parameter(2007)->max==4095&&parameter(2008)->max==15,"native catalog");
 std::cout<<"Native C64 compiler and actual 6510/reSIDfp playback passed\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
