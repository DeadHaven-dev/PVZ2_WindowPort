// Inside Game. Day 25 runs the mech's action table in place of WaveManager.
struct Mech {
    const BossScript* script=&egyptBoss;
    string rig="sphinx/";
    void init(int world){
        if(world==2){script=&pirateBoss;rig="plank/";}
        if(world==3){script=&cowboyBoss;rig="warwagon/";}
        x=cx(script->grid.col);row=script->grid.row;hp=rule().hp;
    }
    string music()const{
        if(phase)return "bossMusic"+to_string(phase+1);
        if(script==&cowboyBoss)return "cowboyBossMusic";
        return script==&pirateBoss?"pirateBossMusic":"bossMusic";
    }
    int phase=0,steps=0,jump=0,volley=0;
    double hp=0,flash=0,chill=0,t=0,clock=0,span=0,lift=0,interrupted=0;
    double x=0,row=0,x0=x,r0=row,x1=x,r1=row;
    vector<Cell> targets;
    double falling=-1,lockTime=0;
    string missileRig()const{return script==&cowboyBoss?"cowboyRocket/":"rocket/";}
    bool spawned=false,rushing=false,backing=false,dying=false;
    string clip="intro";
    const BossPhase& rule() const{return script->phases[phase];}
    int damageState()const{
        return rule().halfDamage&&hp<=rule().hp*.5&&(hp>0||dying)?rule().halfDamage:rule().damage;
    }
    bool covers(int r)const{return r<=round(row)&&r>round(row)-script->grid.rows;}
    bool vulnerable()const{return hp>0&&clip!="intro"&&clip!="jump_mid"&&!dying;}
    bool inLane(int r)const{return vulnerable()&&covers(r);}
    bool charging()const{return clip=="rocket_launch_loop";}
    bool stunned()const{return clip.starts_with("stun_");}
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
        rushing=backing=false;steps=0;interrupted=0;
    }
} boss;

