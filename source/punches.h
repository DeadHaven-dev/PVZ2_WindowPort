// Included inside Game. A pharaoh's shell carries damage independently.
// The last blow to the shell cannot damage the mummy inside.
    static bool sealed(const Zombie& z){return z.pharaoh && z.hp>gameData::pharaohHp;}
    static const gameData::PharaPose& pharaohPose(const Zombie& z){
        using namespace gameData;
        int state=sealed(z)?std::clamp(int(3*(1.-(z.hp-pharaohHp)/pharaohHelm)),0,2):3;
        return pharaPoses[state][z.eating];
    }
    void strike(Zombie& z,double damage){
        if(z.hp<=0)return;
        z.flash=.10;
        if(!sealed(z)){
            if(z.barrel>0){
                z.barrel-=damage;
                if(z.barrel<=0)breakBarrel(z);
                else if(shellWait<=0){cues.push_back(Cue::barrelHit);shellWait=gameData::splatInterval;}
                return;
            }
            double before=z.hp;z.hp-=damage;
            if(inStorm(z))z.hp=std::max(0.,z.hp);
            if(damage>0)breakParts(z,before);
            return;
        }
        z.hp=std::max(gameData::pharaohHp,z.hp-damage);
        if(!sealed(z)){
            z.emerging=true;z.eating=false;z.phase=0;
            cues.push_back(Cue::shellBreak);
            cues.push_back(Cue::panelBreak);
        }else if(shellWait<=0){
            cues.push_back(Cue::shellHit);shellWait=gameData::splatInterval;
        }
    }
    struct PunchTarget {Zombie* zombie=nullptr;int tile=-1;double distance=1e6;
        explicit operator bool() const {return zombie || tile>=0;}
    };
    PunchTarget reach(int t,bool behind){
        auto r=translated(gameData::fistRange,cx(t),cy(t));
        PunchTarget best;
        for(auto& z:zombies){
            if(z.hp<=0 || z.row!=t/9 || (z.x<cx(t))!=behind)continue;
            if(z.x<r.x || z.x>r.x+r.w)continue;
            double dx=std::abs(z.x-cx(t));
            if(dx<best.distance)best={&z,-1,dx};
        }
        int u=t+(behind?-1:1);
        if(!best && u>=0 && u<45 && u/9==t/9 && graves[u]>0)best.tile=u;
        return best;
    }
    void punch(int t,bool behind,bool uppercut){
        auto target=reach(t,behind);
        if(!target)return;
        if(auto* z=target.zombie){
            strike(*z,gameData::fistDamage);
            if(z->camelPart>=0)cues.push_back(Cue::panelHit);
        }else damageGrave(target.tile,gameData::fistDamage);
        cues.push_back(uppercut?Cue::uppercut:Cue::bonk);
    }
    void updateChoy(int t,double previous){
        auto& p=plants[t];
        if(previous>0){
            auto m=gameData::punches[p.swing];
            auto crosses=[&](int f){
                double at=(m.frames-f)/30.;
                return previous>at+1e-8 && p.motion<=at+1e-8;
            };
            if(crosses(m.first))punch(t,p.swing==1 || p.swing==4,p.swing>=3);
            if(m.second>=0 && crosses(m.second))punch(t,true,false);
        }
        if(p.motion>1e-7)return;
        auto front=reach(t,false),rear=reach(t,true);
        if(!front && !rear)return;
        auto* target=front?front.zombie:rear.zombie;
        bool uppercut=target && target->hp<=gameData::fistDamage;
        p.swing=front && rear?2:(front?0:1)+(uppercut?3:0);
        p.motion=gameData::punches[p.swing].frames/30.;
    }
    double boostedChoy(int t){
        using namespace gameData;
        auto& p=plants[t];
        constexpr double begin=choyPlantfoodOnFrames/30.,duration=flurryRepeat*choyPlantfoodFrames/30.;
        auto r=translated(flurryRange,cx(t),cy(t));
        while(p.released*flurryPeriod<duration-1.e-7 && p.boost+1.e-7>=begin+p.released*flurryPeriod){
            ++p.released;
            bool hit=false;
            for(auto& z:zombies){
                double y=cy(z.row*9);
                if(z.hp>0 && z.x>=r.x && z.x<=r.x+r.w && y>=r.y && y<=r.y+r.h){
                    strike(z,flurryDamage);hit=true;
                }
            }
            for(int i=0;i<45;++i)if(graves[i]>0 && cx(i)>=r.x && cx(i)<=r.x+r.w && cy(i)>=r.y && cy(i)<=r.y+r.h){
                damageGrave(i,flurryDamage);hit=true;
            }
            if(hit)cues.push_back(Cue::flurryHit);
        }
        return begin+duration+choyPlantfoodOffFrames/30.;
    }
