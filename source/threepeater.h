// Threepeater shoots one straight pea and two with vertical velocity.
// In the Android binary, 0x412a88 builds each salvo and 0x412dfc
// decelerates only the two unpowered side peas.
    void fireThree(int tile,bool boosted,int n=0){
        constexpr double speed=gameData::threeSpeed*boardUnit;
        const double x=cx(tile)+20;
        const int row=tile/9;
        if(boosted){
            int turn=(5*n)%160;
            double a=std::min(turn,160-turn)*3.141592653589793/180.;
            for(int side:{-1,1})peas.push_back({row,x,false,0,speed*std::cos(a),side*gameData::threeSpeed*rowUnit*std::sin(a)});
        }else{
            for(int side:{-1,1})if(active(row+side))
                peas.push_back({row,x,false,0,speed,side*200.*rowUnit,side*25.*rowUnit,true});
            cues.push_back(Cue::shot);
        }
        peas.push_back({row,x,false,0,speed});
    }
    void threeAttackStep(int tile,double previous){
        using namespace gameData;
        auto& p=plants[tile];
        constexpr double release=threeAttackDuration-threeFire/30.;
        if(previous>release+1e-8 && p.motion<=release+1e-8)fireThree(tile,false);
        if(p.timer>0)return;
        for(int s:{0,-9,9})if(tile+s>=0 && tile+s<45 && (nearestWalker(tile+s) || graveAhead(tile+s))){
            p.motion=threeAttackDuration;
            p.timer=jitter(threeMin,threeMax);return;
        }
    }
    double threeBarrage(int tile){
        auto& p=plants[tile];
        // The first three peas follow the 60 ms timer at 0x41257c.
        while((p.released+1)*.06<=std::min(p.boost+1e-7,gameData::threeTime))
            fireThree(tile,true,++p.released);
        return gameData::threeTime;
    }
    static void steer(Pea& p,double dt){
        double y=cy(p.row*9)+p.offset;
        double next=p.dy;
        if(p.curve)next=std::copysign(std::max(0.,std::abs(p.dy)-350.*rowUnit*dt),p.dy);
        y+=(p.dy+next)*.5*dt;p.dy=next;
        if(y<top-14 || y>=top+5*lane+14){p.x=2000;return;}
        p.row=std::clamp(int((y-top)/lane),0,4);
        p.offset=y-cy(p.row*9);
    }

