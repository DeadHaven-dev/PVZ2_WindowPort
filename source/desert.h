// Ancient Egypt obstacles, catapult flight and wind-borne spawns. Included in Game.
    struct Lob {
        int target;
        bool heavy;
        double x,y,destX,destY,age=0;
        double flight=0,arc=0,angle=0,spin=0,ground=0,endGround=0;
        double heightAt(double u) const {return std::lerp(y,destY,u)-arc*u*(1.-u);}
    };
    double heavyWait=0;
    struct Smash {int clip;double x,y,duration,age=0,angle=0;};
    std::array<double,45> graves{};
    std::array<double,45> graveFlash{};
    std::vector<Lob> cabbages;
    std::vector<Smash> smashes;
    std::vector<int> stormTiles;
    int stormsLeft=0;
    double nextStorm=0;
    bool trackingSand=false;
    static constexpr double stormTravel=7.,stormIntro=gameData::sandTopIntroFrames/60.,stormExit=gameData::sandTopOutroFrames/60.;
    struct SandFade {int row;double x,age;};
    std::vector<SandFade> sandFades;
    static bool inStorm(const Zombie& z){return z.wind>=0 && z.wind<stormTravel;}
    void leaveStorm(Zombie& z,double age=0.){
        if(z.wind<0)return;
        if(age<stormExit)sandFades.push_back({z.row,z.x,age});
        z.wind=-1;
        // 5e7d30 checks for a lost head on arrival. The storm state
        // defers the fall, even if the remaining HP already reached zero.
        if(z.headless)z.hp=0;
    }
    static constexpr double stormDistance=600.*cell/64.;
    static double sandX(double landing,double age){
        // ARM 5e2c60 and 5e7c08. Two successive cubic smoothsteps carry a
        // zombie from 600 source units beyond the destination to its center.
        auto smooth=[](double u){return u*u*(3-2*u);};
        return landing+stormDistance*(1.-smooth(smooth(std::clamp(age/stormTravel,0.,1.))));
    }
    double addCamel(int row,double x,int length=3){
        using namespace gameData;
        int formation=nextId+1;
        double phase=jitter(0,camelWalkFrames/30.);
        for(int i=0;i<length;++i){
            double hp=camelHp+(i?camelSignHp:camelFrontHp);
            zombies.push_back({row,0,x+i*camelGap,hp,std::fmod(phase+i*camelPhase+camelWalkFrames/30.,camelWalkFrames/30.),false,wave,0,true});
            auto& z=zombies.back();z.id=++nextId;z.formation=formation;z.camelPart=i==length-1?2:i?1:0;
            waveHealth+=hp;
        }
        return x+(length-1)*camelGap;
    }
    void losePanel(Zombie& z){
        using namespace gameData;
        smashes.push_back({signFalls,z.x,cy(z.row*9)+walkerFoot,signFallsFrames/30.});
        cues.push_back(Cue::panelBreak);
        z.surprise=camelSurprise;z.phase=0;z.eating=false;z.camelPart=-1;
    }
    double formationTravel(Zombie& z,double step){
        using namespace gameData;
        const Zombie* ahead=nullptr;
        for(auto& other:zombies){
            if(other.id>=z.id || other.formation!=z.formation || other.hp<=camelHp || other.camelPart<0)continue;
            if(!ahead || other.id>ahead->id)ahead=&other;
        }
        if(!ahead){z.camelPart=0;return step;}
        double gap=z.x-ahead->x;
        if(gap<camelGap-camelMinGap)return 0;
        if(gap>camelGap+camelMaxGap)step*=1.8;
        return std::clamp(gap-camelGap,0.,step);
    }
    void startStorm(const gameData::WaveExtras& extra){
        if(!extra.storm)return;
        // SandstormZombieSpawner builds a row pool and a separate column
        // pool per row, drawing without replacement until each is empty.
        std::vector<int> rows={0,1,2,3,4};
        std::array<std::vector<int>,5> columns;
        for(auto& pool:columns)for(int c=0;c<9;++c)if(c>=extra.low && c<=extra.high)pool.push_back(c);
        auto draw=[&](std::vector<int>& pool,int first,int last){
            if(pool.empty())return std::uniform_int_distribution<int>(first,last)(random);
            auto i=std::uniform_int_distribution<int>(0,int(pool.size())-1)(random);
            int value=pool[i];pool.erase(pool.begin()+i);return value;
        };
        stormTiles.clear();
        for(int n=0;n<extra.storm;++n){
            int row=draw(rows,0,4);
            stormTiles.push_back(row*9+draw(columns[row],extra.low,std::clamp(extra.high-1,extra.low,8)));
        }
        stormsLeft=extra.storm;nextStorm=0;
        cues.push_back(Cue::sandWarning);
    }
    void updateStorm(double dt){
        for(auto& s:sandFades)s.age+=dt;
        std::erase_if(sandFades,[](const SandFade& s){return s.age+1.e-8>=stormExit;});
        // The first batch is due on activation, subsequent batches wait the
        // level's TimeBetweenGroups. Count across groups for the shared wind.
        if(stormsLeft && (nextStorm-=dt)<-1e-8){
            const auto& rule=waveExtras(wave);
            int count=std::min(stormsLeft,rule.group);
            for(int i=0;i<count;++i){
                int tile=stormTiles[rule.storm-stormsLeft+i],r=tile/9;
                zombies.push_back({r,0,sandX(cx(tile),0),gameData::zombieHealth,0,false,wave,0,true});
                auto& z=zombies.back();
                beginWalk(z);
                z.id=++nextId;z.wind=0;z.land=cx(tile);
            }
            stormsLeft-=count;nextStorm+=rule.interval;
            cues.push_back(Cue::sandRumble);
        }
        // State 11 (5e2c60) travels at ground elevation. The two
        // subterranean rise states excluded by 5e2e34 are 9 and 10.
        trackingSand=false;
        for(auto& z:zombies)if(z.wind>=0){
            if(z.frozen<=0 && z.butter<=0)z.wind+=dt;
            z.x=sandX(z.land,z.wind);
            if(z.wind>=stormTravel-1.e-8){
                z.x=z.land;leaveStorm(z,std::max(0.,z.wind-stormTravel));
            }else trackingSand=true;
        }
    }
    static int graveState(double hp){
        return std::clamp(int(5*(gameData::graveHealth-hp)/gameData::graveHealth),0,4);
    }
    void damageGrave(int t,double damage){
        using namespace gameData;
        int was=graveState(graves[t]);
        graves[t]=std::max(0.,graves[t]-damage);
        graveFlash[t]=.075;
        if(graves[t]==0){
            smashes.push_back({tombBreak,cx(t),cy(t)+33,tombBreakFrames/30.});
            cues.push_back(Cue::crumble);
        }else if(graveState(graves[t])!=was){
            int id=was<1?tombChips:was<2?tombCracks:tombChunks;
            smashes.push_back({id,cx(t),cy(t)+33,(was<1?tombChipsFrames:was<2?tombCracksFrames:tombChunksFrames)/30.});
        }
    }
    bool graveAhead(int t) const {
        for(int u=t+1;u<(t/9+1)*9;++u)if(graves[u]>0)return true;
        return false;
    }
    bool intercept(int row,Box sweep,double front,double distance,bool giant,double offset=0){
        for(int t=row*9;t<row*9+9;++t)if(graves[t]>0){
            Box stone{cx(t)-cell/2+gameData::graveOffset,cy(t)-66,cell+gameData::graveWidth,98};
            if(!overlaps(sweep,stone) || stone.x>front+distance)continue;
            damageGrave(t,giant?gameData::giantDamage:gameData::peaDamage);
            impacts.push_back({row,stone.x});impacts.back().impactOffset=offset;
            if(giant){impacts.back().giant=true;cues.push_back(Cue::cannonHit);}
            else if(splatWait<=0){cues.push_back(Cue::splat);splatWait=gameData::splatInterval;}
            return true;
        }
        return false;
    }
    const Zombie* nearestWalker(int t) const {
        const Zombie* best=nullptr;
        for(const auto& z:zombies){
            if(z.hp<=0 || z.headless || z.row!=t/9 || z.x<cx(t)-8 || z.x>1065)continue;
            if(!best || z.x<best->x)best=&z;
        }
        return best;
    }
    // 48aa44 solves for constant vertical acceleration using the higher
    // endpoint. Convert to a quadratic in normalized time for drawing.
    static double lobArc(double height,double startZ,double elevation,double duration){
        double acceleration=(height-std::max(startZ,elevation))/(duration*.5-duration*duration*.125);
        return .5*acceleration*duration*duration*rowUnit;
    }
    void launchCabbage(int tile,bool heavy,int target,double dest,int row,double elevation){
        using namespace gameData;
        double startZ=heavy?-heavyY:-lobY;
        double ground=cy(tile)+26,endGround=cy(row*9)+26;
        // Cabbagepult 3d50b0 varies time and lob height independently.
        double height=lobHeight*(heavy?1+jitter(0,1):1.);
        double duration=lobTime*(1+jitter(0,heavy?.15:.10));
        double arc=lobArc(height,startZ,elevation,duration);
        cabbages.push_back({target,heavy,cx(tile)+(heavy?heavyX:lobX)*boardUnit,ground-startZ*rowUnit,
                           dest,endGround-elevation*rowUnit,0,duration,arc,
                           heavy?0.:jitter(lobAngleMin,lobAngleMax),heavy?0.:jitter(lobSpinMin,lobSpinMax),
                           ground,endGround});
    }
    std::pair<double,double> aimedLob(int tile,const Zombie& z,double flight){
        // 5e2ec8 predicts the walking target's upper third one nominal
        // flight ahead. A Plant Food projectile locks to the zombie instead.
        Box b=triggerBody(tile,z);
        bool moving=!z.eating && !z.frozen && !z.butter && z.spell<0 && !z.castingLeft && !z.emerging;
        double advance=moving?flight*64*walkSpeed(z):0;
        double aim=int(b.x-advance)+int(b.w)/2;
        double dest=cx(tile)+(aim<0?32:aim)*boardUnit;
        return {dest,-b.y-b.h/3};
    }
    void throwCabbage(int tile,const Zombie& z,bool heavy){
        auto [dest,elevation]=heavy?std::pair{z.x,50.}:aimedLob(tile,z,gameData::lobTime);
        launchCabbage(tile,heavy,z.id,dest,z.row,elevation);
    }
    void cabbageBarrage(int tile){
        // 3d535c walks Zombie and GridItem collections separately. The
        // latter accepts live obstacles in the same or a later column.
        constexpr double rightEdge=left+(800-200)*boardUnit;
        for(const auto& z:zombies)if(z.hp>0 && z.x<=rightEdge)throwCabbage(tile,z,true);
        for(int t=0;t<45;++t)if(t%9>=tile%9 && graves[t]>0)
            launchCabbage(tile,true,-1-t,cx(t),t/9,25);
    }
    void updateCabbage(int t,double previous){
        auto& p=plants[t];
        constexpr double duration=gameData::cabbageAttackFrames/30.;
        constexpr double release=duration-gameData::lobFrame/30.;
        if(previous>release+1.e-8 && p.motion<=release+1.e-8){
            if(auto* z=nearestWalker(t)){
                throwCabbage(t,*z,false);
                cues.push_back(Cue::lob);
            }else for(int tile=t+1;tile<(t/9+1)*9;++tile)if(graves[tile]>0){
                launchCabbage(t,false,-1-tile,cx(tile),tile/9,25);
                cues.push_back(Cue::lob);break;
            }
        }
        if(p.timer<=0 && (nearestWalker(t) || graveAhead(t))){
            p.motion=duration;p.timer=jitter(gameData::lobMin,gameData::lobMax);
        }
    }
    void updateDesert(double dt){
        using namespace gameData;
        updateStorm(dt);
        landBones(dt);
        for(double& f:graveFlash)f=std::max(0.,f-dt);
        for(auto& e:smashes)e.age+=dt;
        std::erase_if(smashes,[](const Smash& e){return e.age>=e.duration;});
        heavyWait=std::max(0.,heavyWait-dt);
        for(auto& a:cabbages){
            a.age+=dt;
            auto it=std::find_if(zombies.begin(),zombies.end(),[&](const Zombie& z){return z.id==a.target && z.hp>0;});
            if(a.heavy && it!=zombies.end())a.destX=it->x;
            if(a.age<a.flight)continue;
            if(it!=zombies.end()){
                if(it->camelPart>=0)cues.push_back(Cue::panelHit);
                strike(*it,a.heavy?heavyDamage:cabbageDamage);
                it->flash=.12;
            }else if(a.target<0 && graves[-a.target-1]>0)damageGrave(-a.target-1,a.heavy?heavyDamage:cabbageDamage);
            smashes.push_back({a.heavy?heavySplat:cabbageSplat,a.destX,a.destY+(a.heavy?53:34),
                               (a.heavy?heavySplatFrames:cabbageSplatFrames)/30.});
            if(!a.heavy)cues.push_back(Cue::lobImpact);
            else if(heavyWait<=1.e-8){cues.push_back(Cue::volleyImpact);heavyWait=heavySoundGap;}
        }
        std::erase_if(cabbages,[](const Lob& a){return a.age>=a.flight;});
    }
