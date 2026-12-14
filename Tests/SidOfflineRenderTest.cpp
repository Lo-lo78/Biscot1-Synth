// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidOfflineRender.h"
#include "../Source/SidWavWriter.h"
#include <fstream>
#include <iostream>
#include <iterator>
int main(int argc,char** argv) try {
 if(argc<2||argc>3)return 1;
 // Optional output must be a WAV, never a test database or SID fixture.
 if(argc==3&&std::filesystem::path(argv[2]).extension()!=".wav"){
  std::cerr<<"Optional export path must end in .wav; refusing to overwrite "<<argv[2]<<'\n';return 27;
 }
 std::ifstream in(argv[1],std::ios::binary);std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(in)),{});if(data.empty())return 2;
 biscot::SidMixSnapshot p{};for(size_t i=0;i<p.size();++i)p[i]=biscot::sidPlayerParameters[i].initial;
 if(biscot::sidPlaybackRate(0,false,90,120)!=1||biscot::sidPlaybackRate(-50,false,120,120)!=.5||biscot::sidPlaybackRate(0,true,90,120)!=.75)return 3;
 for(double rate:{44100.,48000.,96000.}){
  auto live=std::make_unique<biscot::SidNativeSession>(data,rate);live->setOutputRouting({0,0,0,0,0});
  auto mix=std::make_unique<biscot::SidOfflineRender>(data,rate,0,p,120);
  std::array<float,256> l{},r{},refL{},refR{};double energy=0;
  for(int n=0;n<40;++n){if(!mix->render(l.data(),r.data(),256)||!live->render(refL.data(),refR.data(),256,1.f))return 4;for(size_t i=0;i<l.size();++i){if(std::abs(l[i]-refL[i])>1e-6f||std::abs(r[i]-refR[i])>1e-6f)return 5;energy+=l[i]*l[i];}}
  if(energy<.01)return 6;
  // Render the actual five dry stereo buses from one session, preserving shared filter.
  auto routed=p;routed[biscot::sidOutputFirst]=5;routed[biscot::sidOutputFirst+1]=5;routed[38]=1;
  const auto saved=routed;
  auto split=std::make_unique<biscot::SidOfflineRender>(data,rate,0,routed,120,true);
  auto reference=std::make_unique<biscot::SidNativeSession>(data,rate);
  reference->setFilter(0,0,0,0,0,true);reference->setOutputRouting(biscot::sidExportRoutes);
  biscot::SidOfflineRender::AudioBlock audio{},ref{};std::array<float*,12> pointers{};
  for(unsigned j=0;j<12;++j)pointers[j]=ref[j+2].data();
  double splitEnergy=0;
  for(int n=0;n<40;++n){if(!split->renderBuses(audio,256)||!reference->render(ref[0].data(),ref[1].data(),256,1.f,pointers))return 7;
   for(int c=0;c<14;++c)for(int i=0;i<256;++i){if(std::abs(audio[c][i]-ref[c][i])>1e-6f)return 8;if(c<2&&audio[c][i]!=0)return 9;if(c>=2)splitEnergy+=audio[c][i]*audio[c][i];}}
  if(splitEnergy<.01||routed!=saved)return 10;
  auto muted=p;muted[2]=1;muted[38]=1;split=std::make_unique<biscot::SidOfflineRender>(data,rate,0,muted,120,true);
  reference=std::make_unique<biscot::SidNativeSession>(data,rate);reference->setFilter(0,0,0,0,0,true);reference->setVoice(0,1.,true);reference->setOutputRouting(biscot::sidExportRoutes);
  for(int n=0;n<40;++n){if(!split->renderBuses(audio,256)||!reference->render(ref[0].data(),ref[1].data(),256,1.f,pointers))return 17;for(int c=0;c<14;++c)for(int i=0;i<256;++i)if(std::abs(audio[c][i]-ref[c][i])>1e-6f)return 18;}
  // TEST32.30: full waveform None must be identical to mute in export.
  auto none=p;none[8]=-1;none[38]=1;
  split=std::make_unique<biscot::SidOfflineRender>(data,rate,0,none,120,true);
  auto muteRef=std::make_unique<biscot::SidOfflineRender>(data,rate,0,muted,120,true);
  for(int n=0;n<40;++n){if(!split->renderBuses(audio,256)||!muteRef->renderBuses(ref,256)||audio!=ref)return 44;}
  std::cout<<rate<<" Hz: Waveform None and mute export parity OK\n";
  // Actual audio: the local and global fade envelopes multiply on all
  // dry buses and FX taps, without changing the source clock.
  auto fadeMix=p;fadeMix[41]=0;fadeMix[38]=1;
  auto faded=std::make_unique<biscot::SidOfflineRender>(data,rate,0,fadeMix,120,true);
  auto unfaded=std::make_unique<biscot::SidOfflineRender>(data,rate,0,fadeMix,120,true);
  const biscot::SidSongFade global{20,0,0,0};
  const std::vector<biscot::SidCaptureMarker> slices{{.04,.16,false,{},biscot::SidSliceContent::normal,{20,30,0,4}}};
  double fadePos=0.,fadeEnergy=0.;
  for(int n=0;n<100;++n){double a=0.,b=0.;biscot::SidFxTapBlock taps{},rawTaps{};
   if(!faded->renderBuses(audio,256,&a,&taps,&global,fadePos,0.,1000.,false,&slices,fadePos)||!unfaded->renderBuses(ref,256,&b,&rawTaps)||std::abs(a-b)>1.e-9)return 40;
   for(int i=0;i<256;++i){const double seconds=(fadePos+a*i/256)/rate;const float gain=biscot::sidSongFadeGain(global,seconds*1000.,0.,1000.)*biscot::sidSliceFadeGain(slices,seconds);
    for(int c=0;c<14;++c){if(std::abs(audio[c][i]-ref[c][i]*gain)>2.e-6f)return 41;fadeEnergy+=ref[c][i]*ref[c][i];}
    for(size_t c=0;c<taps.size();++c)if(std::abs(taps[c][i]-rawTaps[c][i]*gain)>2.e-6f)return 42;
   }fadePos+=a;
  }if(fadeEnergy<.01)return 43;
  // The actual offline player must apply the same event pan as the native session.
  auto panMix=p;panMix[38]=1;panMix[biscot::sidEventPanIndex(0)]=100;panMix[biscot::sidEventPanIndex(0,1)]=45;
  split=std::make_unique<biscot::SidOfflineRender>(data,rate,0,panMix,120,true);
  reference=std::make_unique<biscot::SidNativeSession>(data,rate);reference->setFilter(0,0,0,0,0,true);reference->setOutputRouting(biscot::sidExportRoutes);reference->setEventPan(0,100,45,0,0);
  double panDifference=0.;for(int n=0;n<40;++n){if(!split->renderBuses(audio,256)||!reference->render(ref[0].data(),ref[1].data(),256,1.f,pointers))return 37;for(int c=0;c<14;++c)for(int i=0;i<256;++i)if(std::abs(audio[c][i]-ref[c][i])>1e-6f)return 38;for(int i=0;i<256;++i)panDifference+=std::abs(audio[2][i]-audio[3][i]);}if(panDifference<.01)return 39;
  // Wet-only output is captured on 13/14, even when original routing has no Main send.
  auto fx=p;for(unsigned i=0;i<5;++i)fx[biscot::sidOutputFirst+i]=5;fx[38]=1;fx[39]=10;fx[41]=100;split=std::make_unique<biscot::SidOfflineRender>(data,rate,0,fx,120,true);double wet=0;auto dryFx=fx;dryFx[41]=0;auto dry=std::make_unique<biscot::SidOfflineRender>(data,rate,0,dryFx,120,true);
  for(int n=0;n<100;++n){if(!split->renderBuses(audio,256)||!dry->renderBuses(ref,256))return 19;for(int c=0;c<12;++c)for(int i=0;i<256;++i)if(std::abs(audio[c][i]-ref[c][i])>1e-6f)return 20;for(int i=0;i<256;++i){wet+=audio[12][i]*audio[12][i]+audio[13][i]*audio[13][i];if(audio[0][i]!=0||audio[1][i]!=0)return 28;}}
  if(wet<.001)return 21;
  // Tail is wet only and never advances the native SID; duration is supplied by caller.
  split->renderTail(audio,256);double tail=0.;for(int i=0;i<256;++i){for(int c=0;c<12;++c)if(audio[c][i]!=0.f)return 34;tail+=audio[12][i]*audio[12][i]+audio[13][i]*audio[13][i];}if(tail<=0.)return 35;
  dry->renderTail(ref,256);for(int c=0;c<14;++c)for(int i=0;i<256;++i)if(ref[c][i]!=0.f)return 36;

  // User routing: dry on 13/14, delay on 3/4, then sum both on 13/14.
  fx[biscot::sidDelayOutputIndex]=1;dryFx[biscot::sidDelayOutputIndex]=1;
  for(unsigned j=0;j<5;++j){fx[biscot::sidOutputFirst+j]=6;dryFx[biscot::sidOutputFirst+j]=6;}
  auto liveFx=std::make_unique<biscot::SidOfflineRender>(data,rate,0,fx,120,false);
  dry=std::make_unique<biscot::SidOfflineRender>(data,rate,0,dryFx,120,false);
  fx[biscot::sidDelayOutputIndex]=6;auto summed=std::make_unique<biscot::SidOfflineRender>(data,rate,0,fx,120,false);
  biscot::SidOfflineRender::AudioBlock sum{};wet=0;
  for(int n=0;n<100;++n){if(!liveFx->renderBuses(audio,256)||!dry->renderBuses(ref,256)||!summed->renderBuses(sum,256))return 29;
   for(int i=0;i<256;++i){for(int c=0;c<14;++c){if(c!=2&&c!=3&&c!=12&&c!=13&&audio[c][i]!=0)return 30;if(c<12&&sum[c][i]!=0)return 31;}
    for(int c=0;c<2;++c){if(audio[12+c][i]!=ref[12+c][i]||std::abs(sum[12+c][i]-audio[12+c][i]-audio[2+c][i])>1e-6f)return 32;wet+=audio[2+c][i]*audio[2+c][i];}}}
  if(wet<.001)return 33;
  for(float speed:{-75.f,-50.f,50.f,100.f}){auto adjusted=p;adjusted[biscot::sidSpeedIndex]=speed;mix=std::make_unique<biscot::SidOfflineRender>(data,rate,0,adjusted,120);double energy2=0;for(int n=0;n<40;++n){if(!mix->render(l.data(),r.data(),256))return 11;for(float x:l){if(!std::isfinite(x))return 12;energy2+=x*x;}}if(energy2<.01)return 13;}
  std::cout<<rate<<" Hz: stereo parity, seven simultaneous buses, mute and delay and speed rendering OK\n";
 }
 // TEST15: oscillator pitch is preserved while the C64 timeline moves at
 // a different rate. Verify the AUDIO crossings, not only the register ratio.
 for(double sr:{44100.,48000.,96000.}){
  auto measure=[&](double tempo,double varispeed){
   auto d=std::make_unique<biscot::SidRegisterSynth>();d->prepare(985248.,sr);d->setModel(false);d->setVoice(3,0.,true);
   d->setPlaybackRate(tempo*varispeed,tempo);d->write(0,0x68);d->write(1,0x1d);d->write(5,0);d->write(6,0xf0);d->write(24,15);d->write(4,0x21);
   unsigned frames=0,crossings=0;double previous=0;
   d->clock(unsigned(std::llround(985248.*tempo*varispeed)),[&](double v){if(frames>sr*.1&&previous<=0&&v>0)++crossings;previous=v;++frames;});
   if(std::abs(double(frames)-sr)>2)throw std::runtime_error("Tempo sample count");return crossings;
  };
  const auto base=measure(1.,1.);
  for(double tempo:{.25,.5,1.5,2.})if(std::abs(int(measure(tempo,1.))-int(base))>2)return 23;
  if(std::abs(int(measure(1.,.5))*2-int(base))>4||std::abs(int(measure(1.,2.))-int(base)*2)>4)return 24;
  const auto synced=biscot::sidPlaybackRates(0,0,true,180,120);if(synced.clock!=1.5||synced.tempo!=1.5)return 25;
  auto q=p;q[biscot::sidTempoIndex]=50.;auto tempoRender=std::make_unique<biscot::SidOfflineRender>(data,sr,0,q,120.);if(tempoRender->playbackRate()!=1.5)return 26;
  std::cout<<sr<<" Hz: tempo pitch preservation and independent varispeed OK ("<<base<<" crossings)\n";
 }
 // Verify actual cycle-to-sample relationship rather than merely the helper.
 auto chip=std::make_unique<biscot::SidRegisterSynth>();chip->prepare(985248.,48000.);
 for(double speed:{.25,.5,1.,1.5,2.}){chip->reset();chip->setPlaybackRate(speed);int frames=0;chip->clockFrame(985248,[&](const biscot::SidAudioFrame&){++frames;});if(std::abs(frames-int(48000/speed))>1)return 14;}
 if(argc==3){auto mix=std::make_unique<biscot::SidOfflineRender>(data,48000.,0,p,120.);biscot::SidWavWriter wav(argv[2],48000,48000);std::array<float,256> l{},r{};for(int pos=0;pos<48000;){const int n=std::min(256,48000-pos);if(!mix->render(l.data(),r.data(),n))return 16;wav.write(l.data(),r.data(),n);pos+=n;}wav.finish();
  // Optional local export fixture: five synchronous float WAV files.
  auto split=std::make_unique<biscot::SidOfflineRender>(data,48000.,0,p,120.,true);biscot::SidOfflineRender::AudioBlock audio{};
  std::array<std::unique_ptr<biscot::SidWavWriter>,5> tracks;const auto path=std::filesystem::path(argv[2]);
  for(unsigned j=0;j<5;++j){auto output=path;output.replace_extension(".track"+std::to_string(j+1)+".wav");tracks[j]=std::make_unique<biscot::SidWavWriter>(output,48000,48000);}
  for(int pos=0;pos<48000;){const int n=std::min(256,48000-pos);if(!split->renderBuses(audio,n))return 22;for(unsigned j=0;j<5;++j)tracks[j]->write(audio[2*(j+1)].data(),audio[2*(j+1)+1].data(),n);pos+=n;}
  for(auto& track:tracks)track->finish();
 }
 return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 15;}
