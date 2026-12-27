#pragma once
#include "Scene.h"
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <array>
namespace rl {
// The cache is exported with the game coordinates, metres and split corner normals.
// Validate everything before replacing any fallback parts.
inline void loadS01(Scene& scene,const std::filesystem::path& file) {
    std::ifstream in(file,std::ios::binary);
    auto read=[&](void* data,size_t n){
        if(!in.read(reinterpret_cast<char*>(data),std::streamsize(n))) throw std::runtime_error("Incomplete S-01.rmesh");
    };
    static_assert(sizeof(Vertex)==32);
    uint32_t signature;
    read(&signature,4);
    if(signature!=0x314d4c52)throw std::runtime_error("Invalid S-01.rmesh");
    std::array<Mesh,Moving+1> chunks;
    size_t bytes=0;
    for(int idx=Chassis;idx<=Moving;++idx) {
        uint32_t header[3];
        read(header,sizeof(header));
        auto [key,n,ni]=header;
        if(key<Chassis||key>Moving||!chunks[key].vertices.empty()||n<3||n>500000||!ni||ni%3||ni>1500000)
            throw std::runtime_error("Invalid S-01 mesh header");
        bytes+=size_t(n)*sizeof(Vertex)+ni*4;
        if(bytes>32*1024*1024)throw std::runtime_error("S-01 file too large");
        Mesh& p=chunks[key];
        p.vertices.resize(n);p.indices.resize(ni);
        read(p.vertices.data(),n*sizeof(Vertex)); read(p.indices.data(),ni*4);
        for(auto index:p.indices)if(index>=n)throw std::runtime_error("Invalid S-01 mesh index");
        for(const auto& v:p.vertices)
            if(!(std::abs(v.x)<2 && std::abs(v.y)<.6 && std::abs(v.z)<2 &&
                 std::abs(v.nx)<=1.01 && std::abs(v.ny)<=1.01 && std::abs(v.nz)<=1.01 && v.material<=Mirror))
                 throw std::runtime_error("Invalid S-01 mesh vertex");
    }
    for(int i=Chassis;i<=Moving;++i)scene.parts[i]=std::move(chunks[i]);
}
}
