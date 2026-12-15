// Jurassic plants use the original frame triggers and level-one power tables.
int newPrimals=0;
static string jurassicVariant(string id,int index){
    if(index)id+=to_string(index+1);
    return id;
}
bool primalImpact(Shot& q,double x,Enemy* hit){
    const auto& stat=primalPeas[q.boost];
    projectileHit(q,x,hit);
    for(auto& e:enemies)if(e.targetable()&&(&e==hit||(q.boost&&
        hypot((e.x-x)/cw,double(e.row-q.r))<=primalRadius))){
        hurt(e,&e==hit?q.damage:primalSplash);
        if(e.dead||e.cube>0)continue;
        e.gas=max(e.gas,stat.stun);
        if(e.b->id!="beach_fisherman"&&roll(0,1)<stat.chance){
            e.eating=false;e.bounce=e.bounceSpan=stat.knockTime;
            e.bounceDistance=stat.dist*cw/64;e.bounceHeight=stat.height;
        }
    }
    return true;
}
void jurassicExplosion(const Plant& p){
    bool mine=p.k==71;
    double x=cx(p.c),y=cy(p.r),radius=mine?primalMineRange:grapeRadius,damage=mine?primalMineDamage:grapeDamage;
    auto inside=[&](double xx,int r){return hypot((xx-x)/cw,double(r-p.r))<=radius;};
    for(auto& e:enemies)if(e.targetable()&&inside(e.x,e.row))hurt(e,damage);
    for(auto& g:graves)if(g.hp>0&&inside(cx(g.c),g.r))g.hp-=damage;
    for(int r=p.r-1;r<=p.r+1;++r)if(boss.inLane(r)&&inside(boss.x,r)){hitBoss(damage);break;}
    if(mine){effects.push_back({jurassicVariant("primalBlast/animation",pick(3)),x,y});return;}
    audio.play("Play_Grapeshot");
    const auto& s=seeds[p.k];
    for(int i=0;i<8;++i){
        double theta=i*grapeAngle*.01745329252,speed=roll(s.speed,grapeSpeed)*cw/64;
        Shot q{72,p.r,x,y,x,y,0,speed*cos(theta),s.damage,0};
        q.vy=speed*sin(theta);shots.push_back(q);
    }
}
bool grapeTravel(Shot& q){
    q.flight+=dt;q.x+=q.speed*dt;q.y+=q.vy*dt;
    q.r=int(floor((q.y-topY)/rh));
    if(!row(q.r)||q.x<leftX||q.x>1240)return true;
    bool contact=false;
    for(auto& e:enemies)if(e.targetable()&&e.row==q.r&&abs(hitX(e)-q.x)<halfHit(e)+10&&q.hits.insert(e.number).second){
        hurt(e,q.damage);contact=true;break;
    }
    if(!contact)for(auto& g:graves)if(g.hp>0&&g.r==q.r&&abs(cx(g.c)-q.x)<36&&q.hits.insert(-1-g.c-9*g.r).second){
        g.hp-=q.damage;contact=true;break;
    }
    if(!contact&&boss.inLane(q.r)&&abs(boss.x-q.x)<boss.halfWidth()&&q.hits.insert(0).second){
        hitBoss(q.damage);contact=true;
    }
    if(!contact)return false;
    effects.push_back({jurassicVariant("grapeHit/animation",pick(3)),q.x,q.y});
    audio.play("Play_Plant_GrapeShot_Impact");
    if(++q.goal>=grapeMax)return true;
    audio.play("Play_Plant_GrapeShot_Riccochet");
    double angle=atan2(q.vy,q.speed)+(pick(2)?1:-1)*grapeAngle*.01745329252;
    double speed=hypot(q.speed,q.vy);
    if((q.x-q.origin)*cos(angle)+(q.y-q.startY)*sin(angle)<0&&roll(0,1)<grapeTendency)angle+=3.14159265;
    q.speed=speed*cos(angle);q.vy=speed*sin(angle);
    return false;
}
bool coldSnap(const Plant& p,bool fire,bool pf){
    const auto& power=snapAttacks[pf];
    double x=cx(p.c),end=x+power.width*cw/64;
    bool found=false,hit=false;
    for(auto& e:enemies)if(e.targetable()&&abs(e.row-p.r)<=1&&e.x>=x&&e.x<=end){
        found=true;if(!fire)return true;
        if(pf){e.freeze=max(e.freeze,power.seconds);e.buttered=false;}
        else e.chill=max(e.chill,power.seconds);
        hurt(e,power.damage);
    }
    for(auto& g:graves)if(g.hp>0&&abs(g.r-p.r)<=1&&g.c>p.c&&cx(g.c)<=end){
        found=true;if(!fire)return true;g.hp-=power.damage;
    }
    for(int r=p.r-1;r<=p.r+1;++r)if(row(r)){
        if(!hit&&boss.inLane(r)&&boss.x>=x&&boss.x-boss.halfWidth()<=end){
            if(!fire)return true;
            hit=true;boss.chill=boss.rule().chill;hitBoss(power.damage,pf);
        }
        if(fire)for(int i=1;i<=power.cols&&p.c+i<9;++i)
            effects.push_back({jurassicVariant(pf?"snapIcePF/animation":"snapIce/animation",pick(3)),
                               cx(p.c+i),cy(r),-(i-1)*power.delay});
    }
    return found;
}
void jurassicFeed(Plant& p){
    if(p.k==69||p.k==72||(p.k==71&&p.anim=="attack"))return;
    cavePose(p,p.k==14||p.k==73?"plantfood":"plantfood_on");
    p.burst=p.k==14?primalPeaTime:1;
    if(p.k==68)p.hp=seeds[p.k].hp+primalArmor;
    if(p.k==70){audio.play("twinFood");p.growth=0;}
    if(p.k==71)p.age=max(p.age,seeds[p.k].arm);
}
void jurassicGrow(Plant& p){
    auto& s=seeds[p.k];auto key=p.key();auto clip=lookup(key);if(!clip)return;
    double t=p.time+1e-8,x=cx(p.c),y=cy(p.r);
    bool done=t>=clip->duration(),release=!p.released&&t>=clip->release(),pf=p.burst>0;
    if(!p.anim.empty())for(auto& cue:jurassicPlantCues)if(p.k==cue.k&&p.anim==cue.clip&&
            t>=max(cue.at,dt)&&t-dt<max(cue.at,dt))audio.play(cue.sound);
    if(p.k==69||p.k==72){
        if(release){
            p.released=true;
            if(p.k==72)jurassicExplosion(p);
            else{
                charmDinos(p.r);
                for(int i=0;i<9;++i){
                    auto id=jurassicVariant("perfume/idle",pick(3));
                    for(int j=0;j<perfLoops;++j)
                        effects.push_back({id,cx(i),y,-abs(i-p.c)*perfDelay-j*duration(id)});
                }
            }
        }
        if(done)p.hp=0;
        return;
    }
    if(p.k==71&&!pf){
        if(p.anim=="attack"){
            if(t>=mineBlastTime){jurassicExplosion(p);p.hp=0;}
        }else if(p.age<s.arm){
            if(p.age+duration("primalpotatomine/recover")>=s.arm&&p.anim!="recover")cavePose(p,"recover");
            else if(done&&p.anim=="plant")cavePose(p,"plant_idle");
        }else{
            if(!p.anim.empty()&&done)cavePose(p,"");
            auto trigger=[&](double dx,double bite){return dx>=mineLeft*cw/64&&dx<=max(mineRight*cw/64,bite);};
            if(boss.inLane(p.r)&&trigger(boss.x-x,boss.halfWidth()))cavePose(p,"attack");
            for(auto& e:enemies)if(e.targetable()&&e.row==p.r&&!e.airborne()&&triggered(p,e)){
                cavePose(p,"attack");break;
            }
        }
        return;
    }
    if(!pf&&(p.anim.empty()||p.anim=="idle2"||p.anim=="idle3")){
        bool ready=p.cool<=0&&(p.k==70||(p.k==14&&target(p)<1450)||(p.k==73&&coldSnap(p,false,false)));
        if(ready){cavePose(p,p.k==70?"special":"attack");if(p.k==70)p.cool=roll(s.lo,s.hi);}
        else if(done){
            int alt=p.k==73?pick(41):pick(2);
            cavePose(p,p.k==73&&alt==40?"idle3":alt>=(p.k==73?20:1)&&!p.wear()?"idle2":"");
        }
        return;
    }
    if(p.k==14){
        if(release){
            const auto& stat=primalPeas[pf];
            p.released=true;x+=s.dx*cw/64;y=shotY(p.r,s.dy);
            Shot q{14,p.r,x,y,x,y,0,stat.speed*cw/64,stat.damage,0};
            q.boost=pf;shots.push_back(q);
        }
        if(pf&&(p.burst=max(0.,p.burst-dt))<=1e-8){p.burst=0;cavePose(p,"");return;}
        if(done)cavePose(p,pf?"plantfood":"");
        return;
    }
    if(p.k==70){
        if(p.anim=="special"&&release){p.released=true;produceSun(p,int(primalSun));}
        if(p.anim=="plantfood"){
            if(!p.growth)for(double at:primalSunTimes)
                if(t>=at&&t-dt<at)produceSun(p,int(primalSun));
            if(done&&++p.growth<primalSunLoops){cavePose(p,"plantfood");return;}
        }
        if(done&&p.anim=="plantfood_off")p.cool=firstSun(p.k);
    }
    if(p.k==71&&p.anim=="plantfood"&&release){p.released=true;newPrimals+=int(primalCopies);}
    if(p.k==73){
        if(pf&&release&&t-dt<clip->release())effects.push_back({"snapFloor/animation",x+2*cw,y});
        if(!p.released&&(pf?t>=coldSnapTime:release)){coldSnap(p,true,pf);p.released=true;}
    }
    if(!done)return;
    if(p.anim=="plantfood_on")cavePose(p,"plantfood");
    else if(p.anim=="plantfood"&&(p.k==68||p.k==70||p.k==71))cavePose(p,"plantfood_off");
    else{p.burst=0;cavePose(p,"");}
}
