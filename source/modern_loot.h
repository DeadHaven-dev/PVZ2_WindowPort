// Inside Game. The loot clock advances in thirds of a ten-wave level.
// Keep both placement and scatter independent of the lane and packet RNG.
struct Coin {
    int kind;
    double x,y,z,vx=0,vz=0,age=0,flight=-1;
    bool bonus=false;
    double top()const{return y-z*rh/76;}
    double duration()const{return bonus?shower.flight:1.;}
};
vector<Coin> coins;
vector<vector<unsigned char>> coinSlots;
mt19937 scatter;
double payout=0,countTime=0;
int countFrom=0;
bool entered=false;
int visibleCoins()const{
    if(payout>0)return rewardBalance;
    int balance=host.wallet.balance;
    double duration=min(.5,.02*abs(balance-countFrom));
    return countTime>=duration?balance:countFrom+int(round((balance-countFrom)*countTime/duration));
}
void account(int amount=0,int thirds=0,unsigned seed=0){
    auto& wallet=host.wallet;
    if(amount){countFrom=visibleCoins();countTime=0;}
    if(host.account)wallet=host.account(amount,thirds,seed);
    else{
        wallet.balance=min(100000000,wallet.balance+amount);
        wallet.thirds+=thirds;
        if(!wallet.seed)wallet.seed=seed;
    }
    if(thirds)countFrom=wallet.balance;
}
void reserveCoins(){
    if(entered||!world)return;
    countFrom=host.wallet.balance;
    entered=true;
    auto& s=stage();
    if(!s.loot)return;
    struct Candidate {size_t wave,slot;int points;};
    vector<Candidate> options;
    int total=0;
    for(auto& w:s.waves){
        auto& slots=coinSlots.emplace_back();
        auto add=[&](const string& id){
            int points=int(breeds.at(id).points);
            if(points>0){
                total+=points;
                options.push_back({coinSlots.size()-1,slots.size(),points});
            }
            slots.push_back(0);
        };
        for(auto& z:w.spawn)add(z.id);
        for(auto& action:w.night)for(auto& id:action.zombies)add(id);
    }
    if(!total)return;
    // libPVZ2 146b3a4 / 1435110. One trigger per interval, even across
    // multiple short battles. Reconstruct it from the saved seed on resume.
    int length=int(s.waves.size())+2;
    if(host.wallet.thirds>100000000-length)return;
    auto stream=rng;
    account(0,length,stream()|1u);
    int end=host.wallet.thirds,start=end-length;
    scatter.seed(host.wallet.seed^unsigned(end)*0x27d4eb2du);
    for(int i=0;i<int(std::size(coinSchedule));++i){
        auto rule=coinSchedule[i];
        int period=rule.period*3;
        for(int n=start/period;total&&n*period<end;++n){
            mt19937 dice(host.wallet.seed^(0x9e3779b9u*(i+1))^(0x85ebca6bu*unsigned(n)));
            double at=n*period+uniform_real_distribution<double>(0,period)(dice);
            if(at<start||at>=end)continue;
            int count=uniform_int_distribution<int>(rule.lo,rule.hi)(dice);
            while(total&&count--){
                int pick=uniform_int_distribution<int>(0,total-1)(scatter);
                for(auto& slot:options)if((pick-=slot.points)<0){
                    coinSlots[slot.wave][slot.slot]=rule.kind;
                    total-=slot.points;slot.points=0;break;
                }
            }
        }
    }
}
int waveCoin(size_t slot)const{
    return wave>0&&wave<=coinSlots.size()&&slot<coinSlots[wave-1].size()?coinSlots[wave-1][slot]:0;
}
void dropCoin(const Enemy& e){
    auto draw=[&](double lo,double hi){return uniform_real_distribution<double>(lo,hi)(scatter);};
    coins.push_back({e.coin,clamp(e.x,350.,1250.),cy(e.row)+22,draw(45,65),draw(-50,50),draw(100,300)});
}
void takeCoin(Coin& c){
    if(c.flight>=0||c.bonus)return;
    c.flight=0;
    account(coinRules[c.kind-1].value);
    audio.play("Play_UI_Game_Reward_Coin");
}
// A clear is committed once. The lawn, bank and reward animation share a
// separate presentation clock so dialogue, focus changes and clicks cannot
// duplicate the wallet transaction or spend an unused mower twice.
double rewardAge=0,lastDefeatX=880,lastDefeatY=414;
double rewardX=0,rewardY=0,rewardLength=0;
int rewardBalance=0;
bool rewardWaiting()const{return page==Page::Won&&payout>0&&rewardAge>=0;}
double rewardZoom()const{return rewardLength-payout;}
void settleCoins(bool win){
    if(!entered)return;
    entered=false;
    if(!win){coins.clear();account();}
}
void beginReward(){
    rewardAge=0;
    countFrom=rewardBalance;
    rewardX=clamp(stage().boss?1010.:lastDefeatX,560.,1210.);
    rewardY=clamp(stage().boss?410.:lastDefeatY,220.,605.);
    int count=0,total=0;
    for(auto& c:coins)if(c.flight<0){
        total+=coinRules[c.kind-1].value;
        c.flight=0;
    }
    for(int r=0;r<5;++r)if(row(r)&&mower[r]==371){
        for(int i=0;i<shower.count;++i){
            coins.push_back({1,371,cy(r),shower.height,0,0,-shower.start-count*shower.gap,-1,true});
            total+=coinRules[0].value;
        }
        ++count;
    }
    rewardLength=payout=max(shower.delay,shower.start+max(0,count-1)*shower.gap+shower.time+shower.flight+.08);
    if(total)account(total);
}
const char* rewardCue(bool landing)const{
    const auto& id=stage().reward;
    if(showingPrize)return landing?"Play_UI_Reward_PinataOnBoard_Drop":"Play_UI_Reward_PinataOnBoard_Collect";
    if(!firstClear||id.empty())return landing?"Play_UI_Game_Prize_MoneyBag_Drop":"Play_UI_Game_Reward_CoinBag";
    if(images.contains("seed"+id))return landing?"Play_UI_Game_Reward_SeedPacket_Drop":"Play_UI_Game_Reward_SeedPacket";
    if(id.starts_with("worldkey_"))return landing?"Play_UI_Game_Reward_Key_World_Drop":"Play_UI_Game_Reward_Key_World_PickUp";
    if(id.starts_with("worldtrophy_"))return landing?"Play_UI_Game_Reward_Zomboss_Drop":"Play_UI_Game_Reward_Zomboss_PickUp";
    if(id=="dangerroom_pirate")return landing?"Play_UI_Game_Reward_TreasureChest_Drop":"Play_UI_Game_Reward_TreasureChest";
    if(landing)return "Play_UI_Prize_Drop_General";
    if(id=="dangerroom_egypt")return "Play_UI_Game_Reward_Pyramid";
    if(id.starts_with("dangerroom_"))return "Play_UI_Game_Reward_CowboyPlunger";
    if(id=="taco")return "Play_UI_Game_Reward_Taco";
    if(id=="giftbox")return "Play_UI_Game_Reward_MysteryGiftBox_Pickup";
    return "Play_PrizePickup";
}
bool collectReward(){
    if(!rewardWaiting()||rewardAge<victory.drop)return false;
    rewardAge=-1;
    audio.track(stage().world+"Prize");
    audio.play(rewardCue(false));
    return true;
}
void tickReward(){
    if(rewardWaiting()){
        if(rewardAge<victory.drop&&rewardAge+dt>=victory.drop)audio.play(rewardCue(true));
        rewardAge+=dt;
        return;
    }
    tickCoins();
    payout=max(0.,payout-dt);
    if(!payout){
        coins.clear();
        countFrom=rewardBalance=host.wallet.balance;
        narrate(firstClear?stage().firstOutro:stage().replayOutro);
    }
}
void tickCoins(){
    countTime+=dt;
    for(auto& c:coins){
        c.age+=dt;
        if(c.flight>=0){
            if(payout>0&&c.flight<c.duration()&&c.flight+dt>=c.duration())
                rewardBalance=min(host.wallet.balance,rewardBalance+coinRules[c.kind-1].value);
            c.flight+=dt;
        }
        else if(c.bonus){
            if(c.age<0)continue;
            if(c.age<dt){
                int r=int(round((c.y-cy(0))/rh));
                if(r>=0&&r<5&&mower[r]==371){
                    mower[r]=1400;
                    effects.push_back({"mowerSpawn/animation",371,cy(r)});
                    audio.play("Play_MoneyFalls");
                }
            }
            double t=min(1.,c.age/shower.time);
            c.x=371+shower.dx*t*cw/64;
            c.z=shower.height+shower.rise*t*(2-t);
            if(t>=1){c.flight=0;audio.play("Play_UI_Game_Reward_Coin");}
        }else if(c.z>0){
            c.x+=c.vx*dt*cw/64;
            c.z=max(0.,c.z+(c.vz-300*dt)*dt);
            c.vz-=600*dt;
            if(c.z==0)audio.play("Play_MoneyFalls");
        }
    }
    erase_if(coins,[](auto& c){return c.flight>=0?c.flight>=c.duration():c.age>=coinRules[c.kind-1].life;});
}
