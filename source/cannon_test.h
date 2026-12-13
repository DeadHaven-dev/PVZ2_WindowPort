// Included in verifyPirate. Fire only through the normal lawn controls.
// Estimate intercepts from visible flocks. No ammunition or score overrides.
    {
        // The previous checks wrote directly through SaveFile. Match the view's
        // last-saved snapshot before keyboard navigation starts syncing it.
        v.saved=g.profile=file.read();
        Profile original=g.profile;
        auto aim=[&](){
            if(!g.coconuts.empty() || g.zombies.empty())return;
            for(int i=0;i<5;++i)if(g.plants[9*i+3].motion>0)return;
            std::vector<Zombie> flight;
            for(auto z:g.zombies)if(z.hp>0 && z.path>=0 && z.x<1120){
                double delay=cocoShot+std::max(0.,z.x-Game::cx(3))/(Game::boardUnit*1000+g.course().speed);
                g.followCurve(z,delay);
                if(z.hp>0)flight.push_back(z);
            }
            auto y=[](const auto& z){return Game::cy(z.row*9)-z.airY;};
            int best=0,chosen=-1;
            for(int i=0;i<5;++i){
                int tile=9*i+3;
                if(g.plants[tile].timer>0)continue;
                double line=Game::cy(tile);
                const Zombie* lead=nullptr;
                for(auto& z:flight)if(z.x>=Game::cx(3) && z.x<Game::cx(8)+40 && std::abs(y(z)-line)<43 &&
                    (!lead || z.x<lead->x))lead=&z;
                if(!lead)continue;
                int count=0;
                for(auto& z:flight)if(std::abs(z.x-lead->x)<Game::cell*1.5 && std::abs(y(z)-line)<Game::lane*1.5)++count;
                if(count>best && (count>=4 || lead->x<Game::cx(5)+35 || int(flight.size())==count)){
                    best=count;chosen=tile;
                }
            }
            if(chosen>=0)g.place(chosen);
        };
        for(int round=0;round<3;++round){
            previous=g.profile;
            v.openAtlas(Scene::title);v.focusWorld(1,false);
            check(v.hasCannons() && v.medals()==round && v.worldHit(v.cannonBox().X+25,705)==View::cannonMap,"Missing Cannons shortcut");
            v.worldKey('C');
            check(v.atlas.selected>=0 && v.region().nodes[v.atlas.selected].sideStage==Game::cannonStage+round,"Shortcut did not find next medal");
            if(round==0){
                shot(L"cannon-preview.png");
                int target=v.atlas.selected;
                v.worldAction(View::mapClose);
                shot(L"cannon-map.png");
                auto& n=v.region().nodes[target];auto p=v.mapPosition(n.x,n.y);
                check(v.worldHit(p.X,p.Y-15)==View::nodeBase+target,"Medal hit area");
                v.visitNode(target);
            }
            v.worldKey(VK_RETURN);
            check(g.scene==Scene::loading && g.cannonChallenge() && !g.deckReplay,"Challenge did not load");
            g.finishMovie();
            if(round<2)for(int i=0;i<2;++i){
                g.tick(1.65);
                check(g.scene==Scene::story && g.egyptLine().text==cannonTalk[round*2+i],"Wrong challenge dialogue");
                if(!round && !i){
                    shot(L"cannon-intro.png");
                    check(v.cachedLine.first==cannonTalk[0] && v.cachedLine.second,"Stale finale speech bubble");
                }
                g.nextLine();
            }
            check(g.scene==Scene::lawn && g.noPackets() && g.level().waves==12+round*4 && !g.cannonLesson(),"Wrong challenge board");
            check(g.musicMode()==2 && !g.powersEnabled() && !g.hasFood(),"Wrong challenge rules");
            if(!round){
                Game miss=g;
                for(int f=0;f<36000 && miss.scene==Scene::lawn;++f)miss.tick(1./60);
                check(miss.scene==Scene::lost && !miss.profile.medal(0),"Challenge no-shot run did not finish");
            }
            g.random.seed(193+round);
            for(int f=0;f<36000 && g.scene==Scene::lawn;++f){
                g.tick(1./60);
                if(f%6==0 && g.openingPhase()==3)aim();
                if(round==2 && g.wave==15 && g.waveAge>1.5 && g.waveAge<1.518)shot(L"cannon-expert.png");
            }
            std::cout<<"Cannons Away "<<round+1<<"  "<<g.galleryScore<<" / "<<g.course().target<<", "<<g.shotsFired<<" shots"<<std::endl;
            check(g.scene==Scene::pickup && g.galleryScore>=g.course().target && !g.bagPrize(),"Challenge target missed");
            g.tick(1.5);g.takePrize();g.tick(Game::revealDuration+.01);
            check(g.scene==Scene::reward && g.profile.medal(round) && g.newRecord && g.profile.pirateCleared==10,"Medal not awarded");
            if(round==2)shot(L"cannon-medal.png");
            g.rewardNext();
            if(round==2)for(int i=0;i<3;++i){
                g.tick(1.65);
                check(g.scene==Scene::story && g.egyptLine().text==cannonTalk[4+i],"Missing cannon outro");
                g.nextLine();
            }
            check(g.scene==Scene::map,"Challenge transition");v.sync();check(!v.failedSave,"Challenge save");
            g.profile=file.read();
            check(g.profile.cannonBest[round]==g.galleryScore && g.profile.pirateCleared==10 &&
                  g.profile.pirateKeys==original.pirateKeys && g.profile.starCount()==original.starCount() &&
                  g.profile.coins==original.coins,"Medal changed main route or currency");
        }
        Profile stale=original;
        stale.assist=true;check(file.write(stale,original) && stale.cannonBest==g.profile.cannonBest && stale.assist,"Old window lost medals");
        auto restore=stale;restore.assist=false;
        check(file.write(restore,stale),"Assist preference restore");
        v.openAtlas(Scene::title);
        v.bookAction(View::bookOpen);v.bookAction(View::bookTab+2);v.bookAction(View::bookEntry+2);
        check(v.hasUpgrade(2) && v.book.path()==5,"Medal bonus missing from Almanac");
        shot(L"cannon-bonus.png");v.bookAction(View::bookLocate);
        check(v.atlas.world==1 && v.atlas.selected<0 && v.medals()==3,"Almanac branch route");
        shot(L"cannon-complete.png");
        g.start(Game::cannonStage);
        check(g.deckReplay && !g.bagPrize() && !g.cannonLesson(),"Replay challenge leaked Day 5");
        g.recordScore();check(!g.newRecord && g.profile.cannonBest[0]>0,"Lost best score on replay");
        for(bool on:{false,true}){
            Game dig;dig.profile=g.profile;dig.profile.gardenUpgrades=on;dig.start(Game::pirateStage);
            dig.time=10;dig.sun=200;dig.select(Kind::pea);dig.place(0);
            int bank=dig.sun;
            check(dig.plants[0].sunSpent==100,"Wrong paid cost");
            dig.select(Kind::shovel);dig.place(0);
            check(dig.plants[0].kind==Kind::none && dig.sun==bank+(on?25:0),"Shovel Bonus did not follow the garden setting");
            dig.plants[0]={Kind::mine,300};bank=dig.sun;
            dig.select(Kind::shovel);dig.place(0);
            check(dig.sun==bank,"Free plant generated refund");
            dig.plants[0]={Kind::pea,300};dig.plants[0].sunSpent=100;dig.sun=maxSun-5;
            dig.select(Kind::shovel);dig.place(0);
            check(dig.sun==maxSun-(on?0:5),"Shovel overflow");
        }
    }
