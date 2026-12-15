// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "ym3438.h"
extern "C" {
#include "ympsg.h"
}
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace ginny {
using U=uint32_t;
using B=uint8_t;
struct PSG {
    U tone[3]{},counter[4]{},lfsr{0x8000},noise{},latch{3};
    B volume[4]{15,15,15,15};
    bool output[4]{};
    // Sega PSG latch + data protocol. Counters run at input/16.
    void write(B data) {
        if(data&128) latch=(data>>4)&7;
        U i=latch>>1;
        if(latch&1) volume[i]=data&15;
        else if(i<3) {
            tone[i]=(data&128)?((tone[i]&0x3f0)|(data&15)):
                               ((tone[i]&15)|((data&63)<<4));
        } else {
            noise=data&7;lfsr=0x8000;output[3]=false;
        }
    }
    void clock() {
        for(U i=0;i<3;i++) {
            if(counter[i]) --counter[i];
            else {counter[i]=std::max(1u,tone[i])-1;output[i]=!output[i];}
        }
        if(counter[3]) --counter[3];
        else {
            U select=noise&3;
            counter[3]=(select==3 ? 2*std::max(1u,tone[2]) : (32u<<select))-1;
            U bit=lfsr&1;
            if(noise&4) bit^=(lfsr>>3)&1;
            lfsr=(lfsr>>1)|(bit<<15);
            output[3]=(lfsr&1)!=0;
        }
    }
    float mix() const {
        constexpr float amp[16]={1,.794328f,.630957f,.501187f,.398107f,.316228f,.251189f,
            .199526f,.158489f,.125893f,.1f,.079433f,.063096f,.050119f,.039811f,0};
        float y=0;
        for(U i=0;i<4;i++) if(output[i]) y+=amp[volume[i]];
        return -y;
    }
};
// Equivalent to Furnace's Sega PSG Nuked acquisition quantum: one
// latch/data byte, then 16 master PSG ticks. Never send adjacent bytes
// before the latch has been consumed. Keep an instance-local bounded FIFO.
struct FurnacePSG {
    ympsg_t core{};
    static constexpr U capacity = 1024;
    B bytes[capacity]{};
    U begin{}, count{};
    bool overflow{};
    float signal{};
    void reset() {
        YMPSG_Init(&core, 0, 12, 15, 32767);
        // IC release is pipelined. Drain it before accepting a frame-zero latch.
        for(unsigned j=0;j<32;++j) YMPSG_Clock(&core);
        begin=count=0;
        overflow=false;
        signal=0;
    }
    void write(B value) {
        if(count==capacity) {overflow=true;return;}
        bytes[(begin+count++)%capacity]=value;
    }
    void clock() {
        if(count) {
            YMPSG_Write(&core,bytes[begin]);
            begin=(begin+1)%capacity;
            --count;
        }
        for(unsigned j=0;j<16;++j) YMPSG_Clock(&core);
        int left=0,right=0;
        YMPSG_GetOutput(&core,&left,&right);
        signal=-float(left)/8192.f; // mono Sega output, Ginny bus polarity
    }
};
struct Opn {
    ym3438_t fm{};
    struct Write {U address;B value;};
    static constexpr U capacity=1024;
    Write queue[capacity]{};
    U read{},count{},phase{};
    bool overflow{};
    void reset(bool integrated) {
        read=count=phase=0;overflow=false;
        OPN2_Reset(&fm);
        OPN2_SetChipType(&fm,integrated?ym3438_mode_readmode:ym3438_mode_ym2612);
    }
    void write(U address,B val) {
        if(count==capacity) {overflow=true;return;}
        queue[(read+count)%capacity]={address,val};++count;
    }
    void tick(int16_t* output) {
        // Address then data two internal ticks later. Allow the 32-tick busy
        // counter to expire and every operator to see the write before advancing.
        if(count) {
            auto [address,val]=queue[read];
            U port=(address>>7)&2;
            if(phase==0) OPN2_Write(&fm,port,B(address));
            if(phase==2) OPN2_Write(&fm,port+1,val);
            if(++phase==36) {phase=0;read=(read+1)%capacity;--count;}
        }
        OPN2_Clock(&fm,output);
    }
};
struct Filter {
    double dc{},lp{},a{},b{};
    void reset(U sr) {
        dc=lp=0;
        a=1.-std::exp(-6.28318530718*16./sr);
        b=1.-std::exp(-6.28318530718*15000./sr);
    }
    float process(double value) {
        dc+=a*(value-dc);lp+=b*(value-dc-lp);return float(lp);
    }
};
}
