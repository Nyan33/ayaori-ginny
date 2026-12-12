// SPDX-License-Identifier: AGPL-3.0-only
#include "audio.hpp"
#include "ginny.hpp"
using namespace qa;
using namespace ginny;
static void test(const Module& m) {
    Opn chip;chip.reset(false);int16_t sample[2]{};
    chip.write(0x24,0xfa);chip.write(0x25,2); // 1002, every 22 scans
    chip.write(0x26,0xf2);                    // 242, every 14 x 16 scans
    chip.write(0x27,0x0f);
    U lastA=0,lastB=0,a=0,b=0;
    for(U t=0;t<40000;t++) {
        chip.tick(sample);
        if(chip.fm.timer_a_overflow) {
            if(lastA) check(t-lastA==22*24,"timer A phase");
            lastA=t;++a;
        }
        if(chip.fm.timer_b_overflow) {
            if(lastB) check(t-lastB==14*16*24,"timer B phase");
            lastB=t;++b;
        }
    }
    check(a>=70 && b>=6 && OPN2_ReadIRQPin(&chip.fm),"missing IRQs");
    std::cout<<"Timer events A="<<a<<" B="<<b<<" over 40000 internal clocks\n";
    chip.write(0x27,0x30);
    for(int i=0;i<80;i++) chip.tick(sample);
    check(!OPN2_ReadIRQPin(&chip.fm),"IRQ reset");
    chip.write(0x27,0x40);chip.write(0xac,0x23);chip.write(0xa8,0x24);
    for(int i=0;i<120;i++) chip.tick(sample);
    check(chip.fm.mode_ch3==1 && chip.fm.fnum_3ch[0]==0x324 && chip.fm.block_3ch[0]==4,"special mode");
    chip.write(0x27,0x8f);
    for(int i=0;i<40;i++) chip.tick(sample);
    check(chip.fm.mode_csm,"CSM mode");
    Instance discrete(m,48000),integrated(m,48000);
    set(integrated,AY_GLOBAL,revision,1);
    auto a1=render(discrete,18000,{on()});
    auto b1=render(integrated,18000,{on()});
    check(a1!=b1,"no difference in revisions");
    discrete.api.reset(discrete.data);
    integrated.api.reset(integrated.data);
    check(render(discrete,18000,{on()})==a1,"shared mutable FM mode");
    check(render(integrated,18000,{on()})==b1,"shared mutable FM mode");
    set(integrated,0,fms,7);
    auto plain=render(integrated,30000,{on()});
    set(integrated,AY_GLOBAL,lfo,6);
    auto mod=render(integrated,30000,{on()});
    check(plain!=mod && magnitude(mod,48000,440,4096,30000)<.75*magnitude(plain,48000,440,4096,30000),"pitch LFO");
    Events stream{reg(0x2a,128),reg(0x2b,128)};
    for(U i=0;i<180;i++) stream.push_back(reg(0x2a,i%2?40:216,48*(i+1)));
    integrated.api.reset(integrated.data);
    auto pcm=render(integrated,9000,stream);
    check(magnitude(pcm,48000,500,500,8400)>.02,"raw register DAC");
    std::cout<<"IRQ, channel 3, CSM, isolated chip modes, LFO and AY_WRITE DAC passed\n";
}
int main(int argc,char** argv){return run(argc,argv,test);}
