// Inside Game. Grave ambushes choose their tiles after the warning.
struct GraveRise {const NightWave* action;size_t slot;};
vector<GraveRise> pendingRises;
struct Potion {int c,r;bool speed;};
struct Flame {int c,r;double time,age=0;};
struct Fireball {int c,r;double time;bool imp;};
vector<Potion> potions;
vector<Flame> flames;
vector<Fireball> fireballs;
double potionTimer=0;
int fireLane=0,fireColumn=0,impCount=0;
bool darkBlocked(int c,int r,int k){
    if(k==11)if(auto g=stone(c,r);g&&g->kind==3)return true;
    for(auto& p:potions)if(p.c==c&&p.r==r)return true;
    for(auto& f:flames)if(f.c==c&&f.r==r)return true;
    return false;
}
void addPotion(){
    vector<Cell> empty;
    for(int c=0;c<9;c++)for(int r=0;r<5;r++)
        if(!at(c,r)&&!stone(c,r)&&!darkBlocked(c,r,0))empty.push_back({c,r});
    if(empty.empty())return;
    auto [c,r]=empty[pick(int(empty.size()))];
    potions.push_back({c,r,pick(2)!=0});
}
void resetNight(){
    pendingRises.clear();
    potions.clear();flames.clear();fireballs.clear();
    if(world!=7)return;
    auto& a=stage().potions;
    for(int i=0;i<a.initial;++i)addPotion();
    potionTimer=roll(a.lo,a.hi);
    for(auto& g:graves)if(g.kind==3){g.hp=timedHP;g.timer=timedFirst;}
}
bool canRise(const Grave& g,const NightWave& a)const{
    return g.hp>0&&find(a.kinds.begin(),a.kinds.end(),g.kind)!=a.kinds.end();
}
void nightWave(const NightWave& a,size_t slot){
    if(!a.positions.empty()){
        auto cells=a.positions;
        shuffle(cells.begin(),cells.end(),rng);
        size_t i=0;
        for(auto [c,r]:cells){
            if(i==a.kinds.size())break;
            if(c<0||c>=9||!row(r)||at(c,r)||stone(c,r)||darkBlocked(c,r,0))continue;
            int kind=a.kinds[i++];
            graves.push_back({c,r,double(kind==3?timedHP:darkGraveHP),double(timedFirst),0,kind});
            effects.push_back({"graveRise/animation",cx(c),cy(r)});
        }
        if(i)audio.play("rise");
        return;
    }
    if(a.suppressIfEmpty&&none_of(graves.begin(),graves.end(),[&](auto& g){return canRise(g,a);}))return;
    pendingRises.push_back({&a,slot});
    audio.play("Play_Gravestone_rumble");announce(7);
}
bool resolveRise(GraveRise rise){
    const auto& a=*rise.action;
    if(waveAge<=a.wait+1e-8)return false;
    vector<Cell> live;
    for(auto& g:graves)if(canRise(g,a))live.push_back({g.c,g.r});
    shuffle(live.begin(),live.end(),rng);
    for(size_t i=0;i<min(a.zombies.size(),live.size());++i){
        groundBurst(live[i].c,live[i].r);
        spawn(a.zombies[i],live[i].r,cx(live[i].c));
        enemies.back().coin=waveCoin(rise.slot+i);
    }
    return true;
}
void nightBreak(const Grave& g){
    double x=cx(g.c),y=cy(g.r);
    if(!g.eaten){
        effects.push_back({"graveBreak/animation",x,y+25});
        audio.play("Play_Zomb_Egypt_Grave_Crumble");
    }
    if(g.kind==1)for(int dx:{-24,24})drop(x+dx,y,graveSun/2);
    if(g.kind==2)dropFood(x,y,54);
}
void ignite(int c,int r,double time){
    if(auto p=at(c,r);p&&p->burst<=0){
        effects.push_back({"scorch/animation",cx(c),cy(r)+40});
        p->hp=0;
    }
    if(auto g=stone(c,r))g->hp=0;
    for(auto& f:flames)if(f.c==c&&f.r==r){f.time=time;f.age=0;return;}
    flames.push_back({c,r,time});
}
void nightTick(){
    erase_if(pendingRises,[&](auto rise){return resolveRise(rise);});
    for(auto& g:graves)if(g.kind==3&&g.hp>0){
        g.age+=dt;
        if(g.age>=timedExpiry)g.hp=0;
        else if((g.timer-=dt)<=0){
            spawn("dark_imp",g.r,cx(g.c));g.timer=timedInterval;audio.play("Play_Gravestone_rumble");
        }
    }
    auto& a=stage().potions;
    if(a.limit&&(potionTimer-=dt)<=0){
        if(int(potions.size())<a.limit)addPotion();
        potionTimer=roll(a.lo,a.hi);
    }
    erase_if(potions,[&](auto& p){
        for(auto& e:enemies)if(e.targetable()&&e.row==p.r&&abs(e.x-cx(p.c))<cw*.36){
            bool crush=e.b->id=="dark_gargantuar";
            int& n=p.speed?e.speedPotions:e.powerPotions;
            if(!crush&&n<3){
                if(p.speed)e.rate*=potionSpeed[n+1]/potionSpeed[n];
                else e.hp+=e.b->hp*.5;
                ++n;
            }
            effects.push_back({string(p.speed?"pinkPotion":"redPotion")+(crush?"DESTROYED/animation":"POOF/animation"),cx(p.c),cy(p.r)});
            if(!crush)effects.push_back({p.speed?"pinkSplash/animation":"redSplash/animation",cx(p.c),cy(p.r)+27});
            audio.play(crush?"Play_Plant_Potion_Crushed_Glass":p.speed?"Play_Plant_EvilShroom_Speed":"Play_Plant_EvilShroom_Toughness");
            return true;
        }
        return false;
    });
    erase_if(fireballs,[&](auto& f){
        if((f.time-=dt)>0)return false;
        if(f.imp){spawn("dark_imp_dragon",f.r,cx(f.c));enemies.back().perform("transition");}
        else ignite(f.c,f.r,(boss.redux?remixDragon:dragonRules)[boss.phase].lobTime);
        effects.push_back({f.imp?"dragonBall/impact2":"dragonBall/impact",cx(f.c),cy(f.r)});
        audio.play(f.imp?"Play_Zomb_DarkAges_Zomboss_Fireball_Impact_02":"Play_Zomb_DarkAges_Zomboss_Fireball_Impact_01");
        return true;
    });
    tickFlames();
}
void tickFlames(){
    erase_if(flames,[&](auto& f){
        f.age+=dt;
        for(auto& e:enemies)if(e.targetable()&&e.row==f.r&&abs(e.x-cx(f.c))<cw*.5&&e.b->id!="dark_imp_dragon")hurt(e,1e6,DeathFx::Ash);
        return (f.time-=dt)<=0;
    });
}
void dragonBreath(){
    boss.interrupted=0;
    fireLane=int(boss.row)-pick(boss.script->grid.rows);
    fireColumn=9-boss.script->grid.reserved;
    boss.play("fire_attack");
}
void dragonLob(){
    auto& b=boss;auto& a=(boss.redux?remixDragon:dragonRules)[b.phase];
    b.interrupted=0;
    vector<Cell> pool;
    for(int c=a.first;c<9-b.script->grid.reserved;++c)
        for(int r=0;r<5;++r)pool.push_back({c,r});
    shuffle(pool.begin(),pool.end(),rng);
    if(roll(0,1)<a.magnet)stable_partition(pool.begin(),pool.end(),[&](Cell t){
        auto p=at(t.c,t.r);return !p||p->k!=39;
    });
    impCount=a.minImps+pick(a.maxImps-a.minImps+1);
    int total=impCount+a.minBalls+pick(a.maxBalls-a.minBalls+1);
    b.targets.assign(pool.end()-min(total,int(pool.size())),pool.end());
    b.play("fire_bomb");
}
void tickDragon(double prev,double length){
    auto& b=boss;auto& p=b.rule();auto& a=(boss.redux?remixDragon:dragonRules)[b.phase];auto& clip=b.clip;
    if(clip=="intro"&&prev<=darkBoss.fireAt&&darkBoss.fireAt<b.t)
        erase_if(graves,[&](auto& g){return g.c>=9-darkBoss.grid.reserved-1;});
    if(clip=="idle"&&b.steps){
        double t=min(1.,b.clock/b.span);b.row=b.r0+(b.r1-b.r0)*t*t*(3-2*t);
    }
    if(clip=="summoning"&&!b.spawned&&b.t>=p.charge)bossWave();
    if(clip=="fire_attack_idle"){
        int front=int((9-darkBoss.grid.reserved)*max(0.,1-b.clock/a.fillTime));
        while(fireColumn>front)ignite(--fireColumn,fireLane,a.fireTime);
    }
    if(b.clock+1e-8<(b.span>0?b.span:length))return;
    if(clip=="idle"&&!b.steps){
        int choice=discrete_distribution<int>(std::begin(p.weights),std::end(p.weights))(rng);
        if(!choice){
            int r=int(b.row);b.steps=1;
            b.move("idle",b.x,r+(r<=1?1:r>=4?-1:pick(2)?1:-1),.65);
        }else if(choice==1){b.spawned=false;b.play("summoning");}
        else if(choice==2)dragonBreath();
        else dragonLob();
    }else if(clip=="fire_attack"){b.play("fire_attack_idle",a.fillTime);audio.play("dragonFireLoop");}
    else if(clip=="fire_attack_idle")b.play("fire_attack_end");
    else if(clip=="fire_bomb"||clip=="fire_bomb_loop"){
        if(b.targets.empty()){b.play("fire_bomb_end");return;}
        auto [c,r]=b.targets.back();b.targets.pop_back();
        fireballs.push_back({c,r,1.3,int(b.targets.size())<impCount});
        b.play("fire_bomb_loop");
    }else if(clip=="vulnerable")b.play("vulnerable_loop",magnetStun);
    else if(clip=="vulnerable_loop")b.play("vulnerable_end");
    else if(clip=="stun_start")b.play("stun_loop",p.stun);
    else if(clip=="stun_loop")b.play("stun_end");
    else if(clip=="die")b.play("die_talk");
    else if(clip=="die_talk")b.play("die_exit");
    else if(clip=="die_exit")finish(true);
    else bossIdle();
}
