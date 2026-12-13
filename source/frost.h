// Iceberg Lettuce's attack is keyed to the PAM "freeze" command.
// Keep the targeted walker by id so another kill never transfers a freeze.
    static void chill(Zombie& z,double duration){
        if(z.headless)return;
        z.frozen=std::max(z.frozen,duration);
        z.torch=false;
    }
    void iceContact(int tile,double previous){
        using namespace gameData;
        auto& p=plants[tile];
        if(previous>0){
            if(previous>(icePlantAttackFrames-iceActionFrame)/30. && p.motion<=(icePlantAttackFrames-iceActionFrame)/30.){
                cues.push_back(Cue::freezeOne);
                for(auto& z:zombies)if(z.id==p.target && z.hp>0){
                    chill(z,freezeTime);
                    break;
                }
            }
            if(p.motion<=0)p={};
            return;
        }
        for(auto& z:zombies){
            if(!groundedAt(tile,z) || z.headless || z.frozen>0)continue;
            if(!overlaps(iceTrigger,triggerBody(tile,z)))continue;
            p.target=z.id;p.motion=icePlantAttackFrames/30.;
            break;
        }
    }
    void iceBarrage(Plant& p,int frame){
        using namespace gameData;
        if(!p.released && frame>=iceBoostFrame){
            for(auto& z:zombies)if(z.hp>0 && z.x<1065)chill(z,iceBoostTime);
            p.released=1;cues.push_back(Cue::freezeBoard);
        }
        if(frame>=icePlantBoostFrames)p={};
    }
    void burnAhead(const Zombie& z,double travel){
        using namespace gameData;
        auto reach=zombieBox(z,explorerBite);
        reach.x-=torchRange+travel;
        reach.w+=torchRange+travel;
        for(int i=z.row*9+8;i>=z.row*9;--i){
            auto& p=plants[i];
            if(p.kind==Kind::none || p.kind==Kind::iceberg || p.boost>=0 || !overlaps(reach,plantBox(i,p.kind)))continue;
            smashes.push_back({scorched,cx(i),cy(i)+32,scorchedFrames/24.});
            cues.push_back(Cue::scorch);p={};
        }
    }
