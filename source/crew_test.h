// Included in verifyPirate, with the temporary save from the first three days.
    for(int day=4;day<=10;++day){
        constexpr int totals[]={67,83,76,48,57,81,107};
        constexpr int food[]={7,0,8,6,8,9,16};
        std::cout<<"Day "<<day<<std::endl;
        v.openAtlas(Scene::title);v.focusWorld(1,false);
        int island=v.dayNode(day);
        check(island>=0 && v.playable(v.region().nodes[island]),"Unreachable island");
        if(day==10)shot(L"pirate10-map.png");
        v.visitNode(island);check(g.scene==Scene::loading && g.pirateIndex()==day-1,"Wrong island target");
        g.finishMovie();
        if(day!=5 && day!=10){
            check(g.scene==Scene::chooser,"Expected a seed bank");
            g.skipChoicePan();
            if(day==9)shot(L"pirate9-chooser.png");
            g.beginDefense();
        }
        check(g.scene==Scene::lawn && !g.deckReplay,"Expected first play");
        if(day==5 || day==10)check(Sound::score(g).id==(day==5?seaB:seaA),"Wrong minigame score");
        for(int seed=0;seed<96;++seed){
            Game sim=g;sim.random.seed(seed);
            int drops=0;
            for(sim.wave=0;sim.wave<sim.level().waves;++sim.wave)sim.launchWave();
            check(sim.zombies.size()==totals[day-4],"Roster size changed");
            for(auto& z:sim.zombies){
                drops+=z.carrier;
                check(z.row>=0 && z.row<5 && (z.swash || z.gull || sim.plank(z.row) || z.crew==Zombie::turret),"Pirate walking on water");
                if(day==5)check(z.path>=0 && z.path<5,"Missing seagull path");
            }
            check(drops==food[day-4],"Plant Food carrier count changed");
        }
        if(day==4){
            Game m=g;Zombie z{2,0,Game::cx(4)+1.23*Game::cell,270,0};
            z.pirate=z.egypt=true;z.crew=Zombie::roller;z.barrel=barrelHitpoints;m.zombies.push_back(z);
            m.plants[22]={Kind::spike,300};m.updateCombat(.016);
            check(m.plants[22].kind==Kind::none && m.zombies.size()==3 && !m.zombies[0].barrel &&
                    m.zombies[1].row==1 && m.zombies[2].row==3,"Spikeweed did not split a barrel");
        }
        if(day==5){
            Game miss=g;miss.time=10;miss.spawnTimer=0;miss.deckReplay=true;
            for(int frames=0;frames<60*420 && miss.scene==Scene::lawn;++frames)miss.tick(1./60);
            check(miss.scene==Scene::lost && miss.galleryScore==0,"Cannon challenge failed to enforce minimum score");
        }
        if(day==7){
            Game m=g;int q=0;
            Zombie z{2,0,Game::cx(7),270,0};z.pirate=z.egypt=true;z.id=++m.nextId;
            m.setupCrew(z,14,q,0);z.cool=0;m.zombies.push_back(z);
            m.plants[0]={Kind::flower,300};m.updateCombat(.016);
            check(m.zombies.size()==2 && m.zombies.back().perch==0,"Captain missing parrot");
            for(int tick=0;tick<1200 && m.plants[0].kind!=Kind::none;++tick)m.updateCombat(1./60);
            check(m.plants[0].kind==Kind::none,"Parrot could not steal plant");
        }
        if(day==8){
            Game m=g;
            Zombie z{0,0,Game::cx(4),270,0};z.pirate=z.egypt=true;
            m.zombies.push_back(z);m.plants[4]={Kind::bean,300};
            m.springStep(4,true); // Plant Food waits for its launch frame.
            check(!m.zombies.front().hang,"Spring Bean jumped too early");
            m.plants[4].boost=beanJump+.01;m.springStep(4,true);
            check(m.zombies.front().hang>0,"Spring Bean did not launch");
            m.updateCombat(beanKnockbackTime+.01);
            check(m.zombies.empty(),"Spring Bean did not send pirate into the sea");
        }
        if(day==10){
            Game m=g;
            for(int i=0;i<64;++i){
                m.beltWait=0;m.updateBelt(.016);
                check(m.packetCount==1 && std::any_of(std::begin(seaSeeds),std::end(seaSeeds),
                    [&](const auto& seed){return seed.id==m.packetOrder[0];}),"Incorrect finale packet");
                m.removePacket(0);
            }
        }
        g.time=10;g.spawnTimer=0;g.random.seed(491+day);
        if(day!=5)for(int t=0;t<45;++t)if(t%9<5){
            auto k=std::array{Kind::flower,Kind::kernel,Kind::repeater,Kind::snap,Kind::spike}[t%9];
            g.plants[t]={k,300,.2,0,22};
        }
        bool sample=false;
        for(int i=0;i<60*900 && g.scene==Scene::lawn;++i){
            g.tick(1./60);
            if(day==5 && i%6==0)for(int r=0;r<5;++r){
                int tile=r*9+3;
                if(g.plants[tile].timer>0)continue;
                for(const auto& z:g.zombies)if(z.hp>0 && z.x>Game::cx(4) && z.x<Game::cx(7)+55 &&
                    std::abs(Game::cy(z.row*9)-z.airY-Game::cy(tile))<31){g.place(tile);break;}
            }
            if(!sample && day==5 && !g.coconuts.empty() && g.coconuts[0].age>.12){
                shot(L"pirate5-cannon.png");sample=true;
            }
            if(!sample && day==10 && g.wave>=20 && g.waveAge>5){shot(L"pirate10-wave.png");sample=true;}
            if(!sample && day!=5 && day!=10)for(auto& z:g.zombies)if(z.x<925 && z.x>665 && !z.flash &&
                    (day==4?z.crew==Zombie::roller:z.crew==Zombie::captain || z.crew==Zombie::turret)){
                shot((L"pirate"+std::to_wstring(day)+L"-crew.png").c_str());sample=true;break;
            }
        }
        std::cout<<g.wave+1<<" waves, "<<g.defeated<<" defeated, "<<g.galleryScore<<" points, "<<g.shotsFired<<" shots"<<std::endl;
        if(g.scene!=Scene::pickup)shot(L"pirate-failure.png");
        check(g.scene==Scene::pickup,"Failed Pirate Seas defense");
        g.tick(1.5);g.takePrize();g.tick(Game::revealDuration+.01);
        check(g.scene==Scene::reward && g.profile.pirateCleared==day,"Missing Pirate Seas reward");
        if(g.deckReward()>=0)check(g.earnedPlant(g.deckReward()),"Seed locked after win");
        shot((L"pirate"+std::to_wstring(day)+L"-reward.png").c_str());
        if(day==9){
            for(unsigned i=0;i<std::size(seaNote);++i){
                check(g.readingNote() && g.lines==i,"Missing note dialogue");g.rewardNext();
            }
        }else g.rewardNext();
        if(day==10){
            check(g.finalTalk && g.scene==Scene::story,"Missing final scene");
            for(unsigned i=0;i<std::size(seaOutro);++i){
                g.tick(1.7);if(!i)shot(L"pirate10-outro.png");g.nextLine();
            }
        }
        check(g.scene==Scene::map && file.write(g.profile,previous),"Return to map or write failure");
        g.profile=file.read();check(g.profile.pirateCleared==day,"Lost pirate progress");
    }
    v.openAtlas(Scene::title);v.focusWorld(1,false);
    v.visitNode(v.dayNode(10));g.finishMovie();
    check(g.deckReplay && g.beltDay() && g.scene==Scene::lawn,"Finale replay unavailable");
    v.openAtlas(Scene::title);v.focusWorld(1,false);
