#pragma once
#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <string>

namespace adventure {
using Clears=std::set<std::string>;
struct Host {
    std::function<void(const std::string&)> record;
    std::function<void(bool)> playMap;
    std::function<void(int)> changeWorld;
};
struct Progress {
    int lastWorld=1;
    Clears wins;
    bool operator==(const Progress&) const = default;
};
inline constexpr int worldCount=11;
inline std::filesystem::path oldProgressFile(const std::filesystem::path& local,int slot){
    const auto suffix=slot?"-"+std::to_string(slot+1):"";
    return local/"pvz2-windows"/("adventure-13.6.3"+suffix+".txt");
}
inline bool importClears(const std::filesystem::path& path,Clears& wins){
    std::ifstream in(path);
    bool skip=false;
    for(std::string id;in>>id;){
        if(id=="skip-tutorial")skip=true;
        else wins.insert(id);
    }
    return skip;
}
struct WorldStats {int won=0,total=0;};
WorldStats worldStats(int world,const Clears& wins);
const wchar_t* worldName(int world);
}
