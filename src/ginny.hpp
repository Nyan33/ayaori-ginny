// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "aychip.hpp"
#include "chips.hpp"

namespace ginny {
using namespace aychip;
enum : U {revision=3,lfo=4,alg=5,feedback=6,fms=7,ams=8,pan=9,dac=10,pcmRate=11,
          loopPcm=12,psgLevel=13,white=14,noiseClock=15,mask=16,base=20,stride=16};
enum : U {mul=0,detune=1,tl=2,ar=3,dr=4,sr=5,sl=6,rr=7,ks=8,am=9,ssg=10};
constexpr U op(U index,U field){return base+index*stride+field;}
constexpr auto parameters() {
    constexpr auto main=std::to_array<AyParam>({
        {revision,0,discrete,0,1,0,"Output chip","Master","YM2612|YM3438"},
        {lfo,0,knob,0,8,0,"LFO","Master","Off|3.98 Hz|5.56 Hz|6.02 Hz|6.37 Hz|6.88 Hz|9.63 Hz|48.1 Hz|72.2 Hz"},
        {alg,63,knob,0,7,7,"Algorithm","FM",nullptr},
        {feedback,63,knob,0,7,0,"Feedback","FM",nullptr},
        {fms,63,knob,0,7,0,"Pitch depth","FM",nullptr},
        {ams,63,knob,0,3,0,"AM depth","FM",nullptr},
        {pan,63,knob,0,2,1,"Stereo","FM","Left|Both|Right"},
        {mask,63,knob,0,15,15,"Key mask","FM",nullptr},
        {dac,32,discrete,0,1,0,"Channel 6","Sample","FM|DAC"},
        {pcmRate,32,knob,1000,24000,12000,"PCM Hz","Sample",nullptr},
        {loopPcm,32,knob,0,1,0,"Loop","Sample","Once|Repeat"},
        {psgLevel,960,knob,0,15,12,"Level","PSG",nullptr},
        {white,512,knob,0,1,1,"Noise type","PSG","Periodic|White"},
        {noiseClock,512,knob,0,3,1,"Clock","PSG","High|Mid|Low|Tone 3"}
    });
    std::array<AyParam,main.size()+44> all{};
    size_t i=0;
    for(auto p:main) all[i++]=p;
    const char* groups[]={"OP 1","OP 2","OP 3","OP 4"};
    for(U k=0;k<4;k++) {
        auto add=[&](U field,int top,int initial,const char* name) {
            all[i++]={op(k,field),63,knob,0,float(top),float(initial),name,groups[k],nullptr};
        };
        add(mul,15,1,"Multiplier");add(detune,7,0,"Detune");add(tl,127,k==3?6:127,"Attenuation");
        add(ar,31,31,"Attack rate");add(dr,31,0,"Decay rate");add(sr,31,0,"Sustain rate");
        add(sl,15,0,"Sustain level");add(rr,15,12,"Release rate");add(ks,3,0,"Key scale");
        add(am,1,0,"AM enable");add(ssg,15,0,"SSG-EG");
    }
    return controls<1023,63,7,511,1023>(all,"Feedback");
}
struct Ginny {
    static constexpr auto id="org.ayaori.ginny",name="Ginny";
    static constexpr U tag=0x314e4947,maxSample=65536;
    static constexpr auto lanes=std::to_array<AyLane>({
        {"FM 1",AY_PITCH,0},{"FM 2",AY_PITCH,0},{"FM 3",AY_PITCH,0},
        {"FM 4",AY_PITCH,0},{"FM 5",AY_PITCH,0},{"FM 6 / DAC",AY_PITCH|AY_SAMPLE,0},
        {"PSG 1",AY_PITCH,0},{"PSG 2",AY_PITCH,0},{"PSG 3",AY_PITCH,0},{"PSG noise",0,0}});
    static constexpr auto params=parameters();
    static constexpr auto patches=std::to_array<AyPatch>({
        {1,63,"Pure carrier"},{2,63,"Rubber bass"},{3,63,"Chime stack"},{4,63,"Voltage brass"},
        {5,63,"Glass arpeggio"},{6,63,"Night organ"},{7,32,"DAC · kick"},{8,32,"DAC · roll"},
        {9,448,"Square lead"},{10,448,"Octave pulse"},{11,512,"Hiss"},{12,512,"Metal ring"}});
    static bool glide(U i,const Settings&) {return i<9;}
    static bool sampleValid(U size){return size && size<=maxSample;}
    static bool accepts(U a){return (a>=0x21 && a<=0xb6) || (a>=0x130 && a<=0x1b6) || a==0x200;}
    static void factory(Settings& s) {
        s.count=2304;
        double phase=0;
        for(U j=0;j<s.count;j++) {
            double t=j/12000.;
            phase+=6.28318530718*(49.+205.*std::exp(-49.*t))/12000.;
            s.bytes[j]=B(128+int(122.*std::sin(phase)*std::exp(-23.*t)));
        }
    }
    static constexpr void patch(Settings& s,U i,U which) {
        auto set=[&](U k,int x){s.at(i,k)=float(x);};
        auto unit=[&](U k,int ratio,int loss,int decay,int sustain) {
            set(op(k,mul),ratio);set(op(k,tl),loss);set(op(k,dr),decay);set(op(k,sl),sustain);
        };
        switch(which) {
        case 2:
            set(alg,0);set(feedback,4);
            unit(0,1,27,17,5);unit(1,1,32,12,4);unit(2,2,26,10,5);unit(3,1,5,8,3);break;
        case 3:case 5:
            set(alg,4);unit(0,5,26,10,7);unit(1,1,10,8,6);
            unit(2,7,22,14,9);unit(3,2,14,12,8);
            set(op(1,rr),6);set(op(3,rr),7);
            if(which==5) s.sequence(i,{0,4,7,11,12,11,7,4},16);
            break;
        case 4:
            set(alg,5);set(feedback,5);unit(0,1,25,11,3);
            for(U k=1;k<4;k++) {unit(k,k==3?2:1,12,8,2);set(op(k,ar),20);set(op(k,detune),k);}
            break;
        case 6:
            for(U k=0;k<4;k++) unit(k,k+1,11+int(k)*3,0,0);
            break;
        case 7:case 8:set(dac,1);set(loopPcm,which==8);break;
        case 10:s.sequence(i,{0,12,0,7},10);break;
        case 12:set(white,0);set(noiseClock,0);break;
        default:break;
        }
    }
    Opn chip;
    PSG psg;
    FurnacePSG nuked;
    bool furnace{},msw{};
    int lastGain[4]{};
    void psgWrite(B byte) {
        if(furnace) nuked.write(byte);
        else psg.write(byte);
    }
    Filter filter[2];
    U master{},sampleRate{},psgClocks{};
    uint64_t phase{},divisor{};
    int scan[24][2]{},sum[2]{},bias{};
    U scanHead{};
    int cache[512]{},lastKey[6]{},lastNoise{-1},lastTone[3]{};
    int cachedLfo{};
    U pendingNote[6]{},previousNote[6]{};
    bool sendNote[6]{};
    U tuneClock{},cursor{};
    bool playing{};
    double pcmPhase{},pcmHz{};
    float pcmAmp{};
    void reset(const Settings& s,U rate) {
        sampleRate=rate;
        master=s.pal()?53203424:53693175;
        phase=0;divisor=uint64_t(rate)*42;
        bool integrated=s.at(AY_GLOBAL,revision)!=0;
        chip.reset(integrated);bias=integrated?0:3;
        scanHead=0;sum[0]=sum[1]=0;
        for(auto& row:scan) row[0]=row[1]=0;
        OPN2_SetMSW(&chip.fm,msw?1:0);
        if(furnace) nuked.reset();
        for(auto& gain:lastGain) gain=-1;
        psg={};psgClocks=0;lastNoise=-1;cachedLfo=0;
        for(auto& f:filter) f.reset(rate);
        for(auto& c:cache) c=-1;
        for(auto& c:lastTone) c=-1;
        for(auto& c:lastKey) c=0;
        for(auto& c:sendNote) c=false;
        for(auto& c:previousNote) c=65535;
        tuneClock=0;cursor=0;playing=false;pcmPhase=0;
    }
    void write(U address,B value) {
        if(address==0x200) psgWrite(value);
        else chip.write(address,value);
    }
    void set(U address,int val) {
        if(cache[address]!=val) {cache[address]=val;chip.write(address,B(val));}
    }
    static U reg(U i) {return (i>=3?256:0)+i%3;}
    static U key(U i) {return i%3+(i>=3?4:0);}
    void stop(U i,const Settings& s) {
        if(i>=6) {lastGain[i-6]=-1;psgWrite(B(0x9f|((i-6)<<5)));return;}
        if(i==5 && s.at(i,dac)>0) {playing=false;chip.write(0x2a,128);return;}
        chip.write(0x28,B(key(i)));lastKey[i]=0;sendNote[i]=false;
    }
    U tune(double hz) const {
        double f=hz*144.*2097152.*7./master;
        U block=0;
        while(f>1232. && block<7){++block;f*=.5;}
        return (block<<11)|U(std::clamp(std::lround(f),1L,2047L));
    }
    void pitch(U i) {
        U x=pendingNote[i];
        if(x!=previousNote[i]) {
            chip.write(0xa4+reg(i),B(x>>8));chip.write(0xa0+reg(i),B(x));
            previousNote[i]=x;
        }
        sendNote[i]=false;
    }
    void update(U i,const Voice& v,const Settings& s) {
        auto get=[&](U k){return s.integer(i,k);};
        float amp=v.amplitude(s,i);
        double h=hz(v.note(s,i));
        if(i>=6) {
            U j=i-6;
            if(j<3) {
                int t=int(std::clamp(std::lround(master/(15.*32.*h)),1L,1023L));
                if(t!=lastTone[j]) {
                    psgWrite(B(0x80|(j<<5)|(t&15)));psgWrite(B(t>>4));lastTone[j]=t;
                }
            } else {
                int mode=(get(white)<<2)|get(noiseClock);
                if(mode!=lastNoise || v.attack) {psgWrite(B(0xe0|mode));lastNoise=mode;}
            }
            int gain=amp>0 ? std::max(0,get(psgLevel)+int(std::lround(10.*std::log10(amp)))):0;
            if(!furnace || lastGain[j]!=gain) {
                lastGain[j]=gain;
                psgWrite(B(0x90|(j<<5)|(15-gain)));
            }
            return;
        }
        U channel=reg(i);
        set(0xb4+channel,(get(pan)==1?192:get(pan)==0?128:64)|(get(ams)<<4)|get(fms));
        if(i==5 && get(dac)) {
            if(v.attack) {
                cursor=0;pcmPhase=0;playing=true;chip.write(0x2a,128);set(0x2b,128);
            }
            pcmAmp=amp;pcmHz=std::clamp(get(pcmRate)*h/hz(60),20.,24000.);
            return;
        }
        if(i==5) set(0x2b,0);
        int algorithm=get(alg);
        set(0xb0+channel,(v.timbre(s,i,get(feedback))<<3)|algorithm);
        constexpr int carriers[8]={8,8,8,8,10,14,14,15};
        int loss=amp>0?int(std::lround(-20.*std::log10(amp)/.75)):127;
        for(U k=0;k<4;k++) {
            auto field=[&](U f){return get(op(k,f));};
            constexpr U offset[4]={0,8,4,12}; // silicon maps 1,3,2,4
            U slot=channel+offset[k];
            set(0x30+slot,(field(detune)<<4)|field(mul));
            set(0x40+slot,std::min(127,field(tl)+((carriers[algorithm]&(1<<k))?loss:0)));
            set(0x50+slot,(field(ks)<<6)|field(ar));
            set(0x60+slot,(field(am)<<7)|field(dr));set(0x70+slot,field(sr));
            set(0x80+slot,(field(sl)<<4)|field(rr));set(0x90+slot,field(ssg));
        }
        pendingNote[i]=tune(h);sendNote[i]=true;
        if(v.attack) pitch(i);
        if(v.attack || lastKey[i]!=get(mask)) {
            lastKey[i]=get(mask);chip.write(0x28,B((get(mask)<<4)|key(i)));
        }
    }
    bool frame(const Settings& s,float& l,float& r) {
        int wanted=s.integer(AY_GLOBAL,lfo);
        if(wanted!=cachedLfo) {chip.write(0x22,B(wanted?7+wanted:0));cachedLfo=wanted;}
        // Coalesce glissandi to a 1 kHz driver tick, allowing all six lanes
        // plus the DAC to share a single physical serial register port.
        if((tuneClock+=1000)>=sampleRate) {
            tuneClock-=sampleRate;
            for(U i=0;i<6;i++) if(sendNote[i]) pitch(i);
        }
        phase+=master;
        U ticks=U(phase/divisor);phase%=divisor;
        double a=0,b=0;
        for(U j=0;j<ticks;++j) {
            if(playing && (pcmPhase+=pcmHz*42.)>=master) {
                pcmPhase-=master;
                if(cursor<s.count) {
                    int value=int(s.bytes[cursor++])-128;
                    chip.write(0x2a,B(128+std::lround(value*pcmAmp)));
                    if(cursor==s.count && s.at(5,loopPcm)) cursor=0;
                } else {playing=false;chip.write(0x2a,128);}
            }
            int16_t out[2]{};
            chip.tick(out);
            if((psgClocks+=42)>=240) {
                psgClocks-=240;
                if(furnace) nuked.clock(); else psg.clock();
            }
            double square=(furnace?nuked.signal:psg.mix())*.19;
            // Integrate an entire 24-slot multiplex scan before decimating.
            // Otherwise a near-53 kHz switching component aliases near 5 kHz.
            for(unsigned k=0;k<2;k++) {
                auto& slot=scan[scanHead][k];
                sum[k]-=slot;slot=out[k]-bias;sum[k]+=slot;
            }
            if(++scanHead==24) scanHead=0;
            a+=sum[0]/(185.*24.)+square;b+=sum[1]/(185.*24.)+square;
        }
        l=filter[0].process(a/ticks);r=filter[1].process(b/ticks);
        return !chip.overflow && !(furnace && nuked.overflow);
    }
};
}
