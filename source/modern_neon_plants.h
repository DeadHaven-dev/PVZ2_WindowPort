// Neon Mixtape Tour. Animation release times, power radii and cue lists come from the OBB.
array<array<int,5>,9> fallen{};
int newCelery=0;
bool neonHidden(const Plant& p)const{
    return p.k==62||p.k==65||(p.k==61&&(p.anim=="down"||p.anim=="idle_down"))||
           (p.k==66&&p.anim.starts_with("down"));
}
void rememberPlant(const Plant& p){
    if(p.uprooted||p.c<0||p.c>=9||p.r<0||p.r>=5)return;
    switch(p.k){
        case 3:case 9:case 11:case 15:case 21:case 23:case 28:case 31:case 33:
        case 43:case 44:case 45:case 47:case 51:case 53:case 54:case 62:case 65:
        case 69:case 71:case 72:return;
    }
    fallen[p.c][p.r]=p.k+1;
}
void neonFeed(Plant& p){
    if(p.k==62||p.k==65)return;
    cavePose(p,p.k==61?"plantfood_on":"plantfood");
    p.burst=duration(p.key());p.interval=0;
    if(p.k==63)p.hp=seeds[p.k].hp;
    if(p.k==66)p.growth=1;
    if(p.k==67)p.growth=0;
}
void warpTick(Enemy& e){
    double before=e.warp;
    e.warp=max(0.,e.warp-dt);
    if(before>warpIn&&e.warp<=warpIn){
        e.x=cx(8)+cw*.5;
        e.hp=e.b->hp*warpHealth;
        if(e.armor>0)e.armor=e.b->armor*warpHealth;
        e.gas=e.freeze=e.cube=e.chill=e.stalled=e.bounce=e.emp=e.flash=e.slide=e.garlic=0;
        e.beanSunLeft=e.speedPotions=e.powerPotions=0;e.buttered=e.hypnotized=e.reverse=false;
        e.perform("");e.jamming=false;e.kicked=e.trail=0;
    }
}
void drawWarp(const Enemy& e,float y){
    if(e.warp>warpIn&&e.warp<=warpIn+warpGone)return;
    bool out=e.warp>warpIn;
    double f=1-(out?(e.warp-warpIn-warpGone)/warpOut:e.warp/warpIn);
    string key=e.b->id.ends_with("gargantuar")?"thymeGarg/":"thyme/";
    key+=out?"warp_out":"warp_in";
    float alpha=float(out?1-f:f);
    zombiePose(e,e.x,y+42,e.gear(),alpha);
    pose(key,f*duration(key),e.x,y-12);
}
void garlicBite(Enemy& e){
    for(auto& id:noGarlicBites)if(e.b->id==id)return;
    if(!e.garlic)e.garlic=garlicEat+garlicRegret+garlicMove;
}
bool garlicTick(Enemy& e){
    if(e.garlic<0){e.garlic=min(0.,e.garlic+dt);return false;}
    double old=e.garlic;e.garlic=max(0.,old-dt);
    if(e.garlic>garlicMove+garlicRegret)return false;
    bool breath=e.gas>0;
    string cue=breath?"Play_Plant_Garlic_Breath_Move_Zombie":"Play_Plant_Garlic_Bite_Move_Zombie";
    if(old>garlicMove+garlicRegret){
        e.perform("");audio.play(cue);effects.push_back({"garlicStink/stink",e.x,cy(e.row)-40});
    }
    if(old>garlicMove&&e.garlic<=garlicMove){
        int dir=!row(e.row+1)?-1:!row(e.row-1)?1:(pick(2)?1:-1);
        if(row(e.row+dir)){
            e.row+=dir;audio.play(cue+(dir==1?"_Down":"_Up"));
            e.slide=-dir*rh;
        }
    }
    if(e.garlic<=garlicMove&&e.slide)e.slide=copysign(rh*e.garlic/garlicMove,e.slide);
    e.time+=dt;
    if(!e.garlic)e.garlic=-garlicImmune;
    return true;
}
void garlicBreath(Plant& p){
    effects.push_back({"badBreath/animation",cx(p.c),cy(p.r)});
    for(auto& e:enemies)if(e.targetable()&&e.row==p.r&&e.x<1240){
        if(find(std::begin(noGarlicBreath),std::end(noGarlicBreath),e.b->id)!=std::end(noGarlicBreath))continue;
        e.garlic=garlicRegret+garlicMove+dt;e.gas=garlicStun;
    }
}
void startBeat(Plant& p,int mode){
    double x=cx(p.c),y=cy(p.r);
    effects.push_back({mode==2?"beetPF/animation":mode?"beetStrong/animation":"beet/animation",x,y+20});
    shots.push_back({60,p.r,x,y,x,y,double(mode),0,0,0});
}
bool beetWave(Shot& q){
    int mode=int(q.goal);auto& pulse=beetAttacks[mode];
    q.flight+=dt;
    auto damage=[&](double x,int r){
        double d=hypot(x-q.x,(r-q.r)*rh)/cw;
        auto& power=mode==2&&d>pulse.radius?beetAttacks[3]:pulse;
        return d<=power.radius*min(1.,q.flight/power.spread)?power.damage:0.;
    };
    for(auto& e:enemies)if(e.targetable()&&!q.hits.count(e.number)){
        double hit=damage(e.x,e.row);if(!hit)continue;
        q.hits.insert(e.number);hurt(e,hit);
        effects.push_back({mode?"beetHit/animation":"beetSmall/animation",e.x,cy(e.row)+20});
        audio.play("Play_Plant_PhatBeet_Zombie_Impact");
    }
    for(auto& g:graves)if(g.hp>0&&!q.hits.contains(-1-g.r*9-g.c)){
        if(double hit=damage(cx(g.c),g.r)){g.hp-=hit;q.hits.insert(-1-g.r*9-g.c);}
    }
    if(boss.inLane(q.r)&&!q.hits.contains(0))
        if(double hit=damage(boss.x-boss.halfWidth(),q.r)){hitBoss(hit,mode==2);q.hits.insert(0);}
    return q.flight>=beetAttacks[mode==2?3:mode].spread;
}
void sporeShot(Plant& p,bool pf){
    auto& s=seeds[p.k];auto& arc=sporeFlight[pf];
    double sx=cx(p.c)+s.dx,sy=cy(p.r)+s.dy;
    int lane=p.r;double goal=target(p);
    if(pf){
        // Spread the volley across available zombies before repeating a target.
        vector<Enemy*> targets;
        for(auto& e:enemies)if(e.targetable()&&e.x<1240)targets.push_back(&e);
        if(!targets.empty()){
            auto& e=*targets[int(p.interval)%targets.size()];
            goal=e.x;lane=e.row;
        }else if(boss.vulnerable())goal=boss.x;
    }
    if(goal>=1450)return;
    double flight=arc.seconds+roll(-arc.variance,arc.variance);
    Shot q{p.k,lane,sx,sy,sx,sy,goal,(goal-sx)/flight,pf?sporePF:s.damage,0};
    q.vy=flight;q.boost=pf;shots.push_back(q);
}
bool neonImpact(Shot& q,double x,Enemy* e){
    if(q.k==66){
        audio.play("Play_Plant_Cactus_Impact");
        effects.push_back({"needleHit/animation",x,q.y});
        auto& needle=needleStats[q.boost];
        return pick(100)>=needle.chance-needle.decay*(q.hits.size()-1);
    }
    audio.play("Play_Splat");effects.push_back({"sporeBall/hit",x,q.y});
    if(e&&e->dead&&e->b->id!="chicken"&&e->b->id!="iceage_weasel"){
        int c=int(floor((e->x-leftX)/cw));
        if(openTile(c,e->row,64)){plant(c,e->row,64);cavePose(plants.back(),"grow");}
    }
    return true;
}
void blueberry(Plant& p,bool pf){
    vector<Enemy*> pool;
    for(auto& e:enemies)if(e.targetable()&&e.x<1240)pool.push_back(&e);
    auto weight=[](const Enemy& e){
        return e.b->id.ends_with("gargantuar")?blueGarg:e.b->hp<250?blueNormal:blueOther;
    };
    auto& s=seeds[p.k];
    for(int i=0;i<(pf?blueCount:1);++i){
        double sum=0;for(auto e:pool)sum+=weight(*e);
        double ticket=roll(0,sum);
        int id=0;
        for(auto it=pool.begin();it!=pool.end();++it)if((ticket-=weight(**it))<=0){
            id=(*it)->number;pool.erase(it);break;
        }
        if(!id&&!boss.vulnerable())break;
        Shot q{67,p.r,cx(p.c)+s.dx,cy(p.r)+s.dy,0,0,double(id),blueSpeed*cw/64,id?blueDamage:blueResist,0};
        q.boost=pf;shots.push_back(q);
    }
}
bool blueTravel(Shot& q){
    q.flight+=dt;
    Enemy* victim=nullptr;
    if(q.goal)for(auto& e:enemies)if(e.number==q.goal&&e.targetable()){victim=&e;break;}
    if(!victim&&(q.goal||!boss.vulnerable())){
        effects.push_back({"blueCloud/death",q.x,q.y});return true;
    }
    if(q.flight<duration("blueCloud/start"))return false;
    double dx=(victim?victim->x:boss.x)-q.x,dy=cy(victim?victim->row:q.r)-110-q.y;
    double dist=hypot(dx,dy);
    if(dist>dt*q.speed){q.x+=dt*q.speed*dx/dist;q.y+=dt*q.speed*dy/dist;return false;}
    effects.push_back({"blueCloud/attack",q.x,q.y});audio.play("Play_Plant_ElectricBlueberry_Attack_LightningStrike");
    if(victim)hurt(*victim,q.damage);else hitBoss(q.damage,q.boost);
    return true;
}
void drawNeonShot(const Shot& q){
    if(q.k==64)pose("sporeBall/animation",q.flight,q.x,q.y,q.boost?2.27f:1.27f);
    if(q.k==66)pose(!q.damage?"airNeedle/idle":q.boost?"needlePF/idle":"needle/idle",q.flight,q.x,q.y);
    if(q.k==67){
        double t=q.flight-duration("blueCloud/start");
        pose(t<0?"blueCloud/start":"blueCloud/idle",t<0?q.flight:t,q.x,q.y);
    }
}
void celeryGrow(Plant& p,bool done){
    auto& s=seeds[p.k];double x=cx(p.c);
    Enemy* target=nullptr;
    for(auto& e:enemies)if(e.targetable()&&e.row==p.r&&!e.airborne()){
        if(triggered(p,e)&&(!target||e.x>target->x))target=&e;
    }
    if(p.burst>0){
        if(!done)return;
        if(p.anim=="plantfood_on"){newCelery+=int(celeryCount);cavePose(p,"plantfood");}
        else if(p.anim=="plantfood")cavePose(p,"plantfood_off");
        else{p.burst=0;cavePose(p,"down");}
        return;
    }
    if(p.anim=="down"){if(done)cavePose(p,"idle_down");return;}
    if(p.anim=="idle_down"){
        if(target)cavePose(p,"up");
        else if(done)p.time=0;
        return;
    }
    if(p.anim=="up"){if(done)cavePose(p,"attack");return;}
    if(p.anim=="attack"){if(done)cavePose(p,"attack_loop");return;}
    if(p.anim=="attack_loop"){
        if(!target){cavePose(p,"attack_end");p.interval=celeryDown;return;}
        if(p.cool<=0&&p.time>=lookup(p.key())->release()){
            hurt(*target,s.damage);p.cool=s.hi;
        }
        if(done)p.time=0;
        return;
    }
    if(p.anim=="attack_end"){if(done)cavePose(p,"");return;}
    if(target)cavePose(p,"attack");
    else if((p.interval-=dt)<=0)cavePose(p,"down");
}
void cactusGrow(Plant& p,bool done,bool release){
    if(p.burst>0){
        if(done){audio.play("Play_Plant_Cactus_Plantfood_Stop");cavePose(p,"");p.cool=p.burst=0;}
        return;
    }
    if(world==11&&todayCactus(p,done,release))return;
    auto& s=seeds[p.k];auto& spike=needleStats[p.growth];
    double x=cx(p.c),y=cy(p.r);bool down=p.anim.starts_with("down");
    if((p.anim=="down"||p.anim=="down_plantfood")&&!done)return;
    bool nearby=false,contact=false;
    for(auto& e:enemies)if(e.targetable()&&e.row==p.r&&!e.airborne()){
        double dist=(e.x-x)*64/cw;
        if(dist>=-60&&dist<=(down?90:65))nearby=true;
        if(dist>=-45&&dist<=50&&p.interval<=0){contact=true;if(down)hurt(e,spike.spike);}
    }
    string tail=p.growth?"_plantfood":"";
    if(nearby&&!down){cavePose(p,"down"+tail);return;}
    if(down){
        p.interval-=dt;
        if(contact){p.interval=spike.interval;if(done||!p.anim.starts_with("down_attack"))cavePose(p,"down_attack"+tail);}
        else if(done){
            if(!nearby)cavePose(p,"up"+tail);
            else cavePose(p,"down_idle"+tail);
        }
        return;
    }
    if(p.anim.empty()){
        if(p.cool<=0&&target(p)<1450){cavePose(p,"attack"+tail);}
        return;
    }
    if(p.anim.starts_with("attack")&&release){
        double sx=x+s.dx*cw/64,sy=shotY(p.r,s.dy);
        Shot q{66,p.r,sx,sy,sx,sy,0,spike.speed*cw/64,spike.damage,0};
        q.boost=p.growth;shots.push_back(q);p.released=true;
    }
    if(done)cavePose(p,"");
}
void neonGrow(Plant& p){
    auto& s=seeds[p.k];auto key=p.key();
    double t=p.time+1e-8;
    if(p.k==67&&p.anim.empty()){p.idleLabel(key);t-=p.idleBegan;}
    auto clip=lookup(key);if(!clip)return;
    bool done=t>=clip->duration(),release=!p.released&&t>=clip->release();
    if(!p.anim.empty()||p.k==67){
        auto name=string_view(key).substr(s.id.size()+1);
        for(auto& cue:neonPlantCues)if(p.k==cue.k&&name==cue.clip&&t>=max(cue.at,dt)&&t-dt<max(cue.at,dt))
            audio.play(cue.sound);
    }
    if(p.k==61){celeryGrow(p,done);return;}
    if(p.k==66){cactusGrow(p,done,release);return;}
    if(p.k==62){
        if(!p.released&&t>=warpStart){
            p.released=true;
            for(auto& e:enemies)if((e.targetable()||e.hypnotized)&&e.x<1240&&!e.dead){
                e.warp=warpIn+warpGone+warpOut;p.interval=warpStart+warpOut+warpGone;
            }
        }
        if(p.interval&&t>=p.interval){audio.play("Play_Plant_ThymeWarp_Attack_End");p.interval=0;}
        if(done)p.hp=0;
        return;
    }
    if(p.k==65){
        if(release){
            auto& prev=fallen[p.c][p.r];
            if(!prev){p.hp=0;return;}
            p=makePlant(p.c,p.r,prev-1);prev=0;
            p.hp*=carrotHP;p.revived=true;
        }
        return;
    }
    if(p.anim.empty()){
        if(p.k==63)return;
        if(p.cool>0)return;
        if(p.k==60){
            if(p.growth<=0)p.growth=int(beetMin)+pick(int(beetMax-beetMin)+1);
            cavePose(p,--p.growth?"idle2":"attack");p.cool=s.hi;
        }else{
            if(p.k==64&&target(p)>=1450)return;
            if(p.k==67&&!boss.vulnerable()&&none_of(enemies.begin(),enemies.end(),
                [](auto& e){return e.targetable()&&e.x<1240;})){p.growth=1;p.cool=1;return;}
            if(p.k==67)p.growth=0;
            cavePose(p,"attack");
        }
        return;
    }
    bool pf=p.burst>0;
    if(p.k==60){
        int mode=pf?2:p.anim=="attack"?1:0;
        if(!p.released&&t>=beetAttacks[mode].delay){startBeat(p,mode);p.released=true;}
    }else if(p.k==63){
        if(!p.released&&t>=garlicWait){p.released=true;garlicBreath(p);}
    }else if(p.k==64){
        if(pf){
            if(p.interval<std::size(sporeFire)&&t>=sporeFire[int(p.interval)]){sporeShot(p,true);++p.interval;}
        }else if(p.anim=="attack"&&release){p.released=true;sporeShot(p,false);}
    }else if(p.k==67&&release){p.released=true;blueberry(p,pf);}
    if(done){cavePose(p,"");p.burst=0;}
}
// The four parts of particle_head already occur together in Punk's first idle frame.
void drawPunkHead(float x,float y){
    auto t=lookup("eighties_punk/idle");
    if(!t||t->frames[0].size()<18)return;
    auto& layers=t->frames[0];auto& skull=layers[15];auto& m=skull.mat;
    auto& tile=tiles[skull.tile];
    float cx=m._31+.5f*(tile.w*m._11+tile.h*m._21),cy=m._32+.5f*(tile.w*m._12+tile.h*m._22);
    auto center=D2D1::Matrix3x2F::Translation(-cx,-cy)*D2D1::Matrix3x2F::Scale(t->scale,t->scale)
                *D2D1::Matrix3x2F::Translation(x,y)*screen;
    for(int i=14;i<18;++i){
        rt->SetTransform((*D2D1::Matrix3x2F::ReinterpretBaseType(&layers[i].mat))*center);
        rt->DrawBitmap(texture(layers[i].tile),nullptr,layers[i].opacity);
    }
    rt->SetTransform(screen);
}
