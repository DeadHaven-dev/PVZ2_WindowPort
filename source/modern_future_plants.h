// Far Future plants. Infi-nut owns one shield shared across all five lanes.
Plant* holoShield(double x,double reach){
    Plant* found=nullptr;
    for(auto& p:plants)if(p.barrier>0&&p.hp>0&&cx(p.c)>=x-reach-1e-6&&cx(p.c)<=x+25&&
            (!found||p.c>found->c))found=&p;
    return found;
}
void damageHolo(Plant& owner,double damage){
    owner.barrier=max(0.,owner.barrier-damage);
}
bool holoBlock(Enemy& e,Plant* meal){
    if(e.reverse||e.dead)return false;
    auto owner=holoShield(e.x,biteReach(e));
    if(!owner||(meal&&meal->c>owner->c))return false;
    if(e.b->id=="future_gargantuar"||e.b->id=="dark_gargantuar"){
        e.smashColumn=owner->c;e.perform("eat");return true;
    }
    chew(e,true);
    damageHolo(*owner,e.b->dps>0?zombieBiteDamage(e):holoShieldHP);
    return true;
}
void drawHolo(const Plant& p){
    double intro=duration("holo/plantfood_shieldON");
    string key=p.barrierAge<intro?"holo/plantfood_shieldON":
        p.barrier<holoShieldHP/3?"holo/plantfood_shieldIdle_damage2":
        p.barrier<holoShieldHP*2/3?"holo/plantfood_shieldIdle_damage1":"holo/plantfood_shieldIdle";
    for(int r=0;r<5;++r)if(row(r))
        pose(key,p.barrierAge<intro?p.barrierAge:p.barrierAge-intro,float(cx(p.c)+15),float(cy(r)+44));
}
void biteHolo(Plant& p,double damage){
    if(p.burst>0)return;
    p.hp-=damage;
    if(p.hp<=0){
        // Keep the projector on the tile while the hologram is down.
        p.hp=.01;p.cool=holoRevive;cavePose(p,"die");
    }else p.cool=holoRegen;
    p.priorHp=p.hp;
}
void growHolo(Plant& p){
    if(p.barrier>0)p.barrierAge+=dt;
    if(p.priorHp==0&&p.anim.empty()){
        cavePose(p,"plant");audio.play("Play_Plant_InfiNut_Spawn");
    }
    if(p.hp<p.priorHp)p.cool=holoRegen;
    if(p.anim=="projector_idle"||p.anim.empty()){
        if((p.hp<seeds[p.k].hp&&p.cool<=0)||(p.anim=="projector_idle"&&p.hp>=seeds[p.k].hp)){
            p.hp=seeds[p.k].hp;cavePose(p,"recover");audio.play("Play_Plant_InfiNut_Spawn");
        }
    }else if(p.time+1e-9>=duration(p.key())){
        cavePose(p,p.anim=="die"?"projector_idle":"");p.burst=0;
    }
    p.priorHp=p.hp;
}
void futureFeed(Plant& p){
    if(p.k!=50&&p.k!=52&&p.k!=55)return;
    p.interval=0;p.growth=0;
    if(p.k==52){
        p.hp=p.priorHp=seeds[p.k].hp;p.barrier=holoShieldHP;p.barrierAge=0;
        cavePose(p,"plantfood");audio.play("Play_Plant_InfiNut_Nitro");
    }else{
        cavePose(p,"plantfood_on");
        audio.play(p.k==50?"Play_LaserBean_Food":"Play_Plant_StarFruit_Nitro");
    }
    p.burst=duration(p.key());
}
void blowOff(Enemy& e){
    e.time+=dt;e.wind+=windAccel*dt;
    e.x+=e.wind*cw*dt;e.lift+=e.wind*dt*4;
    if(e.x>=1280){
        // Resolve the kill normally so the wave and any Plant Food drop still count.
        e.x=min(1150.,e.x);hurt(e,e.hp+e.armor+e.cube);e.time=duration(e.key());
    }
}
void empBurst(const Plant& p){
    double x=cx(p.c),y=cy(p.r),radius=empRadius*cw/64;
    effects.push_back({"empBlast/animation",x,y});
    bool sounded=false;
    for(auto& e:enemies)if(e.targetable()&&hypot(e.x-x,cy(e.row)-y)<=radius){
        if(e.b->id=="west_bull")e.gas=max(e.gas,empTime);
        else if(empTarget(e))disableMech(e,empTime);
        else continue;
        bool alt=pick(2)!=0;
        effects.push_back({alt?"empHit/animation2":"empHit/animation",e.x,cy(e.row)});
        if(!sounded)audio.play(alt?"Play_Plant_EMPeach_Damage_02":"Play_Plant_EMPeach_Damage_01");
        sounded=true;
    }
    if(world==6&&boss.vulnerable()&&!boss.stunned())
        for(int r=0;r<5;++r)if(boss.inLane(r)&&hypot(boss.meleeDistance(x),cy(r)-y)<=radius){
            stunBoss();break;
        }
}
bool laserTravel(Shot& q){
    // Normal beams cross the row on use_action. The powered beam grows over several frames.
    int frame=min(int(q.flight*laserFPS+1e-6),int(std::size(laserReach))-1);
    q.flight+=dt;q.x=q.boost?q.origin+laserReach[frame]:1260.;
    if(q.boost&&laserReach[frame]<=0)return false;
    auto contact=[&](double x,double width,int id){
        return x>=q.origin-42&&x-width<=q.x&&x<1260&&q.hits.insert(id).second;
    };
    for(auto& e:enemies)if(e.row==q.r&&e.targetable()&&contact(hitX(e),halfHit(e),e.number)){
        hurt(e,q.damage);effects.push_back({"laserHit/animation",e.x,cy(q.r)+25});
    }
    for(auto& g:graves)if(g.r==q.r&&g.hp>0&&contact(cx(g.c),30,-1-g.c))g.hp-=q.damage;
    if(boss.inLane(q.r)&&contact(boss.x,boss.halfWidth(),0))hitBoss(q.damage);
    return q.x>=1260||frame+1==int(std::size(laserReach));
}
bool starTarget(const Plant& p){
    auto inPath=[&](double x,int lane,double width){
        double dx=x-cx(p.c),dy=abs(lane-p.r)*cw;
        return dy==0?dx<=width:abs(dx)<=width||abs(dx-dy)<=width+cw/2;
    };
    for(auto& e:enemies)if(e.targetable()&&e.x<1240&&inPath(hitX(e),e.row,halfHit(e)))return true;
    for(auto& g:graves)if(g.hp>0&&inPath(cx(g.c),g.r,30))return true;
    for(int r=0;r<5;++r)if(boss.inLane(r)&&inPath(boss.x,r,boss.halfWidth()))return true;
    return false;
}
void futureFire(Plant& p,bool boost){
    auto& s=seeds[p.k];
    double x=cx(p.c),y=cy(p.r)+starHeight*rh;
    if(p.k==50){
        Shot q{50,p.r,x,y,x,y,0,0,boost?laserBig:s.damage,0};
        q.boost=boost;shots.push_back(q);
        if(!boost)audio.play("Play_LaserBean_Fire");
        return;
    }
    if(!boost)audio.play("Play_Plant_StarFruit_Attack");
    // Normalize the diagonal speed in board coordinates before converting to pixels.
    for(auto d:{Cell{-1,0},Cell{0,-1},Cell{0,1},Cell{1,-1},Cell{1,1}}){
        double speed=s.speed/(d.c&&d.r?hypot(64.,76.):d.c?64.:76.);
        Shot q{55,p.r,x,y,x,y,0,d.c*speed*cw,boost?starBigDamage:s.damage,0};
        q.vy=d.r*speed*rh;q.boost=boost;shots.push_back(q);
    }
}
bool starTravel(Shot& q){
    double prev=q.x;
    q.x+=q.speed*dt;q.y+=q.vy*dt;q.flight+=dt;
    q.r=int(floor((q.y-starHeight*rh-topY)/rh));
    if(!row(q.r)||q.x<330||q.x>1270||shieldHit(q,prev))return true;
    auto contact=[&](double x,double width){
        width+=q.boost?16:7;
        return x+width>=min(prev,q.x)&&x-width<=max(prev,q.x);
    };
    auto splat=[&](){
        impactFx(q.boost?hitStarFruitGiantShot:hitStarFruitShot,"starHit/idle",q.x,q.y);return true;
    };
    for(auto& e:enemies)if(e.row==q.r&&e.targetable()&&contact(hitX(e),halfHit(e))){
        if((world==7||world==11)&&juggleCatch(q,e))return false;
        if(q.speed>0&&lostBlocked(e,false))return true;
        hurt(e,q.damage);return splat();
    }
    for(auto& g:graves)if(g.hp>0&&g.r==q.r&&contact(cx(g.c),30)){g.hp-=q.damage;return splat();}
    if(boss.inLane(q.r)&&contact(boss.x,boss.halfWidth())){hitBoss(q.damage);return splat();}
    return false;
}
void futureGrow(Plant& p){
    int k=p.k;
    if(k==52){growHolo(p);return;}
    auto& s=seeds[k];
    if(p.anim.empty()){
        if(k==51||k==53)audio.play(k==51?"Play_Plant_Blover_Attack":"Play_Plant_EMPeach_Attack");
        else{
            if(k==54||p.cool>1e-9)return;
            if(k==50?(p.age+1e-9<laserStart||target(p)>=1450):!starTarget(p))return;
        }
        cavePose(p,"attack");
    }
    auto track=lookup(p.key());
    if(!track)return;
    double t=p.time+1e-9;
    bool done=t>=track->duration();
    if(k==51){
        if(t>=windStart&&t<windStop)
            for(auto& e:enemies)if(!e.dead&&e.delay<=0&&e.x<1260&&e.wind<=0&&
                    (e.airborne()||e.bounce>0||e.action=="fly"||e.action=="swing success")){
                e.wind=dt*windAccel;e.eating=false;
            }
        if(done)p.hp=0;
    }else if(p.anim=="attack"){
        if(!p.released&&t>=track->release()){
            p.released=true;
            if(k==53)empBurst(p);else futureFire(p,false);
        }
        if(done){if(k==53)p.hp=0;else cavePose(p,"");}
    }else if(p.anim=="plantfood_on"&&done){
        cavePose(p,"plantfood");
        if(k==50)futureFire(p,true);
    }else if(p.anim=="plantfood"){
        if(k==55){
            if(p.growth<s.rapid&&t>=p.growth*starBurst/s.rapid){futureFire(p,true);++p.growth;}
            done=t>=starBurst;
        }
        if(done)cavePose(p,"plantfood_off");
    }else if(p.anim=="plantfood_off"&&done){
        p.burst=0;p.growth=0;cavePose(p,"");
    }
}
