// SPDX-License-Identifier: AGPL-3.0-only
// In-process helper here exercises reset-time profile selection independently
// of the product ABI. The packaged module has its own end-to-end tests.
#include "ginny.hpp"
#include <iostream>
#include <chrono>
#include <cstdlib>
#include <vector>
#include <stdexcept>
using namespace ginny;
using TestDevice = aychip::Device<Ginny>;
struct Hardware {
    const AyApi& api=*TestDevice::api(1);
    void* device;
    explicit Hardware(U rate):device(api.create(rate)) {
        if(!device) throw std::runtime_error("create");
    }
    ~Hardware(){api.destroy(device);}
    void patch(U lane,U value) {
        if(api.patch(device,lane,value)!=AY_OK)throw std::runtime_error("patch");
    }
    std::vector<float> run(U lane, U rate, bool pal, bool profile, bool msw=false) {
        auto& core=TestDevice::backend(device);
        core.furnace=profile;
        core.msw=msw;
        if(api.set(device,AY_GLOBAL,region,pal)!=AY_OK)throw std::runtime_error("clock");
        std::vector<float> samples(rate);
        const AyEvent event{0,AY_ON,lane,1,0,69,1,0};
        for(U j=0;j<rate/2;j+=AY_MAX_BLOCK) {
            U frames=std::min<U>(rate/2-j,AY_MAX_BLOCK);
            if(api.render(device,samples.data()+j*2,frames,&event,!j)!=AY_OK)
                throw std::runtime_error("block overload");
        }
        for(float x:samples)
            if(!std::isfinite(x) || std::abs(x)>1)throw std::runtime_error("unbounded output");
        return samples;
    }
};
static double rms(const std::vector<float>& s) {
    double sum=0;
    for(float x:s) sum+=x*x;
    return std::sqrt(sum/s.size());
}
static double tone(const std::vector<float>& s,U rate) {
    constexpr double turn=6.283185307179586;
    double best=0,freq=0;
    for(int j=-64;j<=64;++j) {
        double f=440+j*.0625,sine=0,cosine=0;
        for(U i=rate/20;i<s.size()/2;++i) {
            sine+=s[i*2]*std::sin(f*turn*i/rate);
            cosine+=s[i*2]*std::cos(f*turn*i/rate);
        }
        if(double v=std::hypot(sine,cosine);v>best) {best=v;freq=f;}
    }
    return freq;
}
int main() try {
    constexpr U rate=48000;
    Hardware h(rate);
    for(bool pal:{false,true}) {
        for(U i=0;i<10;++i) {
            auto a=h.run(i,rate,pal,false),b=h.run(i,rate,pal,true);
            if(rms(a)<.001 || rms(b)<.001) throw std::runtime_error("silent lane");
            if(i<6 && a!=b)throw std::runtime_error("PSG leaked into FM");
            if(i>=6 && a==b)throw std::runtime_error("missing separate PSG");
            if(i>=6 && i<9) {
                double base=(pal?53203424.:53693175.)/480.;
                auto expected=base/std::round(base/440);
                auto result=tone(b,rate);
                std::cout<<i+1<<" PAL="<<pal<<" A4 "<<result<<" expected "<<expected<<'\n';
                if(std::abs(result-expected)>.2) throw std::runtime_error("divider");
            }
        }
        h.patch(5,7);
        auto kick=h.run(5,rate,pal,true);
        if(kick!=h.run(5,rate,pal,false) || rms(kick)<.001)throw std::runtime_error("DAC changed");
        h.patch(5,1);
        auto normal=h.run(0,rate,pal,true);
        auto other=h.run(0,rate,pal,true,true);
        if(rms(other)<.001 || normal==other)throw std::runtime_error("MSW not selected");
    }
    for(bool profile:{false,true}) {
        auto start=std::chrono::steady_clock::now();
        for(unsigned j=0;j<6;++j) h.run(6,rate,false,profile);
        auto dt=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
        std::cout<<(profile?"Furnace/Nuked":"Legacy")<<" 3s at 48 kHz: "<<dt<<"s wall; "<<3./dt<<"x RT\n";
    }
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
