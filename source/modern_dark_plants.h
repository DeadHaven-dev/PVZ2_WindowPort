// Imported Dark Ages powers. Use the shared projectile, damage and wave systems.
bool darkPlant(const Plant& p)const{
    return p.k==13||p.k==58||p.k==59||p.k==39;
}
void darkFeed(Plant& p){
    if(p.k==13){
        cavePose(p,p.growth<2?"growth_stage2":"plantfood_stage3");
        p.growth=2;
    }else cavePose(p,"plantfood_on");
    p.burst=duration(p.key());
    if(p.k==59){p.hp=seeds[59].hp+peaNutShield;p.growth=0;}
}
void darkGrow(Plant& p){
    auto& s=seeds[p.k];double x=cx(p.c),y=cy(p.r),t=p.time+1e-8;
    if(p.k==39){darkMagnet(p);return;}
    if(p.anim.empty()){
        if(p.k==13){
            if(p.growth<2&&p.age>=sunGrowth[0].duration+(p.growth?sunGrowth[1].duration:0)){
                cavePose(p,"growth_stage"+to_string(p.growth+1));++p.growth;return;
            }
            if(p.cool>0)return;
            cavePose(p,"special_stage"+to_string(p.growth+1));
        }else{
            if(p.k==58||p.cool>0||target(p)>=1450)return;
            cavePose(p,p.wear()?"attack_damage"+to_string(p.wear()):"attack");
        }
        if(p.k==13)p.cool=roll(s.lo,s.hi);
        return;
    }
    auto clip=lookup(p.key());if(!clip)return;
    for(auto& cue:darkPlantCues)if(p.k==cue.k&&p.anim==cue.clip&&t>=cue.at&&t-dt<cue.at)audio.play(cue.sound);
    bool done=t>=clip->duration(),release=!p.released&&t>=clip->release();
    if(p.k==13){
        if(p.burst>0&&done&&p.anim=="growth_stage2"){
            cavePose(p,"plantfood_stage3");return;
        }
        if(release&&!p.anim.starts_with("growth")){
            p.released=true;
            for(int i=0;i<(p.burst>0?s.suns:1);++i)produceSun(p,sunGrowth[p.growth].sun);
        }
        if(done&&p.burst>0)p.cool=firstSun(p.k);
    }else if(p.k==58){
        // The charged mushroom keeps its powered pose until it is eaten.
        if(done&&p.anim=="plantfood_on")cavePose(p,"plantfood");
        return;
    }else{
        auto pea=[&](bool upper){
            double sx=x+s.dx,sy=y+s.dy+(upper?-2:25);
            shots.push_back({0,p.r,sx,sy,sx,sy,0,s.speed*cw/64,s.damage,0});
        };
        if(p.anim=="plantfood_on"){
            if(done){cavePose(p,"plantfood");audio.play("Play_Plant_DarkAges_Peanut_PF_Attack");}
            return;
        }
        if(p.anim=="plantfood"){
            while(p.growth<s.rapid&&t>=p.growth*peaNutTime/s.rapid){pea(p.growth%2==0);++p.growth;}
            if(t>=peaNutTime){p.growth=0;cavePose(p,"plantfood_off");}
            return;
        }
        if(p.anim.starts_with("attack")){
            bool top=!p.anim.starts_with("attack2")&&p.wear()<2;
            if(release){pea(top);p.released=true;}
            if(done&&top){cavePose(p,p.wear()?"attack2_damage1":"attack2");return;}
        }
    }
    if(done){p.burst=0;cavePose(p,"");}
}
bool hasAllies=false;
void hypnotize(Enemy& e,Plant& p){
    p.hp=0;
    darkDeath(e);
    if(e.food){dropFood(e.x,cy(e.row));e.food=false;}
    if(p.burst>0){
        e.b=&breeds.at("dark_gargantuar");e.armor=0;e.released=true;
        audio.play("Play_Plant_DarkAges_HypnoShroom_Transform_PlantFood");
    }else audio.play("Play_Plant_DarkAges_HypnoShroom_Transform");
    e.hp=e.b->hp*hypnoHeal;e.hypnotized=e.reverse=hasAllies=true;e.perform("");
    e.freeze=e.chill=e.stalled=e.gas=e.flash=0;e.impsPending=0;
}
bool fightAlly(Enemy& e){
    if(!e.action.empty())return false;
    Enemy* target=nullptr;
    double closest=1e6;auto mouth=zone(e,true);
    for(auto& other:enemies)if(other.hypnotized!=e.hypnotized&&other.row==e.row&&
            !other.dead&&other.delay<=0&&!other.warp&&!other.arriving()){
        double d=abs(other.x-e.x);
        if(d<=closest&&mouth.overlaps(zone(other))){target=&other;closest=d;}
    }
    // The mech is outside the enemy vector. Only a friendly mouth in one
    // of its occupied rows can reach it, and a closer zombie still blocks.
    bool mech=false;
    if(e.hypnotized&&stage().boss&&boss.inLane(e.row)&&abs(e.x-boss.x)<closest){
        double x=boardX(boss.x),half=boss.halfWidth()*64/cw;
        mech=mouth.x<x+half&&mouth.x+mouth.w>x-half;
    }
    if(!target&&!mech)return false;
    bool neon=e.b->id=="eighties_gargantuar",dino=e.b->id=="dino_gargantuar";
    bool giant=neon||dino||e.b->id=="tutorial_gargantuar"||e.b->id=="dark_gargantuar";
    auto strike=[&](double damage,bool flash){
        if(damage<=0)return;
        if(mech){
            double old=boss.flash;
            hitBoss(damage);
            if(!flash)boss.flash=old;
            hurt(e,damage*boss.biteReflection);
            return;
        }
        double old=target->flash;
        hurt(*target,damage*(target->hypnotized?friendlyDamageScale:1.));
        if(!flash)target->flash=old;
    };
    if(giant){
        if(!e.eating){e.eating=true;e.time=0;e.bite=duration(e.b->id+"/eat");}
        if(e.bite<=1e-8){
            strike((dino?dinoSmashDamage:neon?neonSmashDamage:darkSmashDamage)*zombieCrushScale,true);
            if(!e.dead)e.perform("smash_left");
        }
    }else{
        chew(e,true);
        strike(zombieBiteDamage(e),e.bite==1);
    }
    return true;
}
void walkAlly(Enemy& e){
    darkCues(e,e.time,e.time+dt);
    e.time+=dt;e.bite-=dt;e.flash-=dt;
    if(e.action=="smash_left"){
        if(e.time>=duration(e.key()))e.perform("");
        return;
    }
    if(fightAlly(e))return;
    if(e.eating)e.perform("");
    e.x+=dt*cw*e.b->speed*e.rate;
    if(e.x>1280){e.dead=true;e.time=duration(e.key());}
}
// A pulled helmet travels to the mushroom, then either rusts or is thrown on the PAM cue.
void drawDarkMetal(const Plant& p,float x,float y){
    if(p.growth==3)drawPunkHead(x,y-53);
    else if(p.growth)pic(p.growth==2?"darkcrown":"darkbucket",x-24,y-78,48,51);
}
void drawThrownMetal(const Shot& q){
    auto save=screen;
    screen=D2D1::Matrix3x2F::Rotation(float(-q.flight*810),D2D1::Point2F(q.x,q.y))*save;
    rt->SetTransform(screen);
    if(q.punk)drawPunkHead(q.x,q.y);
    else pic(q.boost?"darkcrown":"darkbucket",q.x-24,q.y-25,48,51);
    screen=save;rt->SetTransform(screen);
}
bool pullMetal(Shot& q){
    auto p=at(int((q.origin-leftX)/cw),q.r);
    if(!p||p->k!=39||p->wizard)return true;
    double dx=q.origin-q.x,dy=q.startY-q.y,d=hypot(dx,dy);
    double step=(q.flight+=dt)*magnetAccel*cw/64*dt;
    if(d>step){q.x+=step*dx/d;q.y+=step*dy/d;return false;}
    q.x=q.origin;q.y=q.startY;
    if(p->burst>0){
        if(p->anim=="plantfood"&&!p->released)return false;
        if(p->anim=="plantfood_collection"||p->anim=="plantfood_on")return false;
        q.goal=0;q.flight=0;q.speed=metalSpeed*cw/64;q.wait=p->interval;
        p->interval+=dt;
        return false;
    }
    p->growth=q.punk?3:q.boost?2:1;p->cool=magnetTime;cavePose(*p,"catch");return true;
}
void darkMagnet(Plant& p){
    double x=cx(p.c),y=cy(p.r)-53,t=p.time+1e-8;
    auto nearest=[&](bool all){
        Enemy* best=nullptr;double dist=1e8;
        for(auto& e:enemies)if(e.targetable()&&e.x<1260){
            // Only the hidden plate is metal on a Poncho Zombie.
            bool metal=e.b->magnetic||(e.plate&&e.b->id=="poncho");
            if(e.cube>0||(e.b->id!="eighties_punk"&&(!metal||e.armor<=0)))continue;
            if((world==8||world==11)&&neonProtected(e))continue;
            if(!all&&(abs(e.row-p.r)>magnetH/2||abs(e.x-x)>magnetW*cw/2))continue;
            double d=hypot(e.x-x,(e.row-p.r)*rh);
            if(d<dist){best=&e;dist=d;}
        }
        return best;
    };
    auto pull=[&](double sx,double sy,int kind){
        Shot q{39,p.r,sx,sy,x,y,-1,0,metalDamage,0};q.boost=kind==2;q.punk=kind==3;shots.push_back(q);
    };
    auto stripMetal=[&](Enemy& e){
        if(e.b->id=="eighties_punk"){
            pull(e.x,cy(e.row)-78,3);hurt(e,e.hp+e.armor+e.cube);
        }else{
            pull(e.x,cy(e.row)-78,e.b->gear==3?2:1);
            if(e.b->id=="poncho"){e.armor=max(0.,e.armor-plateHP);e.plate=false;}
            else e.armor=0;
        }
    };
    if(p.anim.empty()){
        if(p.cool<=0&&nearest(false))cavePose(p,"special");
        return;
    }
    if(p.anim=="busy"){if(p.cool<=0){p.growth=0;cavePose(p,"");}return;}
    for(auto& cue:caveSounds)if(cue.k==39&&cue.action==p.anim&&t>=max(dt,cue.at)&&t-dt<max(dt,cue.at))
        audio.play(cue.sound);
    bool done=t>=duration(p.key());
    if(p.anim=="special"&&done){
        if(auto e=nearest(false)){
            stripMetal(*e);
            audio.play("Play_Plant_DarkAges_MagnetShroom_Attract");
            cavePose(p,"busy");p.cool=magnetTime;
        }else cavePose(p,"");
    }else if(p.anim=="catch"&&done)cavePose(p,"busy");
    else if(p.anim=="plantfood_on"&&done){
        cavePose(p,"plantfood_collection");p.interval=0;
        int count=0;
        if(p.growth){pull(x,y,p.growth);p.growth=0;++count;}
        while(count<magnetLimit){
            auto e=nearest(true);if(!e)break;
            stripMetal(*e);++count;
        }
        if(count)audio.play("Play_Plant_DarkAges_MagnetShroom_Attract");
        if(boss.dark()&&boss.vulnerable()&&!boss.stunned())stunBoss();
    }else if(p.anim=="plantfood_collection"&&t>=magnetCollect)cavePose(p,"plantfood");
    else if(p.anim=="plantfood"){
        if(!p.released&&t>=magnetThrow){p.released=true;audio.play("Play_Plant_DarkAges_MagnetShroom_Throw");}
        if(done)cavePose(p,"plantfood_off");
    }else if(p.anim=="plantfood_off"&&done){
        p.burst=p.cool=0;cavePose(p,"");
    }
}
