// Inside Game. Each world finale runs the mech's action table in place of WaveManager.
struct Mech {
    const BossScript* script=&egyptBoss;
    string rig="sphinx/";
    bool redux=false;
    void init(int world,const Rematch* rematch=nullptr){
        if(world==10){script=&beachBoss;rig="shark/";}
        if(world==9){script=&dinoBoss;rig="rex/";}
        if(world==8){script=&eightiesBoss;rig="concert/";}
        if(world==7){script=&darkBoss;rig="dragon/";}
        if(world==6){script=&futureBoss;rig="tomorrow/";}
        if(world==2){script=&pirateBoss;rig="plank/";}
        if(world==5){script=&lostcityBoss;rig="gondola/";}
        if(world==4){script=&iceageBoss;rig="mammoth/";crust=crustHP;}
        if(world==3){script=&cowboyBoss;rig="warwagon/";}
        if(rematch){redux=true;script=rematch->script;}
        x=cx(script->grid.col)+(concert()?cw*.75:0);row=script->grid.row;hp=rule().hp;
    }
    double crust=0,exposed=0;
    const GondolaAction* action=nullptr;
    int dropRow=0;
    bool gondola()const{return (script==&lostcityBoss||script==&remix_lostcityBoss);}
    // Lost City's basket spans three cells. Count contact at the near edge
    // for punches and projectiles, keeping the aim point at the center.
    double halfWidth()const{return gondola()?gondolaWidth*cw/128:50;}
    double meleeDistance(double px)const{return max(0.,abs(x-px)-(halfWidth()-50));}
    const RexAction* rexAction=nullptr;
    double laser=-1;
    int repeat=0;
    bool shark()const{return (script==&beachBoss||script==&remix_beachBoss);}
    bool rex()const{return (script==&dinoBoss||script==&remix_dinoBoss);}
    bool concert()const{return (script==&eightiesBoss||script==&remix_eightiesBoss);}
    bool dark()const{return (script==&darkBoss||script==&remix_darkBoss);}
    bool future()const{return (script==&futureBoss||script==&remix_futureBoss);}
    bool ice()const{return (script==&iceageBoss||script==&remix_iceageBoss);}
    // 13.6.3 PowerUpDamageModifier and FoeEatDamageReflectPct are shared
    // by the original mechs and their Modern Day variants.
    double powerDamageScale()const{return rex()?.20:.25;}
    static constexpr double biteReflection=.5;
    double effectX()const{
        if(rex()||shark())return x+cw;
        if(concert())return x+31;
        if(ice())return x+77;
        return script->art.width?x+script->art.dx(195):x;
    }
    string music()const{
        // Each rematch uses its arena's StageModule and MusicSuffix.
        // The concert runs on MusicalJams instead of Zomboss_Wave_1.
        if(concert())return "eighties";
        if(phase)return "bossMusic"+to_string(phase+1);
        if(shark())return "bossMusic";
        if(rex())return "dinoBossMusic";
        if(gondola())return "lostcityBossMusic";
        if(future())return "futureBossMusic";
        if(dark())return "darkBossMusic";
        if(ice())return "iceageBossMusic";
        if((script==&cowboyBoss||script==&remix_cowboyBoss))return "cowboyBossMusic";
        return (script==&pirateBoss||script==&remix_pirateBoss)?"pirateBossMusic":"bossMusic";
    }
    int phase=0,steps=0,jump=0,volley=0;
    double hp=0,flash=0,chill=0,t=0,clock=0,span=0,lift=0,interrupted=0;
    double x=0,row=0,x0=x,r0=row,x1=x,r1=row;
    vector<Cell> targets;
    double falling=-1,lockTime=0;
    string missileRig()const{
        if(script==&pirateBoss||script==&remix_pirateBoss)return "pirateRocket/";
        return rex()?"rexRocket/":future()?"futureRocket/":ice()?"iceRocket/":(script==&cowboyBoss||script==&remix_cowboyBoss)?"cowboyRocket/":"rocket/";
    }
    bool spawned=false,rushing=false,backing=false,dying=false;
    string clip="intro";
    const BossPhase& rule() const{return script->phases[phase];}
    int damageState()const{
        if(dark())return -((1<<(rule().damage+int(hp<=rule().hp*.5)))-1);
        if(gondola())return hp<=rule().hp*.5?gondolaHalf[phase]:rule().damage;
        int state=rule().halfDamage&&hp<=rule().hp*.5&&(hp>0||dying)?rule().halfDamage:rule().damage;
        return ice()?1+min(5,state):future()?max(1,state):state;
    }
    bool covers(int r)const{return r<=round(row)&&r>round(row)-script->grid.rows;}
    bool vulnerable()const{return hp>0&&clip!="submerge"&&clip!="intro"&&clip!="jump_mid"&&!dying;}
    bool inLane(int r)const{return vulnerable()&&covers(r);}
    bool charging()const{return clip=="rocket_launch_loop";}
    bool stunned()const{return clip.starts_with("tangled_")||clip=="stun"||clip.starts_with("stun_")||clip.starts_with("vulnerable");}
    void play(string next,double seconds=0){
        clip=std::move(next);t=clock=0;span=seconds;
    }
    void move(string next,double dest,double lane,double seconds){
        x0=x;r0=row;x1=dest;r1=lane;play(next,seconds);
    }
    void jumpTo(int type,int c,int r){
        jump=type;x1=cx(c);r1=r;play("jump_start");
    }
    void resetAttack(){
        rushing=backing=false;steps=repeat=0;interrupted=0;
    }
} boss;
#include "modern_lost.h"
#include "modern_dark.h"
#include "modern_neon.h"
#include "modern_jurassic.h"
#include "modern_beach.h"

