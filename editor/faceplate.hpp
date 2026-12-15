// SPDX-License-Identifier: GPL-3.0-only
// One bounded, self-contained glTF 2.0 faceplate: no external files or URIs.
// This is a textured flat panel, not a reconstruction of cabinet geometry.
#pragma once
#include <QBuffer>
#include <QImageReader>
#include <QtEndian>
#include <bit>
#include <cstdint>

namespace chipui {
namespace plate {
inline void word(QByteArray& data,uint32_t value){
    value=qToLittleEndian(value);data.append(reinterpret_cast<const char*>(&value),4);
}
inline QByteArray geometry(){
    QByteArray bytes;
    // 30:13 image, CCW triangle strip, top-left texture origin.
    for(float x:{-15.f,-6.5f,0.f, 15.f,-6.5f,0.f, -15.f,6.5f,0.f, 15.f,6.5f,0.f,
                  0.f,1.f, 1.f,1.f, 0.f,0.f, 1.f,0.f})
        word(bytes,std::bit_cast<uint32_t>(x));
    return bytes;
}
inline QByteArray description(uint32_t n){
    QByteArray json=R"({"asset":{"version":"2.0"},"extensionsUsed":["KHR_materials_unlit"],"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0}],"meshes":[{"primitives":[{"attributes":{"POSITION":0,"TEXCOORD_0":1},"material":0,"mode":5}]}],"materials":[{"extensions":{"KHR_materials_unlit":{}},"pbrMetallicRoughness":{"baseColorTexture":{"index":0},"metallicFactor":0}}],"textures":[{"source":0}],"images":[{"bufferView":2,"mimeType":"image/png"}],"accessors":[{"bufferView":0,"componentType":5126,"count":4,"type":"VEC3","min":[-15,-6.5,0],"max":[15,6.5,0]},{"bufferView":1,"componentType":5126,"count":4,"type":"VEC2"}],"bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":48,"target":34962},{"buffer":0,"byteOffset":48,"byteLength":32,"target":34962},{"buffer":0,"byteOffset":80,"byteLength":)";
    json+=QByteArray::number(n)+R"(}],"buffers":[{"byteLength":)"+QByteArray::number(80+n)+"}]}";
    while(json.size()%4)json+=' ';
    return json;
}
inline QByteArray pack(const QByteArray& png){
    const auto json=description(uint32_t(png.size()));
    auto bin=geometry()+png;
    while(bin.size()%4)bin+='\0';
    QByteArray bytes="glTF";
    word(bytes,2);word(bytes,uint32_t(json.size()+bin.size()+28));
    word(bytes,uint32_t(json.size()));bytes+="JSON";bytes+=json;
    word(bytes,uint32_t(bin.size()));bytes.append("BIN\0",4);bytes+=bin;
    return bytes;
}
} // namespace plate

inline QImage faceplate(const uint8_t* bytes,uint32_t count){
    // Accept only this narrow, canonical profile. No general scene parser.
    if(!bytes || count<128 || count>4194304)return {};
    const auto le=[&](uint32_t off){return qFromLittleEndian<uint32_t>(bytes+off);};
    auto data=QByteArray::fromRawData(reinterpret_cast<const char*>(bytes),count);
    const auto json=le(12);
    if(json>2048 || json>count-128)return {};
    uint32_t start=28+json+80,n=count-start;
    // A PNG ends with the non-zero IEND checksum, then up to 3 alignment bytes.
    for(int i=0;i<3 && !bytes[start+n-1];++i)--n;
    if(n<24 || bytes[start+n-1]!=0x82)return {};
    auto png=QByteArray::fromRawData(data.constData()+start,n);
    if(plate::pack(png)!=data)return {};
    QBuffer input(&png);
    if(!input.open(QIODevice::ReadOnly))return {};
    QImageReader reader(&input,"PNG");reader.setAutoDetectImageFormat(false);
    if(reader.size()!=QSize(1440,624))return {};
    auto image=reader.read();
    return image.size()==QSize(1440,624)?image:QImage{};
}
} // namespace chipui
