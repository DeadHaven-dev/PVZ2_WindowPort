// Included inside Game. Queue reinforcements until the combat walk is
// complete so hits, lobs and deaths cannot invalidate live zombie references.
    std::vector<Zombie> boarding;
    struct Coconut {double x,speed,age;int row;bool big;};
    std::vector<Coconut> coconuts;
    struct CannonAward {double x,age;int row,points,tier,cheer;};
    std::vector<CannonAward> cannonAwards;
    int galleryScore=0,shotsFired=0;
    void scoreBlast(double x,int row,int kills){
        using namespace gameData;
        if(!kills)return;
        int tier=-1,cheer=-1,multiplier=1;
        for(int i=0;i<int(std::size(combos));++i)if(kills>=combos[i].count)tier=i;
        if(tier>=0){
            auto a=combos[tier];
            multiplier=a.multiplier;
            // Cosmetic variation must not alter the next shot or the waves.
            cheer=a.first+(shotsFired+wave+row)%a.choices;
            constexpr Cue voices[]={Cue::cheerShort,Cue::cheerShout,Cue::cheerShout2,Cue::cheerCrazy};
            cues.push_back(voices[a.voice]);
        }
        int points=kills*flockBaseZombieKillScore*multiplier;
        galleryScore+=points;
        cannonAwards.push_back({x,0,row,points,tier,cheer});
    }
    bool openWater(int row,double x) const {return pirateDay() && !plank(row) && x>cx(gameData::landingColumn)+.5*cell;}
    void seaEffect(int row,double x,int id,double duration,double dy=0){
        Effect e{row,x,0,true};
        e.special=id;e.lifetime=duration;e.yOffset=dy;impacts.push_back(e);
    }
    void setupCrew(Zombie& z,int type,int& raidNumber,int ordinal){
        using namespace gameData;
        switch(type){
        case 11:
            if(shootingGallery()){
                z.path=z.row;z.pathDistance=-ordinal*flockBufferDistance;z.x=left+(course().lanes[z.path].path[0].x-200-z.pathDistance)*boardUnit;
            }break;
        case 12:z.crew=Zombie::roller;z.barrel=barrelHitpoints;break;
        case 13:z.crew=Zombie::turret;z.hp=boatHitpoints;z.cool=-boatTimeToWalkInToPosition;z.startX=z.x;
            z.ammo=int(boatAmmo);cues.push_back(Cue::boatRoll);break;
        case 14:z.crew=Zombie::captain;z.hp=skipperHitpoints;z.cool=skipperParrotCooldown;break;
        case 15:
            for(auto a:raids)if(a.island==pirateIndex()+1 && a.wave==wave+1){
                z.raidWait=raidNumber/a.group*a.gap;
                // Each simultaneous group uses different ropes.
                if(raidNumber%a.group==0)raidLane=z.row;
                z.row=(raidLane+raidNumber%a.group)%5;++raidNumber;break;
            }
        }
    }
    int raidLane=0;
    static void arc(Zombie& z,double dest,double height,double duration){
        z.startX=z.x;z.endX=dest;z.peak=height;z.hang=z.travelTime=duration;
        z.phase=0;z.eating=false;
    }
    void sendImp(const Zombie& from,int row,double dest,double height,double duration){
        Zombie z{row,0,from.x,gameData::impHitpoints,0,false,from.wave};
        z.egypt=z.pirate=true;z.crew=Zombie::imp;z.id=++nextId;
        beginWalk(z);arc(z,dest,height,duration);
        boarding.push_back(z);cues.push_back(Cue::impVoices);
    }
    void breakBarrel(Zombie& z){
        z.barrel=0;z.phase=0;
        double at=z.x-.86*cell;
        seaEffect(z.row,at,gameData::kegDie,gameData::kegDieDuration);
        cues.push_back(Cue::barrelBreak);
        for(int r:{z.row-1,z.row+1})if(r>=0 && r<5)sendImp(z,r,at,65,.45);
    }
    void crewDeath(const Zombie& z){
        using namespace gameData;
        if(z.powerKill)return;
        switch(z.crew){
        case Zombie::roller:seaEffect(z.row,z.x,rollerDie2,rollerDie2Duration);break;
        case Zombie::turret:seaEffect(z.row,z.x,boatDie,boatDieDuration);cues.push_back(Cue::boatBreak);break;
        case Zombie::imp:seaEffect(z.row,z.x,impDie,impDieDuration,-z.airY);break;
        case Zombie::captain:seaEffect(z.row,z.x,z.away?skipperDieSolo:skipperDie,skipperDieDuration);break;
        case Zombie::parrot:seaEffect(z.row,z.x,birdDie,birdDieDuration,-z.airY);break;
        default:break;
        }
    }
    // The five paths use board coordinates, not tile indices. Sample arc
    // length just once so tightly curved sections keep their authored speed.
    struct FlightSample {double x,y,d;};
    const std::vector<FlightSample>& curve(int laneIndex) const {
        static const auto paths=[](){
            std::array<std::vector<FlightSample>,5*std::size(gameData::courses)> result;
            for(int i=0;i<int(result.size());++i){
                auto lane=gameData::courses[i/5].lanes[i%5];auto& line=result[i];
                auto p=lane.path;
                line.push_back({p[0].x,p[0].y,0});
                for(int j=0;j+1<lane.count;++j)for(int f=1;f<=32;++f){
                    double u=f/32.;
                    auto spline=[=](double a,double b,double c,double d){
                        return b+.5*u*((c-a)+u*((2*a-5*b+4*c-d)+u*(3*(b-c)+d-a)));
                    };
                    auto a=p[std::max(0,j-1)],b=p[j],c=p[j+1],d=p[std::min(lane.count-1,j+2)];
                    double x=spline(a.x,b.x,c.x,d.x),y=spline(a.y,b.y,c.y,d.y);
                    auto prev=line.back();line.push_back({x,y,prev.d+std::hypot(x-prev.x,y-prev.y)});
                }
            }
            return result;
        }();
        return paths[5*courseIndex()+laneIndex];
    }
    void followCurve(Zombie& z,double dt){
        using namespace gameData;
        const auto& path=curve(z.path);
        bool lesson=!shotsFired && cannonLesson() && !wave;
        z.pathDistance+=dt*(lesson?course().slow:course().speed);
        if(lesson)z.pathDistance=std::min(z.pathDistance,185.-(z.id-1)*flockBufferDistance);
        auto it=std::lower_bound(path.begin(),path.end(),z.pathDistance,[](const auto& p,double d){return p.d<d;});
        if(it==path.end()){z.hp=0;z.powerKill=true;return;}
        auto b=*it;double x=b.x,y=b.y;
        if(it==path.begin())x-=z.pathDistance;
        else{
            auto a=*(it-1);double u=(z.pathDistance-a.d)/(b.d-a.d);
            x=a.x+(b.x-a.x)*u;y=a.y+(b.y-a.y)*u;
        }
        z.x=left+(x-200)*boardUnit;
        z.row=std::clamp(int((y-184)/76),0,4);
        z.airY=cy(9*z.row)-(cy(0)+(y-222)*rowUnit);
        z.phase+=dt;
    }
    void turretStep(Zombie& z,double dt){
        using namespace gameData;
        z.phase+=dt;
        if(z.cool<0){
            z.cool+=dt;z.x=cx(8)+(z.startX-cx(8))*std::max(0.,-z.cool/boatTimeToWalkInToPosition);
            if(z.cool>=0){z.cool=boatInitialShotCooldown;z.phase=0;}
            return;
        }
        if(z.ammo<0){
            if(z.phase>=.8 && z.ammo==-1){
                for(int i=0;i<boatExplosionImpSpawnCount;++i){
                    int col=std::uniform_int_distribution<int>(int(boatExplosionImpTargetColumnMin),int(boatExplosionImpTargetColumnMax))(random);
                    double flight=boatExplosionImpLaunchTime+jitter(-boatExplosionImpLaunchTimeVariance,boatExplosionImpLaunchTimeVariance);
                    sendImp(z,i%5,cx(col),boatExplosionImpLaunchHeight*rowUnit,flight);
                }
                --z.ammo;
            }
            if(z.phase>=boatFinalDieDuration){z.hp=0;z.powerKill=true;}
            return;
        }
        z.actionTime=std::max(0.,z.actionTime-dt);
        if((z.cool-=dt)>0)return;
        z.phase=0;z.cool=boatShotCooldown;
        if(!z.ammo){
            z.ammo=-1;z.actionTime=boatFinalDieDuration;cues.push_back(Cue::boatEnd);return;
        }
        --z.ammo;z.actionTime=boatFireDuration;cues.push_back(Cue::boatShoot);
        int col=!plank(z.row) && jitter(0,1)<boatChanceImpFallsInWater?6:landingColumn;
        sendImp(z,z.row,cx(col),boatImpShotHeight*rowUnit,boatImpShotTime);
    }
    void captainStep(Zombie& z){
        using namespace gameData;
        std::array<int,45> tiles{};int n=0;
        for(int t=0;t<45;++t)if(plants[t].kind!=Kind::none && plants[t].boost<0 &&
            std::none_of(zombies.begin(),zombies.end(),[t](auto& other){return other.perch==t;}))tiles[n++]=t;
        if(!n){z.cool=skipperParrotRetryCooldown;return;}
        int t=tiles[std::uniform_int_distribution<int>(0,n-1)(random)];
        Zombie bird{t/9,0,z.x,birdHitpoints,0,false,z.wave};
        bird.crew=Zombie::parrot;bird.owner=z.id;bird.id=++nextId;bird.perch=t;bird.egypt=bird.pirate=true;
        bird.airY=cy(t)-cy(z.row*9)+95;bird.startX=z.x;bird.peak=bird.airY;
        bird.travelTime=std::max(.25,std::abs(z.x-cx(t))/(birdSpeed*cell));
        bird.cool=birdPlantLiftingWaitTime;boarding.push_back(bird);
        z.away=true;z.actionTime=skipperParrotReleaseDuration;z.phase=0;cues.push_back(Cue::parrotVoice);
    }
    bool carried(int t) const {
        return pirateDay() && pirateIndex()>=5 && std::any_of(zombies.begin(),zombies.end(),[t](const auto& z){
            return z.perch==t && z.actionTime>0 && z.hp>0;
        });
    }
    // A parrot claims the plant it selected, never the next occupant of
    // the tile. A leaf can rescue a plant even as the lift starts.
    void releasePerch(Zombie& bird){
        bird.perch=-1;bird.cool=gameData::birdReturningToCaptainWaitTime;
        bird.airY=900;bird.actionTime=0;
    }
    void rescuePlant(int t){
        if(pirateDay())for(auto& z:zombies)if(z.perch==t)releasePerch(z);
    }
    void parrotStep(Zombie& z,double dt){
        using namespace gameData;
        z.phase+=dt;
        if((z.wingClock-=dt)<=0){z.wingClock=.2;cues.push_back(Cue::parrotWings);}
        if(z.perch>=0 && (plants[z.perch].kind==Kind::none || plants[z.perch].boost>=0)){
            releasePerch(z);return;
        }
        if(z.perch>=0 && z.phase<z.travelTime){
            double u=z.phase/z.travelTime;
            z.x=z.startX+(cx(z.perch)-z.startX)*u;
            z.airY=z.peak*(1-u)+67*u+58*std::sin(3.14159265*u);return;
        }
        if(z.perch>=0){
            auto& p=plants[z.perch];
            z.x=cx(z.perch);z.airY=67;
            if(p.kind!=Kind::none && p.boost<0){
                if((z.cool-=dt)>0)return;
                z.actionTime+=dt;z.airY+=z.actionTime*birdLiftSpeed*rowUnit;
                if(z.airY<cy(z.perch)+130)return;
                p={};
            }
            releasePerch(z);return;
        }
        if((z.cool-=dt)>0)return;
        for(auto& a:zombies)if(a.id==z.owner && a.hp>0){
            a.away=false;a.cool=skipperParrotCooldown;a.phase=0;a.actionTime=skipperParrotLandDuration;
        }
        z.hp=0;z.powerKill=true;
    }
    bool crewStep(Zombie& z,double dt){
        using namespace gameData;
        if(z.path>=0){followCurve(z,dt);return true;}
        if(z.hang>0){
            z.hang=std::max(0.,z.hang-dt);
            double u=1-z.hang/z.travelTime;
            z.x=z.startX+(z.endX-z.startX)*u;z.airY=4*u*(1-u)*z.peak;
            if(!z.hang){
                if(openWater(z.row,z.x)){
                    z.hp=0;z.powerKill=true;seaEffect(z.row,z.x,swashSplash,swashSplashDuration,14);
                }else if(z.crew==Zombie::imp){z.phase=0;z.actionTime=impLandDuration;}
            }
            return true;
        }
        if(z.crew==Zombie::turret){turretStep(z,dt);return true;}
        if(z.crew==Zombie::parrot){parrotStep(z,dt);return true;}
        if(z.actionTime>0){z.actionTime=std::max(0.,z.actionTime-dt);z.phase+=dt;if(!z.actionTime)z.phase=0;return true;}
        if(z.crew==Zombie::captain && !z.away && z.x<=left+9*cell && (z.cool-=dt)<=0){
            captainStep(z);if(z.away)return true;
        }
        if(z.barrel>0){
            double front=z.x-1.23*cell;
            for(int col=8;col>=0;--col){
                int t=9*z.row+col;auto& p=plants[t];
                if(p.kind==Kind::none || std::abs(front-cx(t))>cell*.37)continue;
                if(p.kind==Kind::spike){
                    if(p.boost<0)p={};
                    breakBarrel(z);return true;
                }
                bitePlant(p,barrelEatDPS*dt);
                if(p.hp<=0){p={};cues.push_back(Cue::finishBite);}
                else return true;
                break;
            }
            z.phase+=dt*walkRate(z);z.x-=walkSpeed(z)*cell*dt;return true;
        }
        return false;
    }
    bool fireCoconut(int t){
        if(t<0 || t>=45 || plants[t].kind!=Kind::coco)return false;
        auto& p=plants[t];
        if(p.timer<=0 && p.motion<=0 && p.boost<0 && !carried(t)){
            p.motion=gameData::cocoAttackDuration;p.released=0;
            p.timer=gameData::cocoWait;
            if(shootingGallery() && ++shotsFired==1 && cannonLesson())message(gameData::cannonText[1],3);
        }
        return true;
    }
    void coconutStep(int t,bool power){
        using namespace gameData;
        auto& p=plants[t];
        if(p.released || !(power?p.boost>=cocoBig:p.motion>0 && cocoAttackDuration-p.motion>=cocoShot))return;
        p.released=1;
        coconuts.push_back({cx(t)+15*boardUnit,(power?bigNutMin:jitter(nutMin,nutMax))*boardUnit,0,t/9,power});
        cues.push_back(power?Cue::cocoPower:Cue::cocoFire);
    }
    void advanceCoconuts(double dt){
        using namespace gameData;
        for(auto& ball:coconuts){
            ball.age+=dt;
            double prev=ball.x;
            ball.x+=ball.speed*dt;
            Zombie* first=nullptr;
            for(auto& z:zombies){
                if(z.hp<=0 || z.swingAge>=0 || z.crew==Zombie::parrot && z.perch<0)continue;
                double dy=cy(z.row*9)-z.airY-cy(ball.row*9);
                if(std::abs(dy)>lane*.58 || z.x<prev-34 || z.x>ball.x+32)continue;
                if(ball.big){z.x=ball.x+20;z.eating=false;}
                else if(!first || z.x<first->x)first=&z;
            }
            if(first || (ball.big && ball.x>=left+(cocoExplodeAtXPosition-200)*boardUnit)){
                double at=first?first->x:ball.x;int kills=0;
                for(auto& z:zombies)if(z.hp>0 && z.swingAge<0 && std::abs(z.x-at)<=cell*1.5 &&
                    std::abs(cy(z.row*9)-z.airY-cy(ball.row*9))<=lane*1.5){
                    strike(z,ball.big?bigNutSplash:&z==first?nutDirect:nutSplash);
                    if(z.hp<=0)++kills;
                }
                if(shootingGallery())scoreBlast(at,ball.row,kills);
                int col=std::clamp(int((at-left)/cell),0,8);
                for(int i=0;i<45;++i)if(graves[i] && std::abs(i%9-col)<=1 && std::abs(i/9-ball.row)<=1)
                    damageGrave(i,ball.big?bigNutSplash:nutSplash);
                seaEffect(ball.row,at,nutBlast,nutBlastDuration,68);
                cues.push_back(Cue::cocoBoom);ball.x=3000;
            }
        }
        std::erase_if(coconuts,[](auto& b){return b.x>left+10*cell;});
    }
    void springStep(int t,bool power){
        using namespace gameData;
        auto& p=plants[t];
        if(power?(p.released || p.boost<beanJump):p.timer>0)return;
        bool sprung=false;
        for(auto& z:zombies)if(z.hp>0 && !z.gull && z.crew!=Zombie::parrot && z.crew!=Zombie::turret &&
                                !z.hang && z.lift<=0 && z.swingAge<0 && !inStorm(z) && z.x<left+9*cell){
            if(!power){
                if(z.row!=t/9)continue;
                auto b=triggerBody(t,z);
                if(b.x>15 || b.x+b.w<-30)continue;
            }
            arc(z,z.x+(power?2.5*cell:beanKnockbackOffset*boardUnit),beanKnockbackHeight*rowUnit,beanKnockbackTime);
            sprung=true;
            if(!power)break;
        }
        if(power)p.released=1;
        else if(sprung){p.motion=beanAttack2Duration;p.timer=beanAttackRecoveryTime;cues.push_back(Cue::beanKick);}
    }
