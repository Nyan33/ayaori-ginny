// SPDX-License-Identifier: AGPL-3.0-only
#include "v2.hpp"
#include "module_v2.hpp"
#include <fstream>
#include <set>

using namespace verify;
namespace g=ginny::v2;
struct Source {
    const AyApi& api;
    void* data;
    explicit Source(const AyApi& a,U rate):api(a),data(a.create(rate)){check(data,"old module");}
    ~Source(){api.destroy(data);}
    void patch(U lane,U id){check(api.patch(data,lane,id)==AY_OK,"legacy patch");}
    Bytes bytes()const{
        Bytes out(api.save(data,nullptr,0));
        check(api.save(data,out.data(),U(out.size()))==out.size(),"legacy save");
        return out;
    }
    Audio play(U lane,U n){
        Audio a(2*n);
        auto start=on(lane);
        for(U i=0;i<n;i+=AY_MAX_BLOCK)
            check(api.render(data,a.data()+i*2,std::min<U>(n-i,AY_MAX_BLOCK),&start,i==0)==AY_OK,"legacy audio");
        return a;
    }
};

static void descriptors(const AyPluginV2& api){
    check(!api.create(7999) && !api.create(192001),"invalid rate accepted");
    Device d(api);
    auto initial=d.save();
    std::set<U> unique;
    U automated=0;
    for(U i=0;i<api.parameter_count;++i) {
        const auto& p=api.parameters[i];
        check(p.id && !p.lanes && unique.insert(p.id).second && p.group && p.name && *p.name &&
              !(p.flags&~U(AY_DISCRETE|AY_AUTOMATE)),"parameter table");
        if(p.labels)check(std::count(p.labels,p.labels+std::strlen(p.labels),'|')==p.maximum-p.minimum,
                          "wrong labels");
        check(d.get(p.id)==p.initial,"initial differs from actual");
        for(float value:{p.minimum,p.maximum}){
            d.set(p.id,value);check(d.get(p.id)==value,"setter/getter mismatch");
            d.load(initial);
        }
        for(float value:{p.minimum-1,p.maximum+1,std::numeric_limits<float>::quiet_NaN()})
            check(api.set(d.data,p.id,value)==AY_INVALID && d.save()==initial,"bad value mutated state");
        if(p.flags&AY_AUTOMATE){
            ++automated;
            d.run(31,{{27,AY_PARAMETER,AY_GLOBAL,p.id,0,p.maximum,0,0}});
            check(d.get(p.id)==p.maximum,"automation target");d.load(initial);
        }
    }
    check(unique.size()==g::total && g::total<=AY_MAX_PARAMS,"wrong parameter count");
    std::cout<<unique.size()<<" controls, "<<automated<<" automated, all limits and defaults passed\n";
}
// A test-only envelope around historical chip settings allows direct
// differential playback against an independently supplied 1.0 processor.
// Production modules never import these raw files.
static Bytes referenceState(const Bytes& raw){
    check(raw.size()>g::rawHeader && raw.size()<=g::rawMax,"old state size");
    Bytes out(raw.size()+g::overhead);
    auto p=out.data();
    aychip::put(p,g::magic);aychip::put(p,1);aychip::put(p,0);aychip::put(p,U(raw.size()));
    p=std::copy(raw.begin(),raw.end(),p);
    aychip::put(p,aychip::hash({out.data(),out.size()-4}));
    return out;
}
static void legacy(const AyPluginV2& api,const AyApi& old){
    size_t pairs=0;
    for(U rate:{44100,48000}){
        Source source(old,rate);
        Device d(api,rate);
        for(U lane=0;lane<g::channels;++lane) {
            for(U id=g::bank[lane].first;id<=g::bank[lane].last;++id) {
                source.patch(lane,id);
                auto raw=source.bytes();
                d.set(g::profile,2);
                auto before=d.save();
                check(api.load(d.data,raw.data(),U(raw.size()))==AY_INVALID && before==d.save(),
                      "raw ABI 1 preset accepted at runtime");
                d.load(referenceState(raw));
                check(d.get(g::destination)==0 && d.get(g::profile)==0,"old profile not preserved");
                if(d.get(g::cartridge+lane)!=id)throw std::runtime_error("unrecognized cartridge: "+std::to_string(id)+" lane "+std::to_string(lane));
                d.set(g::destination,float(lane));
                auto expected=source.play(lane,8192);
                auto actual=d.run(8192,{on()},71);
                check(expected==actual && peak(actual)>.0001,"old audio mismatch");
                ++pairs;
            }
        }
        for(U count:{1,164,2304,65536}) {
            Bytes pcm(count);
            for(U j=0;j<count;++j)pcm[j]=uint8_t(137+j*39);
            source.patch(5,8);
            check(old.sample(source.data,pcm.data(),count)==AY_OK,"old sample load");
            auto raw=source.bytes();
            d.load(referenceState(raw));d.set(g::destination,5);
            auto state=d.save();
            check(state.size()==raw.size()+g::overhead &&
                  std::equal(raw.begin(),raw.end(),state.begin()+16),"bad raw state retention");
            d.set(g::profile,2);d.load(state);
            check(d.save()==state && d.run(8192,{on()},83)==source.play(5,8192),"old DAC playback");
        }
    }
    std::cout<<pairs<<" legacy lane/preset/rate pairs plus 8 PCM extents, bit-exact\n";
}
static void lifecycle(const AyPluginV2& api){
    Device d(api);
    d.set(g::destination,9);d.set(g::profile,2);d.set(1102,0);
    auto before=d.save();
    for(U i:{0u,4u,8u,12u,16u,25u,89u,static_cast<U>(before.size()-1)}) {
        auto bad=before;bad[i]^=0xff;
        check(api.load(d.data,bad.data(),U(bad.size()))==AY_INVALID && d.save()==before,"checksum failed open");
    }
    const auto seal=[](Bytes& b){auto p=b.data()+b.size()-4;aychip::put(p,aychip::hash({b.data(),b.size()-4}));};
    for(U route:{10,0x10a,0x30,0x40,0x40000}) {
        auto bad=before;
        for(U j=0;j<4;++j)bad.at(8+j)=uint8_t(route>>(8*j));
        seal(bad);
        check(api.load(d.data,bad.data(),U(bad.size()))==AY_INVALID && d.save()==before,"invalid profile");
    }
    for(U n:{0u,100u,g::rawHeader-1,U(before.size()-1),g::stateMax+1})
        check(api.load(d.data,before.data(),n)==AY_INVALID && d.save()==before,"wrong length");
    auto shortOutput=before;
    check(!api.save(d.data,shortOutput.data(),U(before.size()-1)) && shortOutput==before,"short save");
    d.set(g::profile,0);d.load(before);
    check(d.save()==before && d.get(g::destination)==9 && d.get(g::profile)==2 && !d.get(1102),"state recall");
    float buffer[64];
    auto e=on();
    AyBlockV2 block{sizeof(block),32,0,nullptr,buffer,&e,1,0};
    for(auto invalid:{AyEvent{0,AY_WRITE,AY_GLOBAL,0x2a,0,1,0,0},
                      AyEvent{0,AY_PARAMETER,AY_GLOBAL,g::destination,0,2,0,0},
                      AyEvent{0,AY_PARAMETER,AY_GLOBAL,g::profile,0,1,0,0},
                      on(16),on(1,0),glide(0,1,0,0),on(0,1,32)}) {
        e=invalid;std::fill_n(buffer,64,3.f);
        check(api.process(d.data,&block)==AY_INVALID && d.save()==before,"malformed block accepted");
        for(float v:buffer)check(!v,"failure not silent");
    }
    std::cout<<"damaged, truncated, wrong route, unsupported event and preset rejection passed\n";
}
static void routes(const AyPluginV2& api) {
    for(U mode=0;mode<3;++mode)for(U lane=0;lane<g::channels;++lane){
        Device d(api);
        d.set(g::profile,float(mode));d.set(g::destination,float(lane));
        Events score{on(),glide(0,1,13),off(0,1,1200)};
        auto a=d.run(3000,score,49);check(peak(a)>.0001,"silent selected voice");
        api.reset(d.data);
        for(auto& e:score)e.lane=lane;
        check(a==d.run(3000,score,256),"direct lane not equivalent");
    }
    Device d(api),reference(api);
    for(auto* p:{&d,&reference}) {
        p->set(g::destination,6);
        p->run(1000,{on(0,11)});
    }
    d.set(g::destination,2);
    check(d.run(3000,{off(0,11,101)})==reference.run(3000,{off(0,11,101)}),"selector broke release");
    for(auto* p:{&d,&reference}) {p->set(g::destination,6);p->api.reset(p->data);}
    auto a=d.run(3000,{on(0,14),on(6,15,600),off(0,14,700),off(0,15,800),glide(0,15,880)});
    auto b=reference.run(3000,{on(0,14),on(6,15,600)});
    check(a==b && peak(a,2100)>.001,"wrong channel stole attack");
    for(U mode:{0u,1u,2u}){
        Device selected(api),fixed(api);
        for(auto* dev:{&selected,&fixed}){
            dev->set(g::profile,float(mode));dev->set(g::destination,6);
            dev->run(900,{on(0,89)});
        }
        // Reusing a live note ID must not leave the first square running
        // after MIDI 1 changes destination and the host releases the note.
        selected.set(g::destination,7);
        Events cycle{on(0,89,13,81),glide(0,89,211),off(0,89,950)};
        check(selected.run(5400,cycle,173)==fixed.run(5400,cycle,79),"retrigger crossed voices");
        check(selected.run(2500,{on(0,90)})!=fixed.run(2500,{on(0,90)}),
              "future attacks ignored destination");
    }
    std::cout<<"30 lane/profile routes plus overlapping notes and redirected releases passed\n";
}
static void isolation(const AyPluginV2& api) {
    // Separate chip revisions, regions and waveforms have to stay independent
    // when several tracks are interleaved and another track is reinitialized.
    constexpr U blocks=43,frames=127;
    const Events notes{on(0,1),on(2,2,11,45),on(7,3,18,57),on(9,4,36,49)};
    std::array<Audio,3> reference;
    for(U mode=0;mode<3;++mode){
        Device d(api);
        d.set(g::profile,float(mode));d.set(aychip::region,float(mode%2));d.set(ginny::revision,float(mode/2));
        reference[mode]=d.run(blocks*frames,notes,249);
        check(peak(reference[mode])>.001,"silent profile");
    }
    check(reference[0]!=reference[1] && reference[1]!=reference[2] &&
          reference[2]!=reference[0],"test requires distinct voices");
    Device classic(api),furnace(api),msw(api),other(api);
    const std::array<Device*,3> tracks{&classic,&furnace,&msw};
    for(U mode=0;mode<3;++mode){
        auto& t=*tracks[mode];
        t.set(g::profile,float(mode));t.set(aychip::region,float(mode%2));t.set(ginny::revision,float(mode/2));
    }
    for(U i=0;i<blocks;++i)for(U mode=0;mode<3;++mode) {
        other.set(g::profile,float((mode+i+1)%3));api.reset(other.data);
        other.run(39,notes);
        const auto pcm=tracks[mode]->run(frames,i?Events{}:notes);
        check(std::equal(pcm.begin(),pcm.end(),reference[mode].begin()+2*frames*i),
              "chip state leaked between instances");
    }
    std::cout<<"3 independent mix tracks, 129 interleaved blocks and resets passed\n";
}
static void transport(const AyPluginV2& api){
    for(U mode=0;mode<3;++mode)for(U revision=0;revision<2;++revision){
        for(U rate:{8000u,48000u,192000u}){
            Device d(api,rate);d.set(g::profile,float(mode));d.set(3,float(revision));
            auto initial=d.save();
            check(peak(d.run(1100,{},71))==0,"idle chip leak");
            const AyEvent panic{511,AY_PANIC,AY_GLOBAL,0,0,0,0,0};
            auto scored=d.run(1700,{on(6,1),on(1,2),on(5,3),panic},73);
            check(peak(scored)>0 && peak(scored,511)==0,"panic leak or silent attack");
            check(d.save()==initial,"panic changed controls");
            api.reset(d.data);
            check(peak(d.run(315,{}))==0,"reset leaked audio");
        }
    }
    Device d(api);
    auto before=d.save();
    // Reject a bad last event before applying any earlier event in the block.
    std::array<AyEvent,AY_MAX_EVENTS> batch;
    for(U i=0;i<AY_MAX_EVENTS;i++)batch[i]={i,AY_PARAMETER,AY_GLOBAL,1,0,.2f,0,0};
    batch.back().id=0;
    float out[AY_MAX_BLOCK*2];
    std::fill_n(out,AY_MAX_BLOCK*2,3.f);
    AyBlockV2 b{sizeof(b),AY_MAX_BLOCK,0,nullptr,out,batch.data(),AY_MAX_EVENTS,0};
    check(api.process(d.data,&b)==AY_INVALID && d.save()==before,"partial invalid batch");
    for(float sample:out)check(sample==0,"invalid batch leaked audio");
    batch.back().id=1;
    check(api.process(d.data,&b)==AY_OK && d.get(1)==.2f,"full parameter batch");
    std::cout<<"18 idle/reset/panic combinations and full 256-event atomicity passed\n";
}
int main(int argc,char** argv)try{
    check(argc==2 || argc==3,"pass built module and optionally trusted legacy module");
    Library lib(argv[1]);const auto& api=lib.ginny();
    descriptors(api);lifecycle(api);routes(api);transport(api);isolation(api);
    if(argc==3){
        Library old(argv[2]);auto entry=old.get<AyEntry>("ayaori_plugin");check(entry && entry(1),"ABI 1 unavailable");
        legacy(api,*entry(1));
    }else legacy(api,*g::Driver::api(1));
    return 0;
}catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
