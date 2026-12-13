// Included inside View. Practice runs on a copy of the entire seed chooser.
// Returning restores the seed order, wave rolls, drop clocks and player settings.
    std::unique_ptr<Game> beforePractice;
    enum class TrialPhase { showing, waiting, playing, complete };
    TrialPhase trialPhase{};
    double trialAge=0;
    bool trialButter=false;
    static constexpr int supportTile=28;
    bool canPractice() const {
        int i=game.pirateIndex();
        return game.scene==Scene::chooser && (i==1 || i==3 || i==6) &&
               game.earnedPlant(int(i==3?Kind::spike:Kind::kernel));
    }
    int practiceTile() const {return game.pirateIndex()==3?22:20;}
    RectF practiceTarget(bool butter=false) const {
        int t=butter?supportTile:practiceTile();
        auto p=onScreen(Game::cx(t),Game::cy(t));
        float w=Game::cell*fieldZoom(),h=Game::lane*fieldZoom();
        return {p.X-w*.5f,p.Y-h*.53f,w,h};
    }
    void leavePractice(){
        if(!beforePractice)return;
        game=std::move(*beforePractice);
        beforePractice.reset();focus=0;drag=down=false;pressed.reset();
        accumulator=0;last=Clock::now();
    }
    void startPractice(){
        if(!beforePractice){
            if(!canPractice())return;
            beforePractice=std::make_unique<Game>(game);
            beforePractice->cues.clear();
        }else game=*beforePractice;
        auto& m=game;
        m.scene=Scene::lawn;m.time=10;m.fast=false;m.cues.clear();
        // Each drill gets one action and one threat. Never start a wave or
        // roll rewards. The player's real bank stays in the chooser.
        m.rolledLoot=true;m.dropTimer=m.spawnTimer=60;m.deckPractice=true;trialButter=false;
        bool barrels=m.pirateIndex()==3, birds=m.pirateIndex()==1;
        int t=practiceTile();
        m.food=barrels?0:1;
        if(barrels){
            m.packetOrder[0]=int(Kind::spike);m.packetCount=1;
            m.sun=Game::seed(int(Kind::spike)).cost;m.cooldown[int(Kind::spike)]=0;
        }else{
            Kind k=birds?Kind::kernel:Kind::nut;
            m.plants[t]={k,double(Game::seed(int(k)).hp),20};
        }
        auto enemy=[&](int row,int col,int type){
            Zombie z{row,0,Game::cx(col),gameData::zombieHealth,0};
            z.egypt=z.pirate=true;z.id=++m.nextId;
            int raid=0;m.setupCrew(z,type,raid,0);
            z.gull=type==11;z.cool=0;m.beginWalk(z);m.zombies.push_back(z);
        };
        if(birds){enemy(1,6,11);enemy(2,7,11);enemy(3,6,11);}
        else enemy(barrels?2:1,barrels?6:7,barrels?12:14);
        if(!birds && !barrels){
            // Let the Captain claim the nut first, then offer a second response.
            m.updateCombat(1./60);
            m.plants[supportTile]={Kind::kernel,double(Game::seed(int(Kind::kernel)).hp),20};
        }
        trialPhase=TrialPhase::showing;trialAge=0;
        accumulator=0;last=Clock::now();
    }
    void playCounter(bool butter=false){
        if(!beforePractice || trialPhase!=TrialPhase::waiting)return;
        Kind tool=game.pirateIndex()==3?Kind::spike:Kind::food;
        int target=butter?supportTile:practiceTile();
        if(game.validTile(target,tool) && game.select(tool)){
            trialButter=butter;game.place(target);trialPhase=TrialPhase::playing;trialAge=0;
        }
    }
    void stepPractice(double dt){
        if(trialPhase==TrialPhase::waiting || trialPhase==TrialPhase::complete)return;
        game.tick(dt);trialAge+=dt;
        if(trialPhase==TrialPhase::showing){
            // Stop on the first target ring. The player can read at leisure.
            if(trialAge>=(game.pirateIndex()==6?1.2:.65))trialPhase=TrialPhase::waiting;
            return;
        }
        bool solved=game.pirateIndex()==1?game.zombies.empty():
                    game.pirateIndex()==3?std::none_of(game.zombies.begin(),game.zombies.end(),[](auto& z){return z.barrel>0;}):
                    game.plants[practiceTile()].kind==Kind::nut && (trialButter || game.plants[practiceTile()].shield>0) && std::none_of(game.zombies.begin(),game.zombies.end(),[](auto& z){return z.perch>=0;});
        if(solved && trialAge>=2.3)trialPhase=TrialPhase::complete;
        else if(trialAge>=8)startPractice();
    }
    std::vector<Button> practiceButtons() const {
        std::vector<Button> list{{Action::leavePractice,{724,680,258,61},L"Choose plants  (Esc)"},
                                 {Action::tryCounter,{42,680,195,61},L"Try again  (R)"}};
        if(trialPhase==TrialPhase::waiting)list.push_back({Action::playCounter,practiceTarget(),L""});
        if(trialPhase==TrialPhase::waiting && game.pirateIndex()==6)list.push_back({Action::butterCounter,practiceTarget(true),L""});
        return list;
    }
    void practiceHud(Graphics& g){
        bool barrels=game.pirateIndex()==3,birds=game.pirateIndex()==1;
        const wchar_t* heading=birds?L"Seagull Zombies":barrels?L"Barrel Rollers":L"The Captain's parrot";
        const wchar_t* tip;
        if(trialPhase==TrialPhase::complete)
            tip=birds?L"One leaf covered every lane. Butter knocks flying zombies down.":
                barrels?L"Spikeweed broke the barrel. Watch the two lanes beside it for Imps.":
                        trialButter?L"Butter stopped the parrot. Try feeding Wall-nut next time.":
                        L"Safe! Plant Food stopped the theft. Try feeding Kernel-pult next time.";
        else if(trialPhase==TrialPhase::playing)
            tip=birds?L"Watch the butter fly across the deck.":barrels?L"Watch what happens when the barrel hits the spikes.":trialButter?L"Watch the butter hit the parrot.":L"Watch the parrot let go of Wall-nut.";
        else tip=birds?L"Click Kernel-pult to spend one leaf on the whole flock.":
                barrels?L"Click the marked tile to plant Spikeweed ahead of the barrel.":
                        L"Spend one leaf. Click Wall-nut for armor or Kernel-pult for butter.";
        card(g,{123,5,778,105});
        fit(g,portraits[int(barrels?Kind::spike:birds?Kind::kernel:Kind::nut)],{146,19,96,76});
        title(g,std::wstring(L"Practice  \u00b7  ")+heading,{250,9,630,44},30);
        label(g,tip,{247,48,638,54},22,Color::White,true,StringAlignmentCenter,true);
        const wchar_t* key=trialPhase==TrialPhase::waiting?(game.pirateIndex()==6?L"Enter for armor   /   B for butter":L"Enter to try the counter"):
            trialPhase==TrialPhase::complete?L"Counter complete!":L"Practice";
        outlined(g,key,{242,679,476,61},27,Color::White);
    }
