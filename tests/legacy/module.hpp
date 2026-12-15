// SPDX-License-Identifier: GPL-3.0-only
// Internal test adapter, not an installed host or an ABI 1 module.
#pragma once
#include "ginny.hpp"
#include "digest.hpp"
#include <stdexcept>
namespace ay {
inline void check(bool valid,const char* text) {
    if(!valid)throw std::runtime_error(text);
}
struct Module {
    const AyApi* api=aychip::Device<ginny::Ginny>::api(1);
};
struct Instance {
    const AyApi& api;
    void* data;
    Instance(const Module& m,uint32_t rate):api(*m.api),data(api.create(rate)) {
        check(data!=nullptr,"instance creation failed");
    }
    Instance(const Instance&)=delete;
    Instance& operator=(const Instance&)=delete;
    ~Instance(){api.destroy(data);}
    std::vector<uint8_t> save() const {
        uint32_t n=api.save(data,nullptr,0);
        check(n && n<=AY_MAX_STATE,"state size");
        std::vector<uint8_t> out(n);
        check(api.save(data,out.data(),n)==n,"save failed");
        return out;
    }
};
}
