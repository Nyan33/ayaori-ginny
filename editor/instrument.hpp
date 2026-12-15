// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "v2.hpp"
#include <stdexcept>
#include <vector>
namespace chipui {
struct Instrument:ginny::v2::Chip {
    Instrument():Chip(48000){if(!data)throw std::bad_alloc();}
    std::vector<uint8_t> save()const {
        std::vector<uint8_t> out(Chip::save(nullptr,0));
        if(!Chip::save(out.data(),uint32_t(out.size())))throw std::runtime_error("Cannot save instrument");
        return out;
    }
    bool load(std::span<const uint8_t> bytes){
        return bytes.size()<=AY_MAX_STATE && restore(bytes.data(),uint32_t(bytes.size()));
    }
    uint32_t profile()const{return mode;}
    void selectProfile(uint32_t value){if(value<=2)setMode(value);}
    uint32_t lane()const{return target;}
    bool setLane(uint32_t lane){
        if(lane>=ginny::v2::channels)return false;
        target=lane;return true;
    }
    static uint32_t idFor(uint32_t lane,uint32_t key){return ginny::v2::idFor(lane,key);}
};
} // namespace chipui
