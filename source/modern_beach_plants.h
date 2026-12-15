// Inside Game. Bowling tools and living bulbs use the same projectile data.
void bowl(int k,int c,int r,bool planted=false){
    auto& b=beachBalls[k-79];
    double x=cx(c)+(planted?b.px:b.x),y=cy(r)+24+(planted?b.py:b.y);
    shots.push_back({k,r,x,y,x,y,0,roll(b.lo,b.hi)*cw/64,b.damage,0});
    if(!planted)audio.play(b.launch);
}
void drawBowlingTool(int k,double x,double y){
    pose("bowl"+to_string(k==83?3:k-78)+"/animation",age,x,y,float(beachBalls[k-79].scale));
}
void beachBlast(double x,int row,double damage,double radius,bool power,int exclude=-9999){
    auto inside=[&](int r,double xx){return abs(r-row)<=radius&&abs(xx-x)<=(radius+.5)*cw;};
    for(auto& z:enemies)if(z.targetable()&&z.number!=exclude&&inside(z.row,z.x))hurt(z,damage);
    for(auto& g:graves)if(g.hp>0&&-1-g.c-9*g.r!=exclude&&inside(g.r,cx(g.c)))g.hp-=damage;
    if(exclude!=0&&abs(boss.x-x)<=(radius+.5)*cw+boss.halfWidth())
        for(int i=0;i<5;++i)if(boss.inLane(i)&&abs(i-row)<=radius){hitBoss(damage,power);break;}
}
bool rollBulb(Shot& q){
    auto& b=beachBalls[q.k-79];
    q.x+=q.speed*dt;q.y+=q.vy*dt;
    q.r=int(floor((q.y-topY)/rh));
    if(q.x>1280||!row(q.r))return true;
    int id=-9999;
    for(auto& z:enemies)if(z.row==q.r&&z.targetable()&&beachCanHit(z,76,q.k==82)&&
            abs(hitX(z)-q.x)<b.width+halfHit(z)&&q.hits.insert(z.number).second){
        id=z.number;hurt(z,q.damage);break;
    }
    if(id==-9999)for(auto& g:graves)if(g.hp>0&&g.r==q.r&&abs(cx(g.c)-q.x)<b.width+25&&q.hits.insert(-1-g.c-9*g.r).second){
        g.hp-=q.damage;id=-1-g.c-9*g.r;break;
    }
    if(id==-9999&&boss.inLane(q.r)&&abs(boss.x-q.x)<boss.halfWidth()+b.width&&q.hits.insert(0).second){
        hitBoss(q.damage,b.splash>0);id=0;
    }
    if(id==-9999)return false;
    audio.play(b.impact);
    if(b.splash){
        beachBlast(q.x,q.r,b.splash,b.radius,true,id);
        effects.push_back({"bowl4/explosion",q.x,q.y});
        audio.play("Play_Plant_BowlingBulb_PlantFood_Explosion");
    }
    int dir=q.vy?((q.vy<0?-1:1)*(roll(0,1)<b.outward?1:-1)):(pick(2)?1:-1);
    if(!row(q.r+dir))dir=-dir;
    double angle=b.angle*.01745329252,speed=hypot(q.speed,q.vy);
    q.speed=speed*cos(angle);q.vy=dir*speed*sin(angle);
    return false;
}
void guacCharge(Plant& p,bool power=false){
    double x=cx(p.c),y=cy(p.r);
    Shot q{37,p.r,x,y,x,y,0,guacSpeed*cw/64,guacDamage,0};q.boost=true;
    shots.push_back(q);
    if(!power)p.hp=0;
}
bool guacTravel(Shot& q){
    q.x+=dt*q.speed;
    if(q.x>1280)return true;
    double radius=q.boost?guacRange:15;
    if(q.boost){
        if(q.flight-dt>0&&int(q.flight*guacRate)==int((q.flight-dt)*guacRate))return false;
        audio.play("Play_Plant_Guacodile_JawSnap_End");
    }
    bool hit=false;
    for(auto& e:enemies)if(e.targetable()&&e.row==q.r&&beachCanHit(e,37,q.boost)&&abs(hitX(e)-q.x)<radius+halfHit(e)){
        hurt(e,q.damage);hit=true;if(!q.boost)break;
    }
    if(!hit||q.boost)for(auto& g:graves)if(g.hp>0&&g.r==q.r&&abs(cx(g.c)-q.x)<radius+26){g.hp-=q.damage;hit=true;break;}
    if((!hit||q.boost)&&boss.inLane(q.r)&&abs(boss.x-q.x)<boss.halfWidth()+radius){hitBoss(q.damage,q.boost);hit=true;}
    if(!hit)return false;
    audio.play("Play_Plant_Guacodile_Impact");
    if(!q.boost)effects.push_back({"guacPop/animation"+to_string(4+int(q.goal)),q.x,q.y});
    return !q.boost;
}
// Thistle targets the front of the closest wave, regardless of lane.
struct BeachMark {int id=-9999;double x=1500,y=0;};
BeachMark thistleMark(int preferred=-9999,int skip=0){
    BeachMark best;
    auto add=[&](int id,double x,double y){
        if(x>1250||(best.id==preferred&&preferred!=-9999))return;
        if(skip>0){--skip;return;}
        if(id==preferred||x<best.x)best={id,x,y};
    };
    for(auto& z:enemies)if(z.targetable()&&beachCanHit(z,77))add(z.number,z.x,cy(z.row));
    if(boss.vulnerable())add(0,boss.x,cy(int(boss.row))-30);
    if(best.id==-9999||(preferred<0&&preferred!=-9999))
        for(auto& g:graves)if(g.hp>0)add(-1-g.c-9*g.r,cx(g.c),cy(g.r));
    return best;
}
void thistleFire(Plant& p,bool power){
    auto& s=thistleLeaves[power];
    double x=cx(p.c)+seeds[77].dx,y=cy(p.r)+seeds[77].dy+22;
    BeachMark target=thistleMark(-9999,power?p.growth:0);
    if(target.id==-9999)target=thistleMark();
    double angle=power?(p.growth-4)*thistleAngle*.01745329252:atan2(target.y-y,target.x-x);
    Shot q{77,p.r,x,y,x,y,double(target.id),s.speed*cw/64,s.damage,0};
    q.boost=power;q.vy=angle;shots.push_back(q);
}
bool thistleTravel(Shot& q){
    auto& s=thistleLeaves[q.boost];
    if(q.flight>s.life)return true;
    auto z=thistleMark(int(q.goal));q.goal=z.id;
    double dx=z.x-q.x,dy=z.y-q.y;
    if(z.id!=-9999){
        double turn=s.turn*6.28318530718*dt;
        q.vy+=clamp(remainder(atan2(dy,dx)-q.vy,6.28318530718),-turn,turn);
    }
    q.x+=cos(q.vy)*q.speed*dt;q.y+=sin(q.vy)*q.speed*dt;
    if(z.id==-9999||hypot(dx,dy)>25)return false;
    if(z.id>0){for(auto& e:enemies)if(e.number==z.id){hurt(e,q.damage);break;}}
    else if(z.id==0)hitBoss(q.damage,q.boost);
    else if(auto g=stone((-1-z.id)%9,(-1-z.id)/9))g->hp-=q.damage;
    effects.push_back({jurassicVariant(q.boost?"thistlePFHit/animation":"thistleHit/animation",pick(3)),q.x,q.y});
    audio.play("Play_Plant_Thistle_Impact");return true;
}
double bananaNotice=0;
void bananaFire(int c,int r,bool pf,int rocket=1){
    double x=cx(c),y=cy(r)+bananaY;
    Shot q{78,r,x,y+seeds[78].dy,x,y,roll(-bananaA0,-bananaA1),roll(-bananaV0,-bananaV1),bananaDamage,pf?rocket*bananaQuick:bananaDelay};
    q.boost=pf;shots.push_back(q);
    effects.push_back({"bananaAim/banana_lock_recticle",x,y,-(rocket-1)*bananaQuick});
}
void bananaVolley(){
    // The launcher queues the whole volley at activation. PAM fire cues are audio only.
    struct Aim {double x,v;int r;};
    vector<Aim> targets;
    for(auto& z:enemies)if(z.targetable()&&row(z.row)){
        double v=z.eating||z.freeze>0||z.gas>0?0:z.b->speed*z.rate*jamSpeed;
        if(z.chill>0)v*=.5;
        targets.push_back({(z.x-leftX)/cw,z.reverse?v:-v,z.row});
    }
    if(boss.vulnerable())targets.push_back({clamp((boss.x-leftX)/cw,0.,8.),0,clamp(int(boss.row),0,4)});
    shuffle(targets.begin(),targets.end(),rng);
    bool used[5][9]{};
    for(int n=1;n<=bananaHits;++n){
        auto best=targets.end();
        int c=-1;
        for(auto it=targets.begin();it!=targets.end();++it){
            int col=int(floor(it->x+it->v*n*bananaQuick));
            if(col<0||col>=9)continue;
            if(best==targets.end()||!used[it->r][col]){best=it;c=col;}
            if(!used[it->r][col])break;
        }
        if(best==targets.end()){bananaFire(pick(9),pick(5),true,n);continue;}
        used[best->r][c]=true;
        bananaFire(c,best->r,true,n);
        targets.erase(best);
    }
}
bool bananaClick(int c,int r){
    for(auto& p:plants)if(p.k==78&&p.hp>0&&p.anim=="ready_idle"){
        if(c==p.c&&r==p.r){cavePose(p,"");audio.play("Play_Plant_Banana_Attack_Disarm");}
        else{bananaFire(c,r,false);cavePose(p,"special");}
        return true;
    }
    auto p=at(c,r);
    if(!p||p->k!=78||p->wizard||p->ice>0||p->burst>0||p->anim=="special")return false;
    if(p->cool>0){bananaNotice=age+2;return true;}
    cavePose(*p,"ready_idle");audio.play("Play_Plant_Banana_Attack_Activate");return true;
}
void drawBananaAim(int c,int r){
    if(c<0||c>=9||!row(r))return;
    for(auto& p:plants)if(p.k==78&&p.hp>0&&p.anim=="ready_idle"){
        pose("bananaAim/banana_lock_recticle",age,cx(c),cy(r)+bananaY);break;
    }
}
bool beachTravel(Shot& q){
    q.flight+=dt;
    if(q.k>=79)return rollBulb(q);
    if(q.k==37)return guacTravel(q);
    if(q.k==77)return thistleTravel(q);
    q.speed+=q.goal*dt;q.y+=q.speed*dt;
    if(q.y<q.startY)return false;
    beachBlast(q.x,q.r,q.damage,bananaRadius,q.boost);
    impactFx(hitBananaDefault,jurassicVariant("bananaHit/animation",pick(3)),q.x,q.startY);
    audio.play("Play_Plant_Banana_Explosion");return true;
}
void drawBeachShot(const Shot& q){
    if(q.k>=79)drawBowlingTool(q.k,q.x,q.y);
    else if(q.k==37&&q.boost)lawnPose(seeds[37].art,"guacodile/special2_projectile",q.flight,q.x,q.y+plantBase);
    else if(q.k==37)pose(jurassicVariant("guacSeed/animation",int(q.goal)),q.flight,q.x,q.y);
    else if(q.k==78)pose("bananaShot/animation",q.flight,q.x,q.y);
    else{
        auto base=screen;
        screen=D2D1::Matrix3x2F::Rotation(float(q.vy*57.29577951),D2D1::Point2F(float(q.x),float(q.y)))*base;
        pose(q.boost?"thistlePF/animation":"thistle/animation",q.flight,q.x,q.y);
        screen=base;rt->SetTransform(screen);
    }
}
void beachFeed(Plant& p){
    p.growth=0;p.interval=0;p.burst=1;
    cavePose(p,p.k>=74&&p.k<=76?"plantfood_on":"plantfood");
    if(p.k==78)bananaVolley();
}
Enemy* beachReach(const Plant& p,double left,double right){
    Enemy* best=nullptr;
    for(auto& z:enemies)if(z.targetable()&&!z.airborne()&&z.row==p.r&&beachCanHit(z,p.k,p.k==37)){
        double dx=z.x-cx(p.c);
        if(dx>=left*cw/64&&dx<=right*cw/64&&(!best||z.x<best->x))best=&z;
    }
    return best;
}
void chomperGrow(Plant& p,bool done){
    double x=cx(p.c);
    auto chewable=[](const Enemy& z){
        return !z.b->id.ends_with("_gargantuar")&&find(std::begin(chewExcluded),std::end(chewExcluded),z.b->id)==std::end(chewExcluded);
    };
    if(p.burst>0){
        if(p.anim=="plantfood"){
            int n=0;
            for(auto& z:enemies)if(z.row==p.r&&z.targetable()&&z.x>x-30&&z.x<1260&&n<chewTargets){
                ++n;
                if(chewable(z)){
                    z.x=max(x+15,z.x-chewSuction*cw*dt);
                    if(z.x>x+16)continue;
                    hurt(z,50000);z.time=10;++p.growth;
                    if(p.growth>=chewTargets)break;
                }else if(p.time<=dt){hurt(z,chewPower);++p.growth;}
            }
            if(p.time<=dt&&boss.inLane(p.r)&&boss.x>x){hitBoss(chewPower,true);++p.growth;}
            if(p.growth>=chewTargets||!n||p.time>9./chewSuction)cavePose(p,"plantfood_off");
        }else if(done){
            if(p.anim=="plantfood_on")cavePose(p,"plantfood");
            else if(p.anim=="plantfood_off")cavePose(p,"plantfood_burp");
            else if(p.anim=="plantfood_burp"){
                if(p.time+duration("chomper/plantfood_burp_end")<chewBurp)return;
                cavePose(p,"plantfood_burp_end");
            }
            else{p.burst=0;p.growth=0;p.cool=0;cavePose(p,"");}
        }
        return;
    }
    if(p.anim=="special"||p.anim=="special_idle"){
        if(done)cavePose(p,p.cool<=0?"special_end":"special_idle");
        return;
    }
    if(p.anim=="bite"){
        if(!done)return;
        if(auto z=beachReach(p,chewLeft,chewRight)){
            if(chewable(*z)){hurt(*z,50000);z->time=10;++p.growth;p.interval=chewSeconds;}
            else hurt(*z,chewDamage);
        }else if(boss.inLane(p.r)&&boss.meleeDistance(x)<=chewRight*cw/64)hitBoss(chewDamage);
        if(p.growth>=chewLimit){p.cool=chewSeconds;p.growth=0;cavePose(p,"special");}
        else cavePose(p,"bite_end");
        return;
    }
    if(p.growth&&((p.interval-=dt)<=0))p.growth=0;
    if(p.anim=="bite_end"||p.anim=="special_end"){if(done)cavePose(p,"");return;}
    if(p.cool<=0&&(beachReach(p,chewLeft,chewRight)||(boss.inLane(p.r)&&boss.meleeDistance(x)<=chewRight*cw/64))){
        cavePose(p,"bite");
    }else if(done)cavePose(p,jurassicVariant("idle",idleChoice(74,4,0,idleRoll(p))));
}
void kelpGrow(Plant& p,bool done,bool release){
    double x=cx(p.c);
    auto drown=[&](Enemy& e){
        int c=clamp(int((e.x-leftX)/cw),0,8);
        if(water(c)){splash(c,e.row);hurt(e,seeds[75].damage);if(e.dead)e.time=10;}
        else hurt(e,kelpSlap);
    };
    if(p.burst>0){
        if(p.anim=="plantfood_on"&&release){
            p.released=true;
            vector<Enemy*> targets;
            for(auto& z:enemies)if(z.targetable()&&!z.airborne()&&z.x<1260&&water(clamp(int((z.x-leftX)/cw),0,8)))targets.push_back(&z);
            shuffle(targets.begin(),targets.end(),rng);
            int n=min(int(targets.size()),int(kelpMin)+pick(int(kelpMax-kelpMin+1)));
            for(int i=0;i<n;++i){
                auto& z=*targets[i];
                effects.push_back(Effect::plantAction(75,"attack_emerge",z.x,z.row));drown(z);
            }
        }
        if(done){
            if(p.anim=="plantfood_on")cavePose(p,"plantfood");
            else if(p.anim=="plantfood")cavePose(p,"plantfood_off");
            else{p.hp=p.burst=0;}
        }
        return;
    }
    if(p.anim=="attack"){
        if(release){
            p.released=true;
            for(auto& z:enemies)if(z.number==p.growth&&z.targetable()){drown(z);break;}
            if(p.growth==0&&boss.inLane(p.r)&&boss.meleeDistance(x)<cw)hitBoss(kelpSlap);
        }
        if(done)p.hp=0;
        return;
    }
    auto z=beachReach(p,kelpLeft,kelpRight);
    if(z||(boss.inLane(p.r)&&boss.meleeDistance(x)<cw*.5)){
        p.growth=z?z->number:0;
        if(z)z->gas=max(z->gas,duration("tanglekelp/attack"));
        cavePose(p,"attack");
    }else if(done)cavePose(p,jurassicVariant("idle",pick(3)));
}
void bulbGrow(Plant& p,bool done,bool release){
    int& missing=p.growth;
    if(p.anim=="plantfood_on"){
        if(done){p.burst=0;p.cool=0;cavePose(p,"plantfood_idle");}
        return;
    }
    if(p.anim=="plantfood_idle"){
        if(target(p)<1450||any_of(enemies.begin(),enemies.end(),[&](auto& e){
            return e.targetable()&&e.row==p.r&&e.x>=cx(p.c)-42&&e.x<1240&&beachCanHit(e,76,true);
        }))cavePose(p,missing==0?"plantfood1":missing==1?"plantfood2":"plantfood3");
        else if(done)p.time=0;
        return;
    }
    if(p.anim.starts_with("plantfood")){
        int n=p.anim.back()-'1';
        if(release){bowl(82,p.c,p.r,true);missing|=1<<n;p.released=true;}
        if(done){
            if(n==2){cavePose(p,"");p.interval=bulbRefresh;}
            else cavePose(p,"plantfood_idle");
        }
        return;
    }
    if(missing)p.interval-=dt;
    if(!p.anim.empty()){
        if(p.anim.starts_with("special")&&release){
            int n=p.anim=="special"?0:p.anim.back()-'1';
            bowl(79+n,p.c,p.r,true);missing|=1<<n;p.interval=bulbRefresh;p.released=true;
        }
        if(!done)return;
        cavePose(p,"");
    }
    if(missing&&p.interval<=0){
        int n=missing&1?0:missing&2?1:2;
        missing^=1<<n;p.interval=bulbRefresh;cavePose(p,jurassicVariant("reload",n));
    }else if(p.cool<=0&&missing!=7&&target(p)<1450){
        int n=!(missing&1)?0:!(missing&2)?1:2;
        cavePose(p,jurassicVariant("special",n));
    }
}
void beachGrow(Plant& p){
    auto clip=lookup(p.key());if(!clip)return;
    double t=p.time+1e-8;
    bool done=t>=clip->duration(),release=!p.released&&t>=clip->release(),idle=p.anim.empty()||p.anim.starts_with("idle");
    if(!p.anim.empty())for(auto& cue:beachPlantCues)if(cue.k==p.k&&cue.clip==p.anim&&
          t>=max(cue.at,dt)&&t-dt<max(cue.at,dt)){
        audio.play(cue.sound);
    }
    if(p.k==74){chomperGrow(p,done);return;}
    if(p.k==75){kelpGrow(p,done,release);return;}
    if(p.k==76){bulbGrow(p,done,release);return;}
    auto& s=seeds[p.k];
    if(p.k==78){
        if(p.anim=="ready_idle"&&selected!=-1){cavePose(p,"");audio.play("Play_Plant_Banana_Attack_Disarm");return;}
        if(p.anim=="reload"||p.anim=="reload_idle"){
            if(p.cool<=1e-8){p.cool=0;cavePose(p,"reload_end");}
            else if(done)cavePose(p,"reload_idle");
            return;
        }
        if(!done)return;
        if(p.anim=="special"){p.cool=s.lo;cavePose(p,"reload");}
        else if(p.anim=="ready_idle")p.time=0;
        else if(idle)cavePose(p,pick(2)?"idle2":"");
        else{p.burst=p.cool=0;cavePose(p,"");}
        return;
    }
    if(p.k==37){
        bool swimming=water(p.c)&&!pad(p.c,p.r);
        if(p.anim=="special2"){
            if(t>=guacLeap)guacCharge(p);
            return;
        }
        if(p.burst>0){
            if(release){p.released=true;guacCharge(p,true);}
            if(done){
                if(++p.growth<guacCopies)cavePose(p,"plantfood");
                else{p.burst=0;cavePose(p,"");}
            }
            return;
        }
        if(beachReach(p,guacLeft,swimming?guacRight:kelpRight)||(boss.inLane(p.r)&&boss.meleeDistance(cx(p.c))<cw*.6)){
            cavePose(p,"special2");return;
        }
        if(p.anim=="attack"&&release&&!swimming){
            double x=cx(p.c)+s.dx,y=cy(p.r)+s.dy+22;
            shots.push_back({37,p.r,x,y,x,y,double(pick(3)),s.speed*cw/64,s.damage,0});p.released=true;
        }
        if(idle&&!swimming&&p.cool<=0&&target(p)<1450){cavePose(p,"attack");}
        else if(done)cavePose(p,jurassicVariant("idle",pick(3)));
        return;
    }
    if(p.burst>0){
        if(p.anim=="plantfood_loop"){
            for(double when:thistleVolley)if(t>=max(dt,when)&&t-dt<max(dt,when)){
                thistleFire(p,true);++p.growth;
            }
            p.interval+=dt;
            if(done)cavePose(p,p.interval>=thistleDuration&&p.growth>=thistleMin?"plantfood_end":"plantfood_loop");
        }else if(done){
            if(p.anim=="plantfood")cavePose(p,"plantfood_loop");
            else{p.burst=0;cavePose(p,"");}
        }
        return;
    }
    if(p.anim=="attack"&&release){thistleFire(p,false);p.released=true;}
    if(idle&&p.cool<=0&&thistleMark().id!=-9999){cavePose(p,"attack");}
    else if(done)cavePose(p,pick(2)?"idle2":"");
}