void bossIdle(){
    auto& p=boss.rule();
    boss.resetAttack();
    boss.play("idle",roll(p.idleMin,p.idleMax));
}
void stunBoss(){
    auto& b=boss;
    b.resetAttack();
    b.move("stun_start",min(cx(b.script->grid.maxCol),b.x+80),b.row,.4);
}
void hitBoss(double damage){
    auto& b=boss;
    if(!b.vulnerable())return;
    b.flash=.08;
    b.hp=max(0.,b.hp-damage*(b.stunned()?b.rule().stunScale:1));
    if(b.hp>0){
        if((b.rushing||b.charging())&&(b.interrupted+=damage)>=(b.rushing?b.rule().interrupt:b.rule().imps.interrupt))stunBoss();
        return;
    }
    b.resetAttack();b.chill=0;b.targets.clear();b.falling=-1;
    if(b.phase+1<int(std::size(b.script->phases))){
        ++b.phase;
        audio.play("Play_Zomb_Global_Zomboss_Wave_Change");
        audio.track(b.music());
        b.jumpTo(0,b.script->grid.maxCol,1+pick(4));
    }else{
        b.dying=true;b.jumpTo(0,b.script->grid.deathCol,b.script->grid.deathRow);
        for(auto& e:enemies)if(!e.dead){
            e.dead=true;e.time=e.delay>0?duration(e.key()):0;e.delay=0;
        }
        selected=-1;
        audio.track("");
    }
}
void bossWave(){
    auto& b=boss;auto& p=b.rule();
    int budget=p.low+pick(p.high-p.low+1);
    size_t first=enemies.size();
    while(budget>0){
        vector<string> pool;
        for(auto& id:p.pool)if(breeds.at(id).points>0&&breeds.at(id).points<=budget)pool.push_back(id);
        if(pool.empty())break;
        auto& id=pool[pick(int(pool.size()))];
        budget-=int(breeds.at(id).points);
        int i=int(enemies.size()-first);
        spawn(id,int(b.row)-i%b.script->grid.rows,b.x-80+roll(-20,20),i*.16);
    }
    if(enemies.size()>first)enemies[first+pick(int(enemies.size()-first))].food=true;
    ++b.volley;b.spawned=true;
}
void launchImps(){
    auto& b=boss;auto& a=b.rule().imps;
    for(int i=0;i<a.count;++i){
        int c=a.first+pick(a.last-a.first+1);
        spawn(a.type,pick(5),b.x-55);
        auto& imp=enemies.back();imp.perform("fly");
        imp.impFrom=imp.x;imp.impTo=cx(c)+roll(-15,15);
        imp.impHeight=a.height*.64;
        // All six arcs leave the same muzzle, independent of the landing lane.
        imp.impY=cy(imp.row)-cy(int(b.row))+172;
        imp.landing=a.time+roll(-a.variance,a.variance);
    }
}
void aimRocket(){
    auto& b=boss;auto& p=b.rule();
    vector<Cell> cells;vector<int> weights;
    for(int r=0;r<5;++r)if(abs(r-b.row)<=p.range)
        for(int c=p.first;c<=p.last;++c)if(!stone(c,r)){
            int weight=at(c,r)?p.plantWeight:p.emptyWeight;
            if(p.railWeight)for(auto& t:tilesOnBoard)
                if(t.id=="cart"&&t.c==c&&r>=t.lo&&r<=t.hi)weight=p.railWeight;
            cells.push_back({c,r});weights.push_back(weight);
        }
    if(cells.empty()){bossIdle();return;}
    // Lock onto cells, so the player can slide a minecart out of danger.
    b.targets.clear();b.lockTime=0;
    while(!cells.empty()&&int(b.targets.size())<p.rocketCount){
        int i=discrete_distribution<int>(weights.begin(),weights.end())(rng);
        b.targets.push_back(cells[i]);
        cells.erase(cells.begin()+i);weights.erase(weights.begin()+i);
    }
    b.play("missile_start");
    audio.play("Play_Zomb_Global_Zomboss_Attack_Reticle_Start_Appear");
}
void rocketImpact(int c,int r){
    auto& b=boss;
    effects.push_back({b.missileRig()+"missile_explosion",cx(c),cy(r)+47});
    if(auto p=at(c,r);p&&!p->burst)p->hp=0;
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
    int action=discrete_distribution<int>(std::begin(p.weights),std::end(p.weights))(rng);
    if(action==0){b.steps=p.minSteps+pick(p.maxSteps-p.minSteps+1);bossStep();}
    if(action==1)b.jumpTo(1,b.script->grid.minCol+pick(b.script->grid.maxCol-b.script->grid.minCol+1),1+pick(4));
    if(action==2){
        b.backing=true;b.move("walk_backwards",b.x+p.backup,b.row,p.windup);
        audio.play(p.rushSound);
    }
    if(action==3)aimRocket();
    if(action==4)b.play("missile_start");
}
void tickBoss(){
    auto& b=boss;auto& p=b.rule();auto& clip=b.clip;
    b.flash-=dt;b.chill=max(0.,b.chill-dt);
    if(!b.targets.empty())b.lockTime+=dt;
    if(b.falling>0&&(b.falling-=dt)<=0){
        audio.play(b.script==&cowboyBoss?"Play_Zomb_WildWest_Zomboss_Attack_Projectile_Impact":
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
        if(clip=="rocket_launch"&&string_view(cue.event).ends_with("_Launch")){
            b.falling=p.hitTime;audio.play(p.whistle);
        }
    }
    if(clip.starts_with("walk_")||clip=="jump_mid"||clip=="stun_start"){
        double f=min(1.,b.clock/b.span);
        if(b.rushing)f*=f;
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
    if(clip=="intro")bossIdle();
    else if(clip=="idle")bossAction();
    else if(b.backing){
        b.backing=false;b.rushing=true;
        b.move("walk_forward",cx(0)-p.overshoot,b.row,p.rush);
    }else if(b.rushing||clip=="stun_end"){
        b.resetAttack();b.jumpTo(0,b.script->grid.maxCol,1+pick(4));
    }else if(clip=="stun_start")b.play("stun_loop",p.stun);
    else if(clip=="stun_loop")b.play("stun_end");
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
    else if(clip=="missile_start")b.play(p.imps.count?"rocket_launch_start":"rocket_launch");
    else if(clip=="rocket_launch_start"){b.interrupted=0;b.play("rocket_launch_loop",p.imps.delay);}
    else if(clip=="rocket_launch_loop")b.play("rocket_launch_fire");
    else if(clip=="die")b.play("die_idle");
    else if(clip=="die_idle")b.play("die_talk");
    else if(clip=="die_talk")b.play("die_exit");
    else if(clip=="die_exit")finish(true);
    else if(b.steps>0)bossStep();
    else bossIdle();
}
