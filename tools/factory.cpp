// SPDX-License-Identifier: AGPL-3.0-only
// Build-only factory bank. No filesystem operations enter the processor.
#include "v2.hpp"
#include "aypreset.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>

namespace {
namespace fs=std::filesystem;
using U=uint32_t;
using namespace ginny::v2;
struct Preset {const char* name;U voice,patch,mode;};
constexpr Preset factory[]{
    {"01-Pure-carrier",0,1,0},{"02-Rubber-bass",0,2,0},
    {"03-Chime-stack",0,3,0},{"04-Voltage-brass",0,4,0},
    {"05-Glass-arpeggio",0,5,0},{"06-Night-organ",0,6,0},
    {"07-DAC-kick",5,7,0},{"08-DAC-roll",5,8,0},
    {"09-Square-lead",6,9,0},{"10-Octave-pulse",6,10,0},
    {"11-Hiss",9,11,0},{"12-Metal-ring",9,12,0},
    {"13-Furnace-Square-lead",6,9,1},{"14-Furnace-MSW-Night-organ",0,6,2}
};
void check(bool valid,const char* why){if(!valid)throw std::runtime_error(why);}
}
int main(int argc,char** argv)try{
    check(argc==2,"pass a local build output directory");
    const auto out=fs::absolute(argv[1]);
    check(!fs::is_symlink(out),"use a local build directory");
    fs::create_directories(out);
    for(const auto& item:factory) {
        Chip chip(48000);
        check(chip.data && chip.set(destination,float(item.voice))==AY_OK &&
              chip.set(cartridge+item.voice,float(item.patch))==AY_OK &&
              chip.set(profile,float(item.mode))==AY_OK,"invalid factory controls");
        std::vector<uint8_t> state(chip.save(nullptr,0));
        check(chip.save(state.data(),U(state.size()))==state.size(),"patch save failed");
        const auto bytes=ayaori::preset::encode(ginny::Ginny::id,state);
        check(ayaori::preset::decode(bytes,ginny::Ginny::id).state==state,"factory preset did not round-trip");
        const auto file=out/(std::string(item.name)+".aypreset");
        check(!fs::is_symlink(file),"unexpected link in build directory");
        std::ofstream stream(file,std::ios::binary);
        stream.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size()));
        stream.close();check(bool(stream),"cannot write factory bank");
    }
    std::cout<<std::size(factory)<<" factory files for "<<ginny::Ginny::id<<'\n';
    return 0;
}catch(const std::exception& e){std::cerr<<"Factory: "<<e.what()<<'\n';return 1;}
