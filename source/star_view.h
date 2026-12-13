    void goalTiles(int row,double cy){
        using Goal=Game::Goal;
        const auto& o=game.objective;
        if(game.target(Goal::flowers)){
            int id=goalFlowersIdle;double t=game.time;bool loop=true;
            if(o.flowersAt>=0){
                t=game.defenseAge-o.flowersAt+std::max(0.,game.rewardAge);
                bool fail=game.goalFailed(Goal::flowers);
                double change=fail?goalFlowersFailDuration:goalFlowersWinDuration;
                if(t>=change){t-=change;id=fail?goalFlowersFailIdle:goalFlowersWinIdle;}
                else {id=fail?goalFlowersFail:goalFlowersWin;loop=false;}
            }else if(o.warning){
                t=game.defenseAge-o.warningAt;
                if(t>=goalFlowersZombiesDuration){t-=goalFlowersZombiesDuration;id=goalFlowersZombiesIdle;}
                else {id=goalFlowersZombies;loop=false;}
            }
            actor(id,t,game.flowerLine(),cy+47,false,.9,loop);
        }
        int n=game.target(Goal::mold);
        for(int col=0;col<n;++col){
            int tile=row*9+col;
            bool alt=tile%2!=0;
            bool win=game.goalReached(Goal::mold);
            int id=alt?(win?goalMoldAltWin:goalMoldAltIdle):(win?goalMoldWin:goalMoldIdle);
            actor(id,win?game.rewardAge:game.time+tile*.17,Game::cx(tile),cy+(alt?27:40),false,.95,!win);
        }
    }
    void checkGoals(Graphics& g,bool awarding){
        float x=awarding?389.f:695.f,y=awarding?308.f:119.f,w=awarding?447.f:319.f;
        if(!awarding){
            float h=63.f+60*game.goals().size();
            card(g,{x,y,w,h});
            title(g,starAdvice[3],{x+8,y+10,w-16,36},24);
            y+=44;
        }
        for(const auto& spec:game.goals()){
            int icon=awarding?(game.goalFailed(spec.type)?goalFail:goalSuccess):emptyStar;
            fit(g,icon,{x+19,y+14,31,31});
            label(g,spec.text,{x+58,y,w-73,60},awarding?24:20,
                  awarding?Color(255,53,43,27):Color::White,true,StringAlignmentNear,true);
            y+=60;
        }
    }
    void goalMeters(Graphics& g){
        using Goal=Game::Goal;
        int slot=0;
        for(auto spec:game.goals()){
            int icon;
            auto k=spec.type;
            switch(k){
            case Goal::spent:icon=goalSpent;break;
            case Goal::produced:icon=goalMade;break;
            case Goal::capacity:icon=goalPlant;break;
            case Goal::lost:icon=goalLoss;break;
            case Goal::hold:icon=goalHold;break;
            case Goal::combo:icon=goalZombie;break;
            default:continue;
            }
            float expand=std::min(62.f,fieldShift()*.52f);
            float x=slot++?568.f:171.f-expand;
            float w=105.f+expand;
            buttonSkin(g,goalBack,{x,10,w,45});
            bool reached=game.goalReached(k),failed=game.goalFailed(k);
            fit(g,failed?goalFail:reached?goalSuccess:icon,{x+4,13,34,37});
            int n=game.score(k);
            if(k==Goal::hold || k==Goal::produced)n=std::max(0,spec.amount-n);
            if(k==Goal::hold && reached)n=0;
            std::wstring value=std::to_wstring(n);
            if(k==Goal::hold)value+=L"s";
            if(k==Goal::combo || k==Goal::lost || k==Goal::capacity || (k==Goal::spent && expand>38))
                value+=L"/"+std::to_wstring(spec.amount);
            label(g,value,{x+38,10,w-41,43},value.size()>6?19:24,
                  failed?Color(255,255,116,92):reached?Color(255,177,248,100):Color::White);
            if(k==Goal::combo && !failed && !reached && !game.objective.kills.empty()){
                float width=w-42;
                for(auto t:game.objective.kills){
                    float part=std::clamp(float((game.defenseAge-t)/spec.seconds),0.f,1.f);
                    overlay(goalTick,{x+38+(1-part)*width,49,4,11},false);
                }
            }
        }
    }
