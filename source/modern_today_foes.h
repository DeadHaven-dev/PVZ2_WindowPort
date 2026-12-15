// Modern Day. Trigger movement and attacks off the same clips as their sound cues.
void todayCues(const Enemy& e,double before,double after){
    auto& id=e.b->id;
    if(!id.starts_with("modern_")&&id!="tutorial_gargantuar"&&id!="west_bull_veteran")return;
    string key=e.key();
    double len=duration(key),t=fmod(max(0.,before),len),end=t+after-before;
    for(auto& cue:todayFoeCues)
        if(((t<=cue.time&&cue.time<end)||cue.time+len<end)&&key==cue.clip)audio.play(cue.event);
}
void initTodayEnemy(Enemy& e){
    if(e.b->id=="modern_allstar")e.rate*=starRunningSpeedScale/e.b->speed;
}
void todayArmor(Enemy& e){
    if(e.b->id=="modern_newspaper"){
        audio.play("Play_Zomb_Modern_Newspaper_Paper_Impact");
        if(!e.armor&&e.hp>0){e.released=true;e.perform("newspaper_defeat");}
    }else if(e.b->id=="modern_balloon"&&!e.armor&&e.hp>0){
        e.released=true;e.rate*=breeds.at("tutorial").speed/e.b->speed;
        e.perform("die_balloon");
    }
}
bool todayCactus(Plant& p,bool done,bool release){
    if(p.anim.empty()&&p.cool<=0){
        for(auto& e:enemies)if(e.b->id=="modern_balloon"&&!e.released&&e.row==p.r&&
                e.targetable()&&e.x>=cx(p.c)-cw*.5&&e.x<1260){
            cavePose(p,"up_stretch");return true;
        }
    }
    if(!p.anim.ends_with("_stretch"))return false;
    if(p.anim=="attack_stretch"&&release){
        double x=cx(p.c)+airNeedleX,y=cy(p.r)+airNeedleY;
        shots.push_back({66,p.r,x,y,x,y,0,airNeedleSpeed*cw/64,0,0});
        p.released=true;p.cool=roll(airNeedleMin,airNeedleMax);
        audio.play("Play_Plant_Cactus_Attack");
    }
    if(done)cavePose(p,p.anim=="up_stretch"?"attack_stretch":p.anim=="attack_stretch"?"down_stretch":"");
    return true;
}
bool todayNeedle(Shot& q){
    q.flight+=dt;q.x+=q.speed*dt;
    for(auto& e:enemies)if(e.b->id=="modern_balloon"&&e.row==q.r&&!e.released&&
            e.targetable()&&abs(hitX(e)-q.x)<halfHit(e)&&q.hits.insert(e.number).second){
        hurt(e,e.armor);
        effects.push_back({"needleHit/animation",e.x,q.y});
        audio.play("Play_Plant_Cactus_Impact");
        // CactusAirAttack pierces at 150%, dropping 125 points per hit.
        if(pick(100)>=150-125*(int(q.hits.size())-1))return true;
    }
    return q.x>1320;
}
bool todayMeal(Enemy& e,Plant& p){
    if(e.released||(e.b->id!="modern_balloon"&&e.b->id!="modern_allstar")||holoShield(e.x,biteReach(e)))return false;
    if(e.b->id=="modern_balloon"&&p.k!=27){e.perform("fly_start");return true;}
    if(e.b->id!="modern_allstar")return false;
    e.smashColumn=p.c;e.perform("tackle");return true;
}
void todaySmash(Enemy& e,double damage){
    if(auto shield=holoShield(e.x,e.x-cx(e.smashColumn)))damageHolo(*shield,damage);
    else if(auto p=at(e.smashColumn,e.row);p&&p->burst<=0){
        if(p->k==52)biteHolo(*p,damage);
        else p->hp-=p->k==68?primalSmash:damage;
    }
}
bool todayBalloon(Enemy& e){
    if(e.action=="fly_start"||e.action=="fly_end"){
        if(e.time>=duration(e.key()))e.perform(e.action=="fly_start"?"fly":"");
        return true;
    }
    if(e.action!="fly")return false;
    if(holoShield(e.x,biteReach(e))){e.perform("fly_end");return true;}
    bool over=false;
    for(auto& p:plants)if(p.r==e.row&&p.hp>0&&zone(e,true).overlaps(plantZone(p))){
        if(p.k==27){e.perform("fly_end");return true;}
        over=true;
    }
    if(!over)e.perform("fly_end");
    else e.x-=cw*dt*e.rate*e.b->speed;
    return true;
}
bool todayStar(Enemy& e){
    if(e.action.empty()){
        if(e.released||e.eating)return false;
        if(auto p=holoShield(e.x,biteReach(e))){
            e.smashColumn=p->c;e.perform("tackle");return true;
        }
        for(auto& imp:enemies)if(imp.b->id=="modern_superfanimp"&&imp.row==e.row&&imp.targetable()&&
                imp.action.empty()&&zone(e,true).overlaps(zone(imp))){
            e.ramColumn=imp.number;e.perform("kick");return true;
        }
        return false;
    }
    if(e.action!="kick"&&e.action!="tackle")return false;
    if(!e.acted&&e.time>=lookup(e.key())->release()){
        e.acted=true;
        if(e.action=="tackle"){
            todaySmash(e,starSmashDamage);
            e.released=true;e.rate*=e.b->speed/starRunningSpeedScale;
        }else for(auto& imp:enemies)if(imp.number==e.ramColumn&&imp.row==e.row&&imp.targetable()&&imp.action.empty()){
            if(imp.x<=cx(fanMaxTriggerColumn)){imp.perform("eplode");break;}
            int c=fanMinTriggerColumn+pick(fanMaxTriggerColumn-fanMinTriggerColumn+1);
            imp.impFrom=imp.x;imp.impTo=min(imp.x,cx(c));
            if(auto p=holoShield(imp.x,imp.x-imp.impTo))imp.impTo=cx(p->c);
            imp.impY=0;imp.impHeight=todayImpApex*.64;imp.landing=todayImpFlightTime;
            imp.perform("fly");break;
        }
    }
    if(e.time>=duration(e.key()))e.perform("");
    return true;
}
bool todayRodeo(Enemy& e){
    if(e.action.empty()){
        if(e.released&&e.skill>0)return false;
        if(e.x>leftX+(rodeoBullPawLocation-200)*cw/64)e.x-=rodeoBullEnterSpeed*cw*dt;
        else{e.perform("stamp");audio.play("Play_Zomb_WildWest_Bull_Snort");}
    }else if(e.action=="run"){
        for(auto& p:plants)if(p.hp>0&&p.r==e.row&&p.k!=11&&p.k!=15&&abs(e.x-cx(p.c))<cw){
            if(p.k==12||p.k==36){hurt(e,e.hp+e.armor);return true;}
            e.smashColumn=p.c;todaySmash(e,rodeoBullRammingDamage);e.perform("jump back");return true;
        }
        e.x-=rodeoBullRunSpeed*cw*dt;
    }else{
        if(e.action=="jump back"){
            if(e.time>=jump_back_begin&&e.time<jump_back_end)e.x+=cw*dt/(jump_back_end-jump_back_begin);
            if(!e.released&&e.time>=lookup(e.key())->release()){
                ++e.impsPending;e.released=true;audio.play("Play_Zomb_WildWest_Bull_Yell_Throw");
            }
        }
        if(e.time>=duration(e.key())){
            if(e.action=="stamp"){e.perform("run lead in");audio.play("Play_Zomb_WildWest_Bull_FS_Scuff");}
            else if(e.action=="run lead in")e.perform("run");
            else{e.perform("");e.skill=rodeoBullRunAgainDelay;}
        }
    }
    return true;
}
bool todayAction(Enemy& e){
    auto& id=e.b->id;
    double before=e.time-dt;
    if(id=="modern_newspaper"&&e.released&&e.action.empty()){
        e.time+=dt*((e.eating?paperEnragedDamageScale:paperEnragedSpeedScale)-1);
    }
    todayCues(e,before,e.time);
    if(id=="modern_newspaper"&&e.action=="newspaper_defeat"){
        if(e.time>=duration(e.key())){
            e.rate*=paperEnragedSpeedScale;e.perform("");
            audio.play("Play_Zomb_Modern_Newspaper_Speedup_Start");
        }
        return true;
    }
    if(id=="modern_balloon")return todayBalloon(e);
    if(id=="modern_allstar")return todayStar(e);
    if(id=="west_bull_veteran")return todayRodeo(e);
    if((id=="tutorial_imp"||id=="modern_superfanimp")&&e.action=="fly"&&e.landing>0){
        double f=min(1.,e.time/e.landing);
        e.x=e.impFrom+f*(e.impTo-e.impFrom);
        if(f>=1)e.perform("land");
        return true;
    }
    if(id=="modern_superfanimp"&&(e.action=="land"||e.action=="eplode")){
        if(e.time>=lookup(e.key())->release()){
            if(auto shield=holoShield(e.x,cw*.5))damageHolo(*shield,fanExplosionDamage);
            else for(auto& p:plants)if(p.r==e.row&&abs(e.x-cx(p.c))<cw*(.5+fanExplosionRadius)&&p.burst<=0)
                p.hp-=fanExplosionDamage;
            effects.push_back({e.key(),e.x,cy(e.row)+zombieBase,e.time,0,0,0,&e.b->art});
            hurt(e,50000);e.time=duration(e.key());
        }
        return true;
    }
    if(id!="tutorial_gargantuar")return false;
    if(e.action.empty()){
        if(e.time<=dt&&e.skill>=7-dt)audio.play("Play_Zomb_Tutorial_Gargantuar_Mvmt_Idle");
        if(!e.released&&e.hp<=todayThrowHP*e.b->hp&&e.x>leftX+(todayMinPosXThrowImp-200)*cw/64){
            e.perform("fire");return true;
        }
        if(auto p=holoShield(e.x,biteReach(e))){e.smashColumn=p->c;e.perform("eat");return true;}
        return false;
    }
    if(e.time>=duration(e.key())){
        if(e.action=="eat"){todaySmash(e,todaySmashDamage);e.perform("smash_left");}
        else if(e.action=="fire"){e.perform("cannon_fire");e.released=true;++e.impsPending;}
        else e.perform("");
    }
    return true;
}
void todayRelease(size_t i){
    double from=enemies[i].x+todayImpX*.64;
    spawn("tutorial_imp",enemies[i].row,from);
    auto& imp=enemies.back();imp.perform("fly");
    imp.impFrom=from;imp.impTo=cx(todayImpTargetColumn);imp.impY=todayImpZ*.64;
    imp.impHeight=todayImpApex*.64;imp.landing=todayImpFlightTime;
}
