// Included inside Game. Standard Adventure never opens a shop unless the
// active profile has explicitly enabled Assist. The Day 2 trial stays free.
enum class AssistStep {None, Wait, FoodIntro, Gift, FreeLeaf, Thanks, PowerIntro};
AssistStep assistStep=AssistStep::None;
double assistTime=0,denied=0;
bool foodOffer=false,powersEarned=false;
static constexpr int leafPrice=1000;
bool inAssist()const{return assistStep!=AssistStep::None;}
bool assistBoard()const{
    return host.assist&&world&&lesson==Lesson::Off&&!planning&&!gallery&&!match&&!boss.dying;
}
bool showPowers()const{
    if(inZone&&zonePowers>=zonePowerCap&&power.kind<0)return false;
    if(match)return host.assist&&stage().powerSet==3;
    return stage().unlimitedPowers||(assistBoard()&&powersEarned&&
           (stage().powerSet==1||stage().powerSet==2)&&(!inAssist()||assistStep==AssistStep::PowerIntro));
}
int trayPower(int slot)const{
    if(match)return slot==0?PowerShuffle:slot==1?PowerShovel:Zap;
    return !slot&&stage().powerSet==2?Flame:slot;
}
bool offerLeaf()const{
    return (!inZone||zoneBought<zoneLeafCap)&&assistBoard()&&food<foodSlots&&power.kind<0&&age>=0&&
           (assistStep==AssistStep::FreeLeaf||(!inAssist()&&done.contains(foodUnlock)));
}
void resetAssist(){
    assistStep=AssistStep::None;assistTime=denied=0;foodOffer=false;
}
bool payAssist(int delta){
    auto& w=host.wallet;
    if(!host.assist||(delta>0&&w.introPaid))return false;
    int start=visibleCoins();
    if(w.balance+delta<0||(host.transact&&!host.transact(delta,w))){
        denied=2;return false;
    }
    if(!host.transact){
        w.balance=min(100000000,w.balance+delta);
        if(delta>0)w.introPaid=true;
    }
    countFrom=start;countTime=denied=0;return true;
}
void leafOrder(){
    if(!offerLeaf()){foodOffer=false;return;}
    if(!foodOffer){
        if(selected==-3)audio.play("foodDisarm");
        selected=-1;foodOffer=true;audio.play("click");return;
    }
    foodOffer=false;
    bool demo=assistStep==AssistStep::FreeLeaf;
    if(!demo&&!payAssist(-leafPrice))return;
    if(inZone)++zoneBought;
    audio.play("foodBuy");
    collecting.push_back({foodWidth()+22.,612,age,food});
    ++food;
    if(demo){assistStep=AssistStep::Thanks;assistTime=0;}
}
// Egypt 3 runs before the chooser. The five display coins represent a single
// profile award (20dad38), never five independent gold-coin pickups.
void collectGift(){
    if(!host.wallet.introPaid)payAssist(adventure::introCoins);
    for(auto& c:coins)c.flight=0;
    audio.play("Play_UI_Game_Reward_Coin");
    assistStep=AssistStep::FreeLeaf;assistTime=0;
}
void finishAssist(){
    bool beforeChooser=assistStep!=AssistStep::PowerIntro;
    resetAssist();coins.clear();collecting.clear();bankSuns.clear();age=0;
    if(beforeChooser)openChooser();else startHorde();
}
void nextAssist(){
    if(assistStep==AssistStep::PowerIntro){finishAssist();return;}
    if(host.wallet.introPaid){assistStep=AssistStep::FreeLeaf;return;}
    assistStep=AssistStep::Gift;assistTime=0;
    audio.play("Play_UI_Game_Give_Coins");
    for(int i=-2;i<=2;i++)coins.push_back({2,viewX(240),viewY(400),110,54.*i,225.-30.*abs(i)});
}
void tickAssist(){
    assistTime+=dt;age+=dt;
    for(auto& p:plants)p.time+=dt;
    if(assistStep==AssistStep::Wait&&assistTime+1e-8>=1){
        assistStep=AssistStep::FoodIntro;narrate(stage().assistIntro);
    }else if(assistStep==AssistStep::Gift&&assistTime>=1.6)collectGift();
    else if(assistStep==AssistStep::Thanks){
        if(assistTime>=1)collecting.clear();
        if(assistTime+1e-8>=5)finishAssist();
    }
}
bool assistKey(int key){
    if(assistStep==AssistStep::Gift&&(key=='C'||key==VK_RETURN))collectGift();
    else if(assistStep==AssistStep::Thanks&&key==VK_RETURN)finishAssist();
    else if((key=='B'||(key==VK_RETURN&&(foodOffer||inAssist())))&&offerLeaf())leafOrder();
    else return foodOffer||inAssist();
    return true;
}
