#pragma once

static void verifyPyramid(){
    int patterns=0,visited=0,boards=0,types=0;
    for(int round:{1,2,3,4,5,9,10,14,15,19,20,50}){
        for(int trial=0;trial<200;++trial){
            PyramidBoard p;p.generate(round,trial*6187u+1,6);++boards;
            int flags=p.level.waves/p.interval;
            check(flags>=1 && flags<=(round<3?1:round<5?2:round<10?3:4),"Pyramid flag tier");
            patterns|=1<<flags;
            check(flags==1?p.interval==12:flags==2?p.interval>=10 && p.interval<=12:p.interval>=8 && p.interval<=10,"Pyramid flags");
            int mask=0;
            for(int i:p.pool)mask|=1<<i;
            types|=mask;
            check(std::popcount(unsigned(mask))==5 && (mask&1),"Wrong Pyramid zombie pool");
            check(p.waves.size()==p.extras.size() && p.enemies.size()==p.entries.size(),"Mismatched Pyramid table lengths");
            check(p.graves.size()<=std::min(35,3*round),"Tomb count");
            unsigned long long used=0;
            for(int t:p.graves){
                check(t>=0 && t<45 && t%9 && !(used&(1ull<<t)),"Illegal or repeated grave");
                used|=1ull<<t;
            }
            int storms=0,carriers=0;
            for(int w=0;w<p.level.waves;++w){
                auto row=p.waves[w];auto event=p.extras[w];
                check(row.count>0 && row.first+row.count<=p.enemies.size(),"Empty generated wave");
                bool flag=(w+1)%p.interval==0;
                check((p.enemies[row.first].armor==3)==flag,"Flag position");
                int budget=100+w*(30+5*round),food=0;
                if(flag)budget=budget*5/2;
                for(int i=row.first+int(flag);i<row.first+row.count;++i){
                    auto z=p.enemies[i];auto details=p.entries[i];
                    bool found=false;
                    for(int index:p.pool){
                        auto spec=doomTypes[index];
                        if(spec.armor==z.armor && spec.ra==z.ra){
                            found=true;budget-=spec.cost;
                            check(details.width==spec.width,"Generated spawn width");
                            break;
                        }
                    }
                    check(found,"Unannounced Pyramid zombie");
                    food+=int(details.carriesFood);
                }
                check(budget>=0 && budget<100 && food==event.food,"Wrong Pyramid budget or Plant Food");
                if(flag && round<20)check(food>=1,"No carrier on flag wave");
                carriers+=food;
                if(event.storm){
                    ++storms;
                    check(w>=4 && event.group>=2 && event.group<=5 && event.interval==2 &&
                          event.low<=event.high && event.high<=9 && event.storm<=15,"Generated storm bounds");
                }
                ++visited;
            }
            check(storms<=flags*3 && (!storms || p.extras.back().storm),"Missing Pyramid final storm");
            check(carriers<=flags*(round<10?4:round<15?3:round<20?2:1),"Excess Plant Food");
        }
    }
    check(types==255 && patterns==30,"Not all Pyramid layouts reachable");
    std::cout<<"Pyramid of Doom: "<<boards<<" boards, "<<visited<<" waves, all 8 types and 4 flag patterns.\n";

    const auto path=std::filesystem::temp_directory_path()/(L"pvz2-pyramid-"+std::to_wstring(GetCurrentProcessId())+L".dat");
    SaveFile file(path);
    {std::ofstream f(path);f<<"PVZ2-T1 4 1 1 8060 1 1 11 0 0 0 0 0 0 1 0 0\n";}
    Game g;g.profile=file.read();
    auto& r=g.profile.run;
    auto speak=[&](){for(int i=0;i<20 && g.hall.dialogue;++i)g.speakNext();check(!g.hall.dialogue,"Dialogue stuck");};
    g.openPyramid();
    check(r.state==PyramidRun::idle && g.hall.dialogue==PyramidRun::welcome,"Pyramid introduction");
    speak();g.hallPrimary();speak();
    check(r.state==PyramidRun::draft && r.lives==3 && r.deck==7 && g.hall.cards.size()==4,"Opening draft");
    auto cards=g.hall.cards;
    check(file.write(g.profile,file.read()),"Draft save");
    g.profile=file.read();g.openPyramid();
    check(cards==g.hall.cards,"Reload changed cards");
    int i=0;while(i<int(cards.size()) && cards[i]<0)++i;
    check(i<int(cards.size()),"Expected plant card");
    g.pickCard(i);g.hallPrimary();speak();g.hallPrimary();g.finishMovie();
    selectTestPlants(g);check(g.scene==Scene::chooser && g.requiredPackets()==4 && g.packetOrder[0]==1 && g.packetOrder[3]==cards[i],"Starting deck");
    auto stone=g.pyramid.graves;auto seed=r.seed;
    g.beginDefense();g.time=50;
    check(r.state==PyramidRun::active && g.level().waves==12,"Pyramid first attack");
    g.rollLoot();g.launchWave();check(g.zombies.size()==1,"Pyramid wave one");
    check(!g.buyFood() && !g.powersEnabled(),"Unrequested help in the Pyramid");
    g.profile.assist=true;
    g.buyFood();check(g.buyFood(),"First Plant Food purchase");
    auto gold=g.profile.coins;g.buyFood();g.buyFood();
    check(g.profile.coins==gold && g.food==1 && !g.confirmFood,"Repeated food purchase");
    g.startPower(0);g.startPower(0);check(g.activePower==0,"First power purchase");
    g.clearPower();gold=g.profile.coins;g.startPower(1);g.startPower(1);
    check(g.profile.coins==gold && g.activePower==-1 && g.pendingPower==-1,"Repeated power purchase");
    check(file.write(g.profile,file.read()),"Active save");
    g.profile=file.read();g.openPyramid();speak();
    check(r.lives==2 && r.state==PyramidRun::failed,"Interrupted game cost");
    g.hallPrimary();g.finishMovie();selectTestPlants(g);g.beginDefense();
    check(stone==g.pyramid.graves && seed==r.seed && g.food==0,"Retry changed board");
    g.mowers[2].used=true;g.food=2;g.time=40;g.wave=g.level().waves-1;g.spawned=1;
    g.tick(1./60);
    check(r.state==PyramidRun::cleared && r.record==1 && r.mowers==27 && r.leaves==2 && g.scene==Scene::pickup,"Round carry");
    for(i=0;i<145;++i)g.tick(1./60);
    check(g.scene==Scene::pyramidHall && g.hall.dialogue==PyramidRun::success,"First success speech");
    speak();g.hallPrimary();speak();
    check(r.round==2 && r.packets()==4,"New round deck");
    g.pickCard(0);g.hallPrimary();speak();
    bool missing=(r.mowers&4)==0;
    g.hallPrimary();g.finishMovie();selectTestPlants(g);g.beginDefense();
    check(g.mowers[2].used==missing && g.food>=2 && r.lives==2,"Carry into second level");
    for(int lives=1;lives>=0;--lives){
        g.time=50;g.zombies={{0,0,20,270,0,false,0,0,true}};g.mowers[0].used=true;
        g.tick(1./60);
        check(g.scene==Scene::pyramidHall && r.lives==lives,"Run lost wrong number of lives");
        speak();if(lives){g.hallPrimary();g.finishMovie();selectTestPlants(g);g.beginDefense();}
    }
    check(r.state==PyramidRun::over && r.payout()==100,"Final payout tier");
    check(file.write(g.profile,file.read()),"Final results save");
    auto old=file.read();gold=old.coins;
    g.hallPrimary();auto other=g.profile;
    check(file.write(g.profile,old) && file.write(other,old),"Concurrent payout write");
    auto loaded=file.read();
    check(loaded.coins==gold+100 && loaded.run.state==PyramidRun::idle && loaded.run.record==1,"Concurrent payout duplicated");
    std::error_code ec;std::filesystem::remove(path,ec);
    std::cout<<"Verified Pyramid draft, retry, mowers, Plant Food, one-purchase limits, lives and two-window payout.\n";
}