void bossIdle(){
    auto& p=boss.rule();
    boss.resetAttack();
    boss.play("idle",roll(p.idleMin,p.idleMax));
}
void stunBoss(){
    auto& b=boss;
    b.resetAttack();
    if(b.dark()){audio.play("dragonFireStop");b.targets.clear();b.play("vulnerable");return;}
    b.move("stun_start",min(cx(b.script->grid.maxCol),b.x+80),b.row,.4);
}
void hitBoss(double damage,bool plantFood=false){
    auto& b=boss;
    if(!b.vulnerable())return;
    b.flash=.08;
    if(b.crust>0){
        b.crust=max(0.,b.crust-damage);
        if(!b.crust){
            b.exposed=revealPeriod;b.play("reveal");
            if(b.falling<0)b.targets.clear();
        }
        return;
    }
    b.hp=max(0.,b.hp-damage*(b.stunned()?b.rule().stunScale:1));
    if(b.hp>0){
        if(b.shark()&&plantFood&&b.clip.starts_with("suction_")&&b.clip!="suction_off"&&
           (b.interrupted+=damage)>=(b.redux?remixShark:sharkRules)[b.phase].interrupt){sharkStun(false);return;}
        if(b.rexAction&&plantFood&&b.rexAction->interrupt&&b.clip.starts_with("lazer_")&&
           (b.interrupted+=damage)>=b.rexAction->interrupt){rexStun();return;}
        if(b.dark()&&plantFood&&(b.clip.starts_with("fire_attack")||b.clip=="fire_bomb"||b.clip=="fire_bomb_loop")&&
           (b.interrupted+=damage)>=(b.redux?remixDragon:dragonRules)[b.phase].interrupt){
            // Cancel pending shots only. Fireballs already airborne keep their trajectories.
            b.targets.clear();b.resetAttack();audio.play("dragonFireStop");b.play("stun_start");return;
        }
        if((b.rushing||b.charging())&&(b.interrupted+=damage)>=(b.rushing?b.rule().interrupt:b.rule().imps.interrupt))stunBoss();
        return;
    }
    if(b.dark())audio.play("dragonFireStop");
    double center=b.concert()?300:cy(0)+rh*b.row-76;
    if(b.concert()&&b.phase+1<int(b.script->phases.size()))
        effects.push_back({"jamChange/zomboss_transform",b.x+31,center});
    else{
        const char* debris[]={"bossDebris/animation","bossDebris/animation2","bossDebris/animation3"};
        effects.push_back({debris[b.phase%3],b.effectX(),center});
    }
    b.resetAttack();b.chill=0;b.targets.clear();b.falling=-1;
    if(b.phase+1<int(std::size(b.script->phases))){
        ++b.phase;
        audio.play("Play_Zomb_Global_Zomboss_Wave_Change");
        if(b.concert()){concertStart();return;}
        audio.track(b.music());
        if(b.shark()){b.hp=b.rule().hp;sharkDive(true);return;}
        if(b.rex()){b.hp=b.rule().hp;rexStun();return;}
        if(b.dark()){b.hp=b.rule().hp;b.play("stun_start");return;}
        if(b.gondola()){
            b.hp=b.rule().hp;b.action=nullptr;
            b.move("float_up",cx(b.script->grid.maxCol),1+pick(4),b.script->jumps[0].time);return;
        }
        if(b.ice()){b.hp=b.rule().hp;b.exposed=0;b.crust=crustHP;b.play("cover_up");return;}
        b.jumpTo(0,b.script->grid.maxCol,1+pick(4));
    }else{
        b.dying=true;
        if(b.shark()){
            clearFan();fins.clear();graves.clear();squids.clear();
            b.move("die",cx(b.script->grid.deathCol),b.script->grid.deathRow,duration("shark/die"));
        }else if(b.rex()){
            b.rexAction=nullptr;b.laser=-1;dinos.clear();flames.clear();
            b.move("die",cx(b.script->grid.deathCol),b.script->grid.deathRow,duration("rex/die"));
        }
        else if(b.concert()){graves.clear();rays.clear();concertAction=nullptr;b.play("die");}
        else if(b.dark()){flames.clear();fireballs.clear();b.play("die");}
        else if(b.ice()){b.play("die");graves.clear();winds.clear();snowballs.clear();melts.clear();}
        else if(b.gondola()){
            hazards.clear();graves.clear();b.action=nullptr;
            b.move("float_down",cx(b.script->grid.deathCol),b.script->grid.deathRow,b.script->jumps[0].time);
        }
        else b.jumpTo(0,b.script->grid.deathCol,b.script->grid.deathRow);
        for(auto& e:enemies)if(!e.dead){
            e.dead=true;e.time=e.delay>0?duration(e.key()):0;e.delay=0;
        }
        selected=-1;
        audio.track("");
    }
}
void bossWave(){
    auto& b=boss;auto& p=b.rule();
    bool alternate=p.alt.weight&&pick(p.weights[1])<p.alt.weight;
    auto& ids=alternate?p.alt.pool:p.pool;
    int budget=alternate?p.alt.low+pick(p.alt.high-p.alt.low+1):p.low+pick(p.high-p.low+1);
    size_t first=enemies.size();
    double variance=b.dark()?(b.redux?remixDragon:dragonRules)[b.phase].variance:20;
    while(budget>0){
        vector<string> pool;
        for(auto& id:ids)if(breeds.at(id).points>0&&breeds.at(id).points<=budget)pool.push_back(id);
        if(pool.empty())break;
        auto& id=pool[pick(int(pool.size()))];
        budget-=int(breeds.at(id).points);
        int i=int(enemies.size()-first);
        spawn(id,int(b.row)-i%b.script->grid.rows,b.x-80+roll(-variance,variance),i*.16);
    }
    if(b.dark())for(size_t i=first;i<enemies.size();++i)enemies[i].delay=roll(0,p.cooldown-p.charge);
    if(enemies.size()>first)enemies[first+pick(int(enemies.size()-first))].food=true;
    ++b.volley;b.spawned=true;
}
void launchImps(){
    auto& b=boss;auto& a=b.rule().imps;
    auto& art=breeds.at(a.type).art;
    double x=b.x+b.script->art.dx(b.script->muzzleX+2*art.x);
    double y=cy(0)+rh*b.row+b.script->art.dy(b.script->muzzleY+2*art.y);
    for(int i=0;i<a.count;++i){
        int c=a.first+pick(a.last-a.first+1);
        spawn(a.type,pick(5),x);
        auto& imp=enemies.back();imp.perform("fly");
        imp.impFrom=imp.x;imp.impTo=cx(c)+roll(-15,15);
        imp.impHeight=a.height*.64;
        imp.impY=cy(imp.row)-y;
        imp.landing=a.time+roll(-a.variance,a.variance);
    }
}
void aimRocket(){
    auto& b=boss;auto& p=b.rule();
    vector<Cell> cells;vector<int> weights;
    for(int r=0;r<5;++r)if(abs(r-b.row)<=p.range)
        for(int c=p.first;c<=p.last;++c)if(!stone(c,r)&&(!b.ice()||!cubeAt(c,r))){
            int weight=at(c,r)?p.plantWeight:p.emptyWeight;
            if(p.railWeight)for(auto& t:tilesOnBoard)
                if(t.id=="cart"&&t.c==c&&r>=t.lo&&r<=t.hi)weight=p.railWeight;
            if(p.tileWeight&&!linkAt(c,r).empty())weight=p.tileWeight;
            if(weight>0){cells.push_back({c,r});weights.push_back(weight);}
        }
    if(cells.empty()){bossIdle();return;}
    // Lock onto cells, so the player can slide a minecart out of danger.
    b.targets.clear();b.lockTime=0;
    while(!cells.empty()&&int(b.targets.size())<p.rocketCount){
        int i=discrete_distribution<int>(weights.begin(),weights.end())(rng);
        b.targets.push_back(cells[i]);
        cells.erase(cells.begin()+i);weights.erase(weights.begin()+i);
    }
    string clip=b.ice()?"slingshot":"missile_start";
    if(b.future()){
        auto [x,y]=b.targets.front();
        auto tile=linkAt(x,y);
        int i=0;
        for(auto name:{"linkalpha","linkbeta","linkgamma","linkdelta","linkepsilon"}){
            ++i;if(tile==name)clip="linktile"+to_string(i)+"_start";
        }
    }
    b.play(clip);
    audio.play("Play_Zomb_Global_Zomboss_Attack_Reticle_Start_Appear");
}
void rocketImpact(int c,int r){
    auto& b=boss;
    // The Mechasaur uses a center-pivoted projectile and reticle.
    effects.push_back({b.missileRig()+"missile_explosion",cx(c),cy(r)+(b.rex()?0:47)});
    if(b.ice()){
        if(at(c,r))freezePlant(c,r,true);
        else if(!stone(c,r)&&!cubeAt(c,r)&&c<9-b.script->grid.reserved)graves.push_back({c,r,iceHP});
        return;
    }
    if(b.future()){
        bool hit=at(c,r)||!linkAt(c,r).empty();
        audio.play(hit?"Play_Zomb_Future_Zomboss_Attack_Projectile_Impact":"Play_Zomb_Future_Zomboss_Attack_Projectile_NoDamage");
        erase_if(tilesOnBoard,[&](auto& t){return t.c==c&&t.r==r&&t.id.starts_with("link");});
    }
    if(auto p=at(c,r);p&&p->burst<=0)p->hp=0;
    for(auto& e:enemies)if(e.row==r&&abs(e.x-cx(c))<cw*.5)hurt(e,50000);
    if(!b.script->grid.stones)return;
    vector<Cell> pool;
    for(int dx=-1;dx<=1;++dx)for(int dy=-1;dy<=1;++dy){
        int x=c+dx,y=r+dy;
        if(x>=0&&x<9-b.script->grid.reserved&&row(y)&&!at(x,y)&&!stone(x,y))pool.push_back({x,y});
    }
    shuffle(pool.begin(),pool.end(),rng);
    for(int i=0;i<min(b.script->grid.stones,int(pool.size()));++i)graves.push_back({pool[i].c,pool[i].r});
}
void bossStep(){
    auto& b=boss;int c=int(round((b.x-cx(0))/cw)),r=int(b.row);
    int dc=0,dr=0;
    if(roll(0,1)<b.rule().vertical)dr=r<=1?1:r>=4?-1:pick(2)?1:-1;
    else dc=c<=b.script->grid.minCol?1:c>=b.script->grid.maxCol?-1:pick(2)?1:-1;
    for(auto& p:plants)if(p.hp>0&&p.c==c-1&&b.covers(p.r)&&c>b.script->grid.minCol){dc=-1;dr=0;break;}
    string clip=dr?(dr>0?"walk_down":"walk_up"):(dc>0?"walk_backwards":"walk_forward");
    b.move(clip,cx(c+dc),r+dr,duration(b.rig+clip));--b.steps;
}
void bossAction(){
    auto& b=boss;auto& p=b.rule();
    if(b.gondola()){gondolaAction();return;}
    int action=discrete_distribution<int>(std::begin(p.weights),std::end(p.weights))(rng);
    if(b.ice()){
        if(action==0)b.play("glacier_column_"+to_string(1+pick(int(std::size(glacierSpawns)))));
        else if(action==1)b.play("wind_"+to_string(1+pick(4)));
        else aimRocket();
        return;
    }
    if(action==0){b.steps=p.minSteps+pick(p.maxSteps-p.minSteps+1);bossStep();}
    if(action==1)b.jumpTo(1,b.script->grid.minCol+pick(b.script->grid.maxCol-b.script->grid.minCol+1),1+pick(4));
    if(action==2){
        b.backing=true;b.move("walk_backwards",b.x+p.backup,b.row,p.windup);
        audio.play(p.rushSound);
    }
    if(action==3)aimRocket();
    if(action==4){
        auto& a=p.imps;
        int volleys=a.repeatMin+(a.repeatMax>a.repeatMin?pick(a.repeatMax-a.repeatMin+1):0);
        b.repeat=max(0,volleys-1);
        b.play("missile_start");
    }
}
void layGlacier(int c,int r){
    if(at(c,r)){freezePlant(c,r,true);return;}
    if(stone(c,r)||cubeAt(c,r))return;
    auto& pool=glacierSpawns[c];int total=0;
    for(auto& entry:pool)total+=entry.second;
    int roll=pick(total);
    for(auto& [id,weight]:pool)if((roll-=weight)<0){
        if(id.empty())graves.push_back({c,r,iceHP});
        else{
            spawn(id,r,cx(c));auto& e=enemies.back();
            e.cube=iceHP;e.perform("iceblock");
        }
        break;
    }
}
void tickBoss(){
    auto& b=boss;auto& p=b.rule();auto& clip=b.clip;
    b.flash-=dt;b.chill=max(0.,b.chill-dt);
    if(!b.targets.empty())b.lockTime+=dt;
    if(b.falling>0&&(b.falling-=dt)<=0){
        if(!b.future())audio.play(b.ice()?"Play_Zomb_IceAge_Zomboss_SlingShot_IceImpact":(b.script==&cowboyBoss||b.script==&remix_cowboyBoss)?"Play_Zomb_WildWest_Zomboss_Attack_Projectile_Impact":
                                        "Play_Zomb_Egypt_Zomboss_Attack_Projectile_Impact");
        for(auto [c,r]:b.targets)rocketImpact(c,r);
        b.targets.clear();b.falling=-1;
    }
    double step=dt*(b.chill>0?.5:1);
    if(!b.dying&&clip!="intro"&&!b.rushing&&!b.backing&&!b.stunned())step*=p.rate;
    if(clip.starts_with("jump_")&&clip!="jump_mid")step*=b.script->jumps[b.jump].rate;
    double speed=b.rushing?p.startRate+(p.endRate-p.startRate)*min(1.,b.clock/p.rush):1;
    double prev=b.t;b.t+=step*speed;b.clock+=step;
    double length=duration(b.rig+clip);
    if(clip=="rocket_launch_fire"&&prev<=b.script->fireAt&&b.script->fireAt<b.t)launchImps();
    for(auto& cue:b.script->cues)if(clip==cue.clip&&cue.time>=prev&&cue.time<b.t){
        audio.play(cue.event);
        if(b.rex()&&clip=="lazer_buildup"&&string_view(cue.event).ends_with("_Laser_Fire"))b.laser=0;
        if(b.rex()&&clip=="rocket_launch"&&string_view(cue.event).ends_with("_Rocket_Fire")){
            b.falling=b.rexAction->hitTime;audio.play(b.rexAction->whistle);
        }
        if(clip=="slingshot"&&string_view(cue.event).ends_with("_IceLaunch"))b.falling=p.hitTime;
        if(clip=="rocket_launch"&&string_view(cue.event).ends_with("_Launch")){
            b.falling=p.hitTime;audio.play(p.whistle);
        }
    }
    if(b.shark()){tickShark(length);return;}
    if(b.rex()){tickRex(length,step);return;}
    if(b.concert()){tickConcert(length);return;}
    if(b.dark()){tickDragon(prev,length);return;}
    if(b.ice()&&!b.dying){
        if(b.exposed>0&&(b.exposed-=dt)<=0){
            b.crust=crustHP;b.play("cover_up");
            if(b.falling<0)b.targets.clear();
            return;
        }
        if(clip.starts_with("glacier_column_")){
            // PAM column 1 is nearest the mech. Each jet travels from the bottom up.
            int jet=clip.back()-'1';
            for(int i=0;i<5;++i)if(prev<=glacierTimes[jet][i]&&glacierTimes[jet][i]<b.t)
                layGlacier(int(std::size(glacierSpawns))-1-jet,4-i);
        }
        if(clip.starts_with("wind_")&&prev<=windRelease&&windRelease<b.t){
            int r=clip.back()-'1';startWind({r,r+1});
        }
    }
    if(b.gondola()&&clip=="sandbag_drop"&&prev<=bagRelease&&bagRelease<b.t)
        hazards.push_back({HazardType::Bag,8,b.dropRow,100,roll(bagMotion[1],bagMotion[0]),roll(bagMotion[3],bagMotion[2])});
    if(clip.starts_with("float_")||clip.starts_with("walk_")||clip=="jump_mid"||clip=="stun_start"){
        double f=min(1.,b.clock/b.span);
        if(b.rushing)f*=f;
        if(b.gondola())f=f*f*(3-2*f);
        b.x=b.x0+(b.x1-b.x0)*f;b.row=b.r0+(b.r1-b.r0)*f;
        if(clip=="jump_mid")b.lift=4*f*(1-f)*b.script->jumps[b.jump].height*.64;
    }
    if(!b.dying&&((clip.starts_with("walk_")&&!b.backing)||clip=="jump_land")){
        for(auto& plant:plants)if(plant.hp>0&&b.covers(plant.r)&&abs(cx(plant.c)-b.x)<cw*.6){
            if(plant.burst>0){if(b.rushing){stunBoss();return;}}
            else if(plant.k==9){b.chill=p.chill;plant.hp=0;audio.play("ice");}
            else plant.hp=0;
        }
        if(b.rushing)for(auto& e:enemies)if(b.covers(e.row)&&abs(e.x-b.x)<cw*.65)hurt(e,50000);
    }
    if(clip=="zombie_portal_loop"&&!b.spawned&&b.clock>=p.charge)bossWave();
    if(b.clock+1e-8<(b.span>0?b.span:length)){
        if(b.t>=length)b.t-=length;
        return;
    }
    if(clip.starts_with("float_")){
        if(b.dying)b.play("die_idle");
        else if(b.action)b.play(b.action->clip);
        else bossIdle();
    }else if(clip=="zombie_drop")gondolaDrop();
    else if(clip=="zombie_drop_loop")b.play("zombie_drop_end");
    else if(clip=="air_strike")gondolaPilots();
    else if(clip=="air_strike_loop")b.play("air_strike_end");
    else if(clip=="reveal")b.play("stun",p.stun);
    else if(clip=="intro")bossIdle();
    else if(clip=="idle")bossAction();
    else if(b.backing){
        b.backing=false;b.rushing=true;
        b.move("walk_forward",cx(0)-p.overshoot,b.row,p.rush);
    }else if(b.rushing||clip=="stun_end"){
        b.resetAttack();b.jumpTo(0,b.script->grid.maxCol,1+pick(4));
    }else if(clip=="stun_start")b.play(b.future()?"stun_idle":"stun_loop",p.stun);
    else if(clip=="stun_loop"||clip=="stun_idle")b.play("stun_end");
    else if(clip=="jump_start")b.move("jump_mid",b.x1,b.r1,b.script->jumps[b.jump].time);
    else if(clip=="jump_mid"){b.lift=0;b.play("jump_land");}
    else if(clip=="jump_land"){
        if(b.dying)b.play("die");
        else if(b.jump==1)b.play("zombie_portal_start");
        else{if(b.hp<=0)b.hp=p.hp;bossIdle();}
    }else if(clip=="zombie_portal_start"){
        b.steps=p.minWaves+(p.maxWaves>p.minWaves?pick(p.maxWaves-p.minWaves+1):0);
        b.spawned=false;b.play("zombie_portal_loop",p.charge+p.cooldown);
    }else if(clip=="zombie_portal_loop"){
        if(--b.steps>0){b.spawned=false;b.play("zombie_portal_loop",p.charge+p.cooldown);}
        else b.play("zombie_portal_end");
    }
    else if(clip=="missile_start"||clip.starts_with("linktile"))b.play(p.imps.count?"rocket_launch_start":"rocket_launch");
    else if(clip=="rocket_launch_start"){b.interrupted=0;b.play("rocket_launch_loop",p.imps.delay);}
    else if(clip=="rocket_launch_loop")b.play("rocket_launch_fire");
    else if(clip=="rocket_launch_fire"&&b.repeat>0){--b.repeat;b.play("rocket_launch_start");}
    else if(clip=="die")b.play(b.ice()?"die_talk":"die_idle");
    else if(clip=="die_idle")b.play("die_talk");
    else if(clip=="die_talk")b.play("die_exit");
    else if(clip=="die_exit")finish(true);
    else if(b.steps>0)bossStep();
    else bossIdle();
}
