// Inside Game. All attack markers and cooldowns are simulation seconds.
void initLostEnemy(Enemy& e){
    auto& id=e.b->id;
    if(id=="lostcity_lostpilot")e.perform("hang_drop");
    if(id=="lostcity_relichunter"){
        e.x=cx(lostMinLandingColumn+pick(lostMaxLandingColumn-lostMinLandingColumn+1));
        e.perform("swing success");
    }
    if(id=="lostcity_crystalskull")e.skill=0;
}
void lostCues(const Enemy& e,double before,double after){
    auto play=[&](const auto& cues){
        auto key=e.key();string_view clip(key);clip.remove_prefix(e.b->id.size()+1);
        double len=duration(key),t=fmod(max(0.,before),len),end=t+after-before;
        for(auto& cue:cues)if(clip==cue.clip&&((t<=cue.time&&cue.time<end)||cue.time+len<end))audio.play(cue.event);
    };
    auto& id=e.b->id;
    if(id=="lostcity_bug")play(lostcity_bugCues);
    else if(id=="lostcity_excavator")play(lostcity_excavatorCues);
    else if(id=="lostcity_crystalskull")play(lostcity_crystalskullCues);
    else if(id=="lostcity_jane")play(lostcity_janeCues);
    else if(id=="lostcity_lostpilot")play(lostcity_lostpilotCues);
    else if(id=="lostcity_gargantuar")play(lostcity_gargantuarCues);
    else if(id=="lostcity_impporter")play(lostcity_impporterCues);
    else if(id=="lostcity_relichunter")play(lostcity_relichunterCues);
}
bool lostBlocked(Enemy& e,bool lob){
    if(lob&&e.b->id=="lostcity_jane"){
        audio.play("Play_Zomb_LostCity_Jane_Impact_Bounce");return true;
    }
    if(!lob&&e.b->id=="lostcity_excavator"&&e.armor>0){
        audio.play("Play_Zomb_LostCity_Excavator_Shovel_Impact");return true;
    }
    return false;
}
void bounceLob(Shot& q){
    q.reflected=true;q.flight=0;q.origin=q.x;q.startY=cy(q.r)-100;
}
bool lostGarg(Enemy& e){
    if(e.action.empty()){
        if(!e.released&&e.hp<=e.b->hp*lostThrowHP&&e.x>leftX+(lostMinPosXThrowImp-200)*cw/64){
            e.perform("fire");return true;
        }
        return false;
    }
    if(e.time<duration(e.key()))return true;
    if(e.action=="eat"){
        if(auto p=at(e.smashColumn,e.row);p&&p->burst<=0)p->hp-=lostSmashDamage;
        e.perform("smash_left");
    }else if(e.action=="fire"){
        e.perform("cannon_fire");e.released=true;++e.impsPending;
    }else e.perform("");
    return true;
}
void lostRelease(size_t i){
    auto& e=enemies[i];
    if(e.b->id=="lostcity_bug"){
        // SpawnedZombieName carries its own armor, unless Magnet-shroom took it.
        int gear=e.armor>0?int(e.b->gear):0;
        spawn(gear?"lostcity_armor"+to_string(gear):"lostcity",e.row,e.x);
    }else if(e.b->id=="lostcity_gargantuar"){
        double from=e.x+lostImpX*.64;
        spawn("lostcity_imp",e.row,from);
        auto& imp=enemies.back();imp.perform("fly");
        imp.impFrom=from;imp.impTo=cx(lostImpTargetColumn);imp.impY=lostImpZ*.64;
        imp.impHeight=lostImpApex*.64;imp.landing=lostImpFlightTime;
    }
}
bool lostPilot(Enemy& e){
    if(e.action=="hang_drop"){
        if(e.time>=duration(e.key())){e.perform("hang_idle");e.skill=lostHangingNoEatTimeUntilDrop;}
    }else if(e.action=="hang_cut"){
        if(e.time>=duration(e.key()))e.perform("");
    }else{
        auto p=at(int(round((e.x-cx(0))/cw)),e.row);
        if(p&&p->k!=12&&p->k!=36&&zone(e,true).overlaps(plantZone(*p))){
            if(e.action!="hang_eat")e.perform("hang_eat");
            e.skill=lostHangingNoEatTimeUntilDrop;
            chew(e);
            if(p->k==23){eatChili(*p,e);return true;}
            p->hp-=zombieBiteDamage(e);
        }else if(e.skill<=0)e.perform("hang_cut");
        else if(e.action!="hang_idle")e.perform("hang_idle");
    }
    return true;
}
bool lostSkull(Enemy& e){
    if(e.action.empty()){
        if(e.skill>0||e.x>cx(8)+cw/2)return false;
        e.perform("power_up");e.skill=lostChargingTime;
    }else if(e.action=="power"){
        // Nearby unclaimed sun accelerates the charge. Plant Food is never absorbed.
        for(auto it=drops.begin();it!=drops.end();++it)if(it->value>0){
            auto& d=*it;
            double distance=hypot(e.x-d.x,cy(e.row)-62-d.y);
            if(distance>24){
                d.x+=(e.x-d.x)*480*dt/distance;d.y+=(cy(e.row)-62-d.y)*480*dt/distance;
                d.end=d.y;d.vz=0;
            }else{
                e.skill-=it->value/5.*lostChargingTimeDecrementPerFiveSun;
                drops.erase(it);audio.play("Play_Zomb_LostCity_CrystalSkull_PowerSuck");
            }
            break;
        }
        if(e.skill<=0)e.perform("attack");
    }else if(e.action=="attack"){
        if(!e.acted&&e.time>=lost_laser_on){
            e.acted=true;
            double length=lostLaserBeamLength*cw/64;
            effects.push_back({"skullRay/laser_beam",e.x-length/2,cy(e.row)-27});
            for(auto& p:plants)if(p.r==e.row&&p.hp>0&&p.burst<=0&&e.x-cx(p.c)>=-25&&e.x-cx(p.c)<=length)p.hp-=lostLaserBeamDamage;
        }
        if(e.time>=duration(e.key()))e.perform("power_down");
    }else if(e.time>=duration(e.key())){
        if(e.action=="power_up")e.perform("power");
        else{e.perform("");e.skill=lostLaserCooldownTime;}
    }
    return true;
}
bool lostAction(Enemy& e){
    auto& id=e.b->id;
    double before=e.time-dt;
    if(id=="lostcity_gargantuar"&&!e.action.empty()){
        bool smash=e.action=="eat"||e.action=="smash_left";
        double span=smash?duration("lostcity_gargantuar/eat")+duration("lostcity_gargantuar/smash_left"):
                          duration("lostcity_gargantuar/fire")+duration("lostcity_gargantuar/cannon_fire");
        e.time=before+dt*span/(smash?lostSmashDuration:lostThrowImpDuration);
    }
    lostCues(e,before,e.time);
    if(id=="lostcity_gargantuar")return lostGarg(e);
    if(id=="lostcity_lostpilot"&&e.action.starts_with("hang_"))return lostPilot(e);
    if(id=="lostcity_crystalskull")return lostSkull(e);
    if(id=="lostcity_excavator"&&e.action=="shovel_attack"){
        if(!e.acted&&e.time>=lost_use_shovel){
            e.acted=true;
            if(auto p=at(e.smashColumn,e.row)){
                int c=p->c-lostPreferredDistanceToThrowPlant;
                while(c<p->c&&c>=0&&(at(c,e.row)||stone(c,e.row)))++c;
                if(c<0||c==p->c||p->k==11)p->hp=0;
                else{p->tossFrom=p->c;p->toss=.6;p->c=c;}
            }
        }
        if(e.time>=duration(e.key()))e.perform("");
        return true;
    }
    if(id=="lostcity_impporter"){
        if(e.action=="land"){
            if(!e.acted&&e.time>=lost_tent_intro){
                e.acted=true;
                if(!at(e.smashColumn,e.row)&&!stone(e.smashColumn,e.row))
                    graves.push_back({e.smashColumn,e.row,lostTentHP});
            }
            if(e.time>=duration(e.key())){
                e.b=&breeds.at("lostcity_imp");e.hp=min(e.hp,double(e.b->hp));
                e.x-=cw*.45;e.perform("");
            }
            return true;
        }
        for(auto& t:tilesOnBoard)if(t.r==e.row&&t.id=="goldtile"&&abs(e.x-cx(t.c)-lostTentTargetingOffsetX*.64)<3
                                  &&!at(t.c,t.r)&&!stone(t.c,t.r)){
            e.smashColumn=t.c;e.perform("land");return true;
        }
    }
    if(id=="lostcity_bug"){
        bool blocked=any_of(plants.begin(),plants.end(),[&](auto& p){
            return p.hp>0&&p.r==e.row&&p.k==27&&e.x-cx(p.c)>-24&&e.x-cx(p.c)<cw*.75;
        });
        if(e.action.empty()&&blocked!=e.released){
            e.released=blocked;e.perform(blocked?"fly_end":"fly_start");return true;
        }
    }
    return false;
}
