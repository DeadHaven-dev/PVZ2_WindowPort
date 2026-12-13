// PowerupTutorialIntro. The pictured order on the bar is pinch, flick, lightning.
// Day 5 has no seed bank, mower module or sun drops. Its power stock is unlimited.
    struct Flight {
        int clip;
        double phase,x,y,vx,vy,duration,age=0;
        double angle() const {return -1120.*age*(3.141592653589793/180.);}
    };
    std::vector<Flight> flights;
    int demonstration=-1,activePower=-1;
    double demoAge=0,powerLeft=0,zapAge=0,zapX=0,zapY=0;
    // Static arrays at d02120. 46dda0 expands these as 200 + 800*x,
    // with y = GridY(2) = 374. The same actors are used in both passes.
    static constexpr std::array<std::array<double,5>,3> demoOffsets{{
        {{.15,.35,.50,.55}},{{.15,.30,.35}},{{.05,.17,.29,.41,.53}}
    }};
    static constexpr int demoCounts[]={4,3,5};
    static constexpr double handX(double offset){return left+800*boardUnit*offset;}
    static constexpr double snapTime=gameData::glovePinchFrames/30.;
    static constexpr double sweepTime=gameData::gloveFlickFrames/30.;
    static constexpr double zapBegin=gameData::gloveZapFrames/30.;
    static constexpr double zapRelease=zapBegin+3.;
    static constexpr double travel=.75;
    // 46a704, 46a7a0 and 46a934 give each formation two seconds
    // before the glove, after the last gesture, and on a failed attempt.
    static constexpr double demoHold=2.,bannerSlide=.3;
    int missedPowers=0;
    double retryWait=0;
    bool handVisible() const {return showing && demoAge>=0 && demoAge<handDuration();}
    double demoBar() const {
        if(!showing)return 0.;
        double u=std::clamp(std::min(demoAge+demoHold,handDuration()+bannerSlide-demoAge)/bannerSlide,0.,1.);
        return u*u*(3.-2.*u);
    }
    double handDuration() const {
        return demonstration==0?3*snapTime+2*travel:
               demonstration==1?2*sweepTime+travel:zapRelease+gameData::gloveEndFrames/30.;
    }
    struct HandPose {int id;double time,x;};
    HandPose handPose() const {
        using namespace gameData;
        // 469f88 applies smoothstep twice between the two action offsets.
        auto move=[](double a,double b,double u){
            u=std::clamp(u,0.,1.);u=u*u*(3-2*u);u=u*u*(3-2*u);
            return handX(std::lerp(a,b,u));
        };
        double t=std::max(0.,demoAge);
        if(demonstration==2){
            if(t<zapBegin)return {gloveZap,t,handX(.05)};
            if(t<zapRelease)return {gloveHold,t-zapBegin,move(.05,.53,(t-zapBegin)/3.)};
            return {gloveEnd,t-zapRelease,handX(.53)};
        }
        bool flick=demonstration==1;
        double length=flick?sweepTime:snapTime;
        double offsets[]={.15,flick?.325:.35,.525};
        for(int i=0;i<3;++i){
            if(t<length || i==(flick?1:2))return {flick?gloveFlick:glovePinch,t,handX(offsets[i])};
            t-=length;
            if(t<travel)return {gloveIdle,t,move(offsets[i],offsets[i+1],t/travel)};
            t-=travel;
        }
        return {gloveIdle,0,handX(.15)};
    }
    bool zapLinked=false;
    bool zapping() const {return (activePower==2 && holding) ||
        (showing && demonstration==2 && demoAge+1.e-8>=gameData::gestureTapStart/30. && demoAge+1.e-8<zapRelease+gameData::gestureTapEnd/30.);}
    bool showing=false,holding=false;
    double pressX=0,pressY=0,powerX=0,powerY=0;
    bool powerSalesTalk=false;
    int bagLine=1,pendingPower=-1;
    bool powerDay() const {return stage==8;}
    bool powersEnabled() const {return powerDay() || (!deckPractice && profile.assist && (stage>=9 || (repeatEgypt && profile.progress()>=5)) && !memoryDay() && !shootingGallery() && !planning);}
    bool bagPrize() const {return !cannonChallenge() && !starReward() && (stage==9 || stage==10 || stage==pirateStage+3 || stage==pirateStage+5 || deckReplay || repeatEgypt);}
    bool powerLesson() const {return powerDay() && demonstration>=0;}
    static constexpr double tossTime=1.25;
    static double tossProgress(const Zombie& z){return std::clamp(1.-z.lift/tossTime,0.,1.);}
    static double tossY(const Zombie& z){
        return z.lift>0?std::lerp(z.toss.fromY,z.toss.toY,tossProgress(z)):cy(z.row*9);
    }
    static double tossZ(const Zombie& z){
        if(z.lift<=0)return 0.;
        // Motion controller 67a6b4, 67af34 integrates uniform vertical
        // acceleration. A second lift starts from the current elevation.
        double u=tossProgress(z);
        constexpr double accel=-150./(.5*tossTime-.125*tossTime*tossTime);
        return (1.-u)*(z.toss.z-.5*accel*tossTime*tossTime*u);
    }
    static double liftHeight(const Zombie& z){
        return z.lift>0?cy(z.row*9)-tossY(z)+tossZ(z)*rowUnit:0.;
    }
    static void animateLift(Zombie& z,double dt){
        z.lift=std::max(0.,z.lift-dt);
        if(z.lift<1.e-8)z.lift=0.;
        double u=tossProgress(z);
        z.x=std::lerp(z.toss.fromX,z.toss.toX,u);
        z.row=std::clamp(int((std::lerp(z.toss.fromY,z.toss.toY,u)-top)/lane),0,4);
    }
    void toss(Zombie& z,double dx,double dy){
        using namespace gameData;
        // 45c318 quantizes each normalized swipe axis at +/- 0.5.
        // An airborne rightward swipe uses ZS_FlickedOff (5e6200).
        if(inStorm(z))leaveStorm(z);
        double a=dx/boardUnit,b=dy/rowUnit;
        double d=std::max(.001,std::hypot(a,b));
        double h=tossZ(z);
        auto y=tossY(z);
        smashes.push_back({tossStroke,z.x,targetY(z),tossStrokeFrames/30.,0,std::atan2(dy,dx)});
        if(z.lift>0 && a>0){
            double climb=std::max(0.,150.-h);
            double duration=std::hypot(850.,climb)/400.;
            flights.push_back({powerLesson()?mummyIdle:walkerClip(z),z.phase,z.x,y+walkerFoot-h*rowUnit,
                               850.*boardUnit/duration,-climb*rowUnit/duration,duration});
            z.hp=0;
            return;
        }
        auto axis=[d](double x){return x>.5*d?1:x<-.5*d?-1:0;};
        double target=std::clamp((z.lift>0?z.toss.toX:z.x)+cell*axis(a),left,left+9*cell);
        double line=std::clamp((z.lift>0?z.toss.toY:y)+lane*axis(b),cy(0),cy(36));
        z.toss={z.x,y,target,line,h};
        z.lift=tossTime;z.eating=false;z.frozen=0;z.butter=0;
        cues.push_back(Cue::sweep);
    }
    void beginJarTalk(){
        scene=Scene::story;storyTime=pennyTime=0;lines=profile.progress()>=5?2:0;
        startLine();
    }
    void nextJarLine(){
        if(lines==0 && storyTime<1.45)return;
        if(lines==0){lines=1;startLine();return;}
        scene=Scene::lawn;time=openingEnd;fast=false;
        if(lines==2){spawnTimer=2.5;message(gameData::powerAdvice[3]);}
        else preparePower(0,true);
    }
    void clearPower(){
        activePower=pendingPower=-1;powerLeft=0;holding=false;zapAge=0;zapLinked=false;
    }
    void preparePower(int n,bool watch){
        clearPower();zombies.clear();impacts.clear();
        // Preserve the short impact and the longer electrocution effects
        // under the next prompt. They expire in updateDesert.
        if(watch || demonstration!=n)missedPowers=0;
        demonstration=n;showing=watch;demoAge=watch?-demoHold:0.;feedbackTime=retryWait=0;
        if(n>=3){
            demonstration=-1;showing=false;spawnTimer=2.8;
            message(gameData::powerAdvice[6],7.);return;
        }
        if(!watch)message(gameData::powerAdvice[n],6.);
        for(int i=0;i<demoCounts[n];++i){
            double x=handX(demoOffsets[n][i]);
            zombies.push_back({2,0,x,gameData::zombieHealth,jitter(0.,2.95),false,-1,0,true});
            zombies.back().id=++nextId;
        }
    }
    void startPower(int n){
        if(n<0 || n>=3 || !powersEnabled() || paused || scene!=Scene::lawn || activePower>=0)return;
        if(powerLesson() && (n!=demonstration || retryWait>0))return;
        if(!powerDay()){
            if(pyramidDay() && powersBought>=gameData::doomMaxPowerupPurchases){
                pendingPower=-1;message(gameData::doomTalkPower[1]);cues.push_back(Cue::deny);return;
            }
            if(pendingPower!=n){
                cancelTool();pendingPower=n;cues.push_back(Cue::select);return;
            }
            int cost=gameData::powerRule[n].price;
            pendingPower=-1;
            if(profile.coins<cost){message(L"Not enough coins.");return;}
            profile.coins-=cost;
            if(pyramidDay())++powersBought;
        }
        if(showing)preparePower(n,false);
        activePower=n;holding=false;powerLeft=gameData::powerRule[n].duration;
        zapAge=0;zapLinked=false;feedbackTime=0;cues.push_back(Cue::powerOn);
        if(powerLesson())message(gameData::powerAdvice[missedPowers?4:5],6.);
    }
    static double targetY(const Zombie& z){return cy(z.row*9)-23-liftHeight(z);}
    Zombie* pinchTarget(double x,double y){
        // 462c84, 248bc4: first intersect a radius of 20 with the
        // authored rectangle. 462d74 then ranks projected head positions.
        Zombie* best=nullptr;
        double nearest=1.e9;
        for(auto& z:zombies){
            if(z.hp<=0 || z.headless || z.x>1075 || z.crew==Zombie::turret ||
               z.crew==Zombie::parrot || z.barrel>0 || z.swingAge>=0 || z.raidWait>0)continue;
            auto b=hitRect(z);
            double foot=cy(z.row*9)+gameData::walkerFoot-liftHeight(z);
            double x0=b.x-int(b.w)/2,y0=b.y-b.h;
            double px=(x-z.x)/boardUnit,py=(y-foot)/rowUnit;
            double dx=px-std::clamp(px,x0,x0+b.w),dy=py-std::clamp(py,y0,y0+b.h);
            if(dx*dx+dy*dy>400.)continue;
            auto anchor=headAnchor(z);
            dx=(x-z.x-anchor.x)/boardUnit;dy=(y-foot-anchor.y)/rowUnit;
            double d=dx*dx+dy*dy;
            if(d<nearest){nearest=d;best=&z;}
        }
        return best;
    }
    void pinch(Zombie& z){
        using namespace gameData;
        if(z.headless || z.hp<=0)return;
        auto head=headAnchor(z);
        double x=z.x+head.x,y=cy(z.row*9)+walkerFoot+head.y-liftHeight(z);
        // 462e78..462fd4 removes armor first, then deals current body
        // HP minus the bleed threshold plus one. The body keeps walking.
        auto use=[&](){
            if(activePower==0)powerLeft=std::max(0.,powerLeft-powerRule[0].use);
        };
        if(sealed(z)){
            strike(z,z.hp-pharaohHp);
            use();
        }else if(z.camelPart>=0){
            z.hp=camelHp;losePanel(z);use();
        }else if((z.armor==1 || z.armor==2) && z.hp>zombieHealth){
            strike(z,z.hp-zombieHealth);use();
        }
        if(activePower==0 && powerLeft<=0)return;
        z.emerging=false;z.surprise=0;
        strike(z,std::max(1.,z.hp-bodyHealth(z)/3.+1.));
        z.frozen=z.butter=0;
        static constexpr int pops[]={popHead,popHead2,popHead3};
        smashes.push_back({pops[z.id%3],x,y+34,popHeadFrames/30.});
        cues.push_back(Cue::pinch);
    }
    void applyPower(Zombie& z,int n,double dx=0,double dy=0){
        using namespace gameData;
        if(n==0)pinch(z);
        else if(n==1)toss(z,dx,dy);
        z.powerKill=z.hp<=0;
        if(activePower==n)powerLeft=std::max(0.,powerLeft-powerRule[n].use);
    }
    // Wizard Finger, 475030 and 47552c. Both the grab radius and
    // distance to each hit-rectangle center are in native board units.
    void updateZap(double dt){
        using namespace gameData;
        zapLinked=false;
        if(!zapping()){zapAge=0;return;}
        zapAge+=dt;
        Zombie* aim=nullptr;
        double best=112.*112.;
        for(auto& z:zombies){
            if(z.hp<=0 || z.x>1075)continue;
            auto b=bodyBox(z);
            double x=b.x+int(b.w)/2,y=b.y+int(b.h)/2;
            double dx=(powerX-x)/boardUnit,dy=(powerY-y)/rowUnit;
            double dist=dx*dx+dy*dy;
            if(dist>=best)continue;
            aim=&z;zapX=x;zapY=y;best=dist;
        }
        if(!aim){
            // The fallback list at 4751e0 is only consulted if no
            // live zombie wins. Damageable gravestones use the same DPS.
            int stone=-1;
            for(int t=0;t<45;++t)if(graves[t]>0){
                double x=cx(t),y=cy(t)-14;
                double dx=(powerX-x)/boardUnit,dy=(powerY-y)/rowUnit;
                double dist=dx*dx+dy*dy;
                if(dist>=best)continue;
                stone=t;zapX=x;zapY=y;best=dist;
            }
            if(stone>=0){zapLinked=true;damageGrave(stone,1100.*dt);}
            return;
        }
        zapLinked=true;
        auto& z=*aim;
        // Damage flag 0x10 sends the victim directly to ZS_Electrocute
        // at the normal bleeding threshold (5e1288, 5e1838). A broken
        // sarcophagus absorbs the rest of that tick as for pea damage.
        double damage=1100.*dt;
        bool finish=z.hp<=damage || (!z.headless && z.hp-damage<bodyHealth(z)/3.);
        if(inStorm(z) || sealed(z) || !finish){strike(z,damage);return;}
        z.hp=0;z.powerKill=true;
        smashes.push_back({electrocute,z.x,cy(z.row*9)+walkerFoot-liftHeight(z),(electrocuteFrames+ashFallFrames)/30.});
        cues.push_back(Cue::zap);
    }
    void powerDown(double x,double y){
        if(activePower<0)return;
        holding=true;powerX=pressX=x;powerY=pressY=y;
        if(activePower==2){zapAge=0;zapLinked=false;}
        if(activePower==0)if(auto* z=pinchTarget(x,y))applyPower(*z,0);
    }
    void powerMove(double x,double y){
        if(!holding || paused || scene!=Scene::lawn)return;
        powerX=x;powerY=y;
        if(activePower!=1)return;
        double dx=x-pressX,dy=y-pressY;
        double a=dx/boardUnit,b=dy/rowUnit,len2=a*a+b*b;
        if(len2<=625.)return;
        for(auto& z:zombies){
            if(z.hp<=0 || z.headless || z.x>1075)continue;
            auto bounds=bodyBox(z);
            double ox=(bounds.x+int(bounds.w)/2-pressX)/boardUnit;
            double oy=(bounds.y+int(bounds.h)/2-pressY)/rowUnit;
            double u=std::clamp((ox*a+oy*b)/len2,0.,1.);
            // 45cd14 doubles the tolerance during the second swipe.
            double range=z.lift>0?80.:40.;
            if(std::hypot(ox-u*a,oy-u*b)<=range)applyPower(z,1,dx,dy);
        }
        holding=false;
    }
    void updatePowers(double dt){
        using namespace gameData;
        for(auto& z:zombies)if(z.lift>0)animateLift(z,dt);
        for(auto& f:flights)f.age+=dt;
        std::erase_if(flights,[](const Flight& a){return a.age>=a.duration || a.x+a.age*a.vx>left+(850.-200.)*boardUnit;});
        if(showing){
            double last=demoAge;demoAge+=dt;
            if(std::abs(demoAge)<1.e-8)demoAge=0;
            if(demoAge<0)return;
            auto crossed=[&](double t){return last+1.e-8<t && demoAge+1.e-8>=t;};
            // 468618 pinches both overlapping heads. The demo then
            // uses a rightward toss (46902c) followed by a second stroke.
            if(!demonstration){
                for(int i=0;i<3;++i)if(crossed(i*(snapTime+travel)+gesturePinch/30.)){
                    auto x=handX(i==0?.15:i==1?.35:.525);
                    for(auto& z:zombies)if(!z.headless && z.hp>0 && std::abs(x-z.x)<=20*boardUnit+1.e-7)
                        applyPower(z,0);
                }
            }else if(demonstration==1){
                for(int i=0;i<2;++i){
                    double t=i*(sweepTime+travel);
                    if(crossed(t+gestureSwipe/30.)){
                        double x=handX(i?.325:.15);
                        for(auto& z:zombies)if(z.hp>0 && std::abs(x-z.x)<=50*boardUnit)
                            applyPower(z,1,110,0);
                    }
                    if(crossed(t+gestureSwipe2/30.))
                        for(auto& z:zombies)if(z.hp>0 && z.lift>0)applyPower(z,1,110,0);
                }
            }else{
                powerX=handPose().x+10*boardUnit;powerY=cy(18)+walkerFoot-72*rowUnit;
                updateZap(dt);
            }
            if(demoAge+1.e-8>=handDuration()+demoHold)preparePower(demonstration,false);
            return;
        }
        if(retryWait>0){
            retryWait-=dt;
            if(retryWait<1.e-8){
                retryWait=0;
                startPower(demonstration);
            }
            return;
        }
        if(activePower<0)return;
        if(activePower==2)updateZap(std::min(dt,powerLeft));
        powerLeft=std::max(0.,powerLeft-dt);
        if(powerLesson() && std::none_of(zombies.begin(),zombies.end(),[](auto& z){return z.hp>0 && !z.headless;})){
            preparePower(demonstration+1,true);
        }else if(powerLeft<=0){
            clearPower();cues.push_back(Cue::powerOff);
            if(powerLesson()){
                ++missedPowers;
                preparePower(demonstration,false);
                retryWait=demoHold;feedbackTime=0;
            }
        }
    }
