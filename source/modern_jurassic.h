// Inside Game. The Dinotronic Mechasaur calls dinosaurs with the same wave
// rules as the lawn. Its laser sweeps first, leaving a timed trail of fire.
void rexMove(const RexAction& a){
    auto& b=boss;b.rexAction=&a;b.spawned=false;b.interrupted=0;
    if(!a.spawn.pool.empty()){
        b.play(*a.species?"summon_dinosaurs":"idle",a.spawn.end);
    }else if(a.maxRockets){
        vector<Cell> cells;vector<int> weights;
        int count=a.minRockets+pick(a.maxRockets-a.minRockets+1);
        for(int r=0;r<5;++r)if(abs(r-b.row)<a.range)for(int c=a.first;c<=a.last;++c){
            int weight=at(c,r)?a.plantWeight:a.emptyWeight;
            if(weight){cells.push_back({c,r});weights.push_back(weight);}
        }
        b.targets.clear();b.lockTime=0;
        while(!cells.empty()&&int(b.targets.size())<count){
            int i=discrete_distribution<int>(weights.begin(),weights.end())(rng);
            b.targets.push_back(cells[i]);
            cells.erase(cells.begin()+i);weights.erase(weights.begin()+i);
        }
        if(b.targets.empty()){b.rexAction=nullptr;bossIdle();return;}
        b.play("rocket_buildup");
    }else if(a.fireTime){
        fireLane=int(round(b.row))-pick(b.script->grid.rows);
        fireColumn=rexLast+1;b.laser=-1;
        b.play("lazer_buildup");
    }else{
        int lane=int(round(b.row));
        int step=lane==4?-1:lane==b.script->grid.rows-1?1:pick(2)?1:-1;
        b.move("idle",b.x,lane+step,1.);
    }
}
void rexStun(){
    auto& b=boss;
    b.rexAction=nullptr;b.laser=-1;b.repeat=0;b.targets.clear();b.falling=-1;
    b.move("stun_start",cx(b.script->grid.col)+rexBack*.64,b.row,rexStagger);
}
void tickRex(double length,double elapsed){
    auto& b=boss;auto& clip=b.clip;auto a=b.rexAction;
    if(!flames.empty())tickFlames();
    if(a&&b.laser>=0){
        b.laser+=elapsed;
        double progress=(b.laser-rexWarmup)/a->fillTime;
        int front=rexLast+1-int(clamp(progress,0.,1.)*(rexLast-rexFirst+1));
        while(fireColumn>front){
            ignite(--fireColumn,fireLane,a->fireTime);
            audio.play(fireColumn%2?"Play_Zomb_DarkAges_Zomboss_Fireball_Impact_01":"Play_Zomb_DarkAges_Zomboss_Fireball_Impact_02");
        }
    }
    if(clip=="idle"&&a&&a->spawn.pool.empty()){
        double f=clamp(b.clock/b.span,0.,1.);
        b.row=b.r0+(b.r1-b.r0)*f*f*(3-2*f);
    }
    if(a&&!a->spawn.pool.empty()&&!b.spawned&&b.t>=a->spawn.begin){
        int lane=int(round(b.row))-pick(b.script->grid.rows);
        if(*a->species)sendDino(a->species,lane);
        summonWave(a->spawn,*a->species?lane:-1);
        b.spawned=true;
    }
    if(clip=="stun_start"||clip=="stun_end"||clip=="die"){
        double f=min(1.,b.clock/b.span);
        b.x=b.x0+(b.x1-b.x0)*f;b.row=b.r0+(b.r1-b.r0)*f;
    }
    if(b.clock<(b.span>0?b.span:length))return;
    if(clip=="idle"&&!a){
        auto& moves=(boss.redux?remixRex:rexMoves)[b.phase];vector<int> weights;
        for(auto& m:moves)weights.push_back(m.weight);
        auto& next=moves[discrete_distribution<int>(weights.begin(),weights.end())(rng)];
        b.repeat=pick(next.repeatMax+1);rexMove(next);return;
    }
    if(clip=="rocket_buildup"){b.play("rocket_launch");return;}
    if(clip=="lazer_buildup"){b.play("lazer_loop",rexWarmup+a->fillTime-b.laser);return;}
    if(clip=="lazer_loop"){b.laser=-1;b.play("lazer_end");return;}
    if(clip=="stun_start"){b.play("stun_loop",b.rule().stun);return;}
    if(clip=="stun_loop"){b.move("stun_end",cx(b.script->grid.col),b.row,rexStagger);return;}
    if(clip=="die"){b.play("die_idle");return;}
    if(clip=="die_idle"){b.play("die_talk");return;}
    if(clip=="die_talk"){b.play("die_exit");return;}
    if(clip=="die_exit"){finish(true);return;}
    if(a&&b.repeat>0){--b.repeat;rexMove(*a);return;}
    b.rexAction=nullptr;bossIdle();
}
void drawRex(float foot){
    auto& b=boss;
    int wear=b.hp<=b.rule().hp*.5?rexHalf[b.phase]:b.rule().damage;
    float x=float(b.x+cw),y=foot-47;
    pose(b.rig+b.clip,b.t,x,y,1,-((1<<wear)-1),1,b.flash>0);
    for(auto [c,r]:b.targets){
        pose("rexRocket/missile_lock_reticle",b.lockTime,cx(c),cy(r));
        if(b.falling>0)pose("rexRocket/missile",b.rexAction->hitTime-b.falling,cx(c),cy(r)-b.rexAction->speed*b.falling);
    }
    if(b.laser<rexWarmup)return;
    auto track=lookup(b.rig+b.clip);
    size_t i=size_t(b.t*track->fps)%track->frames.size();
    auto& eye=rexEye[i+(b.clip=="lazer_loop"?rexLoopFrame:0)];
    float ex=eye[0]?x+float(eye[0])*.64f:float(b.x+rexEyeX*cw/64);
    float ey=eye[1]?y+float(eye[1])*.64f:float(y+rexEyeY*cw/64);
    float tx=float(cx(rexLast)+(cx(rexFirst)-cx(rexLast))*min(1.,(b.laser-rexWarmup)/rexSweep)),ty=float(cy(fireLane)+28);
    float dx=tx-ex,dy=ty-ey;
    auto base=screen;
    screen=D2D1::Matrix3x2F::Scale(hypotf(dx,dy)/249.f,1.f)*
        D2D1::Matrix3x2F::Rotation(atan2f(dy,dx)*57.29578f)*D2D1::Matrix3x2F::Translation((tx+ex)*.5f,(ty+ey)*.5f)*base;
    pose("rexBeam/laser_beam",b.laser,0,0);
    screen=base;rt->SetTransform(screen);
    pose("rexHit/laser_hit",b.laser,tx,ty);
}
