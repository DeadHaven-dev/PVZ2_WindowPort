// Included in Game. Stable zombie IDs are positive and grave tiles are negative.
    struct Disc {
        int tile,dx,dy;
        double x,y,velocity,reach;
        bool powered=false,back=false;
        double distance=0,age=0,pause=0;
        std::vector<int> hit;
    };
    struct DiscSpark {double x,y; int clip;double age=0;};
    std::vector<Disc> discs;
    std::vector<DiscSpark> discSparks;
    double discQuiet=0;
    void launchDisc(int t,int dx,int dy,bool powered){
        using namespace gameData;
        double x=cx(t)+(powered?dx*10.:boomerX),y=cy(t)+boomerY;
        double reach=dx>0?1080-x:dx<0?x-194:dy>0?top+5*lane-y:y-top+50;
        // 0x3d1154 uses no target cap for the four-way attack and
        // 0x3d115c..0x3d117c varies its speed by 0.7 + random(0.6).
        double velocity=(dx?boardUnit:rowUnit)*jitter(boomerLo,boomerHi)*(powered?jitter(.7,1.3):1.);
        discs.push_back({t,dx,dy,x,y,velocity,reach,powered});
    }
    void bloomAttack(int t,double previous){
        using namespace gameData;
        auto& p=plants[t];
        constexpr double release=(boomerAttackFrames-boomerRelease)/30.;
        if(p.swing==1 && previous>release+1e-8 && p.motion<=release+1e-8){
            launchDisc(t,1,0,false);
        }
        if(p.timer<=0 && p.motion<=0 && (nearestWalker(t) || graveAhead(t))){
            cues.push_back(Cue::discAttack);
            p.swing=1;p.motion=boomerAttackFrames/30.;p.timer=jitter(boomerMin,boomerMax);
        }
    }
    static constexpr double burstAt=(gameData::boomerOnFrames+gameData::boomerRapid)/30.;
    static constexpr double burstEnd=burstAt+gameData::boomerBurst*.07;
    static constexpr double bloomFinish=burstEnd+gameData::boomerOffFrames/30.;
    double poweredBloom(int t){
        using namespace gameData;
        auto& p=plants[t];
        while(p.released<boomerBurst && p.boost+1e-7>=burstAt+p.released*.07){
            launchDisc(t,1,0,true);launchDisc(t,0,-1,true);
            launchDisc(t,-1,0,true);launchDisc(t,0,1,true);
            ++p.released;
        }
        if(p.released==boomerBurst && p.boost>=burstEnd){cues.push_back(Cue::discEnd);++p.released;}
        return bloomFinish;
    }
    void updateDiscs(double dt){
        using namespace gameData;
        discQuiet=std::max(0.,discQuiet-dt);
        for(auto& e:discSparks)e.age+=dt;
        std::erase_if(discSparks,[](auto& e){return e.age>=boomerHit1Frames/24.;});
        std::erase_if(discs,[&](Disc& d){
            d.age+=dt;
            if(d.pause>0){d.pause-=dt;return false;}
            double remaining=d.reach-d.distance;
            double reachRadius=boomerRadius*(d.dx?boardUnit:rowUnit);
            double speed=d.velocity*std::clamp(remaining/reachRadius,boomerSlow,1.);
            double step=d.back?-std::min(d.distance,d.velocity*dt):std::min(remaining,speed*dt);
            Box sweep=translated(boomerBox,d.x,d.y);
            sweep.x+=std::min(0.,step*d.dx);sweep.y+=std::min(0.,step*d.dy);
            sweep.w+=std::abs(step*d.dx);sweep.h+=std::abs(step*d.dy);
            d.x+=step*d.dx;d.y+=step*d.dy;d.distance+=step;
            auto hit=[&](int id,Box b){
                if(!overlaps(sweep,b) || (!d.powered && d.hit.size()>=boomerLimit) ||
                    std::find(d.hit.begin(),d.hit.end(),id)!=d.hit.end())return false;
                d.hit.push_back(id);
                if(!d.back && !d.powered && d.hit.size()==boomerLimit)
                    d.reach=std::min(d.reach,d.distance+reachRadius);
                discSparks.push_back({d.x,d.y,boomerHit1+int((d.hit.size()+d.tile+d.back)%4)});
                if(discQuiet<=0){cues.push_back(Cue::discHit);discQuiet=.055;}
                return true;
            };
            for(auto& z:zombies){
                if(z.hp<=0 || (d.dx && z.row!=d.tile/9))continue;
                if(hit(z.id,peaTarget(z))){
                    if(z.camelPart>=0)cues.push_back(Cue::panelHit);
                    strike(z,boomerDamage);
                }
            }
            for(int t=0;t<45;++t){
                if(graves[t]<=0 || (d.dx && t/9!=d.tile/9))continue;
                if(hit(-t-1,{cx(t)-cell/2+graveOffset,cy(t)-66,cell+graveWidth,98}))
                    damageGrave(t,boomerDamage);
            }
            if(!d.back && d.distance>=d.reach-1e-7){
                d.hit.clear();d.back=true;d.pause=boomerWait;
            }
            if(!d.back || d.distance>1e-7)return false;
            auto& p=plants[d.tile];
            if(!d.powered && p.kind==Kind::bloomerang && p.motion<=0 && p.boost<0){
                p.swing=2;p.motion=boomerCatchFrames/30.;
            }
            return true;
        });
    }
