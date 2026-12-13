static void verifyPirate(){
    using namespace gameData;
    auto temp=std::filesystem::temp_directory_path()/(L"pvz2-deck-"+std::to_wstring(GetCurrentProcessId())+L".dat");
    View v(temp);auto& g=v.game;
    auto shot=[&](const wchar_t* file){frame(v,std::filesystem::path("work")/file,1920,1080);};
    {
        auto path=temp;path+=L".assist";
        auto local=std::make_unique<View>(path);auto& sample=*local;auto& play=sample.game;
        play.profile.mapUnlocked=true;play.profile.cleared=4;play.profile.egyptCleared=2;play.profile.coins=9000;
        play.loadDay(6);play.finishMovie();
        check(play.scene==Scene::chooser && play.food==1 && play.hasFood() && !play.buyDrill() && !play.foodShop(),"Standard Day 3 gift");
        selectTestPlants(play);play.beginDefense();play.time=12;sample.key('P');
        check(play.selected==Kind::food,"Gift not playable");
        play.profile.egyptCleared=5;play.loadDay(9);play.finishMovie();
        check(play.scene==Scene::chooser && !play.powerSalesTalk,"Standard sales prompt");
        selectTestPlants(play);play.beginDefense();play.time=12;frame(sample,{},1280,720);
        auto hit=[&](RectF r){
            float x=r.X+r.Width/2,y=r.Y+r.Height/2;
            sample.pointerDown(x,y);sample.pointerUp(x,y);
        };
        check(play.scene==Scene::lawn && !play.foodShop() && !play.powersEnabled(),"Standard battle controls");
        int leaves=play.food;
        hit(sample.plusBox());hit(sample.priceBox());hit(sample.powerBox(1));hit(sample.powerBox(1));
        sample.key('8');sample.key('8');
        check(play.pendingPower<0 && play.activePower<0 && !play.confirmFood && play.profile.coins==9000 && play.food==leaves,"Hidden store accepted input");
        play.profile.egyptCleared=10;play.start(14);play.time=12;sample.key(VK_F1);sample.key(VK_F1);
        check(play.beltDay() && play.pendingPower<0 && play.activePower<0 && play.profile.coins==9000,"Conveyor bypassed Assist");
        play.start(8);check(play.powersEnabled(),"Free power lesson disabled");
        play.profile.pirateUnlocked=true;play.profile.egyptCleared=11;play.profile.assist=true;
        for(int day:{2,4,7}){
            play.profile.pirateCleared=day-1;
            play.loadDay(Game::pirateStage+day-1);play.finishMovie();play.skipChoicePan();
            play.togglePacket(0);sample.sync();
            auto profile=play.profile;auto saved=sample.save.read();auto rolls=play.random;auto seeds=play.packetOrder;
            check(sample.canPractice(),"Counter lesson missing");
            frame(sample,{},1280,720);
            if(day==7)frame(sample,std::filesystem::path(L"work")/L"practice-picker.png",1024,768);
            if(day==2)sample.key('T');else hit(sample.buttons().back().box);
            check(sample.beforePractice && play.scene==Scene::lawn && !play.powersEnabled(),"Counter entry");
            check(play.profile==profile && !play.foodShop() && Sound::score(play).id==deckChoose,"Practice music or settings changed");
            auto advance=[&](int frames){for(int i=0;i<frames;++i)sample.stepPractice(1./60);};
            auto snap=[&](const wchar_t* what){frame(sample,std::filesystem::path(L"work")/(L"practice"+std::to_wstring(day)+what+L".png"),1280,720);};
            advance(200);check(sample.trialPhase==View::TrialPhase::waiting,"Counter did not wait");
            snap(L"-ready");sample.key('R');advance(120);
            sample.key('8');sample.key('8');sample.key('F');
            check(!play.fast && play.pendingPower<0 && sample.save.read()==saved,"Practice accepted campaign command");
            if(day==4)sample.key(VK_RETURN);else hit(sample.practiceTarget());
            check(sample.trialPhase==View::TrialPhase::playing,"Counter action failed");
            advance(46);snap(L"-action");advance(420);
            check(sample.trialPhase==View::TrialPhase::complete,"Counter lesson failed");
            snap(L"-complete");
            if(day==7){
                check(play.plants[20].shield>0 && !play.carried(20),"Missed rescue");
                sample.key('R');advance(120);
                check(std::any_of(play.zombies.begin(),play.zombies.end(),[](auto& z){return z.perch==20;}),"Parrot did not claim Wall-nut");
                sample.key('B');advance(51);snap(L"-butter");advance(240);
                check(sample.trialPhase==View::TrialPhase::complete && play.plants[20].kind==Kind::nut &&
                    !play.plants[20].shield && !play.food && !play.carried(20),"Butter rescue failed");
            }
            if(day==4)check(play.plants[22].kind==Kind::none,"Barrel missed the spike");
            if(day==2)check(play.zombies.empty(),"Flock escaped butter");
            if(day==7)hit(sample.buttons()[0].box);else sample.key(VK_ESCAPE);
            check(!sample.beforePractice && play.scene==Scene::chooser && play.packetOrder==seeds &&
                play.profile==profile && play.random==rolls && sample.save.read()==saved,"Practice changed the campaign");
            std::cout<<"Day "<<day<<" counter lesson and return passed."<<std::endl;
        }
        local.reset();std::filesystem::remove(path);
    }
    check(!g.available(Game::pirateStage),"Pirate gate bypassed");
    g.profile.cleared=4;g.profile.mapUnlocked=true;g.profile.egyptCleared=11;
    g.profile.sideStars=31;g.profile.gateMask=g.profile.prizes=31;
    g.profile.pirateUnlocked=true;g.profile.music=true;
    check(!g.earnedPlant(int(Kind::kernel)) && g.profile.balance()==5,"Unexpected first visit inventory");
    g.enterMap();v.focusWorld(1,false);
    {
        Sound harbor;
        harbor.sync(g,0);check(harbor.currentAmbience()==deckSea[0],"Missing dock ambience");
        g.scene=Scene::universe;harbor.sync(g,.1);check(harbor.currentAmbience()==spaceLoop,"Waves over world selection");
        g.scene=Scene::map;g.profile.effects=false;harbor.sync(g,.2);check(!harbor.currentAmbience(),"Map effects mute");
        g.profile.effects=true;
        Game classic=g,boosted=g;
        classic.profile.gardenUpgrades=false;
        classic.start(Game::pirateStage);boosted.start(Game::pirateStage);
        check(classic.sun==classic.level().sun && boosted.sun==classic.sun+originalSun &&
              boosted.foodCapacity()==classic.foodCapacity()+1,"Garden bonuses did not toggle");
        check(classic.earnedPlant(int(Kind::bloomerang)) && classic.profile.prizes==31,"Garden setting removed unlocks");
    }
    shot(L"pirate-start.png");
    int node=v.dayNode(1);
    check(v.playable(v.region().nodes[node]) && !v.playable(v.region().nodes[v.dayNode(2)]),"Pirate map routing");
    v.visitNode(node);
    check(g.scene==Scene::loading && g.pirateDay(),"Day 1 launch");
    g.finishMovie();g.tick(1.7);
    check(g.scene==Scene::story && g.egyptLine().speaker==2 && Sound::score(g).id==deckChoose,"Pirate intro");
    shot(L"pirate-dialogue.png");
    g.nextLine();g.tick(.4);check(g.egyptLine().speaker==1,"Dave line missing");g.nextLine();
    check(g.scene==Scene::chooser && !g.street.empty(),"Pirate preview");
    g.skipChoicePan();shot(L"pirate-chooser.png");selectTestPlants(g);
    g.beginDefense();
    check(g.scene==Scene::lawn && g.level().waves==10 && g.spawnTimer==18,"Pirate seed bank");
    for(int t=0;t<45;++t)check(g.validTile(t,Kind::pea)==(t/9!=2 || t%9<=4),"Pirate plank geometry");
    g.time=10;g.spawnTimer=0;
    check(Sound::score(g).id==deckBattle,"Missing pirate score");
    // Walk the same transport used by DirectSound on a deterministic clock.
    {
        Game music=g;Sound sound;
        auto at=[&](double now){sound.sync(music,now);return sound.activeTrack();};
        music.scene=Scene::chooser;check(at(0)==deckChoose,"Pirate selection loop");
        music.scene=Scene::lawn;
        check(at(.22)==deckChoose && std::abs(sound.switchDelay()+.22-deckChooseGrid)<1.e-6,"Pirate selection grid");
        double begin=deckChooseGrid;
        check(at(begin)==deckBattle && sound.tailTrack()==deckChoose,"Pirate battle crossfade");
        music.wave=9;
        check(at(begin+1.8)==deckBattle,"Pirate bar cut short");
        double sting=begin+2*deckBattleBar;
        check(!at(sting) && sound.accentTrack()==deckFinalIntro && sound.tailTrack()==deckBattle,"Pirate final entrance");
        double loop=sting+deckLead;
        check(at(loop)==deckFinal && !sound.accentTrack(),"Pirate final loop");
        music.scene=Scene::pickup;
        check(at(loop+.4)==deckFinal && at(loop+deckFinalBar)==deckWin && sound.tailTrack()==deckFinal,"Pirate win marker");
        music.revealAge=.1;
        check(at(loop+3)==deckPrize,"Pirate unlock music");
        music.profile.music=false;
        check(!at(loop+4) && !sound.tailTrack(),"Pirate mute");
    }
    {
        std::mt19937 dice(471);
        for(int count:{1,3,5,7}){
            PirateVoices mix;
            int plays=0;double first=-1;
            check(mix.switchValue(count)==count,"Pirate voice switch threshold");
            for(int frame=0;frame<60*90;++frame)mix.advance(count,1./60,dice,[&](int index){
                bool routed=false;
                for(auto& row:pirateLayers)if(row.count==count &&
                    std::find(row.takes,row.takes+row.size,index)!=row.takes+row.size)routed=true;
                check(routed && deckLength[index]>0,"Pirate ambient voice routing");
                if(first<0)first=frame/60.;
                ++plays;
            });
            check(std::abs(first-groanLead)<.02 && plays>=4,"Pirate voice start or repeat");
            mix.advance(0,.1,dice,[](int){check(false,"Groan continued on empty deck");});
            check(!mix.active(),"Pirate switch failed to stop");
        }
    }
    int falls=0,arrivals=0;
    for(int seed=0;seed<96;++seed){
        Game sim=g;sim.random.seed(seed);
        int flags=0,cones=0,food=0,swash=0;
        for(sim.wave=0;sim.wave<10;++sim.wave){
            sim.launchWave();
            for(const auto& z:sim.zombies)if(z.wave==sim.wave){
                check(z.pirate && (z.swash || g.plank(z.row)),"Walker spawned in water");
                flags+=z.armor==3;cones+=z.armor==1;food+=z.carrier;swash+=z.swash;
                if(z.swash){falls+=z.missDeck;arrivals+=!z.missDeck;}
                if(z.carrier)check(!z.swash && (z.wave==3 || z.wave==6 || z.wave==9),"Wrong leaf carrier");
                check(deckPose(Game::walkerClip(z))!=nullptr,"Pose or contact missing");
            }
        }
        check(sim.zombies.size()==27 && flags==1 && cones==5 && food==3 && swash==3,"Pirate Day 1 roster");
    }
    check(falls && arrivals,"Swashbuckler outcomes missing");
    for(int t=0;t<45;++t)if(t%9<3){
        auto k=std::array{Kind::flower,Kind::repeater,Kind::cabbage}[t%9];
        g.plants[t]={k,300,.2,0,22};
    }
    bool seen=false,late=false;
    for(int i=0;i<60*500 && g.scene==Scene::lawn;++i){
        g.tick(1./60);
        if(!seen && g.wave==5 && g.waveAge>1.20){shot(L"pirate-swing.png");seen=true;}
        if(!late && g.wave==9 && g.waveAge>9.){
            check(Sound::score(g).id==deckFinal,"Pirate final music");
            shot(L"pirate-wave.png");late=true;
        }
    }
    check(seen && late && g.scene==Scene::pickup && g.defeated==27 && Sound::score(g).id==deckWin,"Pirate clear");
    g.tick(1.5);g.takePrize();check(Sound::score(g).id==deckPrize,"Pirate prize music");
    g.tick(Game::revealDuration+.01);
    check(g.scene==Scene::reward && g.profile.pirateCleared && g.profile.progress()==11,"Corrupt Egypt after pirate victory");
    shot(L"pirate-reward.png");g.rewardNext();v.openAtlas(Scene::title);
    check(v.atlas.world==1 && g.earnedPlant(int(Kind::kernel)),"Pirate map return");
    int egyptKeys=g.profile.bonusKeys,pirateKeys=g.profile.pirateKeys;
    g.dropPrize(Game::keyDrop,500,300);g.takeLoot(g.treasure.back());
    check(g.profile.bonusKeys==egyptKeys && g.profile.pirateKeys==pirateKeys+1,"Deck key spent in Egypt");
    SaveFile file(temp);Profile previous{};
    check(file.write(g.profile,previous),"Pirate garden write");
    g.profile=file.read();check(g.profile.pirateCleared && g.profile.pirateUnlocked && g.profile.pirateKeys==pirateKeys+1,"Pirate reload");
    for(int day=2;day<=3;++day){
        previous=g.profile;
        auto target=v.dayNode(day);
        check(v.playable(v.region().nodes[target]) && !v.playable(v.region().nodes[v.dayNode(day+1)]),"Pirate unlock sequence");
        shot(day==2?L"pirate2-map.png":L"pirate3-map.png");
        v.visitNode(target);g.finishMovie();g.skipChoicePan();
        check(g.scene==Scene::chooser && !g.deckReplay && g.pirateIndex()==day-1,"Missing day chooser");
        check(g.levelName()==L"Pirate Seas - Day "+std::to_wstring(day),"Island title");
        int pick=day==2?int(Kind::kernel):int(Kind::snap);
        selectTestPlants(g);g.togglePacket(0);
        for(int i=0;i<g.seedChoices();++i)if(g.seedAt(i)==pick)g.togglePacket(i);
        check(g.packetSlot(pick)>=0 && g.packetCount==g.requiredPackets(),"Day's plant unavailable");
        shot(day==2?L"pirate2-chooser.png":L"pirate3-chooser.png");
        g.beginDefense();
        check(g.scene==Scene::lawn && g.level().waves==(day==2?10:16) && g.flagInterval()==(day==2?10:8),"Pirate wave definitions");
        for(int t=0;t<45;++t)check(g.validTile(t,Kind::pea)==(t/9!=(day==2?4:0) || t%9<=4),"Plank geometry by day");
        int water=0;
        for(int seed=0;seed<96;++seed){
            Game sim=g;sim.random.seed(seed);
            int flags=0,cones=0,buckets=0,flyers=0,swing=0,leaves=0;
            for(sim.wave=0;sim.wave<sim.level().waves;++sim.wave){
                sim.launchWave();
                for(auto& z:sim.zombies)if(z.wave==sim.wave){
                    check(z.pirate && (z.swash || z.gull || sim.plank(z.row)),"Pirate walked over water");
                    flags+=z.armor==3;cones+=z.armor==1;buckets+=z.armor==2;flyers+=z.gull;swing+=z.swash;leaves+=z.carrier;
                    if(z.gull){water+=!sim.plank(z.row);check(z.wave>=4 && !Game::groundedAt(z.row*9,z),"Gull trigger");}
                    if(z.armor==2)check(z.hp==1370 && Game::walkerClip(z)==deckBucketWalk,"Bucket armor");
                    check(Game::damagedPose(z) && Game::peaTarget(z).w>0,"Invalid pirate hitbox");
                }
            }
            if(day==2)check(sim.zombies.size()==32 && flags==1 && cones==5 && flyers==9 && leaves==4,"Day 2 roster");
            else check(sim.zombies.size()==52 && flags==2 && cones==16 && buckets==6 && swing==6 && leaves==7,"Day 3 roster");
        }
        if(day==2)check(water>0,"Seagulls never crossed water");
        if(day==3){
            Game m=g;m.time=24;m.wave=6;m.flagWarning=true;m.spawnTimer=7.3;
            Sound sound;
            auto at=[&](double t){sound.sync(m,t);return sound.activeTrack();};
            check(at(0)==deckBattle,"Midpoint started early");
            m.spawnTimer=7.25;
            check(at(.2)==deckBattle && Sound::score(m).id==deckHuge,"Huge wave switch");
            check(!at(deckBattleBar) && sound.accentTrack()==deckHugeIntro,"First flag entrance");
            double base=deckBattleBar+hugeLead;
            check(at(base)==deckHuge && !sound.accentTrack(),"Midpoint loop");
            m.wave=14;
            check(at(base+.2)==deckHuge && !at(base+deckHugeBar) && sound.accentTrack()==deckFinalIntro,"Final entrance after huge wave");
            check(at(base+deckHugeBar+deckLead)==deckFinal,"Pirate final loop");
        }
        g.time=10;g.spawnTimer=0;g.random.seed(491+day);
        for(int t=0;t<45;++t)if(t%9<4){
            auto k=std::array{Kind::flower,Kind::kernel,Kind::repeater,day==2?Kind::cabbage:Kind::snap}[t%9];
            g.plants[t]={k,300,.2,0,22};
        }
        bool middle=false,late=false;
        for(int i=0;i<60*660 && g.scene==Scene::lawn;++i){
            g.tick(1./60);
            if(!middle && ((day==2 && g.wave>=4 && std::any_of(g.zombies.begin(),g.zombies.end(),[](const Zombie& z){return z.gull && z.x<940 && z.flash<=0;})) ||
                          (day==3 && g.wave==7 && g.waveAge>6.))){
                shot(day==2?L"pirate2-gull.png":L"pirate3-bucket.png");middle=true;
            }
            if(!late && g.wave+1==g.level().waves && g.waveAge>6.){
                check(Sound::score(g).id==deckFinal,"Day finale score");
                shot(day==2?L"pirate2-wave.png":L"pirate3-wave.png");late=true;
            }
        }
        check(middle && late && g.scene==Scene::pickup && g.defeated==(day==2?32:52),"Pirate clear count");
        g.tick(1.5);g.takePrize();g.tick(Game::revealDuration+.01);
        check(g.scene==Scene::reward && g.profile.pirateCleared==day && g.earnedPlant(g.deckReward()),"Pirate seed unlock");
        shot(day==2?L"pirate2-reward.png":L"pirate3-reward.png");
        g.rewardNext();v.openAtlas(Scene::title);
        int keys=g.profile.pirateKeys;
        check(file.write(g.profile,previous),"Cannot persist island");
        g.profile=file.read();check(g.profile.pirateCleared==day && g.profile.pirateKeys==keys,"Lost pirate save");
    }
    v.visitNode(v.dayNode(3));g.finishMovie();g.skipChoicePan();
    check(g.scene==Scene::chooser && g.bagPrize() && g.earnedPlant(int(Kind::spike)),"Missing Spikeweed on replay");
    selectTestPlants(g);g.togglePacket(0);g.togglePacket(g.seedChoices()-1);
    check(g.packetSlot(int(Kind::spike))>=0,"Spikeweed bank");
    shot(L"pirate3-replay.png");g.beginDefense();g.time=30;
    g.plants[20]={Kind::snap,300,0,0,20};g.plants[31]={Kind::spike,300,0,0,20};
    for(int row=0;row<5;++row){
        Zombie z{row,0,Game::cx(4),270};z.pirate=z.egypt=true;z.id=row+1;g.zombies.push_back(z);
    }
    g.zombies[0].gull=true;
    g.landProduce({Game::Payload::butter,1,0},&g.zombies[0]);
    check(g.zombies[0].hp<=0 && !g.zombies[0].butter,"Butter did not drop gull");
    g.updateCombat(1./60);
    check(g.impacts.back().clip()==gullDie,"Gull death clip");
    for(int tick=0;tick<39;++tick)g.updatePlants(1./60);
    check(g.zombies[0].hp==240 && g.zombies[1].hp==240 && g.zombies[2].hp==220 && g.zombies[3].hp==270,"Snapdragon and Spikeweed ranges");
    for(int tick=0;tick<32;++tick){g.updatePlants(1./60);g.ageImpacts(1./60);}
    for(auto& z:g.zombies)z.flash=0;
    shot(L"pirate3-fire.png");
    g.food=2;g.feed(20);g.feed(31);
    g.zombies[2].x+=2*Game::cell;
    for(int tick=0;tick<60;++tick)g.updatePlants(1./60);
    check(std::abs(g.zombies[2].x-Game::cx(4))<.01 && g.zombies[2].hp==130,"Spikeweed pull or damage");
    for(int tick=0;tick<88;++tick)g.updatePlants(1./60);
    check(g.zombies[0].hp<=0 && g.zombies[1].hp<=0 && g.zombies[3].hp==270,"Snapdragon special marker");
    for(auto& z:g.zombies)z.flash=0;
    shot(L"pirate3-power.png");
    v.openAtlas(Scene::title);
    #include "crew_test.h"
    g.profile.sideStars=0;check(g.earnedPlant(int(Kind::kernel)),"First day reward depends on Egyptian trials");
    v.visitNode(node);g.finishMovie();
    check(g.scene==Scene::chooser && g.bagPrize(),"Pirate replay");
    g.scene=Scene::lost;check(Sound::score(g).id==deckLoss,"Wrong pirate loss music");
    std::filesystem::remove(temp);
    std::cout<<"Pirate Seas Days 1-10 cleared, 960 rosters verified, "<<arrivals<<" landed and "<<falls<<" failed swings selected. Map, banks, Kernel-pult, Snapdragon, Spikeweed, save and replay passed.\n";
}
