// The same first-clear receipt powers the reveal and the album. A set
// pays exactly once, even when two saves reach its last stamps together.
PrizeBook pinatas;
bool showingPrize=false;
double prizeTime=-1;
void awardPrize(){
    auto& id=stage().id;
    auto it=pinataDays.find(id);
    if(it==pinataDays.end()||pinatas.contains(id))return;
    PinataPrize prize{it->second};
    if(host.grant){
        if(!host.grant(id,prize,host.wallet,pinatas))return;
    }else{
        pinatas.emplace(id,prize);
        account(prize.coins+payStampSets(pinatas,id));
    }
    showingPrize=true;
}
int prizeCards()const{
    auto& id=stage().id;
    int count=1;
    for(auto& m:stampSet(id)->members)count+=id==m.day;
    return count;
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
