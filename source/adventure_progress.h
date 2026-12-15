#pragma once
#include <filesystem>
#include "world_select.h"
#include <fstream>
#include <functional>
#include <set>
#include <sstream>
#include <map>
#include <vector>
#include <string>

namespace adventure {
using Clears=std::set<std::string>;
inline constexpr int introCoins=4000;
inline constexpr int worldCount=11;
struct Wallet {int balance=0,thirds=0;unsigned seed=0;bool introPaid=false;};
struct ZoneRun {
    int depth=1,best=0,lives=3,food=0,mowers=31,sun=0,pick=-1;
    unsigned seed=0;
    std::vector<int> deck;
    bool operator==(const ZoneRun&)const=default;
};
using ZoneBook=std::map<int,ZoneRun>;
inline bool validZone(int world,const ZoneRun& z){
    if(world<1||world>worldCount||z.depth<1||z.depth>1000000||z.best<0||z.best>1000000||
       z.lives<0||z.lives>3||z.food<0||z.food>5||z.mowers<0||z.mowers>31||
       z.sun<0||z.sun>99999||z.pick< -1||z.pick>3||z.deck.size()>256)return false;
    for(int key:z.deck)if(key<0||key>255)return false;
    return true;
}
inline std::string zonesText(const ZoneBook& book){
    std::ostringstream out;
    for(auto& [world,z]:book){
        out<<"\nPVZ2-Z1 "<<world<<' '<<z.depth<<' '<<z.best<<' '<<z.lives<<' '<<z.food
           <<' '<<z.mowers<<' '<<z.sun<<' '<<z.pick<<' '<<z.seed<<' '<<z.deck.size();
        for(int key:z.deck)out<<' '<<key;
    }
    return out.str();
}
inline void readZone(const std::string& line,ZoneBook& book){
    std::istringstream in(line);
    std::string tag;int world,count;
    ZoneRun z;
    if(!(in>>tag>>world>>z.depth>>z.best>>z.lives>>z.food>>z.mowers>>z.sun>>z.pick>>z.seed>>count)
       ||tag!="PVZ2-Z1"||count<0||count>256)return;
    z.deck.resize(count);
    for(int& key:z.deck)if(!(in>>key))return;
    if(!(in>>tag)&&validZone(world,z))book.emplace(world,std::move(z));
}
struct PinataPrize {
    int coins=0;
    std::vector<std::pair<std::string,int>> packets;
    int setBonus=0;
    bool operator==(const PinataPrize&) const = default;
};
using PrizeBook=std::map<std::string,PinataPrize>;
#include "world_stamps.h"
inline std::string prizesText(const PrizeBook& book){
    std::ostringstream out;
    for(auto& [id,p]:book){
        out<<"\nPVZ2-P2 "<<id<<' '<<p.coins<<' '<<p.setBonus;
        for(auto& [plant,n]:p.packets)out<<' '<<plant<<' '<<n;
    }
    return out.str();
}
inline void readPrize(const std::string& line,const Clears& wins,PrizeBook& book){
    std::istringstream in(line);
    std::string tag,id,key;
    PinataPrize p;
    if(!(in>>tag>>id>>p.coins)||(tag!="PVZ2-P1"&&tag!="PVZ2-P2")||!wins.contains(id)||p.coins<0||p.coins>100000)return;
    if(tag=="PVZ2-P2"&&(!(in>>p.setBonus)||p.setBonus<0||p.setBonus>1000))return;
    while(in>>key){
        int n;
        if(key.size()>64||!(in>>n)||n<1||n>10000||p.packets.size()>=16)return;
        p.packets.emplace_back(key,n);
    }
    if(!p.packets.empty()||(tag=="PVZ2-P2"&&stampSet(id)))book.emplace(id,std::move(p));
}
struct Host {
    std::function<void(const std::string&)> record;
    std::function<void(bool)> playMap;
    std::function<void(int)> changeWorld;
    bool gardenUpgrades=true;
    Wallet wallet;
    std::function<Wallet(int,int,unsigned)> account;
    bool assist=false;
    std::function<bool(int,Wallet&)> transact;
    std::function<bool(const std::string&,const PinataPrize&,Wallet&,PrizeBook&)> grant;
    std::function<bool(const ZoneBook&,int,Wallet&)> saveZones;
};
struct Progress {
    int lastWorld=1;
    Clears wins;
    bool introPaid=false;
    PrizeBook pinatas;
    ZoneBook zones;
    bool operator==(const Progress&) const = default;
};
inline std::filesystem::path oldProgressFile(const std::filesystem::path& local,int slot){
    const auto suffix=slot?"-"+std::to_string(slot+1):"";
    return local/"pvz2-windows"/("adventure-13.6.3"+suffix+".txt");
}
inline bool importClears(const std::filesystem::path& path,Clears& wins,PrizeBook* book=nullptr,Wallet* wallet=nullptr,ZoneBook* zones=nullptr){
    std::ifstream in(path);
    bool skip=false;
    for(std::string line;std::getline(in,line);){
        if(line.starts_with("PVZ2-P1 ")||line.starts_with("PVZ2-P2 ")){
            if(book)readPrize(line,wins,*book);
        }else if(line.starts_with("PVZ2-Z1 ")){
            if(zones)readZone(line,*zones);
        }else if(line.starts_with("PVZ2-W1 ")){
            Wallet w;
            if(wallet&&std::istringstream(line.substr(8))>>w.balance>>w.thirds>>w.seed>>w.introPaid&&
               w.balance>=0&&w.balance<=100000000&&w.thirds>=0&&w.thirds<=100000000)*wallet=w;
        }else{
            std::istringstream row(line);
            for(std::string id;row>>id;)if(id=="skip-tutorial")skip=true;else wins.insert(id);
        }
    }
    return skip;
}
struct WorldStats {int won=0,total=0;};
WorldStats worldStats(int world,const Clears& wins);
const wchar_t* worldName(int world);
}
