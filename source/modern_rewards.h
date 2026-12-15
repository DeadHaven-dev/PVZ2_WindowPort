// Receipts are keyed by stage, so a pre-update clear can still claim its
// missing prize once. Keep the draw stream independent of combat and scenery.
PrizeBook pinatas;
bool showingPrize=false;
double prizeTime=-1;
int packetCount(const string& id)const{
    int n=0;
    for(auto& [day,prize]:pinatas)
        for(auto& [key,amount]:prize.packets)if(id==key)n+=amount;
    return n;
}
PinataPrize drawPrize(const PinataRule& rule)const{
    PinataPrize prize{rule.coins};
    unsigned seed=host.wallet.seed;
    if(!seed)seed=random_device{}();
    for(unsigned char c:stage().id)seed=(seed^c)*16777619u;
    mt19937 dice(seed);
    auto draw=[&](const vector<PacketRoll>& pool,int count){
        vector<int> weights;
        for(auto& option:pool)weights.push_back(option.weight);
        while(count--){
            auto index=discrete_distribution<int>(weights.begin(),weights.end())(dice);
            auto& packet=pool[index];
            prize.packets.emplace_back(packet.id,uniform_int_distribution<int>(packet.low,packet.high)(dice));
            weights[index]=0;
        }
    };
    draw(rule.packets,rule.draws);
    if(rule.bonus)draw(pinataBonus,1);
    return prize;
}
void awardPrize(){
    auto& id=stage().id;
    auto it=pinataDays.find(id);
    if(it==pinataDays.end()||pinatas.contains(id))return;
    auto prize=drawPrize(pinataRules[it->second]);
    if(host.grant){
        if(!host.grant(id,prize,host.wallet))return;
    }else account(prize.coins);
    pinatas.emplace(id,std::move(prize));
    showingPrize=true;
}
int prizeCards()const{
    auto& p=pinatas.at(stage().id);
    return int(p.packets.size())+(p.coins>0);
}
double burstTime()const{return duration(stage().reward+"/explode");}
double cardTime(int i)const{return burstTime()+.10*i;}
bool prizesReady()const{
    return prizeTime>=cardTime(prizeCards()-1)+duration("prizeReveal/prize_reveal");
}
void openPrize(){
    if(prizeTime>=0)return;
    prizeTime=0;
    audio.play("Play_UI_LOD_Zombie_Pinata_Break_Basic");
}
void tickPrize(){
    if(prizeTime<0)return;
    double old=prizeTime;
    prizeTime+=dt;
    if(old<burstTime()&&prizeTime>=burstTime())audio.play("Play_UI_LOD_Zombie_Pinata_Drop");
}
