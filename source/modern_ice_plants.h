// Game methods for the Frostbite Caves rewards, loaners and conveyor plants.
bool warmPlant(const Plant& p)const{return p.k==10||p.k==29||p.k==34;}
void cavePose(Plant& p,string action){
    p.anim=std::move(action);p.time=0;p.released=false;
}
void iceFeed(Plant& p){
    cavePose(p,p.k==31||p.k==32?"plantfood_on":"plantfood");
    p.burst=duration(p.key());p.interval=0;
    switch(p.k){
        case 29:p.heat=pepperPFDelay;break;
        case 30:p.growth=0;p.hp=seeds[p.k].hp;break;
        case 31:p.burst+=duration("stunion/plantfood")+duration("stunion/plantfood_off");break;
        case 32:audio.play("Play_Plant_StarFruit_Nitro");break;
        case 34:p.heat=firePFDelay;p.burst+=flameTime+duration("firepeashooter/plantfood_end");break;
        case 36:p.burst=spikeTime;audio.play("Play_Plant_Spikerock_Nitro");break;
        case 38:effects.push_back({"citrusCharge/Citron_Plantfood_Lightning_Charge",cx(p.c),cy(p.r)-16});break;
    }
}
void warmingPulse(Plant& p){
    if((p.heat-=dt)>1e-7)return;
    // Snapdragon and Pepper-pult share level-one WarmingRadius values.
    bool pf=p.burst>0,pea=p.k==34;
    double radius=pea?(pf?firePFRadius:fireRadius):(pf?pepperPFRadius:pepperRadius);
    double heat=pea?(pf?firePFHeatDamage:fireHeatDamage):(pf?pepperPFHeatDamage:pepperHeatDamage);
    p.heat=pea?(pf?firePFPeriod:firePeriod):(pf?pepperPFPeriod:pepperPeriod);
    int r=p.r;double x=cx(p.c);
    effects.push_back({"heatPulse/animation",x,cy(r)});
    for(int j=max(0,r-1);j<=min(4,r+1);++j)for(int i=max(0,p.c-1);i<=min(8,p.c+1);++i)
        if((i-p.c)*(i-p.c)+(j-r)*(j-r)<=radius*radius){
            thaw(i,j);
            if(world==4)if(auto g=stone(i,j))g->hp-=heat;
        }
    for(auto& e:enemies)if(e.cube>0&&e.targetable()&&abs(e.row-r)<=1&&abs(e.x-x)<=radius*cw)
        hurt(e,min(heat,e.cube));
}
void iceGrow(Plant& p){
    int k=p.k,r=p.r;double x=cx(p.c),y=cy(r),t=p.time;
    auto& s=seeds[k];
    bool pf=p.burst>0;
    auto due=[&](double at){return t+1e-8>=at&&t-dt+1e-8<at;};
    auto range=[&](double pos,int lane){
        double d=pos-x;
        if(k==32)return abs(abs(d/cw)-abs(lane-r))<.6&&lane!=r;
        if(k==36)return lane==r&&abs(d)<=cw*.5;
        if(lane!=r||d< -40)return false;
        return k==30?d<=73*cw/64:k==35?d<5*cw:true;
    };
    if(p.anim.empty()){
        if(k==30&&p.idleTake==2){
            auto id=p.key();p.idleLabel(id);
            auto label=string_view(id).substr(s.id.size()+1);
            for(auto& cue:caveSounds)if(cue.k==k&&label==cue.action&&due(p.idleBegan+cue.at))audio.play(cue.sound);
        }
        if(k==28)return;
        if(k==31||k==33){cavePose(p,"attack");return;}
        if(k==38&&!p.growth){cavePose(p,"charge");return;}
        if(p.cool>0||(k==30&&p.growth>=3))return;
        bool ready=false;
        for(auto& e:enemies)if(e.targetable()&&e.x<=1240&&range(e.x,e.row)&&(k!=36||!e.airborne())){ready=true;break;}
        if(!ready&&k!=30&&k!=36)for(auto& g:graves)if(g.hp>0&&range(cx(g.c),g.r)){ready=true;break;}
        if(boss.vulnerable())for(int j=0;j<5;++j)if(boss.covers(j)&&range(boss.x,j))ready=true;
        if(!ready)return;
        cavePose(p,k==30?"attack_leaves"+to_string(3-p.growth):k==35?"special":"attack");
        if(!timedShot[k])p.cool=k==36?0:roll(s.lo,s.hi);
        return;
    }
    auto track=lookup(p.key());
    if(!track)return;
    for(auto& cue:caveSounds)if(cue.k==k&&due(max(dt,cue.at))&&p.anim==cue.action)audio.play(cue.sound);
    if(pf)p.burst=max(0.,p.burst-dt);
    auto shot=[&](double speed,double damage,bool boost=false){
        Shot q{k,r,x+s.dx,y+s.dy+22,x+s.dx,y+s.dy+22,0,speed*cw/64,damage,0};
        q.boost=boost;return q;
    };
    auto pulse=[&](int lane,double length,double damage,double push){
        for(auto& e:enemies)if(e.targetable()&&e.row==lane&&e.x>=x-38&&e.x<x+length){
            if(push>0&&!e.cube&&e.b->id!="dark_king")e.x=min(1240.,e.x+push);
            if(k==34)e.freeze=e.chill=0;
            if(k==35&&!pf)effects.push_back({"fumeHit/animation",e.x,cy(e.row)});
            if(damage>0)hurt(e,damage,k==34?DeathFx::Ash:DeathFx::Normal);
        }
        if(boss.inLane(lane)&&boss.x>x-38&&boss.x<x+length&&damage>0)hitBoss(damage,pf);
        for(auto& g:graves)if(g.r==lane&&cx(g.c)>=x-38&&cx(g.c)<x+length)g.hp-=damage;
    };
    auto rotorShot=[&](bool big){
        for(int a:{-1,1})for(int b:{-1,1}){
            auto q=shot(big?rotorSpeed:s.speed,big?rotorDamage:s.damage,big);
            q.x=q.origin=x+20*a;q.y=q.startY=y-32+b*12;
            effects.push_back({big?"rotorFlash/animation3":b<0?"rotorFlash/animation2":"rotorFlash/animation",q.x,q.y});
            q.speed*=a*.707107;q.vy=abs(q.speed)*b*rh/cw;
            if(big)q.vy*=1+roll(-rotorVariance,rotorVariance)*.035;
            shots.push_back(q);
        }
    };
    bool finish=t+1.e-8>=track->duration(),release=due(track->release());
    if(k==29){
        auto toss=[&](int row,double goal){
            auto& lob=pf?pepperPF:pepper;
            auto q=shot(0,lob.damage,pf);q.r=row;q.goal=goal;q.lob=&lob;
            shots.push_back(q);
        };
        if(pf){
            for(double at:pepperActions)if(due(at)){
                vector<Cell> pool;
                for(auto& e:enemies)if(e.targetable()&&e.x<1250)pool.push_back({int(e.x),e.row});
                for(auto& g:graves)if(g.hp>0)pool.push_back({int(cx(g.c)),g.r});
                if(boss.vulnerable())pool.push_back({int(boss.x),int(round(boss.row))});
                shuffle(pool.begin(),pool.end(),rng);
                for(int i=0;i<pepperCount;++i){
                    if(i<int(pool.size()))toss(pool[i].r,pool[i].c);
                    else toss(pick(5),cx(3+pick(6)));
                }
            }
        }else if(release)toss(r,min(1240.,target(p)-8));
    }else if(k==30){
        if(p.anim.starts_with("attack_leaves")){
            if(finish)cavePose(p,"attack_flip_leaves"+to_string(3-p.growth));
            return;
        }
        if(release){
            for(auto& e:enemies)if(e.targetable()&&abs(e.row-r)<=int(pf)&&e.x>=x-40*cw/64&&e.x<=x+92*cw/64){
                if(pf)hurt(e,chardDamage);
                if(!e.dead&&!e.cube){e.eating=false;e.bounce=beanKnockbackTime;e.bounceDistance=chardDistance;}
            }
            if(!pf)++p.growth;
        }
    }else if(k==31){
        if(p.anim=="plantfood_on"){if(finish)cavePose(p,"plantfood");return;}
        if(p.anim=="plantfood_off"){if(finish)p.hp=0;return;}
        if(release){
            if(pf){
                for(int lane=max(0,r-1);lane<=min(4,r+1);++lane){
                    auto q=shot(burpSpeed,0,true);q.r=lane;q.y=cy(lane)-22;q.goal=x+burpRange*cw;
                    shots.push_back(q);
                }
            }else for(auto& e:enemies)if(e.targetable()&&e.row==r&&e.x>=x-30*cw/64&&e.x<=x+90*cw/64)e.gas=burpStun;
        }
        if(finish){if(pf)cavePose(p,"plantfood_off");else p.hp=0;}
        return;
    }else if(k==32){
        if(pf){
            for(int i=0;i<int(s.rapid);++i)if(due(track->release()+i*rotorTime/s.rapid))rotorShot(true);
        }else if(release)rotorShot(false);
    }else if(k==33){
        if(finish)p.time=track->duration()-dt;
        if(t>=track->release()){
            if(due(track->release())||int(t*2)>int((t-dt)*2)){
                effects.push_back({"kaleBack/attack",x,y});
                effects.push_back({"kaleWind/attack",x,y});
            }
            for(auto& e:enemies)if(!e.cube&&e.row==r&&e.targetable()){
                if(e.b->id=="lostcity_bug"&&e.airborne()){hurt(e,50000);continue;}
                e.chill=kaleChill;e.eating=false;e.x=min(1240.,e.x+kaleSpeed*cw*dt);
            }
            if(p.age>=track->release()+kaleTime)p.hp=0;
        }
        return;
    }else if(k==34&&pf){
        if(p.anim=="plantfood"&&finish){cavePose(p,"plantfood_loop");return;}
        if(p.anim=="plantfood_loop"){
            if(t>=flameTime){cavePose(p,"plantfood_end");p.burst=duration(p.key());return;}
            if((p.interval-=dt)<=0){
                p.interval+=flameInterval;pulse(r,8*cw,flameDamage,0);
                for(int i=p.c+1;i<9;++i){thaw(i,r);effects.push_back({"peaFlame/idle",cx(i),y});}
            }
            return;
        }
    }else if(k==35){
        if(release)effects.push_back({pf?"fumes/plantfood":"fumes/special",x,y-32});
        if(pf&&t>track->release()){
            double elapsed=min(t,track->duration())-max(t-dt,track->release());
            pulse(r,12*cw,fumesDamage*elapsed/(track->duration()-track->release()),fumesSpeed*cw*elapsed);
        }
        if(!pf&&release)pulse(r,5*cw,s.damage,0);
    }else if(k==36){
        if(pf){
            for(auto& e:enemies)if(e.targetable()&&e.row==r&&!e.airborne()){
                e.x+=clamp(x-e.x,-spikeSpeed*cw*dt,spikeSpeed*cw*dt);hurt(e,spikeDPS*dt);
            }
            if((p.interval-=dt)<=0){p.interval+=duration("spikes/action");for(int i=0;i<9;++i)effects.push_back({"spikes/action",cx(i),y+33});}
        }else{
            if(p.cool<=0){
                p.cool+=s.lo;
                for(auto& e:enemies)if(e.targetable()&&!e.airborne()&&range(e.x,e.row))hurt(e,s.damage);
                if(boss.inLane(r)&&range(boss.x,r))hitBoss(s.damage);
            }
            if(finish)cavePose(p,"");
            return;
        }
    }else if(k==38&&(p.anim=="charge"||p.anim=="recovery")){
        if(finish){p.growth=p.anim=="charge";cavePose(p,"");}
        return;
    }else if(release)shots.push_back(shot(s.speed,pf?plasmaDamage:s.damage,pf));
    if(pf?p.burst<=1.e-8:finish){
        p.burst=0;cavePose(p,k==38?"recovery":"");
    }
}
bool iceTravel(Shot& q){
    double prev=q.x;q.flight+=dt;q.x+=q.speed*dt;
    if(q.k==29){
        double f=min(1.,q.flight/q.lob->seconds);
        q.x=q.origin+f*(q.goal-q.origin);
        q.y=q.startY+f*(cy(q.r)-30-q.startY)-4*f*(1-f)*q.lob->height*.64;
        if(f<1)return false;
        bool direct=boss.inLane(q.r)&&abs(boss.x-q.x)<50;
        if(!direct)for(auto& e:enemies)if(e.targetable()&&e.row==q.r&&abs(e.x-q.x)<40){
            if((world==7||world==11)&&juggleCatch(q,e))return false;
            if(lostBlocked(e,true)){bounceLob(q);return false;}
            break;
        }
        if(boss.vulnerable()&&abs(boss.x-q.x)<1.5*cw&&
           (boss.covers(q.r)||boss.covers(q.r-1)||boss.covers(q.r+1)))
            hitBoss(direct&&!q.boost?q.damage:q.lob->splash,q.boost);
        for(auto& e:enemies)if(e.targetable()&&abs(e.row-q.r)<=1&&abs(e.x-q.x)<1.5*cw){
            if(e.b->id=="dark_imp_dragon")continue;
            bool hit=!direct&&e.row==q.r&&abs(e.x-q.x)<40;
            e.freeze=e.chill=0;hurt(e,hit&&!q.boost?q.damage:q.lob->splash,q.boost?DeathFx::Ash:DeathFx::Normal);
            direct|=hit;
        }
        for(auto& g:graves)if(g.hp>0&&abs(g.r-q.r)<=1&&abs(cx(g.c)-q.x)<1.5*cw)
            g.hp-=!direct&&!q.boost&&g.r==q.r&&abs(cx(g.c)-q.x)<40?q.damage:q.lob->splash;
        int c=clamp(int((q.x-leftX)/cw),0,8);
        for(int i=max(0,c-1);i<=min(8,c+1);++i)
            for(int j=max(0,q.r-1);j<=min(4,q.r+1);++j)thaw(i,j);
        impactFx(q.boost?hitPepperpultPlantfoodDefault:hitPepperpultDefault,
                 q.boost?"pepperBigHit/animation":"pepperHit/animation",q.x,q.y);
        if(q.boost)for(int side:{-1,1}){
            // Render the secondary fragments within the splash already applied above.
            constexpr double flight=.32;
            effects.push_back({"pepperSmall/animation",q.x,cy(q.r),0,side*cw,0,flight});
            effects.push_back({"pepperSmallHit/animation",q.x+side*cw,cy(q.r)+15,-flight});
        }
        return true;
    }
    if(q.k==32){
        q.y+=q.vy*dt;q.r=int(floor((q.y+32-topY)/rh));
        if(!row(q.r))return true;
    }
    if(q.k==31){
        for(auto& e:enemies)if(e.targetable()&&e.row==q.r&&abs(e.x-q.x)<45&&q.hits.insert(e.number).second)
            e.gas=burpPF;
        return q.x>q.goal||q.x>1320;
    }
    if(q.k==34&&q.x>=leftX&&q.x<leftX+9*cw){
        int c=int((q.x-leftX)/cw);
        if(q.flight<=dt||c!=int((prev-leftX)/cw))thaw(c,q.r);
    }
    bool pierce=q.k==38&&q.boost;
    if((world==6||world==11)&&!pierce&&shieldHit(q,prev))return true;
    auto impact=[&](double x){
        if(q.k==32)impactFx(q.boost?hitXShotGiantShot:hitXShotShot,
                            q.boost?"rotorBigHit/animation":"rotorHit/animation",x,q.y);
        if(q.k==34)impactFx(hitFirePeaDefault,"fireHit/animation",x,q.y);
        if(q.k==38){
            impactFx(pierce?hitGiantPlasmaBall:hitPlasmaBall,pierce?"citrusBigHit/animation":"citrusHit/animation",x,q.y);
            if(pierce)audio.play("Play_Plant_Future_Citron_PF_Impact_Flick");
        }
        if(q.k==39)audio.play("Play_Plant_DarkAges_MagnetShroom_Impact_Helmet_Zombie");
    };
    Enemy* hit=nullptr;
    Grave* obstacle=nullptr;
    double distance=1.e6;
    for(auto& e:enemies)if(e.targetable()&&e.row==q.r&&!q.hits.contains(e.number)){
        double x=hitX(e),width=halfHit(e)+(q.boost?20:5);
        if(x+width<min(prev,q.x)||x-width>max(prev,q.x))continue;
        if(pierce&&(world==7||world==11)&&juggleCatch(q,e))return false;
        if(pierce){
            static constexpr const char* shock[]={"citrusShock/animation","citrusShock/animation2","citrusShock/animation3"};
            effects.push_back({shock[q.hits.size()%3],e.x,cy(e.row)});
            hurt(e,q.damage);q.hits.insert(e.number);impact(e.x);
        }
        else if(abs(x-prev)<distance){hit=&e;distance=abs(x-prev);}
    }
    for(auto& g:graves)if(g.hp>0&&g.r==q.r){
        double x=cx(g.c);
        if(x+30<min(prev,q.x)||x-30>max(prev,q.x))continue;
        if(pierce){if(q.hits.insert(-1-g.c).second){g.hp-=q.damage;impact(x);}}
        else if(abs(x-prev)<distance){obstacle=&g;distance=abs(x-prev);}
    }
    if(boss.inLane(q.r)&&abs(boss.x-q.x)<50&&abs(boss.x-prev)<distance&&!q.hits.contains(0)){
        hitBoss(q.damage,q.boost);q.hits.insert(0);impact(q.x);return !pierce;
    }
    if(obstacle){obstacle->hp-=q.damage;impact(cx(obstacle->c));return true;}
    if(hit){
        if(q.speed>0&&lostBlocked(*hit,false))return true;
        if((world==7||world==11)&&juggleCatch(q,*hit))return false;
        if(q.k==34&&hit->b->id=="dark_imp_dragon"){impact(hit->x);return true;}
        if(q.k==34)hit->freeze=hit->chill=0;
        hurt(*hit,q.damage);impact(hit->x);return true;
    }
    return q.x>1340||q.x<340;
}
void drawIceShot(const Shot& q){
    const char* id=q.k==29?"pepper/animation":q.k==31?"burp/attack":
        q.k==32?(q.boost?"rotorBig/animation":"rotor/animation"):
        q.k==34?"firePea/animation":
        q.boost?"citrusBig/Plantfood_Citron_Plasma_Orb":"citrus/Citron_Citrus_Orb";
    float scale=q.k==29&&q.boost?1.6f:q.k==32?(q.boost?2.f:1.25f):q.k==34?1.27f:
                q.k==38?(q.boost?1.5f:1.25f):1.f;
    if(q.k==32){
        // Both darts face right in the source PAM. Align the tip with the swept hit point.
        auto save=screen;
        screen=D2D1::Matrix3x2F::Rotation(float(atan2(q.vy,q.speed)*57.29578),D2D1::Point2F(q.x,q.y))*save;
        pose(id,q.flight,q.x-scale*(q.boost?7:29),q.y,scale);
        screen=save;rt->SetTransform(screen);
    }else pose(id,q.flight,q.x,q.y,scale);
}
