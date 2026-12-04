#pragma once
#include "TrackerSongFxCore.h"
#include <array>
namespace biscot {
inline constexpr unsigned sidStereoPairs=7, sidAudioChannels=14;
inline void sidProcessWet(std::array<float,14>& frame,TrackerSongFxCore& delay,unsigned destination,double bpm,float master,float width,const std::array<float,2>* send=nullptr) noexcept {
 if(delay.volume>0){
  float inL=frame[0],inR=frame[1];
  for(unsigned j=2;j<frame.size();j+=2){inL+=frame[j];inR+=frame[j+1];}
  if(send){inL=(*send)[0];inR=(*send)[1];}
  float l=inL,r=inR;delay.process(inL,inR,l,r,bpm);
  destination=std::min(destination,6u);
  if(!send&&destination==0&&inL==frame[0]&&inR==frame[1]){frame[0]=l;frame[1]=r;}
  else{frame[2*destination]+=l-inL;frame[2*destination+1]+=r-inR;}
 }
 // At unity do not round-trip L/R through mid/side or multiply unnecessarily.
 if(width==1.f){if(master!=1.f)for(auto& x:frame)x*=master;return;}
 for(unsigned j=0;j<frame.size();j+=2){const float mid=(frame[j]+frame[j+1])*.5f,side=(frame[j]-frame[j+1])*.5f*width;frame[j]=(mid+side)*master;frame[j+1]=(mid-side)*master;}
}
}
