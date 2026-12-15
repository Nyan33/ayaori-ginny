// SPDX-License-Identifier: AGPL-3.0-only
// Ginny's legacy Yamaha/Sega driver is strictly internal. ABI 2 exposes
// MIDI channels, not register writes or ABI 1 implementation pointers.
#pragma once
#include "ginny.hpp"
#include "aycheck_v2.h"

namespace ginny::v2 {
using Driver=aychip::Device<Ginny>;
constexpr U channels=Ginny::lanes.size(),destination=1000,profile=1001,cartridge=1101;
constexpr U magic=0x324e4947; // GIN2
constexpr U overhead=20;
constexpr U pairs=[]{
    U n=0;
    for(const auto& p:Ginny::params)n+=p.lanes?std::popcount(p.lanes):1;
    return n;
}();
constexpr U rawHeader=24+12*pairs;
constexpr U rawMax=rawHeader+Ginny::maxSample;
constexpr U stateMax=rawMax+overhead;
static_assert(rawMax==74476 && stateMax<=AY_MAX_STATE);

struct Presets { U first,last,initial; const char* labels; };
constexpr auto fm="User patch|Pure carrier|Rubber bass|Chime stack|Voltage brass|Glass arpeggio|Night organ";
constexpr auto square="User patch|Square lead|Octave pulse";
constexpr Presets bank[channels]={
    {1,6,1,fm},{1,6,2,fm},{1,6,3,fm},{1,6,4,fm},{1,6,6,fm},
    {1,8,7,"User patch|Pure carrier|Rubber bass|Chime stack|Voltage brass|Glass arpeggio|Night organ|DAC · kick|DAC · roll"},
    {9,10,9,square},{9,10,10,square},{9,10,9,square},
    {11,12,11,"User patch|Hiss|Metal ring"}
};
constexpr auto patchValues=[]{
    std::array<std::array<float,AY_MAX_PARAMS>,13> values{};
    for(auto preset:Ginny::patches){
        Settings s{};
        // FM 6 has the three additional DAC fields shared by the FM bank.
        U lane=(preset.lanes&32u)?5u:U(std::countr_zero(preset.lanes));
        for(auto p:Ginny::params)if(p.lanes&(1u<<lane))s.at(lane,p.id)=p.initial;
        Ginny::patch(s,lane,preset.id);
        for(auto p:Ginny::params)values[preset.id][p.id]=s.at(lane,p.id);
    }
    return values;
}();

// Keep automation targets independent of the selected voice. Macro cells
// and the less common operator fields fit in a whole-state transaction,
// not in the host's 192 stable per-parameter slots.
constexpr U idFor(U lane,U key) {
    if(lane==AY_GLOBAL)return key;
    if(lane>=channels)return 0;
    if(!key)return cartridge+lane;
    if(key>=arp)return 0;
    if(key>=base && key<base+4*stride) {
        auto field=(key-base)%stride;
        if(field!=mul && field!=tl && field!=ar && field!=rr)return 0;
    }
    return 2000+lane*256+key;
}
struct Target {U lane,key;};
constexpr U total=[]{
    U n=channels+2;
    for(const auto& p:Ginny::params)if(idFor(0,p.id))n+=p.lanes?std::popcount(p.lanes):1;
    return n;
}();
static_assert(total<=AY_MAX_PARAMS);
struct Table {
    std::array<AyParam,total> params{};
    std::array<Target,total> map{};
    constexpr Table(){
        U j=0;
        auto add=[&](AyParam p,U lane,U key){
            params[j]=p;map[j++]={lane,key};
        };
        add({destination,0,AY_DISCRETE,0,9,0,"Piano Roll voice","Master",
             "FM 1|FM 2|FM 3|FM 4|FM 5|FM 6 / DAC|PSG 1|PSG 2|PSG 3|Noise"},AY_GLOBAL,0);
        add({profile,0,AY_DISCRETE,0,2,0,"Emulation","Master",
             "Legacy|Furnace PSG|Furnace PSG + MSW"},AY_GLOBAL,0);
        for(auto p:Ginny::params)if(!p.lanes)add(p,AY_GLOBAL,p.id);
        constexpr const char* operatorLabels[4][4]={
            {"OP1 Multiplier","OP1 Attenuation","OP1 Attack","OP1 Release"},
            {"OP2 Multiplier","OP2 Attenuation","OP2 Attack","OP2 Release"},
            {"OP3 Multiplier","OP3 Attenuation","OP3 Attack","OP3 Release"},
            {"OP4 Multiplier","OP4 Attenuation","OP4 Attack","OP4 Release"}};
        for(U i=0;i<channels;++i) {
            const auto group=Ginny::lanes[i].name;
            const auto& b=bank[i];
            add({cartridge+i,0,AY_DISCRETE,float(b.first-1),float(b.last),float(b.initial),
                 "Cartridge",group,b.labels},i,0);
            for(auto p:Ginny::params)if((p.lanes&(1u<<i)) && idFor(i,p.id)){
                const auto k=p.id;
                p.id=idFor(i,k);p.lanes=0;p.group=group;
                if(k>=base && k<base+4*stride) {
                    const auto field=(k-base)%stride;
                    p.name=operatorLabels[(k-base)/stride][field==mul?0:field==tl?1:field==ar?2:3];
                }
                p.initial=patchValues[b.initial][k];
                add(p,i,k);
            }
        }
    }
    U find(U id)const noexcept {return ay_index_v2(params.data(),total,id);}
};
inline constexpr Table controls{};

struct Chip {
    const AyApi& api=*Driver::api(1);
    void* const data;
    U target=0,mode=0,manual=0;
    struct Owner {U source{},note{};};
    std::array<Owner,channels> voice{};

