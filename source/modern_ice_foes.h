// Inside Game. Actor actions run on the simulation clock, independent of rendering.
struct Snowball {
    double x;int c,r;double age=0;
    void draw(Paint& view)const{
        double f=age/hunterTime;
        view.pic("hunterBall",x+(cx(c)-x)*f-12,cy(r)-12-(hunterZ*(1-f)+4*hunterApex*f*(1-f))*.64,24,24);
    }
};
vector<Snowball> snowballs;
void iceTick(){
    erase_if(snowballs,[&](Snowball& s){
        if((s.age+=dt)<hunterTime)return false;
        auto p=at(s.c,s.r);
        if(p&&p->ice>0)p->ice=min(double(iceHP),p->ice+hunterHeal);
        else freezePlant(s.c,s.r);
        effects.push_back({"hunterHit/animation",cx(s.c),cy(s.r)+12});
        audio.play("Play_Zomb_IceAge_Hunter_Impact");return true;
    });
}
void initIceEnemy(Enemy& e){
    if(e.b->id=="iceage_hunter")e.skill=roll(iceTimeBeforeFirstMin,iceTimeBeforeFirstMax);
    if(e.b->id=="iceage_dodo"){e.skill=iceInitialSetRandomChanceForJump;e.smashColumn=10;}
}
void iceCues(const Enemy& e,double before,double after){
    auto play=[&](const auto& cues){
        auto key=e.key();string_view clip(key);clip.remove_prefix(e.b->id.size()+1);
        double len=duration(key),t=fmod(max(0.,before),len),end=t+after-before;
        for(auto& cue:cues)if(clip==cue.clip&&((t<=cue.time&&cue.time<end)||cue.time+len<end))audio.play(cue.event);
    };
    const auto& id=e.b->id;
    if(id=="iceage_hunter")play(iceage_hunterCues);
    else if(id=="iceage_gargantuar")play(iceage_gargantuarCues);
    else if(id=="iceage_weaselhoarder")play(iceage_weaselhoarderCues);
    else if(id=="iceage_weasel")play(iceage_weaselCues);
    else if(id=="iceage_troglobite")play(iceage_troglobiteCues);
    else if(id=="iceage_dodo")play(iceage_dodoCues);
}
// Only move a contiguous run of blocks. A gap lets the Troglobite advance first.
void moveCube(Enemy& e){
    if(e.landing<=0)return;
    e.landing=max(0.,e.landing-dt);
    e.x=e.impTo+(e.impFrom-e.impTo)*e.landing/icePushTime;
}
bool iceSlider(int c,int r)const{
    return any_of(tilesOnBoard.begin(),tilesOnBoard.end(),[&](auto& t){
        return t.c==c&&t.r==r&&t.id.starts_with("slider");
    });
}
bool pushBlocks(Enemy& e,bool move){
    int first=min(8,int(round((e.x-cx(0))/cw))-1);
    if(first<0||e.x-cx(first)>cw*1.04)return false;
    int c=first;
    auto block=[&](int col)->Enemy*{
        for(auto& z:enemies)if(z.cube>0&&!z.dead&&z.row==e.row&&abs(z.x-cx(col))<cw*.4)return &z;
        return nullptr;
    };
    for(;c>=0;--c){
        auto p=at(c,e.row);
        if(!(p&&p->ice>0)&&!block(c))break;
    }
    if(c==first)return false;
    if(!move)return true;
    auto target=c>=0?at(c,e.row):nullptr;
    // Unmovable tiles stop the chain. Break the leading shell on impact
    // so a slide or a protected plant cannot trap the whole wave.
    if(c>=0&&(iceSlider(c,e.row)||stone(c,e.row)||(target&&(target->k==3||target->burst>0)))){
        if(auto z=block(c+1))hurt(*z,z->cube);
        else thaw(c+1,e.row);
        return true;
    }
    if(target){target->hp=0;if(target->guarded)finish(false);}
    for(int i=c+1;i<=first;++i){
        if(auto z=block(i)){
            if(i==0){hurt(*z,z->cube);break;}
            z->impFrom=z->x;z->impTo=cx(i-1);z->landing=icePushTime;
        }else if(auto p=at(i,e.row)){
            if(!i){p->hp=0;break;}
            --p->c;
        }
    }
    return true;
}
bool iceDodo(Enemy& e){
    if(e.action.starts_with("fly_")){
        double f=min(1.,e.time/duration(e.key()));
        if(e.action=="fly_loop")e.x=e.impFrom+(e.impTo-e.impFrom)*f;
        if(f>=1){
            if(e.action=="fly_start")e.perform("fly_loop");
            else if(e.action=="fly_loop")e.perform("fly_end");
            else{e.perform("");e.skill=iceLandedResetRandomChanceForJump;}
        }
        return true;
    }
    e.skill+=dt; // This is a chance per grid square, not a countdown.
    if(e.eating)return false;
    int c=int(floor((e.x-cx(0))/cw+.05));
    // Forced flights check for an obstacle independently of the chance roll.
    bool entered=c>=0&&c<9&&c<e.smashColumn;
    if(!entered&&boardX(e.x)>=e.dodoRollX)return false;
    auto over=[&](int col){
        if(iceSlider(col,e.row))return true;
        if(auto p=at(col,e.row))return find(std::begin(dodoOver),std::end(dodoOver),seeds[p->k].id)!=std::end(dodoOver);
        return false;
    };
    int n=0;
    if(entered){
        e.smashColumn=c;
        while(n<iceMaximumGridSquaresToFlyOver&&c>=n&&over(c-n))++n;
    }
    if(n){
        e.impTo=cx(max(-1,c-n))+.35*cw;
    }else{
        // 13.6.3 ARM64 0x17aef44, 0x17afd1c. The first roll is strictly
        // past board X 744. A miss advances the threshold by one tile.
        if(boardX(e.x)>=e.dodoRollX)return false;
        if(roll(0,1)>=e.skill){
            e.dodoRollX-=64;
            e.skill+=iceAddRandomChanceForJumpPerGridWalked;
            return false;
        }
        n=iceMinRandomGridSquaresToFlyOver+pick(iceMaxRandomGridSquaresToFlyOver-iceMinRandomGridSquaresToFlyOver+1);
        if(n<iceMaximumGridSquaresToFlyOver&&c>=n&&over(c-n))++n;
        e.impTo=e.x-n*cw;
    }
    // Landing consumes the flight's last grid crossing (0x17b0600).
    e.dodoRollX=int(boardX(e.impTo))-64;
    e.smashColumn=c-n;
    e.impFrom=e.x;e.perform("fly_start");
    return true;
}
bool iceAction(Enemy& e){
    const auto& id=e.b->id;
    double before=e.time-dt;
    if(id=="iceage_gargantuar"&&!e.action.empty()){
        bool smash=e.action=="eat"||e.action=="smash_left";
        double span=smash?duration("iceage_gargantuar/eat")+duration("iceage_gargantuar/smash_left"):
                          duration("iceage_gargantuar/fire")+duration("iceage_gargantuar/cannon_fire");
        e.time=before+dt*span/(smash?iceSmashDuration:iceThrowImpDuration);
    }
    iceCues(e,before,e.time);
    if(id=="iceage_dodo")return iceDodo(e);
    if(id=="iceage_imp"&&e.action=="fly"){
        double f=min(1.,e.time/e.landing);
        e.x=e.impFrom+(e.impTo-e.impFrom)*f;
        if(f>=1)e.perform("land");
        return true;
    }
    if(id=="iceage_gargantuar"){
        if(!e.action.empty()){
            if(e.time>=duration(e.key())){
                if(e.action=="eat"){
                    if(auto p=at(e.smashColumn,e.row);p&&p->burst<=0){
                        p->hp-=iceSmashDamage;
                        if(p->guarded&&p->hp<=0)finish(false);
                    }
                    e.perform("smash_left");
                }else if(e.action=="fire"){
                    e.perform("cannon_fire");++e.shotsFired;++e.impsPending;
                }else e.perform("");
            }
            return true;
        }
        if(e.shotsFired<int(std::size(iceThrowHP))&&e.hp<=e.b->hp*iceThrowHP[e.shotsFired]&&
           e.x>leftX+(iceMinPosXThrowImp-200)*cw/64){
            e.perform("fire");return true;
        }
    }
    if(id=="iceage_hunter"){
        if(e.action=="throw"){
            if(!e.acted&&e.time>=lookup(e.key())->release()){
                e.acted=true;snowballs.push_back({e.x+hunterX*.64,e.smashColumn,e.row});
            }
            if(e.time>=duration(e.key())){
                e.perform("");
                if(++e.shotsFired==iceSnowballsPerBarrage){
                    e.shotsFired=0;e.skill=roll(iceTimeBetweenBarragesMin,iceTimeBetweenBarragesMax);
                }else e.skill=roll(iceTimeBetweenMin,iceTimeBetweenMax);
            }
            return true;
        }
        if(!e.eating&&e.skill<=0){
            double best=(iceFarAttackRange+.5)*cw;
            int c=-1;
            for(auto& p:plants)if(p.hp>0&&p.r==e.row&&p.ice<=0){
                double d=e.x-cx(p.c);
                if(d>=(iceNearAttackRange-.5)*cw&&d<best){best=d;c=p.c;}
            }
            if(c>=0){e.smashColumn=c;e.perform("throw");return true;}
            e.skill=.25;
        }
    }
    if(id=="iceage_troglobite"){
        if(!e.released&&e.x<=1215){
            audio.play("Play_Zombie_Troglobite_Walk_VO");
            e.released=true;++e.impsPending;return true;
        }
        if(e.action=="push"){
            if(!e.acted&&e.time>=lookup(e.key())->release()){e.acted=true;pushBlocks(e,true);}
            if(e.time>=duration(e.key()))e.perform("");
            return true;
        }
        if(pushBlocks(e,false)){e.perform("push");return true;}
    }
    if(id=="iceage_weaselhoarder"){
        if(!e.released&&e.hp<=e.b->hp*iceChickeningHealthPercentage){
            e.released=true;e.perform("weasel_attack");
            e.chickTimer=lookup(e.key())->release();
            e.skill=e.chickTimer+iceChickeningDuration+roll(-iceChickeningDurationVariance,iceChickeningDurationVariance);
        }
        if(e.released&&e.skill>0&&(e.chickTimer-=dt)<=0){
            ++e.impsPending;
            e.chickTimer+=iceChickeningInterval+roll(-iceChickeningIntervalVariance,iceChickeningIntervalVariance);
        }
        if(e.action=="weasel_attack"){
            if(e.time>=duration(e.key()))e.perform("");
            return true;
        }
    }
    return false;
}
// Spawn only after the enemy iteration, because spawn() can reallocate enemies.
void iceRelease(size_t i){
    const auto& id=enemies[i].b->id;
    double x=enemies[i].x;int r=enemies[i].row;
    if(id=="iceage_troglobite"){
        for(int c=min(8,int(round((x-cx(0))/cw))-1),n=0;c>=0&&n<(enemies[i].blocks?enemies[i].blocks:iceNumberOfIceblocksToSpawnWith);--c,++n){
            if(at(c,r)||stone(c,r)||iceSlider(c,r)||cubeAt(c,r))break;
            spawn("iceage_imp",r,cx(c));auto& imp=enemies.back();
            imp.perform("iceblock");imp.cube=impCubeHP;
        }
    }else if(id=="iceage_weaselhoarder"){
        spawn("iceage_weasel",clamp(r+pick(3)-1,0,4),x);
        audio.play("Play_WeaselAction");
    }else if(id=="iceage_gargantuar"){
        double from=x+iceImpX*.64;
        spawn("iceage_imp",r,from);
        auto& imp=enemies.back();imp.perform("fly");
        imp.impFrom=from;imp.impTo=cx(iceImpTargetColumn);imp.impY=iceImpZ*.64;
        imp.impHeight=iceImpApex*.64;imp.landing=iceImpFlightTime;
    }
}