static void pyramidInterface(){
    verifyPyramid();
    auto temp=std::filesystem::temp_directory_path()/(L"pvz2-pyramid-play-"+std::to_wstring(GetCurrentProcessId())+L".dat");
    std::filesystem::remove(temp);
    View v(temp);auto& g=v.game;
    auto wnd=createWindow(GetModuleHandleW(nullptr),v);check(wnd!=nullptr,"No challenge test window");
    Player p{v,wnd};
    g.random.seed(1729);g.profile.cleared=4;g.profile.mapUnlocked=true;g.profile.egyptCleared=11;
    auto wide=[&](const wchar_t* path){v.sync();frame(v,std::filesystem::path(L"work")/path,1920,1080);};
    auto talk=[&](){for(int i=0;i<10 && g.hall.dialogue;++i)p.key(VK_RETURN);check(!g.hall.dialogue,"Challenge speech");};
    auto& r=g.profile.run;
    g.goHome();frame(v,{},1920,1080);
    v.openAtlas(Scene::title);wide(L"doom-map.png");p.key('P');
    check(g.scene==Scene::pyramidHall && g.hall.dialogue,"Pyramid map entry");
    wide(L"doom-talk.png");talk();wide(L"doom-intro.png");
    p.button(Action::doomGo);talk();g.tick(1);
    check(r.state==PyramidRun::draft,"Pyramid start button");
    auto cards=g.hall.cards;
    p.key(VK_ESCAPE);
    check(g.scene==Scene::map && v.save.read().run==r,"Save and quit");
    wide(L"doom-entrance.png");p.key('P');
    check(g.scene==Scene::pyramidHall && cards==g.hall.cards,"Pyramid resume");
    auto frames=[&](const char* title,int count){
        std::vector<double> samples;
        for(int i=0;i<count;++i){
            auto start=Clock::now();g.tick(1./60);v.compose(1920,1080);
            samples.push_back(std::chrono::duration<double,std::milli>(Clock::now()-start).count());
        }
        double first=samples.front();std::sort(samples.begin(),samples.end());
        std::cout<<title<<" first "<<first<<"ms median "<<samples[count/2]<<"ms p95 "<<samples[count*95/100]<<"ms max "<<samples.back()<<"ms.\n";
    };
    for(int n=1;n<=3;++n){
        talk();
        if(n==1)frames("Pyramid draft",55);
        g.tick(.95);
        check(r.round==n && r.state==PyramidRun::draft,"Next round");
        int choice=0;
        for(int plant:{7,4,6,5,3})if(auto iter=std::find(g.hall.cards.begin(),g.hall.cards.end(),plant);iter!=g.hall.cards.end()){
            choice=int(iter-g.hall.cards.begin());break;
        }
        if(n==1)p.button(Action(int(Action::doomCard0)+choice));else p.key('1'+choice);
        g.tick(.32);check(g.hall.choice==choice,"Clicked card");
        if(n==1)wide(L"doom-draft.png");
        p.button(Action::doomGo);talk();
        check(r.state==PyramidRun::ready,"Accept card");
        if(n==1){frames("Pyramid ready",50);wide(L"doom-ready.png");}
        auto deal=[&](){
            p.button(Action::doomGo);p.key(VK_RETURN);check(g.scene==Scene::chooser,"Challenge chooser");
            if(n==1)wide(L"doom-chooser.png");
            selectTestPlants(g);p.button(Action::plantNow);
            check(r.state==PyramidRun::active && g.scene==Scene::lawn,"Start challenge fight");
        };
        deal();
        if(n==1){
            p.key(VK_ESCAPE);p.button(Action::doomQuit);wide(L"doom-confirm.png");
            p.key(VK_ESCAPE);p.button(Action::resume);check(!g.paused && r.lives==3,"Cancel leave");
            p.key(VK_ESCAPE);p.button(Action::doomQuit);p.button(Action::doomConfirm);
            check(g.scene==Scene::map && r.lives==2,"Leave challenge");
            p.key('P');talk();wide(L"doom-retry.png");
            deal();
        }
        for(int tick=0;tick<60*900 && g.scene==Scene::lawn;++tick){
            if(g.openingPhase()==3 && tick%12==0)p.defendEgypt();
            g.tick(1./60);
            if(tick==60*98)wide((L"doom-play-"+std::to_wstring(n)+L".png").c_str());
        }
        std::cout<<"Challenge "<<n<<": wave "<<g.wave+1<<"/"<<g.level().waves<<" record "<<r.record<<" mowers "<<r.mowers<<" food "<<r.leaves<<" lives "<<r.lives<<"\n";
        check(r.state==PyramidRun::cleared && g.scene==Scene::pickup,"Challenge playthrough stalled");
        frame(v);for(int i=0;i<141;++i)g.tick(1./60);
        talk();check(g.scene==Scene::pyramidHall && r.record==n,"Challenge tally");
        if(n<3)p.button(Action::doomGo);
    }
    wide(L"doom-finish.png");p.button(Action::doomRetire);wide(L"doom-retire.png");
    auto old=g.profile.coins;p.button(Action::doomGo);
    check(r.state==PyramidRun::idle && r.record==3 && g.profile.coins==old+600 && v.save.read().coins==old+600,"Retire");
    DestroyWindow(wnd);std::filesystem::remove(temp);
    std::cout<<"Challenge Zone interface, 3 fights, exit/retry, milestone and 600 coin retirement verified.\n";
}