    explicit Chip(U sr):data(api.create(sr)){
        if(data)for(U lane=0;lane<channels;++lane)api.patch(data,lane,bank[lane].initial);
    }
    ~Chip(){if(data)api.destroy(data);}
    Chip(const Chip&)=delete;
    Chip& operator=(const Chip&)=delete;
    void reset()noexcept{api.reset(data);voice={};}
    void setMode(U v)noexcept{
        auto& core=Driver::backend(data);
        mode=v;core.furnace=v!=0;core.msw=v==2;reset();
    }
    U patch(U lane)const noexcept {
        if(lane>=channels || (manual&(1u<<lane)))return 0;
        // The chip state has no name. Match every control, including
        // dormant sequence steps, rather than relabelling a user creation.
        for(U id=bank[lane].first;id<=bank[lane].last;++id){
            bool match=true;
            for(const auto& p:Ginny::params)if(permitted(p,lane)){
                float actual{};
                if(api.get(data,lane,p.id,&actual)!=AY_OK || patchValues[id][p.id]!=actual){
                    match=false;break;
                }
            }
            if(match)return id;
        }
        return 0;
    }
    int32_t get(U id,float* out)const noexcept {
        const auto i=controls.find(id);
        if(!out || i==total)return AY_INVALID;
        const auto [lane,key]=controls.map[i];
        if(id==destination){*out=float(target);return AY_OK;}
        if(id==profile){*out=float(mode);return AY_OK;}
        if(!key){
            auto index=patch(lane);
            *out=float(index?index:bank[lane].first-1);
            return AY_OK;
        }
        return api.get(data,lane,key,out);
    }
    int32_t set(U id,float value)noexcept {
        const auto i=controls.find(id);
        if(i==total || !ay_value_v2(&controls.params[i],value))return AY_INVALID;
        const auto [lane,key]=controls.map[i];
        if(id==destination){target=U(value);return AY_OK;}
        if(id==profile){setMode(U(value));return AY_OK;}
        if(!key){
            if(U(value)<bank[lane].first){manual|=1u<<lane;return AY_OK;}
            if(api.patch(data,lane,U(value))!=AY_OK)return AY_INVALID;
            manual&=~(1u<<lane);
        }else if(api.set(data,lane,key,value)!=AY_OK)return AY_INVALID;
        voice={};return AY_OK;
    }
    U save(Byte* out,U cap)const noexcept {
        const U raw=api.save(data,nullptr,0),length=raw+overhead;
        if(!out)return cap==0?length:0;
        if(cap<length)return 0;
        auto cursor=out;
        put(cursor,magic);put(cursor,1);put(cursor,target|(mode<<4)|(manual<<8));put(cursor,raw);
        if(api.save(data,cursor,raw)!=raw)return 0;
        cursor+=raw;put(cursor,hash({out,length-4}));
        return length;
    }
    bool restore(const Byte* src,U n)noexcept {
        // A host saves a complete GIN2 state. Neither ABI 1 payloads nor
        // standalone .aypreset files are accepted in place of that state.
        if(!src || n<=rawHeader+overhead || n>stateMax)return false;
        const auto* sum=src+n-4;
        const auto* p=src;
        if(take(p)!=magic || take(p)!=1 || hash({src,n-4})!=take(sum))return false;
        const U route=take(p);
        if((route&~0x3ff3fu) || (route&15u)>=channels || ((route>>4)&3u)>2 ||
           take(p)!=n-overhead)return false;
        // The driver stages every typed pair, PCM and checksum before
        // publication, so malformed states don't touch voices or controls.
        if(api.load(data,p,n-overhead)!=AY_OK)return false;
        target=route&15u;manual=route>>8;setMode((route>>4)&3u);return true;
    }
    int32_t process(const AyPluginV2& descriptor,const AyBlockV2* b)noexcept {
        if(!ay_validate_block_v2(&descriptor,b))return ay_silence_v2(b,AY_INVALID);
        AyEvent events[AY_MAX_EVENTS];U count=0;
        auto routes=voice;
        for(U j=0;j<b->count;++j){
            auto e=b->events[j];
            if(e.kind==AY_PARAMETER){
                const auto mapped=controls.map[controls.find(e.id)];
                e.lane=mapped.lane;e.id=mapped.key;
            }else if(e.kind==AY_PANIC){
                routes={};
            }else if(e.kind==AY_ON){
                if(e.lane>=channels)continue;
                U dest=e.lane?e.lane:target;
                // A retrigger reuses the active voice. A changed selector
                // only routes NEW note IDs; a later OFF must silence the
                // retrigger without leaving a second square wave running.
                for(U i=0;i<channels;++i)if(routes[i].source==e.lane && routes[i].note==e.id){
                    dest=i;break;
                }
                routes[dest]={e.lane,e.id};e.lane=dest;
            }else{
                // Stolen voices, new selector positions, and other MIDI
                // channels cannot release or bend a different attack.
                U i=0;
                for(;i<channels;++i)if(routes[i].source==e.lane && routes[i].note==e.id)break;
                if(i==channels || (e.kind==AY_GLIDE && i==9))continue;
                if(e.kind==AY_OFF)routes[i]={};
                e.lane=i;
            }
            events[count++]=e;
        }
        auto rc=api.render(data,b->output,b->frames,events,count);
        if(rc==AY_OK)voice=routes;
        else if(rc==AY_BUSY)voice={};
        return rc;
    }
};
} // namespace ginny::v2
