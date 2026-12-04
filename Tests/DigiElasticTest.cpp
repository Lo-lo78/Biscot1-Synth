#include "../Source/DigiInstrumentExport.h"
#include "../Source/ParameterCatalog.h"
#include <iostream>
#include <stdexcept>
using namespace biscot;
void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
std::vector<float> render(DigiBank& bank,int note=60,bool preview=false){DigiSampler s;if(preview)s.preview(bank,0);else s.noteOn(bank,note,4,1);std::vector<float> data;for(int i=0;i<22050*9&&s.active();++i){std::array<float,14> out{};s.tick(bank,22050.,1,out,false);if(s.active())data.push_back(out[0]+out[1]);}return data;}
double tone(const std::vector<float>& x,double hz){double a=0,b=0;const size_t start=x.size()/4,end=x.size()*3/4;for(size_t i=start;i<end;++i){const double ph=i*6.283185307179586*hz/digiSampleRate;a+=x[i]*std::cos(ph);b+=x[i]*std::sin(ph);}return std::hypot(a,b)/double(end-start);}
int main() try {
 DigiBank b(1);DigiPCM pcm(digiSampleRate);for(size_t i=0;i<pcm.size();++i)pcm[i]=int16_t(18000*std::sin(i*6.283185307179586*440./digiSampleRate));b[0].pcm=std::make_shared<const DigiPCM>(pcm);digiMap(b,0,60,48,72);auto& e=b[0].edit;
 for(int j=0;j<int(e.size());++j)check(e[j]==catalog[size_t(digiEditParameter(j)-2)].initial,"defaults mismatch");
 const auto dry=render(b);check(dry.size()==22050,"default duration");
 e[22]=200;auto slow=render(b);check(std::abs(int(slow.size())-44100)<=2,"stretch duration");check(tone(slow,440)>.15&&tone(slow,440)>tone(slow,220)*5,"stretch pitch");
 e[22]=100;e[23]=12;auto high=render(b);check(high.size()==dry.size(),"pitch shift duration");check(tone(high,880)>.12&&tone(high,880)>tone(high,440)*5,"pitch shift pitch");
 e[22]=200;auto both=render(b);check(std::abs(int(both.size())-44100)<=2&&tone(both,880)>.1,"combined controls");
 e[9]=1;auto rev=render(b,60,true);check(rev.size()==both.size()&&tone(rev,880)>.1,"reverse preview");e[9]=0;
 auto instrument=digiexport::prepare(b,100);check(instrument.pcm.size()==1&&instrument.pcm[0].size()==44100&&*b[0].pcm==pcm,"static elastic export / non destructive");
 e[22]=100;e[23]=0;e[11]=1;e[19]=100;e[20]=0;DigiSampler s;s.noteOn(b,60,4,1);double left=0,right=0;for(int i=0;i<16000;++i){std::array<float,14> out{};s.tick(b,22050.,1,out,false);if(i>13000){left+=out[0]*out[0];right+=out[1]*out[1];}}check(right>left*3,"envelope pan independent of volume depth");
 e[11]=0;e[19]=0;e[20]=100;e[21]=12;auto envPitch=render(b);check(std::abs(int(envPitch.size())-11025)<=1&&tone(envPitch,880)>.15,"envelope pitch classic speed");
 e[21]=0;e[11]=1;e[20]=100;auto vca=render(b);e[20]=0;auto flat=render(b);double va=0,fa=0;for(int i=0;i<2000;++i){va+=vca[i]*vca[i];fa+=flat[i]*flat[i];}check(fa>va*20,"volume depth bypass");
 e[11]=0;e[20]=100;e[22]=200;e[16]=1;e[17]=20;e[18]=60;e[15]=.01f;s.reset();s.noteOn(b,60,4,1);for(int i=0;i<60000;++i){std::array<float,14> out{};s.tick(b,22050.,1,out,false);}check(s.active(),"elastic sustain loop");s.noteOff(b,60,4);for(int i=0;i<30000&&s.active();++i){std::array<float,14> out{};s.tick(b,22050.,1,out,false);}check(!s.active(),"elastic loop release");
 std::cout<<"Digi elastic: duration/pitch independence, preview, export, envelope pan/volume/pitch, loop/release passed\n";
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
