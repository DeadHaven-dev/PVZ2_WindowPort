// Inside Game. The boost pulse lingers briefly when a Moonflower is removed.
void todayStart(Plant& p){
    if(p.k==84){p.cool=firstSun(p.k);p.interval=moonInitial;}
    if(p.k==90)p.anim="plant";
}
void todayFeed(Plant& p){
    p.burst=1;
    if(p.k==84)audio.play("Play_Plant_Potato_Nitro");
    if(p.k==88){p.interval=grimDuration;cavePose(p,"plantfood_start");}
    else if(p.k==90){p.growth=0;cavePose(p,"pf_burrow");}
    else cavePose(p,"plantfood");
}
int todayArmor(const Plant& p,float x,float y){
    if(p.k==90)return p.anim=="unwrap"?1<<p.growth:0;
    if(p.k==89)return 0;
    if(p.k==84)pose(p.age<duration("moonAura/spawn")?"moonAura/spawn":"moonAura/animation_loop",p.age,x,y+10);
    int mask=p.shadow>0?2:1;
    if(p.k==85){
        // Each petal has separate normal and Plant Food layers.
        int remaining=7&~((1<<p.growth)-1);
        int upgraded=int(p.priorHp)&remaining;
        mask|=((remaining^upgraded)<<2)|(upgraded<<5)|(upgraded?256:512);
    }
    if(p.k==88&&p.shadow>0)mask|=(7>>p.growth)<<2;
    if(p.k==88&&p.anim=="attack_loop"){
        double reach=min(p.interval,p.time*grimSpeed*.64);
        for(double dx=0;dx<reach;dx+=50)pose("grimBeam/animation",p.time,x+dx,y+23);
    }
    return -mask;
}
void moonShield(const Plant& p,float x,float y){
    double amount=(p.hp-seeds[84].hp)/seeds[2].hp;
    string id="moonShield/plantfood_shield";
    pose(id+(p.barrierAge<duration(id+"ON")?"ON":amount<.33?"Idle_damage2":amount<.67?"Idle_damage1":"Idle"),p.barrierAge,x,y);
}
void moonGrow(Plant& p,bool release){
    if(p.age<=dt)audio.play("Play_Plant_Moonflower_Spawn");
    p.barrierAge+=dt;
    bool pulse=(p.interval-=dt)<=1e-8;
    if(pulse||release){
        int count=0;
        for(auto& q:plants)if(&p!=&q&&q.k>=84&&q.k<=88&&q.hp>0&&!q.wizard&&hypot(q.c-p.c,q.r-p.r)<=moonRange){
            ++count;
            if(pulse)q.shadow=moonTime;
        }
        if(pulse)p.interval+=moonPulse;
        if(release){
            produceSun(p,int(p.burst>0?moonMax:min(moonMax,moonBase+count*moonNeighbor)));
            if(p.burst>0){p.hp=seeds[84].hp+seeds[2].hp;p.barrierAge=0;}
        }
    }
}
void infectShadow(Enemy& e,bool spreading){
    e.poison=poisonDuration;e.contagious|=spreading;
    effects.push_back({"poisonPop/special",e.x,cy(e.row)});
}
void eatShroom(Enemy& e,Plant& p){
    if(p.burst>0)return;
    infectShadow(e,p.shadow>0);
    p.hp=0;
    audio.play("Play_Plant_ShadowShroom_Attack");
}
void drawPoison(const Enemy& z,float x,float foot){
    pose("poison/animation",poisonDuration-z.poison,x-21,foot-14,violetScale(z));
}
static float violetScale(const Enemy& z){
    return float(1-.5*min(1.,z.shrink/violetTime));
}
bool todayStatus(Enemy& e){
    if(e.shrink>0)e.shrink=min(violetTime,e.shrink+dt);
    if(e.poison<=0)return false;
    // Poison attacks the body under armor. Keep normal kill and Plant Food bookkeeping.
    if(e.contagious)for(auto& z:enemies)if(!z.poison&&z.targetable()&&z.row==e.row&&abs(e.x-z.x)<.6*cw)infectShadow(z,true);
    double armor=e.armor,flash=e.flash;e.armor=0;
    hurt(e,poisonDps*min(dt,e.poison));
    e.armor=armor;e.poison=max(0.,e.poison-dt);
    e.flash=flash;
    return e.dead;
}
void violetWave(Plant& p){
    effects.push_back({"violetWave/animation",cx(p.c),cy(p.r)});
    bool shrunk=false;
    for(auto& e:enemies)if(!e.shrink&&e.x<1260&&e.targetable()&&
          (p.burst>0||hypot((e.x-cx(p.c))/cw,e.row-p.r)<=violetRadius+1e-6)){
        auto& id=e.b->id;
        if(find(std::begin(violetExclude),std::end(violetExclude),id)!=std::end(violetExclude))continue;
        if(id.ends_with("_imp")||id=="imp"||id=="chicken"||id=="iceage_weasel"){hurt(e,50000);continue;}
        e.shrink=dt;shrunk=true;
        effects.push_back({id.ends_with("_gargantuar")?"violetGiant/animation":"violet/animation",e.x,cy(e.row)});
    }
    if(shrunk)audio.play("Play_Plant_ShrinkingViolet_Wisp");
}
void shadeStrike(Plant& p){
    // The three clips are level tiers with different projectile sizes. Adventure uses tier one.
    bool upgraded=int(p.priorHp)&(1<<p.growth);
    auto melee=beachReach(p,shadeLeft,shadeRight);
    if(melee)hurt(*melee,upgraded?shadeStrong:shadeSlap);
    else if(boss.inLane(p.r)&&boss.meleeDistance(cx(p.c))<=shadeRight*cw/64)hitBoss(upgraded?shadeStrong:shadeSlap,upgraded);
    else if(p.shadow>0){
        int i=upgraded?1:0;
        auto& s=shadeLeaves[i];
        double x=cx(p.c)+20,y=cy(p.r)-12;
        Shot q{85,p.r,x,y,x,y,0,s.speed*cw/64,s.damage,0};
        q.vy=roll(s.lo,s.hi);q.boost=upgraded;shots.push_back(q);
        audio.play("Play_Plant_NightShade_Fire");
    }else return;
    p.priorHp=int(p.priorHp)&~(1<<p.growth);
    if(!p.growth++)p.interval=shadeReload;
}
bool shadeTravel(Shot& q){
    q.x+=q.speed*dt;
    if(q.x>1280)return true;
    for(auto& e:enemies)if(e.targetable()&&e.row==q.r&&beachCanHit(e,85,q.boost)&&abs(hitX(e)-q.x)<15+halfHit(e)){
        hurt(e,q.damage);audio.play("Play_Plant_NightShade_Impact");return true;
    }
    for(auto& g:graves)if(g.hp>0&&g.r==q.r&&abs(cx(g.c)-q.x)<41){
        g.hp-=q.damage;audio.play("Play_Plant_NightShade_Impact");return true;
    }
    if(boss.inLane(q.r)&&abs(boss.x-q.x)<boss.halfWidth()+15){
        hitBoss(q.damage,q.boost);audio.play("Play_Plant_NightShade_Impact");return true;
    }
    return false;
}
bool duskFire(const Plant& p,bool fire){
    auto& s=seeds[87];
    auto launch=[&](int r,double goal,bool pf){
        double x=cx(p.c)+(pf?0:s.dx),y=cy(p.r)+(pf?-40:s.dy)+22;
        Shot q{87,r,x,y,x,y,goal,(goal-x)/duskTime,pf?duskDirect:s.damage,0};
        q.boost=pf;shots.push_back(q);
    };
    if(p.burst>0){
        vector<pair<int,double>> targets;
        for(auto& e:enemies)if(e.targetable()&&e.x<1250)targets.emplace_back(e.row,e.x);
        if(boss.vulnerable())targets.emplace_back(int(boss.row),boss.x);
        if(targets.empty())for(auto& g:graves)if(g.hp>0)targets.emplace_back(g.r,cx(g.c));
        shuffle(targets.begin(),targets.end(),rng);
        for(int i=0;i<duskCount;++i){
            if(targets.empty())launch(pick(5),cx(3+pick(6)),true);
            else{auto [r,x]=targets[i%targets.size()];launch(r,x,true);}
        }
        return true;
    }
    int n=p.shadow>0;
    for(int r=p.r-n;r<=p.r+n;++r)if(row(r)){
        Plant proxy{p.c,r,87,1};double goal=target(proxy);
        if(!fire&&goal<1450)return true;
        if(fire)launch(r,goal<1450?goal:cx(9),false);
    }
    return false;
}
void duskHit(Shot& q,double splash){
    double closest=40;Enemy* direct=nullptr;
    for(auto& z:enemies)if(z.row==q.r&&z.targetable()&&abs(z.x-q.goal)<closest){closest=abs(z.x-q.goal);direct=&z;}
    for(auto& z:enemies)if(z.targetable()&&hypot((z.x-q.goal)/cw,z.row-q.r)<=duskRadius)
        hurt(z,&z==direct&&q.damage?q.damage:splash);
    for(auto& g:graves)if(g.hp>0&&hypot((cx(g.c)-q.goal)/cw,g.r-q.r)<=duskRadius)
        g.hp-=!direct&&q.damage&&g.r==q.r&&abs(cx(g.c)-q.goal)<40?q.damage:splash;
    if(boss.vulnerable()&&abs(boss.x-q.goal)<=boss.halfWidth()+cw*duskRadius)
        for(int r=q.r-1;r<=q.r+1;++r)if(boss.inLane(r)){
            hitBoss(!direct&&q.damage&&boss.inLane(q.r)?q.damage:splash,q.boost);break;
        }
}
bool todayTravel(Shot& q){
    q.flight+=dt;
    if(q.k==85)return shadeTravel(q);
    double f=min(1.,q.flight/duskTime);
    q.x=q.origin+(q.goal-q.origin)*f;
    q.y=q.startY+(cy(q.r)-q.startY)*f-4*f*(1-f)*duskHeight*.64;
    if(f<1)return false;
    if(!q.butter){
        q.butter=true;duskHit(q,q.boost?0:duskSplash);
        impactFx(q.boost?hitDusklobberPlantfoodDefault:hitDusklobberDefault,
                 q.boost?"duskBloom/animation2":"duskPop/animation",q.x,q.y);
        q.damage=0;
    }
    double t=q.flight-duskTime;
    if(q.boost&&t>=duskBurstAt&&t-dt<duskBurstAt){
        duskHit(q,duskMega);audio.play("Play_Plant_DuskLobber_Impact_Explosion");
    }
    if(t<(q.boost?duskPopAt:.43333333))return false;
    if(q.boost)duskHit(q,duskSplinters);
    audio.play("Play_Plant_DuskLobber_Impact_Popcorn");return true;
}
void drawTodayShot(const Shot& q){
    if(q.k==85)pose(string("nightLeaf/")+shadeLeaves[q.boost].clips[0],q.flight,q.x,q.y,float(q.vy));
    else if(!q.butter)pose(q.boost?"duskBloom/animation":"duskShot/animation",q.flight,q.x,q.y);
}
Enemy* grimTarget(int r,double left){
    Enemy* best=nullptr;
    for(auto& z:enemies)if(z.row==r&&z.targetable()&&!z.airborne()&&z.x>=left&&z.x<1240&&(!best||z.x<best->x))best=&z;
    return best;
}
void grimHit(Enemy& z){
    effects.push_back({"grimVoid/animation",z.x,cy(z.row)});
    effects.push_back({"grimVoid/animation2",z.x,cy(z.row),-duration("grimVoid/animation")});
    audio.play("Play_Plant_Grimrose_Attack_Void");
    bool excluded=z.b->id.ends_with("_gargantuar")||find(std::begin(grimExclude),std::end(grimExclude),z.b->id)!=std::end(grimExclude);
    hurt(z,excluded?grimSlap:seeds[88].damage);
    if(z.dead&&!excluded)z.time=10;
}
void grimGrow(Plant& p,bool done,bool release){
    if(p.burst>0){
        if(p.anim=="plantfood_loop"){
            if((p.interval-=dt)>0)return;
            for(int r=0;r<5;++r)for(int i=0;i<grimFood;++i)if(auto z=grimTarget(r,leftX))grimHit(*z);
            if(boss.vulnerable())hitBoss(grimSlap,true);
            cavePose(p,"plantfood_end");
        }else if(done){
            if(p.anim=="plantfood_start")cavePose(p,"plantfood_loop");
            else{p.burst=0;p.growth=0;cavePose(p,"rearm");}
        }
        return;
    }
    if(p.anim=="attack_start"){if(done)cavePose(p,"attack_loop");return;}
    if(p.anim=="attack_loop"){
        if(p.time*grimSpeed*.64>=p.interval)cavePose(p,"attack_end");
        return;
    }
    if(p.anim=="attack_end"){
        if(release){
            if(auto z=grimTarget(p.r,cx(p.c)-40)){grimHit(*z);++p.growth;}
            else if(boss.inLane(p.r)){hitBoss(grimSlap);++p.growth;}
        }
        if(done)cavePose(p,p.growth>=(p.shadow>0?grimBoost:grimSingle)?"disappear":"rearm");
        return;
    }
    if(p.anim=="disappear"){if(done)p.hp=0;return;}
    if(p.anim=="rearm"){if(done)cavePose(p,"");return;}
    auto z=grimTarget(p.r,cx(p.c)-40);
    if(z||boss.inLane(p.r)){
        p.interval=max(0.,(z?z->x:boss.x)-cx(p.c));
        cavePose(p,"attack_start");
    }else if(done)cavePose(p,pick(2)?"":"idle2");
}
bool escapeClick(int c,int r){
    auto target=at(c,r);
    for(auto& p:plants)if(p.k==90&&p.hp>0&&p.anim.find("active_")!=string::npos){
        if(!target||target==&p){cavePose(p,p.age<seeds[90].arm?"plant_idle":"");return true;}
        if(target->ice||target->wizard||target->burst>0||target->k==15||target->k==65||target->k==90||target->toss>0)return true;
        if(water(p.c)&&!pad(p.c,p.r))return true;
        swap(p.c,target->c);swap(p.r,target->r);
        cavePose(p,p.age<seeds[90].arm?"plant_active_burrow":"burrow");p.cool=escapeCooldown;
        return true;
    }
    if(!target||target->k!=90||target->cool>0||target->ice>0||target->burst>0||
       !(target->anim.empty()||target->anim=="plant_idle"||target->anim=="idle_above2"))return false;
    cavePose(*target,target->age<seeds[90].arm?"plant_active_start":"active_start");return true;
}
int escapeKind(){
    int total=0;
    for(auto& b:escapeTypes)total+=b.weight;
    int roll=pick(total);
    for(int i=0;i<4;++i)if((roll-=escapeTypes[i].weight)<0)return i;
    return 0;
}
void escapeBlast(int i,int c,int r,bool power){
    auto& s=escapeTypes[i];
    double x=cx(c),y=cy(r);
    effects.push_back({"escape"+to_string(i)+"/animation",x,i==2?y-50:y});
    if(i==2)effects.push_back({"escape4/animation",x,y-50});
    for(auto& z:enemies)if(z.targetable()&&hypot((z.x-x)/cw,z.row-r)<=s.radius)hurt(z,s.damage);
    for(auto& g:graves)if(g.hp>0&&hypot(g.c-c,g.r-r)<=s.radius)g.hp-=s.damage;
    for(int j=r-1;j<=r+1;++j)if(boss.inLane(j)&&hypot(max(0.,abs(boss.x-x)-boss.halfWidth())/cw,j-r)<=s.radius){
        hitBoss(s.damage,power);break;
    }
    if(i!=3){audio.play(i==2?"Play_CherryBomb":"mine");return;}
    audio.play("Play_Grapeshot");
    for(int j=0;j<8;++j){
        double theta=j*grapeAngle*.01745329252,speed=roll(seeds[72].speed,grapeSpeed)*cw/64;
        Shot q{72,r,x,y,x,y,0,speed*cos(theta),seeds[72].damage,0};
        q.vy=speed*sin(theta);shots.push_back(q);
    }
}
void escapeGrow(Plant& p,bool done){
    bool armed=p.age>=seeds[p.k].arm;
    if(p.burst>0){
        if(!done)return;
        if(p.anim=="pf_burrow"){cavePose(p,"unwrap_quick");return;}
        if(p.anim=="recover"){p.burst=0;p.growth=0;cavePose(p,"");return;}
        vector<Cell> targets;
        for(auto& z:enemies)if(z.targetable()&&z.x<1250)targets.push_back({clamp(int((z.x-leftX)/cw),0,8),z.row});
        if(boss.vulnerable())targets.push_back({clamp(int((boss.x-leftX)/cw),0,8),int(boss.row)});
        auto cell=targets.empty()?Cell{p.c,p.r}:targets[pick(int(targets.size()))];
        escapeBlast(escapeKind(),cell.c,cell.r,true);
        cavePose(p,++p.growth<escapeCount?"unwrap_quick2":"recover");return;
    }
    if(p.anim=="unwrap"){
        if(p.time+1e-8>=escapeBoom){escapeBlast(p.growth,p.c,p.r,false);p.hp=0;}
        return;
    }
    if(p.anim=="plant_idle"||p.anim.empty()||p.anim=="idle_above2"||p.anim.find("active_")!=string::npos){
        if(armed&&beachReach(p,escapeLeft,max(escapeRight,40.))){p.growth=escapeKind();cavePose(p,"unwrap");return;}
        if(p.anim.find("active_")!=string::npos){
            if(selected!=-1)cavePose(p,armed?"":"plant_idle");
            else if(done)cavePose(p,armed?"active_loop":"plant_active_loop");
        }else if(p.anim=="plant_idle"&&armed)cavePose(p,"recover");
        else if(armed&&done)cavePose(p,pick(2)?"":"idle_above2");
    }else if(done)cavePose(p,armed?"":"plant_idle");
}
void todayGrow(Plant& p){
    auto a=lookup(p.key());if(!a)return;
    double t=p.time+1e-8;
    p.shadow=max(0.,p.shadow-dt);
    bool idle=p.anim.empty()||p.anim.starts_with("idle"),done=t>=a->duration();
    bool release=!p.released&&a->trigger>=0&&t>=a->release();
    if(release)p.released=true;
    if(!idle)for(auto& cue:todayPlantCues)if(cue.k==p.k&&cue.clip==p.anim&&t>=cue.at&&t-dt<cue.at)audio.play(cue.sound);
    if(p.k==88){grimGrow(p,done,release);return;}
    if(p.k==90){escapeGrow(p,done);return;}
    if(p.k==84)moonGrow(p,release);
    if(p.k==85){
        if(release){
            if(p.burst>0){p.growth=0;p.priorHp=7;p.hp=seeds[85].hp;}
            else shadeStrike(p);
        }
        if(p.shadow>0&&p.growth&&(p.interval-=dt)<=0){--p.growth;p.interval=shadeReload;}
    }
    if(p.k==86&&release){
        for(auto& z:enemies)if(z.targetable()&&z.x<1260)infectShadow(z,p.shadow>0);
        audio.play("Play_Plant_ShadowShroom_Attack");
    }
    if(p.k==87&&release)duskFire(p,true);
    if(p.k==89&&release)violetWave(p);
    if(!idle){
        if(done){
            if(p.k==89&&p.burst<=0)p.hp=0;
            if(p.k==84&&p.burst>0)p.cool=firstSun(p.k);
            p.burst=0;cavePose(p,"");
        }
        return;
    }
    bool attack=p.cool<=0&&(p.k==84||
        (p.k==85&&p.growth<3&&(p.shadow>0?target(p)<1450:
             beachReach(p,shadeLeft,shadeRight)||(boss.inLane(p.r)&&boss.meleeDistance(cx(p.c))<shadeRight*cw/64)))||
        (p.k==87&&duskFire(p,false))||(p.k==89&&beachReach(p,violetLeft,violetRight)));
    if(attack){
        if(p.k==84||p.k==89)p.cool=roll(seeds[p.k].lo,seeds[p.k].hi);
        cavePose(p,p.k==84?"special":"attack");
    }
    else if(done){
        int take=p.k==85||p.k==87?int(p.anim.empty()):
            idleWeights[p.k][0]?weightedIdle(p.k,idleRoll(p)):int(idleRoll(p)%5==0);
        cavePose(p,take==2?"idle3":take==1?"idle2":"");
    }
}
