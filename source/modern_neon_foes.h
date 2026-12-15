// Inside Game. Ability clocks and authored poses advance with the simulation.
void initNeonEnemy(Enemy& e){
    e.skill=0;
    if(e.b->id=="eighties_gargantuar")e.skill=nextSmash();
}
double nextSmash(){
    return neonArbitrarySmashDelay+roll(-neonArbitrarySmashDelayVariance,neonArbitrarySmashDelayVariance);
}
void neonCues(const Enemy& e,double before,double after){
    auto& id=e.b->id;
    auto play=[&](const auto& cues){
        auto key=e.key();string_view clip(key);clip.remove_prefix(id.size()+1);
        double len=duration(key),t=fmod(max(0.,before),len),end=t+after-before;
        for(auto& cue:cues)if(clip==cue.clip&&((t<=cue.time&&cue.time<end)||cue.time+len<end))audio.play(cue.event);
    };
    if(id=="eighties_gargantuar")play(eighties_gargantuarCues);
    else if(id=="eighties_8bit")play(eighties_8bitCues);
    else if(id=="eighties_punk")play(eighties_punkCues);
    else if(id=="eighties_mc")play(eighties_mcCues);
    else if(id=="eighties_breakdancer")play(eighties_breakdancerCues);
    else if(id=="eighties_glitter")play(eighties_glitterCues);
    else if(id=="eighties_boombox")play(eighties_boomboxCues);
    else if(id=="eighties_arcade")play(eighties_arcadeCues);
}
// Cabinets are destructible grid items. They continue spawning after their
// zombie is gone and share the existing projectile, lob and blast collisions.
void drawCabinet(const Grave& g){
    pose(jam=="jam_8bit"?"neonCab/active":"neonCab/idle",g.age,
         cx(g.c)+cw*g.slide/neonPushTime,cy(g.r)+40,1,g.wear);
}
void breakCabinet(const Grave& g){
    audio.play("Play_Zomb_Eighties_Arcade_BreakCabinet_03");
    effects.push_back({"neonCab/death",cx(g.c),cy(g.r)+40});
}
void cabTick(Grave& g){
    g.age+=dt;g.slide=max(0.,g.slide-dt);g.rest=max(0.,g.rest-dt);
    if(mower[g.r]>371&&abs(cx(g.c)-mower[g.r])<50)g.hp=0;
    if(g.hp<=0)return;
    int wear=1;
    while(wear<6&&g.hp<=neonCabHP*neonCabPhases[wear-1])++wear;
    if(g.wear!=wear){
        g.wear=wear;
        effects.push_back({wear<=2?"neonCabBreak/animation":"neonCabBreak/animation2",cx(g.c),cy(g.r)+40});
        audio.play(wear<=2?"Play_Zomb_Eighties_Arcade_BreakCabinet_01":"Play_Zomb_Eighties_Arcade_BreakCabinet_02");
    }
    if(jam!="jam_8bit"||g.slide>0||(g.timer-=dt)>0)return;
    int total=0;for(int weight:neonCabWeights)total+=weight;
    int ticket=pick(total),i=0;
    while(ticket>=neonCabWeights[i])ticket-=neonCabWeights[i++];
    g.rest=neonCabRest;g.timer=roll(neonTimeBetweenSpawnsMin,neonTimeBetweenSpawnsMax);
    spawn(neonCabTypes[i],g.r,cx(g.c)+neonCabOffset*cw/64);
    audio.play("Play_Zomb_Eighties_8Bit_Spawn");
}
bool arcadeAction(Enemy& e){
    if(!e.released&&e.x<=cx(8)+cw){
        e.released=true;
        if(!stone(8,e.row)&&!at(8,e.row))
            graves.push_back({8,e.row,neonCabHP,roll(neonInitialPauseMin,neonInitialPauseMax),0,8});
    }
    if(e.action=="push"){
        auto track=lookup(e.key());
        if(!e.acted&&e.time>=track->release()){
            e.acted=true;
            auto g=stone(e.smashColumn,e.row);
            if(g&&g->kind==8&&!g->rest&&!g->slide&&!stone(g->c-1,e.row)){
                auto p=at(g->c-1,e.row);
                if(p&&p->k==3){if(p->age>=seeds[3].arm){p->hp=0;g->hp=0;hurt(e,1800);}return true;}
                if(p&&p->burst>0)return true;
                if(p)p->hp=0;
                if(!g->c)g->hp=0;
                else{--g->c;g->slide=neonPushTime;}
            }
        }
        if(e.time>=track->duration())e.perform("");
        return true;
    }
    for(auto& g:graves)if(g.kind==8&&g.hp>0&&g.r==e.row&&e.x>cx(g.c)&&e.x-cx(g.c)<=neonPushWidth*cw/64){
        if(!g.rest&&!g.slide&&!stone(g.c-1,g.r)){e.smashColumn=g.c;e.perform("push");}
        return true;
    }
    return false;
}
bool neonProtected(const Enemy& e){
    if(jam!="jam_pop"||e.hypnotized)return false;
    for(auto& z:enemies)if(&z!=&e&&z.trail>0&&z.targetable()&&z.freeze<=0&&z.gas<=0&&z.row==e.row&&
       (e.x>z.x||(e.x==z.x&&e.number>z.number))&&e.x-z.x<=neonRainbowTrailLength*cw/64)return true;
    return false;
}
void drawGlitter(const Enemy& e,bool front){
    string key=front?"neonTrailFront/":"neonTrailBack/";
    double t=abs(e.trail),intro=duration(key+"intro");
    string clip=e.trail<0?"outro":t<intro?"intro":"animation";
    pose(key+clip,clip=="animation"?t-intro:t,e.x+neonRainbowTrailLength*cw/128,cy(e.row)+37);
}
void neonFoesTick(){
    for(auto& g:graves)if(g.kind==8)cabTick(g);
    for(auto& p:plants)p.lovestruck=false;
    for(auto& z:enemies)if(z.targetable()&&z.freeze<=0&&z.gas<=0){
        if(z.b->id=="eighties_glitter"){
            if(jam=="jam_pop"){
                z.trail=max(0.,z.trail)+dt;
            }else if(z.trail!=0){
                z.trail=min(0.,z.trail)-dt;if(-z.trail>=duration("neonTrailBack/outro"))z.trail=0;
            }
            if(z.trail!=0){
                double t=abs(z.trail)-dt,intro=duration("neonTrailBack/intro");
                string_view clip=z.trail<0?"outro":t<intro?"intro":"animation";
                if(clip=="animation")t=fmod(t-intro,duration("neonTrailBack/animation"));
                for(auto& cue:neonTrailCues)if(clip==cue.clip&&cue.time>=t&&cue.time<t+dt)audio.play(cue.event);
            }
        }
        if(z.b->id=="eighties_boombox"&&z.action=="power"&&jam=="jam_ballad"){
            for(auto& p:plants)if(p.burst<=0&&p.k!=60&&p.k!=21&&p.k!=12&&p.k!=36&&
                hypot(cx(p.c)-z.x,cy(p.r)-cy(z.row))<=neonPlantFreezeRadius*cw/64)p.lovestruck=true;
        }
    }
}
bool boomAction(Enemy& e){
    if(e.action.empty()){
        if(e.released||e.x>cx(neonBoomBoxColumn))return false;
        e.released=true;e.perform("power_up");
    }else if(e.action=="power_up"&&e.time>=duration(e.key())){
        setBallad(neonBoomBoxDuration);e.perform("power");
    }else if(e.action=="power"&&(e.time>=neonBoomBoxDuration||jam!="jam_ballad"))e.perform("power_down");
    else if(e.action=="power_down"&&e.time>=duration(e.key()))e.perform("");
    return true;
}
bool neonMeal(Enemy& e,Plant& p){
    auto& id=e.b->id;
    if(id=="eighties_gargantuar"){
        e.smashColumn=p.c;e.perform("eat");return true;
    }
    if(!e.jamming||p.burst>0)return false;
    if(id=="eighties_glitter"){
        effects.push_back({"neonGlitterHit/animation",cx(p.c),cy(p.r)+35});
        p.hp=0;return true;
    }
    if(id!="eighties_punk")return false;
    if(e.skill>0)return true;
    if(!p.c||p.k==11||p.k==28)p.hp=0;
    else if(!stone(p.c-1,p.r)&&!at(p.c-1,p.r)){
        p.toss=.6;p.tossFrom=p.c;--p.c;
        for(auto& z:enemies)if(z.targetable()&&z.row==p.r&&abs(z.x-cx(p.c))<cw*.5)
            hurt(z,neonPushDamageToZombies);
    }else{
        chew(e);p.hp-=neonKickFallbackDPS*dt;
        return true;
    }
    e.eating=false;e.skill=neonPushCooldown;
    return true;
}
bool mcAction(Enemy& e){
    double range=neonJamAttackRadius*cw/64;
    auto nearMC=[&](Plant& p){
        return p.hp>0&&p.burst<=0&&!neonHidden(p)&&hypot(cx(p.c)-e.x,cy(p.r)-cy(e.row))<=range;
    };
    if(e.action.empty()){
        if(!e.jamming||(!holoShield(e.x,range)&&none_of(plants.begin(),plants.end(),nearMC)))return false;
        e.perform("attack_jam");
    }
    auto track=lookup(e.key());
    if(!e.acted&&e.time>=track->release()){
        e.acted=true;
        if(auto barrier=holoShield(e.x,range))damageHolo(*barrier,neonJamAttackDamage);
        else for(auto& p:plants)if(nearMC(p))p.hp-=neonJamAttackDamage;
    }
    if(e.time>=track->duration())e.perform("");
    return true;
}
bool breakdance(Enemy& e){
    if(e.action.empty()){
        if(!e.jamming)return false;
        for(auto& z:enemies)if(&z!=&e&&z.targetable()&&!z.kicked&&z.row==e.row&&
            z.x<=e.x+10&&e.x-z.x<=neonTossRange*cw/64){
            e.smashColumn=z.number;e.perform("jam_transition_start");return true;
        }
        if(!e.eating)e.x-=dt*cw*e.b->speed*e.rate*jamSpeed*(neonJamWalkSpeedMult-1);
        return false;
    }
    auto track=lookup(e.key());
    if(e.action=="jam_spin"&&!e.acted&&e.time>=track->release()){
        e.acted=true;
        for(auto& z:enemies)if(z.number==e.smashColumn&&z.targetable()&&!z.kicked&&z.row==e.row)
            z.kicked=neonTossTime;
    }
    if(e.time>=track->duration())
        e.perform(e.action=="jam_transition_start"?"jam_spin":e.action=="jam_spin"?"jam_transition_end":"");
    return true;
}
bool sonicTravel(Shot& q){
    q.x+=q.speed*dt;q.flight+=dt;
    if(q.x<leftX-50)return true;
    if(auto barrier=holoShield(q.x,22))damageHolo(*barrier,q.damage);
    else{
        auto hit=find_if(plants.begin(),plants.end(),[&](Plant& p){
            return p.r==q.r&&p.hp>0&&p.burst<=0&&!neonHidden(p)&&abs(cx(p.c)-q.x)<25;
        });
        if(hit==plants.end())return false;
        hit->hp-=q.damage;
    }
    effects.push_back({"neonSonicHit/animation",q.x,q.y+47});
    return true;
}
bool neonGarg(Enemy& e){
    if(e.action.empty()){
        if(!e.released&&e.hp<=e.b->hp*neonThrowHP&&e.x>leftX+(neonMinPosXThrowImp-200)*cw/64){
            e.perform("fire");return true;
        }
        if(auto barrier=holoShield(e.x,biteReach(e))){
            e.smashColumn=barrier->c;e.perform("eat");return true;
        }
        if(e.jamming&&e.skill<=0&&e.x<cx(8)+cw){
            e.smashColumn=-1;e.perform("eat");return true;
        }
        return false;
    }
    if(e.time<duration(e.key()))return true;
    if(e.action=="eat"){
        if(e.smashColumn>=0){
            if(auto barrier=holoShield(e.x,e.x-cx(e.smashColumn)))damageHolo(*barrier,neonSmashDamage);
            else if(auto p=at(e.smashColumn,e.row);p&&p->burst<=0)p->hp-=neonSmashDamage;
        }
        if(e.jamming){
            double x=e.x+neonWaveX*cw/64,y=cy(e.row)+neonWaveY*.64;
            shots.push_back({-80,e.row,x,y,x,y,0,roll(neonWaveFast,neonWaveSlow)*cw/64,neonWaveDamage,0});
        }
        e.skill=nextSmash();e.perform("smash_left");
    }else if(e.action=="fire"){e.perform("cannon_fire");e.released=true;++e.impsPending;}
    else e.perform("");
    return true;
}
void neonRelease(size_t i){
    auto& e=enemies[i];
    if(e.b->id!="eighties_gargantuar")return;
    double from=e.x+neonImpX*.64;
    spawn("eighties_imp",e.row,from);
    auto& imp=enemies.back();imp.perform("fly");
    imp.impFrom=from;imp.impTo=cx(neonImpTargetColumn);imp.impY=neonImpZ*.64;
    imp.impHeight=neonImpApex*.64;imp.landing=neonImpFlightTime;
}
bool neonAction(Enemy& e){
    if(e.kicked>0){
        e.x+=neonTossDistance*cw/64*min(dt,e.kicked)/neonTossTime;
        e.kicked=max(0.,e.kicked-dt);return true;
    }
    auto& id=e.b->id;
    bool active=(id=="eighties_punk"&&jam=="jam_punk")||
        ((id=="eighties_mc"||id=="eighties_breakdancer")&&jam=="jam_rap")||
        (id=="eighties_glitter"&&jam=="jam_pop")||(id=="eighties_gargantuar"&&jam=="jam_metal");
    if(e.jamming!=active&&e.action.empty()&&!e.eating)e.time=dt;
    e.jamming=active;
    neonCues(e,e.time-dt,e.time);
    if(id=="eighties_mc")return mcAction(e);
    if(id=="eighties_breakdancer")return breakdance(e);
    if(id=="eighties_boombox")return boomAction(e);
    if(id=="eighties_arcade")return arcadeAction(e);
    if(id=="eighties_gargantuar")return neonGarg(e);
    if(id=="eighties_imp"&&e.action=="fly"&&e.landing>0){
        double f=min(1.,e.time/e.landing);
        e.x=e.impFrom+(e.impTo-e.impFrom)*f;
        if(f>=1)e.perform("land");
        return true;
    }
    return false;
}
