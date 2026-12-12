// SPDX-License-Identifier: AGPL-3.0-only
#include "audio.hpp"
#include "ginny.hpp"
using namespace qa;
using namespace ginny;
static void test(const Module& m) {
    for(bool pal:{false,true}) for(U lane=6;lane<9;lane++) {
        Instance s(m,48000);
        set(s,AY_GLOBAL,region,pal);
        auto audio=render(s,30000,{on(lane,69)});
        double base=(pal?53203424.:53693175.)/480.;
        auto rate=peak(audio,48000,440,4096);
        std::cout<<"Tone "<<lane-5<<" "<<(pal?"PAL":"NTSC")<<' '<<rate<<" Hz\n";
        check(std::abs(rate-base/std::round(base/440))<.2,"PSG divider");
    }
    for(U white=0;white<2;++white) {
        PSG chip;chip.write(B(0xe0|(white<<2)));
        U recurrence=0;
        do {chip.counter[3]=0;chip.clock();++recurrence;} while(chip.lfsr!=0x8000 && recurrence<65536);
        check(recurrence==(white?57337u:16u),"PSG recurrence");
        std::cout<<"PSG shift sequence "<<recurrence<<'\n';
    }
    PSG chip;chip.write(0xc3);chip.write(0x10);chip.write(0xe7);chip.clock();
    check(chip.tone[2]==259 && chip.counter[3]==517,"noise clock must follow tone 3");
    chip.write(0x9a);chip.write(0x0c);
    check(chip.volume[0]==12,"continuation");
    Instance s(m,48000);
    auto a=render(s,9000,{on(9)});set(s,9,ginny::white,0);
    auto b=render(s,9000,{on(9)});
    check(a!=b && rms(a)>.002 && rms(b)>.002,"PSG noise");
    patch(s,5,7);
    Byte data[24]{};
    for(U i=0;i<24;i++) data[i]=B(128+int(96*std::sin(6.28318530718*i/24)));
    check(s.api.sample(s.data,data,24)==AY_OK,"DAC sample");
    set(s,5,loopPcm,1);
    auto dacAudio=render(s,36000,{on(5,60),off(5,28800)});
    double dacHz=peak(dacAudio,48000,500,4096,28000);
    std::cout<<"24-byte wave at 12000: "<<dacHz<<" Hz; DAC RMS "<<rms(dacAudio,4096,28000)<<'\n';
    check(std::abs(dacHz-500.)<.2 && rms(dacAudio,34000)<.00001,"PCM rate/stop");
    set(s,5,loopPcm,0);
    auto burst=render(s,12000,{on(5,60)});
    check(rms(burst,0,180)>.02 && rms(burst,10000)<1.e-6,"DAC one-shot");
    set(s,5,dac,0);
    auto fm6=render(s,24000,{on(5,60)});
    check(std::abs(peak(fm6,48000,261.63,2000)-261.63)<.5,"FM6 restoration");
    set(s,5,dac,1);set(s,5,loopPcm,1);
    auto mix=render(s,30000,{on(5,60),on(4,69,0,2)});
    check(magnitude(mix,48000,440,4000,30000)>.015 && magnitude(mix,48000,500,4000,30000)>.015,
          "FM5 or DAC lost");
    check(magnitude(mix,48000,261.63,4000,30000)<.002,"phantom seventh channel");
}
int main(int argc,char** argv){return run(argc,argv,test);}
