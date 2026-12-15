// SPDX-License-Identifier: AGPL-3.0-only
#include "module_v2.hpp"
#include "aypreset.hpp"
#include <array>
#include <fstream>
#include <set>
using namespace verify;
int main(int argc,char** argv)try{
    check(argc==2,"pass built Ginny module");
    Library library(argv[1]);const auto& api=library.ginny();
    const auto dir=std::filesystem::path(argv[1]).parent_path()/"Presets";
    std::set<std::pair<int,int>> choices;
    for(const auto& entry:std::filesystem::directory_iterator(dir)){
        check(!entry.is_symlink() && entry.is_regular_file() && entry.path().extension()==".aypreset" &&
              entry.file_size()<=ayaori::preset::max_bytes,"unexpected factory file");
        std::ifstream input(entry.path(),std::ios::binary);
        const Bytes bytes((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());
        auto patch=ayaori::preset::decode(bytes,api.id);
        Device d(api);d.load(patch.state);
        check(d.save()==patch.state && patch.media.kind.empty(),"preset re-save mismatch");
        int lane=int(d.get(1000)),id=int(d.get(1101+lane)),mode=int(d.get(1001));
        check(choices.emplace(id,mode).second,"duplicate factory control set");
        check(lane==(id<=6?0:id<=8?5:id<=10?6:9),"wrong factory voice");
        const auto sound=d.run(8192,{on(0,1,0,60.f),off(0,1,6000)});
        check(peak(sound)>.001,"inaudible factory patch");
        Device after(api);after.load(patch.state);
        check(sound==after.run(8192,{on(0,1,0,60.f),off(0,1,6000)},117),"factory replay");
        auto invalid=[](const Bytes& data,const char* id){
            try{(void)ayaori::preset::decode(data,id);return false;}
            catch(const std::invalid_argument&){return true;}
        };
        check(invalid(bytes,"org.ayaori.nessie") && invalid(patch.state,api.id),"wrong plug-in or raw bytes accepted");
        for(size_t offset:{size_t(4),size_t(5),size_t(16),size_t(126),bytes.size()-1}){
            Bytes bad=bytes;bad[offset]^=1;check(invalid(bad,api.id),"invalid checksum/format accepted");
        }
    }
    for(int id=1;id<=12;++id)check(choices.count({id,0}),"missing original factory preset");
    check(choices.size()==14 && choices.count({9,1}) && choices.count({6,2}),"missing optional Furnace voices");
    std::cout<<"12 original and 2 Furnace presets: ID, revision, digest, rejection, audio and recall passed\n";
    return 0;
}catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
