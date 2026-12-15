// SPDX-License-Identifier: AGPL-3.0-only
// Test-only loader: the module path comes from our own fresh build, never a song.
#pragma once
#include "ayplug_v2.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace verify {
using U=uint32_t;
using Bytes=std::vector<uint8_t>;
using Audio=std::vector<float>;
using Events=std::vector<AyEvent>;
inline void check(bool valid,const char* why){if(!valid)throw std::runtime_error(why);}
struct Library {
#ifdef _WIN32
    HMODULE handle;
    explicit Library(const std::filesystem::path& path):handle(LoadLibraryExW(path.c_str(),nullptr,
          LOAD_LIBRARY_SEARCH_SYSTEM32|LOAD_LIBRARY_SEARCH_APPLICATION_DIR|LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR)){
        check(handle,"failed to load test processor");
    }
    template<class T>T get(const char* symbol)const{return reinterpret_cast<T>(GetProcAddress(handle,symbol));}
    ~Library(){FreeLibrary(handle);}
#else
    void* handle;
    explicit Library(const std::filesystem::path& path):handle(dlopen(path.c_str(),RTLD_NOW|RTLD_LOCAL)){
        if(!handle)throw std::runtime_error(dlerror());
    }
    template<class T>T get(const char* symbol)const{return reinterpret_cast<T>(dlsym(handle,symbol));}
    ~Library(){dlclose(handle);}
#endif
    Library(const Library&)=delete;
    Library& operator=(const Library&)=delete;
    const AyPluginV2& ginny()const{
        auto entry=get<AyEntryV2>("ayaori_plugin_v2");
        check(entry && !entry(0) && !entry(1) && !entry(3) && entry(2) &&
              !get<AyEntry>("ayaori_plugin"),"wrong entry points");
        const auto& api=*entry(2);
        check(api.abi==2 && api.size==sizeof(api) && !api.reserved && api.role==AY_INSTRUMENT_V2 &&
              api.flags==(AY_GLIDE_V2|AY_MIDI_V2) && !api.bind && !api.inputs && api.outputs==2 &&
              api.id==std::string("org.ayaori.ginny") && api.name==std::string("Ginny") &&
              api.version==std::string(GINNY_VERSION),"bad processor metadata");
        return api;
    }
};
struct Device {
    const AyPluginV2& api;
    void* const data;
    explicit Device(const AyPluginV2& a,U rate=48000):api(a),data(a.create(rate)){check(data,"create");}
    ~Device(){api.destroy(data);}
    Device(const Device&)=delete;
    Device& operator=(const Device&)=delete;
    void set(U id,float value){check(api.set(data,id,value)==AY_OK,"set");}
    float get(U id)const{float out=0;check(api.get(data,id,&out)==AY_OK,"get");return out;}
    void load(const Bytes& state){check(api.load(data,state.data(),U(state.size()))==AY_OK,"restore");}
    Bytes save()const{
        auto n=api.save(data,nullptr,0);
        check(n && n<=AY_MAX_STATE,"unknown state length");
        Bytes bytes(n);
        check(api.save(data,bytes.data(),n)==n,"save");
        return bytes;
    }
    Audio run(U frames,const Events& score,U blockSize=AY_MAX_BLOCK){
        Audio out(2*frames,123.f);
        U consumed=0;
        for(U base=0;base<frames;base+=blockSize){
            const auto count=std::min(blockSize,frames-base);
            AyEvent events[AY_MAX_EVENTS];U n=0;
            while(consumed<score.size() && score[consumed].frame<base+count){
                check(score[consumed].frame>=base && n<AY_MAX_EVENTS,"bad test score");
                events[n]=score[consumed++];events[n++].frame-=base;
            }
            AyBlockV2 b{sizeof(b),count,base,nullptr,out.data()+base*2,events,n,0};
            check(api.process(data,&b)==AY_OK,"process");
        }
        check(consumed==score.size(),"events outside score");
        for(auto v:out)check(std::isfinite(v) && std::abs(v)<=1,"nonfinite or unfilled");
        return out;
    }
};
inline AyEvent on(U channel=0,U id=1,U at=0,float pitch=69.f){
    return {at,AY_ON,channel,id,0,pitch,.83f,0};
}
inline AyEvent off(U channel=0,U id=1,U at=0){return {at,AY_OFF,channel,id,0,0,0,0};}
inline AyEvent glide(U channel,U id,U at,U n=512){return {at,AY_GLIDE,channel,id,n,76,.0f,0};}
inline double peak(const Audio& a,U from=0) {
    double r=0;
    for(size_t j=2*from;j<a.size();++j)r=std::max(r,std::abs(double(a[j])));
    return r;
}
}
