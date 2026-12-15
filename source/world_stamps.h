#pragma once
// Album entries are tied to first-clear receipts. Replays cannot roll a
// duplicate and an old receipt still fills the corresponding space.
struct WorldStamp {const char* day;const char* plant;};
struct StampSet {
    int world;
    const wchar_t* title;
    std::vector<WorldStamp> members;
    int bonus()const{return 100*int(members.size());}
    int owned(const PrizeBook& book)const{
        int count=0;
        for(auto& m:members)if(book.contains(m.day))++count;
        return count;
    }
};
inline const StampSet stampSets[]={
    {1,L"Backyard Duo",{{"egypt4","peashooter"},{"egypt6","sunflower"}}},
    {1,L"Pyramid Patrol",{{"egypt7","bloomerang"},{"egypt11","iceburg"},{"egypt12","gravebuster"},
        {"egypt15","bonkchoy"},{"egypt23","twinsunflower"}}},
    {2,L"Deck Crew",{{"pirate5","coconutcannon"},{"pirate8","kernelpult"},{"pirate16","snapdragon"},
        {"pirate19","springbean"},{"pirate23","spikerock"}}},
    {3,L"High Noon",{{"cowboy2","splitpea"},{"cowboy8","chilibean"},{"cowboy14","lightningreed"},
        {"cowboy17","peapod"},{"cowboy22","melonpult"}}},
    {4,L"Fire and Ice",{{"iceage4","hotpotato"},{"iceage8","pepperpult"},{"iceage12","chardguard"},
        {"iceage14","stunion"},{"iceage16","xshot"},{"iceage17","snowpea"},{"iceage22","firepeashooter"},
        {"iceage24","coldsnapdragon"},{"iceage29","wintermelon"},{"iceage29","jalapeno"}}},
    {5,L"Jungle Expedition",{{"lostcity4","redstinger"},{"lostcity8","akee"},{"lostcity12","endurian"},
        {"lostcity14","stallia"},{"lostcity16","toadstool"},{"lostcity17","goldbloom"},{"lostcity23","wasabiwhip"},
        {"lostcity28","bombegranate"},{"lostcity30","grapeshot"}}},
    {6,L"Power Grid",{{"future5","laser_bean"},{"future8","citron"},{"future11","empea"},
        {"future15","holonut"},{"future22","powerplant"}}},
    {7,L"Midnight Garden",{{"dark8","sunshroom"},{"dark10","puffshroom"},{"dark11","fumeshroom"},
        {"dark13","sunbean"},{"dark18","magnetshroom"}}},
    {8,L"Battle of the Bands",{{"eighties12","phatbeet"},{"eighties14","celerystalker"},{"eighties16","garlic"},
        {"eighties24","sporeshroom"},{"eighties29","intensivecarrot"}}},
    {9,L"Primeval Garden",{{"dino6","primalpeashooter"},{"dino7","primalwallnut"},{"dino12","perfumeshroom"},
        {"dino14","primalsunflower"},{"dino16","primalpotatomine"},{"dino24","kiwibeast"},{"dino29","chomper"}}},
    {10,L"Surf Team",{{"beach4","lilypad"},{"beach8","tanglekelp"},{"beach12","bowlingbulb"},{"beach14","guacodile"},
        {"beach16","banana"},{"beach17","hurrikale"},{"beach22","squash"},{"beach25","starfruit"},{"beach30","powerlily"}}},
    {11,L"Through the Rift",{{"modern6","moonflower"},{"modern7","nightshade"},{"modern12","shadowshroom"},
        {"modern14","dusklobber"},{"modern16","grimrose"},{"modern25","caulipower"},{"modern29","solartomato"}}}
};
inline const StampSet* stampSet(const std::string& day){
    for(auto& set:stampSets)for(auto& m:set.members)if(day==m.day)return &set;
    return nullptr;
}
// Run on the merged receipts while the profile is locked. Record the
// payment on the closing day, or the last member for a legacy full set.
inline int payStampSets(PrizeBook& book,const std::string& day={}){
    int coins=0;
    for(auto& set:stampSets){
        const char* receipt=set.members.back().day;
        for(auto& m:set.members){
            auto p=book.find(m.day);
            if(p==book.end()||p->second.setBonus){receipt=nullptr;break;}
            if(day==m.day)receipt=m.day;
        }
        if(receipt){
            book.at(receipt).setBonus=set.bonus();
            coins+=set.bonus();
        }
    }
    return coins;
}
