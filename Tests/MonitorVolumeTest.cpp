// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/MonitorVolume.h"
#include <cmath>
#include <iostream>
int main(){using namespace biscot;int errors=0;auto check=[&](bool ok){if(!ok)++errors;};auto eq=[](float a,float b){return std::abs(a-b)<1.e-5f;};
 check(monitorVolumeDefault==80&&monitorVolumeStep==5);check(monitorVolumeClamp(-5)==0&&monitorVolumeClamp(105)==100);
 check(eq(monitorVolumeGain(80),.8f)&&eq(monitorVolumeGain(0),0)&&eq(monitorVolumeGain(100),1));
 for(double rate:{44100.,48000.,96000.}){MonitorVolumeRamp ramp;ramp.prepare(rate,80);check(ramp.settled()&&eq(ramp.next(),.8f));ramp.setTarget(0);float prev=.8f;for(int n=0;n<int(rate*.005);++n){ramp.setTarget(0);float x=ramp.next();check(x<=prev+1.e-6f&&x>=-1.e-6f);prev=x;}check(ramp.settled()&&eq(ramp.next(),0));ramp.setTarget(100);for(int n=0;n<int(rate*.005);++n)ramp.next();check(ramp.settled()&&eq(ramp.next(),1));ramp.setTarget(20);ramp.next();ramp.setTarget(60);for(int n=0;n<int(rate*.005);++n)ramp.next();check(eq(ramp.next(),.6f));ramp.reset(80);check(eq(ramp.next(),.8f));}
 // Constant linear gain preserves ratios, adds no signal-dependent attenuation or clipping.
 check(eq(2.f*monitorVolumeGain(80),1.6f)&&eq(-.25f*monitorVolumeGain(80),-.2f));
 if(errors){std::cerr<<errors<<" monitor checks failed\n";return 1;}std::cout<<"Monitor volume ramp and linear gain passed\n";
}
