// Twin Sunflower and the two catapults in Locked and Loaded.
// Use zombie IDs so a dead target never redirects an airborne shot to
// the next zombie in the vector. A melon can still splash at its last aim.
    void doubleSunStep(int t,double previous){
        using namespace gameData;
        auto& p=plants[t];
        constexpr double release=doubleSunBloomDuration-doubleSunMarker/30.;
        if(previous>release+1e-8 && p.motion<=release+1e-8){
            twinDrop(t,0);twinDrop(t,1);
        }
        if(p.timer<=0){
            p.timer=jitter(doubleSunMin,doubleSunMax);
            p.motion=doubleSunBloomDuration;
        }
    }
    double doubleSunBonus(int t){
        using namespace gameData;
        auto& p=plants[t];
        int frame=animationFrame(p.boost,30);
        // The two half-second cycles contain six use_special events.
        constexpr int markers=int(std::size(doubleSunMarkers));
        while(p.released<doubleSunCount){
            // 0x415bec attempts each head in order, debiting one sun
            // before each launch. The last half pair uses only head one.
            int event=p.released/2;
            double mark=doubleSunStartDuration+event/markers*doubleSunFoodDuration+doubleSunMarkers[event%markers]/30.;
            if(frame<animationFrame(mark,30))break;
            twinDrop(t,p.released%2);
            ++p.released;
        }
        return doubleSunStartDuration+doubleSunSeconds+doubleSunEndDuration;
    }
    enum class Payload {kernel,butter,melon,heavy,storm};
    struct Missile {
        Payload kind;
        int target,row;
        double x,y,endX,endY,age,flight,arc,angle,spin,scale,ground;
        bool melon() const {return kind==Payload::melon || kind==Payload::heavy;}
    };
    std::vector<Missile> missiles;
    void throwProduce(int t,Payload kind,const Zombie* z,int grave=-1){
        using namespace gameData;
        const bool big=kind==Payload::heavy,melon=kind==Payload::melon,storm=kind==Payload::storm;
        const double startZ=big?60.:storm?40.:95.,ground=cy(t)+26;
        double flight=big?megaFlight*jitter(1,1.1):melon?melonFlight:storm?kernelFlight*jitter(.925,1.075):kernelFlight;
        double height=big?megaHeight*jitter(1,1.1):melon?melonHeight:storm?kernelHeight*jitter(1,2):kernelHeight;
        int row=z?z->row:grave/9;
        double x=0,elevation=0;
        if(z){
            if(big){x=z->x;elevation=50;}
            else{
                auto aim=aimedLob(t,*z,melon?melonFlight:kernelFlight);
                x=aim.first;elevation=storm?40.:aim.second;
            }
        }else if(grave>=0){
            x=cx(grave);elevation=big?50.:storm?40.:25.;
        }else{
            // 3f4e70 allows one column beyond the last plantable tile.
            x=left+(std::uniform_int_distribution<int>(t%9,9)(random)+.5)*cell;
            row=std::uniform_int_distribution<int>(0,4)(random);
        }
        missiles.push_back({kind,z?z->id:-1-grave,row,cx(t)+(big?-10:storm?0:15)*boardUnit,ground-startZ*rowUnit,
                            x,cy(row*9)+26-elevation*rowUnit,0,flight,lobArc(height,startZ,elevation,flight),
                            jitter(0,6.28318),jitter(big?1:10,20),big?jitter(1,1.2):1.,ground});
    }
    void catapultStep(int t,double previous){
        using namespace gameData;
        auto& p=plants[t];
        bool melon=p.kind==Kind::melon;
        double length=melon?melonAttackDuration:p.swing?butterAttackDuration:kernelAttackDuration;
        double release=length-(melon?melonRelease:kernelRelease)/30.;
        if(previous>release+1e-8 && p.motion<=release+1e-8){
            Payload k=melon?Payload::melon:p.swing?Payload::butter:Payload::kernel;
            auto* victim=nearestWalker(t);
            int grave=-1;
            if(!victim)for(int j=t+1;j<t/9*9+9;++j)if(graves[j]>0){grave=j;break;}
            if(victim || grave>=0){
                throwProduce(t,k,victim,grave);
                cues.push_back(melon?Cue::melonStart:Cue::kernelStart);
            }
        }
        if(p.timer<=0 && (nearestWalker(t) || graveAhead(t))){
            p.swing=!melon && jitter(0,1)<butterChance;
            p.motion=melon?melonAttackDuration:p.swing?butterAttackDuration:kernelAttackDuration;
            p.timer=jitter(melonMin,melonMax);
        }
    }
    double melonBarrage(int t,int frame){
        using namespace gameData;
        auto& p=plants[t];
        constexpr int count=int(std::size(melonMarkers));
        while(p.released<count && frame>=melonMarkers[p.released]){
            auto& targets=melonTargets[t];
            // 3f481c recounts live entities on every use_special marker,
            // dividing the remaining targets over the remaining releases.
            if(!p.released)targets.clear();
            const auto before=targets.size();
            int live=0;
            for(const auto& z:zombies)if(z.hp>0)++live;
            for(auto hp:graves)if(hp>0)++live;
            int quota=(live-int(before))/(count-p.released);
            auto fresh=[&](int id){return std::find(targets.begin(),targets.end(),id)==targets.end();};
            constexpr double rightEdge=left+(800-200)*boardUnit;
            for(const auto& z:zombies){
                if(quota<=0)break;
                if(z.hp<=0 || z.headless || z.x>rightEdge || !fresh(z.id))continue;
                throwProduce(t,Payload::heavy,&z);
                targets.push_back(z.id);--quota;
            }
            for(int j=0;j<45 && quota>0;++j)if(graves[j]>0 && fresh(-1-j)){
                throwProduce(t,Payload::heavy,nullptr,j);
                targets.push_back(-1-j);--quota;
            }
            if(targets.size()==before)throwProduce(t,Payload::heavy,nullptr);
            if(++p.released==count)targets.clear();
        }
        return melonFoodDuration;
    }
    std::array<std::vector<int>,45> melonTargets{};
    double butterStorm(int t,int frame){
        using namespace gameData;
        auto& p=plants[t];
        if(!p.released && frame>=butterStart){
            p.released=1;
            // 3e7b38 collects and shuffles targets. 3e8440 launches one
            // ballistic butter projectile per entry from the plant itself.
            struct Target{const Zombie* z;int grave;};
            std::vector<Target> targets;
            constexpr double rightEdge=left+(900-200)*boardUnit;
            for(const auto& z:zombies)if(z.hp>0 && z.x<=rightEdge)targets.push_back({&z,-1});
            for(int j=0;j<45;++j)if(graves[j]>0)targets.push_back({nullptr,j});
            std::shuffle(targets.begin(),targets.end(),random);
            for(auto [z,grave]:targets)throwProduce(t,Payload::storm,z,grave);
        }
        return kernelFoodDuration;
    }
    void landProduce(const Missile& m,Zombie* direct){
        using namespace gameData;
        bool heavy=m.kind==Payload::heavy;
        bool butter=m.kind==Payload::butter || m.kind==Payload::storm;
        double damage=heavy?megaDamage:m.melon()?melonDamage:butter?butterDamage:kernelDamage;
        auto deal=[&](Zombie& z,double amount){
            if(z.camelPart>=0)cues.push_back(Cue::panelHit);
            strike(z,amount);z.flash=.11;
        };
        if(direct){
            bool flying=direct->gull || direct->crew==Zombie::parrot;
            deal(*direct,butter && flying?direct->hp:damage);
            if(butter && direct->hp>0)
                direct->butter=std::max(direct->butter,double(m.kind==Payload::storm?butterPowerStun:butterStun));
        }else if(m.target<0 && graves[-m.target-1]>0)damageGrave(-m.target-1,damage);
        if(m.melon()){
            const double splash=heavy?megaSplash:melonSplash;
            for(auto& z:zombies)if(&z!=direct && z.hp>0 && std::abs(z.row-m.row)<=1 && std::abs(z.x-m.endX)<=cell*1.5)deal(z,splash);
            for(int t=0;t<45;++t)if(graves[t]>0 && m.target!=-1-t && std::abs(t/9-m.row)<=1 && std::abs(cx(t)-m.endX)<=cell*1.5)damageGrave(t,splash);
            smashes.push_back({heavy?melonExplode:melonSplat,m.endX+(heavy?0:25),m.endY+(heavy?70:40),heavy?melonExplodeDuration:melonSplatDuration});
            cues.push_back(Cue::melonLand);
        }else{
            smashes.push_back({butter?butterSplat:kernelSplat,m.endX,m.endY+23,butter?butterSplatDuration:kernelSplatDuration});
            if(!butter)cues.push_back(Cue::kernelLand);
            else if(splatWait<=0){cues.push_back(Cue::splat);splatWait=splatInterval;}
        }
    }
    void advanceProduce(double dt){
        for(auto& m:missiles){
            m.age+=dt;
            Zombie* target=nullptr;
            if(m.target>0)for(auto& z:zombies)if(z.id==m.target && z.hp>0){
                target=&z;
                if(m.kind==Payload::heavy)m.endX=z.x;
                break;
            }
            if(m.age>=m.flight)landProduce(m,target);
        }
        std::erase_if(missiles,[](const Missile& m){return m.age>=m.flight;});
    }

