// Included inside Game. The practice board never consumes a WaveManager wave.
    enum class Practice { none, intro, aim, firing, group, bucket, carrier, outro, retry };
    double practiceShot=0;
    static constexpr double practiceDelay=3.5;
    Practice practice=Practice::none;
    bool practicing() const {return practice!=Practice::none;}
    bool talkingFood() const {return practicing() && scene==Scene::story;}
    static constexpr int demoTile=2*9+2;
    static constexpr int bankSize=3;
    int foodCapacity() const {return bankSize+int(profile.extraFood());}
    int nextId=0,food=0;
    bool buyTalk=false,freeLesson=false,confirmFood=false;
    double giftAge=-1,purchaseAge=-1;
    static constexpr double giftFan=1.,giftEnd=2.,boughtHold=5.;
    bool buyDrill() const {return freeLesson || purchaseAge>=0;}
    bool giftReady() const {return freeLesson && giftAge>=giftEnd;}
    int shownCoins() const {return profile.coins+(giftReady()?foodCost:0);}
    static constexpr int foodCost=1000;
    void startBuyLesson(){
        scene=Scene::story;buyTalk=true;lines=0;storyTime=pennyTime=0;
    }
    void advanceBuyDialog(){
        if(lines==0 && storyTime<1.45)return;
        storyTime=0;
        if(++lines<3){startLine();return;}
        // The tutorial spawns coin_gold_fake. Keep this credit local to the
        // lesson so restarting before payment cannot duplicate persistent coins.
        lines=0;buyTalk=false;freeLesson=true;giftAge=0;
        scene=Scene::lawn;time=openingEnd+1;
    }
    void updateBuy(double dt){
        // PlantfoodPurchaseTutorialIntro (419440, 419420, 4192f8).
        // This is still the intro. No waves, loot, sunlight or cooldowns yet.
        if(freeLesson){
            if(giftReady())return;
            double old=giftAge;
            giftAge+=dt;
            if(old<giftFan && giftAge+1.e-8>=giftFan){
                giftAge=std::max(giftAge,giftFan);cues.push_back(Cue::coinFall);
            }
            if(giftAge+1.e-8>=giftEnd){
                giftAge=giftEnd;cues.push_back(Cue::coin);cues.push_back(Cue::foodBuy);
            }
        }else{
            purchaseAge+=dt;
            if(purchaseAge>boughtHold+1.e-8){
                purchaseAge=giftAge=-1;offerSeeds();
            }
        }
    }
    bool buyFood(){
        if(buyDrill() && !giftReady())return false;
        if(planning || !foodShop() || scene!=Scene::lawn || paused || openingPhase()!=3)return false;
        if(selected!=Kind::none)cancelTool();
        if(pyramidDay() && leavesBought>=gameData::doomMaxPlantfoodPurchases){
            confirmFood=false;message(gameData::doomTalkPower[1]);cues.push_back(Cue::deny);return false;
        }
        if(food>=foodCapacity()){message(gameData::foodAdvice[5]);return false;}
        if(!confirmFood){confirmFood=true;return false;}
        confirmFood=false;
        if(!freeLesson && profile.coins<foodCost){message(L"Plant Food costs 1,000 coins.");cues.push_back(Cue::deny);return false;}
        if(freeLesson){freeLesson=false;purchaseAge=0;}
        else profile.coins-=foodCost;
        if(pyramidDay())++leavesBought;
        ++food;feedbackTime=0;cues.push_back(Cue::foodBuy);return true;
    }
    struct Leaf {
        double x,y,age=0,travel=-1;
        int slot=-1;
        double angle=0,swept=0,turn=50;
        unsigned seed=1;
        bool reenter=false;
        // UIPlantfood (175adc -> 176870) selects curve 3, a one-second
        // quadratic ease out. 1d5388 uses the last 250 ms for alpha.
        double progress() const {
            double u=std::clamp(travel/collectTime,0.,1.);
            return u*(2-u);
        }
        double opacity(bool practice) const {
            auto fade=[](double t){
                t=std::clamp(t,0.,1.);
                for(int pass=0;pass<2;++pass)t=t*t*(3-2*t);
                return t;
            };
            if(travel>=0)return fade((collectTime-travel)/.25);
            if(practice)return 1.;
            double left=gameData::leafLifetime-age;
            double blink=std::max(0.,gameData::leafBlink-left);
            double pulse=1.-std::sin(4*3.141592653589793*blink);
            return std::min(pulse,fade(left/gameData::leafFade));
        }
        void advance(double dt){
            // Collectable::movement type 2 (0x1d3384, 0x1d40c0). Work
            // in 64 x 76 tile units. The board edges pass through the
            // centres of the outermost tiles, not through the art margins.
            constexpr double right=8*64,bottom=4*76,deg=3.141592653589793/180.;
            double px=(x-cx(0))/boardUnit,py=(y-cy(0))/rowUnit;
            auto inside=[](double a,double b){return a>=0 && b>=0 && a<right && b<bottom;};
            while(dt>1.e-9){
                double step=std::min(dt,1./60);dt-=step;
                if(!inside(px,py)){
                    // Carriers can fall outside the lawn. Bring their leaf
                    // back at 250 units/s until it reaches the play area.
                    double dx=right*.5-px,dy=bottom*.5-py;
                    if(!reenter){angle=std::atan2(-dy,-dx)/deg;reenter=true;continue;}
                    double speed=250*step/std::hypot(dx,dy);
                    px+=dx*speed;py+=dy*speed;continue;
                }
                reenter=false;
                swept+=turn*step;angle+=turn*step;
                if(std::abs(int(swept))>90){
                    seed=seed*1664525u+1013904223u;
                    if(seed>>31)turn=-turn;
                }
                double dx=std::cos(angle*deg),dy=std::sin(angle*deg);
                double nextX=px+dx*100*step,nextY=py+dy*100*step;
                if(!inside(nextX,nextY)){
                    if(nextX<=2 || nextX>=right-2)dx=-dx;
                    if(nextY<=2 || nextY>=bottom-2)dy=-dy;
                    angle=std::atan2(dy,dx)/deg;swept=80;
                    nextX=px+dx*100*step;nextY=py+dy*100*step;
                }
                px=nextX;py=nextY;
            }
            x=cx(0)+px*boardUnit;y=cy(0)+py*rowUnit;
        }
    };
    struct Sprout {int source,tile;double age=0;};
    std::vector<Leaf> leaves;
    std::vector<Sprout> sprouts;
    std::array<bool,45> reserved{};
    static constexpr double sproutTime=1.,sproutPeak=200*rowUnit,collectTime=1.;
    static constexpr double landingTime=gameData::mineLandFrames/30.;
    void clonePotatoes(int t){
        // 0x3f7d24 shuffles eligible rows before looking at columns.
        // Repeat a row only when it is the only plantable one left.
        std::array<int,5> rows{};
        int count=0;
        for(int i=0;i<45;++i)if(validTile(i,Kind::mine)){
            rows[count++]=i/9;i=i/9*9+8;
        }
        if(!count)return;
        std::shuffle(rows.begin(),rows.begin()+count,random);
        for(int i=0;i<2;++i){
            int row=rows[i%count]*9;
            int candidates[3],available=0,target=-1;
            for(int c=6;c<9;++c)if(validTile(row+c,Kind::mine))candidates[available++]=row+c;
            if(available)target=candidates[std::uniform_int_distribution<int>(0,available-1)(random)];
            else for(int c=6;c>=0;--c)if(validTile(row+c,Kind::mine)){target=row+c;break;}
            if(target>=0){reserved[target]=true;sprouts.push_back({t,target});}
        }
    }

    // ARM 4233f0 restarts one flash on pickup. Draw (421e2c) applies
    // the triangular 210c7c curve followed by quadratic ease-out 2109dc.
    double flashAge=collectTime;
    int leafFlash() const {
        double u=1.-std::abs(1.-2.*flashAge/collectTime);
        return int(255.*(2.-u)*u);
    }
    bool fillingBank() const {
        return std::any_of(leaves.begin(),leaves.end(),[](const Leaf& l){return l.travel>=0 && l.slot>=0;});
    }
    static constexpr double arcDuration=gameData::leafLandFrames/30.;
    // ARM 5e00fc / 5e02d4. Play the non-looping electrical arc once, then
    // wait 0.5 to 2 s. Keep cosmetic draws independent of wave and loot rolls.
    static void updateCarrier(Zombie& z,double dt){
        z.arcTime+=dt;
        if(z.arcTime<arcDuration)return;
        if(!z.arcSeed)z.arcSeed=unsigned(z.id+1)*2654435761u;
        z.arcSeed=z.arcSeed*1664525u+1013904223u;
        z.arcTime-=arcDuration+.5+1.5*(z.arcSeed>>8)/16777216.;
    }
    void startFoodLesson(){
        zombies.clear();peas.clear();leaves.clear();impacts.clear();debris.clear();
        food=0;selected=Kind::none;practiceShot=0;feedbackTime=0;
        plants[demoTile]={Kind::pea,double(seed(0).hp),0,0,1};
        scene=Scene::story;practice=Practice::intro;lines=0;storyTime=pennyTime=0;
        time=openingEnd+1;
    }
    void demoWave(Practice next){
        practice=next;scene=Scene::lawn;selected=Kind::none;feedbackTime=0;
        zombies.clear();peas.clear();leaves.clear();impacts.clear();
        // The original module plants only once, in introduceDave.
        // Do not heal or reseed it between the group and the Buckethead.
        food=next==Practice::carrier?0:1;
        if(next==Practice::aim)return;
        bool group=next==Practice::group,bucket=next==Practice::bucket;
        for(int i=0;i<(group?4:1);++i){
            double x=group?jitter(cx(6),cx(8)):cx(8);
            zombies.push_back({2,bucket?2:0,x,gameData::zombieHealth+(bucket?gameData::bucketHealth:0),0,false,-1,0,true});
            zombies.back().id=++nextId;beginWalk(zombies.back());
            zombies.back().carrier=next==Practice::carrier;
        }
    }
    void advanceFoodDialog(){
        if(lines==0 && storyTime<1.45)return;
        storyTime=0;
        if(practice==Practice::retry){startFoodLesson();return;}
        if(practice==Practice::outro){start(5);offerSeeds();return;}
        if(++lines==4){demoWave(Practice::aim);return;}
        startLine();
    }
    void practiceTick(double dt){
        updatePlants(dt);updateCombat(dt);
        auto& p=plants[demoTile];
        if(p.kind==Kind::none){
            practice=Practice::retry;scene=Scene::story;lines=5;startLine();return;
        }
        // 41db24 enters the empty-board drag lesson. 41cf00 starts a
        // 3.5 second timer on application, tested strictly at 41cd24.
        if(practice==Practice::aim)return;
        if(practice==Practice::firing){
            practiceShot+=dt;
            if(practiceShot>practiceDelay+1.e-8)demoWave(Practice::group);
            return;
        }
        if(!zombies.empty() || p.boost>=0 || !impacts.empty())return;
        if(practice==Practice::group)demoWave(Practice::bucket);
        else if(practice==Practice::bucket)demoWave(Practice::carrier);
        else if(practice==Practice::carrier && leaves.empty() && food){
            practice=Practice::outro;scene=Scene::story;lines=4;startLine();
        }

    }
    void dropFood(const Zombie& z){
        // 0x175418 posts the centre and upper quarter of the body box.
        auto body=bodyBox(z);
        auto& leaf=leaves.emplace_back(Leaf{body.x+int(body.w)/2,body.y+int(body.h)/4});
        leaf.seed=z.arcSeed?z.arcSeed:unsigned(z.id+1)*2654435761u;
        cues.push_back(Cue::foodDrop);
    }
    bool pickLeaf(double x,double y){
        for(auto& l:leaves)if(l.travel<0 && std::hypot((l.x-x)/boardUnit,(l.y-y)/rowUnit)<=gameData::leafRadius){
            if(food>=foodCapacity()){message(gameData::foodAdvice[5]);return true;}
            l.travel=0;l.slot=food++;flashAge=0;feedbackTime=0;cues.push_back(Cue::foodPick);return true;
        }
        return false;
    }
    void cancelTool(){
        confirmFood=false;pendingPower=-1;
        if(selected==Kind::food)cues.push_back(Cue::foodOff);
        selected=Kind::none;
    }
    void feed(int t){
        auto& p=plants[t];
        rescuePlant(t);
        --food;
        for(auto& leaf:leaves)if(leaf.slot==food)leaf.slot=-1;
        p.boost=p.motion=p.fading=0;p.released=0;
        if(practice==Practice::aim){practice=Practice::firing;practiceShot=0;}
        cues.push_back(Cue::foodApply);
        switch(p.kind){
        case Kind::twinSun:cues.push_back(Cue::doubleBloom);break;
        case Kind::bean:cues.push_back(Cue::beanPower);break;
        case Kind::snap:cues.push_back(Cue::snapPower);break;
        case Kind::spike:cues.push_back(Cue::spikePower);break;
        case Kind::kernel:cues.push_back(Cue::kernelFood);break;
        case Kind::melon:cues.push_back(Cue::melonFood);break;
        case Kind::three:cues.push_back(Cue::rapidFire);break;
        case Kind::bloomerang:cues.push_back(Cue::discPower);break;
        case Kind::repeater:case Kind::pea:cues.push_back(Cue::rapidFire);break;
        case Kind::flower:cues.push_back(Cue::bloom);break;
        case Kind::nut:p.shield=gameData::armorHp;cues.push_back(Cue::fortify);break;
        case Kind::mine:p.age=std::max(p.age,armingTime);cues.push_back(Cue::cloneMines);break;
        case Kind::cabbage:cues.push_back(Cue::cabbageVolley);break;
        case Kind::bonk:cues.push_back(Cue::flurry);break;
        default:break;
        }
    }
    void updateBoost(int t,double dt){
        using namespace gameData;
        auto& p=plants[t];
        p.boost+=dt;
        double end=0;
        int frame=animationFrame(p.boost,30);
        if(p.kind==Kind::pea){
            end=rapidFrame/30.+foodSeconds;
            while(p.released<foodPeas && p.boost+1.e-7>=rapidFrame/30.+p.released*foodSeconds/foodPeas){
                launchPea(t/9,cx(t)+shotX,p.released);++p.released;
            }
        }else if(p.kind==Kind::three){
            end=threeBarrage(t);
        }else if(p.kind==Kind::twinSun){
            end=doubleSunBonus(t);
        }else if(p.kind==Kind::coco){
            coconutStep(t,true);end=cocoFoodDuration;
        }else if(p.kind==Kind::bean){
            springStep(t,true);end=beanFoodDuration;
        }else if(p.kind==Kind::snap){
            end=dragonPower(t);
        }else if(p.kind==Kind::spike){
            end=spikePowerStep(t,dt);
        }else if(p.kind==Kind::kernel){
            end=butterStorm(t,frame);
        }else if(p.kind==Kind::melon){
            end=melonBarrage(t,frame);
        }else if(p.kind==Kind::bloomerang){
            end=poweredBloom(t);
        }else if(p.kind==Kind::repeater){
            end=twinSeconds+twinFinishFrames/30.;
            while(p.released<twinRapid && p.boost+1.e-7>=twinRapidStart/30.+p.released*twinSeconds/twinRapid){
                launchPea(t/9,cx(t)+twinX,p.released);++p.released;
            }
            if(p.released==twinRapid && p.boost+1.e-7>=twinSeconds+twinFinal/30.){
                peas.push_back({t/9,cx(t)+giantX,true});++p.released;
                cues.push_back(Cue::cannon);
            }
        }else if(p.kind==Kind::flower){
            end=(flowerOnFrames+flowerOffFrames)/30.+flowerSeconds;
            while(p.released<foodSuns && frame>=flowerOnFrames+int(p.released/std::size(bloomFrames))*flowerBoostFrames+bloomFrames[p.released%std::size(bloomFrames)]){
                flowerDrop(t,flowerSunX,flowerSunY);
                ++p.released;
            }
        }else if(p.kind==Kind::bonk){
            end=boostedChoy(t);
        }else if(p.kind==Kind::iceberg){
            iceBarrage(p,frame);return;
        }else if(p.kind==Kind::cabbage){
            end=cabbageBoostFrames/30.;
            if(frame>=heavyFrame && !p.released){
                cabbageBarrage(t);
                p.released=1;
            }
        }else if(p.kind==Kind::nut){
            end=(nutOnFrames+nutArmor1Frames)/30.;
        }else if(p.kind==Kind::mine){
            end=(mineOnFrames+mineBoostFrames+mineOffFrames)/30.;
            if(!p.released && frame>=mineOnFrames+mineFrame){
                p.released=1;
                clonePotatoes(t);
            }
        }
        if(p.boost+1.e-7>=end){p.boost=-1;p.fading=foodEndDuration;}
    }
    void updateFood(double dt){
        flashAge=std::min(collectTime,flashAge+dt);
        for(auto& leaf:leaves){
            leaf.age+=dt;
            if(leaf.travel>=0){
                leaf.travel+=dt;
                if(leaf.travel+1.e-8>=collectTime)leaf.travel=collectTime;
                continue;
            }
            leaf.advance(dt);
        }
        std::erase_if(leaves,[this](const Leaf& l){
            return l.travel>=0?l.travel>=collectTime:!practicing() && l.age>=gameData::leafLifetime;
        });
        for(auto& m:sprouts)if((m.age+=dt)+1.e-8>=sproutTime){
            reserved[m.tile]=false;
            if(plants[m.tile].kind==Kind::none){
                // The landing PAM includes its own dust and pop-up.
                plants[m.tile]={Kind::mine,double(seed(3).hp),0,landingTime,armingTime};
                countPlant(0);
            }
        }
        std::erase_if(sprouts,[](const Sprout& m){return m.age+1.e-8>=sproutTime;});
    }
