// SPDX-License-Identifier: AGPL-3.0-only
#include "audio.hpp"
#include "ginny.hpp"
#include <set>
using namespace qa;
using namespace ginny;
static void test(const Module& m) {
    for(bool pal:{false,true}) for(U lane=0;lane<6;lane++) {
        Instance s(m,48000);
        set(s,AY_GLOBAL,region,pal);
        auto audio=render(s,36000,{on(lane,69)});
        double hz=peak(audio,48000,440,4096);
        std::cout<<(pal?"PAL":"NTSC")<<" FM "<<lane+1<<" A4 "<<hz<<" Hz, RMS "<<rms(audio,4096)<<'\n';
        double alias=(pal?53203424.:53693175.)/1008.-48000.-hz;
        double spur=magnitude(audio,48000,alias,4096,36000);
        std::cout<<"Scan alias "<<alias<<" Hz: "<<spur<<"\n";
        check(spur<.001,"OPN multiplex leaked into audio");
        check(std::abs(hz-440.)<.6,"FM tuning");
        check(rms(audio,4096)>.01,"silent operator");
        for(U j=0;j<audio.size();j+=2) check(audio[j]==audio[j+1],"unbalanced");
    }
    Instance synth(m,44100);
    set(synth,0,pan,0);
    auto left=render(synth,22050,{on()});
    std::cout<<"Left RMS "<<rms(left,4096)<<", right "<<rms(left,4096,0,1)<<'\n';
    check(rms(left,4096,0,1)<.01,"hardware pan leakage");
    std::set<std::string> unique;
    patch(synth,0,1);
    for(U i=0;i<4;i++) {
        set(synth,0,op(i,mul),float(i+1));
        set(synth,0,op(i,tl),float(16+i*2));
    }
    for(U j=0;j<8;j++) {
        set(synth,0,alg,float(j));
        auto audio=render(synth,12000,{on()});
        check(rms(audio,1000)>.001,"silent algorithm");
        auto key=digest({reinterpret_cast<const uint8_t*>(audio.data()),audio.size()*4});
        std::cout<<"ALG "<<j<<" "<<key.substr(0,12)<<'\n';
        check(unique.insert(key).second,"identical algorithms");
    }
    for(U i=0;i<4;i++){
        patch(synth,0,1);set(synth,0,op(3,tl),127);
        set(synth,0,op(i,tl),6);set(synth,0,op(i,mul),float(i+1));
        set(synth,0,mask,float(1<<i));
        auto single=render(synth,33075,{on()});
        double expected=440.*(1+i);
        check(std::abs(peak(single,44100,expected,3000)-expected)<1.4,"operator ordering");
        set(synth,0,op(i,tl),127);
        auto muted=render(synth,8000,{on()});
        check(rms(muted,4000)<.0001,"attenuation");
    }
}
int main(int argc,char** argv){return run(argc,argv,test);}
