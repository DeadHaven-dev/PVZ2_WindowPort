// Lost City powers run on the same fixed simulation tick as the original lawn.
struct Pit {int c,r;double age=0;};
vector<Pit> lavaPits;
void payBean(Enemy& e,double damage){
    e.sunCredit+=damage*beanFactor;
    while(e.beanSunLeft>0&&e.sunCredit>=sunValue/2){
        int payout=min(e.beanSunLeft,sunValue/2);
        drop(e.x,cy(e.row),payout);
        e.sunCredit-=payout;e.beanSunLeft-=payout;
    }
}
void cityFields(){
    for(auto& e:effects)if(e.id=="goldleaf/attack"&&e.age>=leafAt&&e.age-dt<leafAt){
        int c=int((e.x-leftX)/cw),r=int((e.y-plantBase-topY)/rh);
        tilesOnBoard.push_back({c,r,"goldtile",0,0});
        if(at(c,r))goldTick(tilesOnBoard.back());
    }
    erase_if(lavaPits,[&](Pit& pit){
        pit.age+=dt;
        if(pit.age>=lavaTime){
            effects.push_back({"lava/end",cx(pit.c),cy(pit.r)});
            audio.play("Play_Plant_LavaGuava_Attack_Stop");return true;
        }
        for(auto& e:enemies)if(e.targetable()&&!e.airborne()&&e.row==pit.r&&abs(e.x-cx(pit.c))<cw*.5)hurt(e,lavaDPS*dt);
        return false;
    });
}
void cityFeed(Plant& p){
    p.growth=0;p.released=false;
    int k=p.k;
    string action="plantfood";
    if(k==40)action+=to_string(p.form());
    if(k==42||k==45||k==46||k==47||k==49)action+="_on";
    cavePose(p,action);p.burst=duration(p.key());
    if(k==40)p.burst+=stingTime;
    if(k==41)audio.play("Play_Plant_CabbagePult_Nitro");
    if(k==42)p.hp=seeds[k].hp+durianArmor;
    if(k==45)p.burst+=crackTime;
    if(k==46){
        p.burst+=puffBurst;p.age=0;
        for(auto& q:plants)if(q.k==46&&q.burst<=0&&q.hp>0){
            q.age=0;q.burst=p.burst;q.interval=0;q.growth=0;
            cavePose(q,"plantfood_on");
            q.time=-puffDelay-puffTravel*hypot(p.c-q.c,p.r-q.r);
        }
    }
    if(k==47)p.burst+=duration("sunbean/plantfood");
    if(k==49){
        audio.play("Play_Plant_MagGrass_Nitro");p.burst+=magTime;
        // Draw light from active sun producers during plantfood_on.
        double tx=cx(p.c)-15*cw/64,ty=cy(p.r)-30*rh/76;
        for(auto& q:plants)if((q.k==1||q.k==13||q.k==16||q.k==70||q.k==84)&&q.hp>0&&!q.wizard&&!q.ice){
            double sx=cx(q.c),sy=cy(q.r)-30*rh/76;
            effects.push_back({"magInput/idle",(tx+sx)/2,(ty+sy)/2,0,tx-sx,ty-sy,p.burst});
        }
    }
}
bool akeeTravel(Shot& q){
    int n=int(q.hits.size());
    double arc=n?.32*pow(akeeDecay,n-1):akeeFlight;
    double f=min(1.,(q.flight+=dt)/arc);
    q.x=q.origin+(q.goal-q.origin)*f;
    q.y=q.startY+(cy(q.r)-28-q.startY)*f-4*f*(1-f)*(n?72*pow(akeeDecay,n-1):akeeHeight*.64);
    if(f<1)return false;
    double nearest=68;Enemy* victim=nullptr;
    for(auto& e:enemies)if(e.row==q.r&&e.targetable()&&!q.hits.contains(e.number)&&abs(e.x-q.goal)<nearest){
        nearest=abs(e.x-q.goal);victim=&e;
    }
    effects.push_back({q.boost?"akeeBigHit/animation":"akeeHit/animation",q.x,q.y});
    if(!victim){
        if(boss.inLane(q.r)&&abs(q.x-boss.x)<boss.halfWidth()+20)hitBoss(q.damage);
        for(auto& g:graves)if(g.r==q.r&&abs(q.x-cx(g.c))<40)g.hp-=q.damage;
        return true;
    }
    if((world==7||world==11)&&juggleCatch(q,*victim))return false;
    if(lostBlocked(*victim,true)){bounceLob(q);return false;}
    audio.play("Play_Plant_Akee_Impact");
    q.hits.insert(victim->number);hurt(*victim,q.damage);
    if(n+1>=(q.boost?akeePFBounces:akeeBounces))return true;
    q.damage-=q.boost?akeePFLoss:akeeLoss;
    q.origin=q.x;q.startY=q.y;q.goal=1500;q.flight=0;
    for(auto& e:enemies)if(e.row==q.r&&e.targetable()&&!q.hits.contains(e.number)&&e.x>=victim->x-2)
        q.goal=min(q.goal,e.x);
    if(boss.inLane(q.r)&&boss.x>q.x)q.goal=min(q.goal,boss.x);
    return q.goal==1500||q.goal-q.x>akeeRadius*cw/64;
}
void cityGrow(Plant& p){
    int k=p.k,r=p.r;
    double x=cx(p.c),y=cy(r),t=p.time;
    if(t<0)return;
    auto& s=seeds[k];
    bool pf=p.burst>0;
    auto due=[&](double at){return t+1e-8>=at&&t-dt+1e-8<at;};
    auto play=[&](string a){cavePose(p,std::move(a));};
    auto shot=[&](double speed,double damage){
        double sx=x+s.dx*cw/64,sy=shotY(p.r,s.dy);
        Shot q{k,r,sx,sy,sx,sy,0,speed*cw/64,damage,0};
        q.boost=pf;return q;
    };
    auto inReach=[&](Enemy& e){
        return e.targetable()&&e.row==r&&!e.airborne()&&triggered(p,e);
    };
    auto nearToad=[&](){
        Enemy* found=nullptr;
        for(auto& e:enemies)if(e.targetable()&&abs(e.row-r)<=(pf?toadRows:0)&&e.x>=x-36&&
                e.x-x<=cw*(pf?toadPFTongueRange:toadNormalTongueRange)&&(!found||e.x<found->x))found=&e;
        return found;
    };
    if(k==46&&p.age>=puffTime){
        if(p.age-dt<puffTime){
            play("");p.idleBase.clear();p.idleTake=0;p.idleBegan=p.idleUntil=0;
            effects.push_back({"expirePuff/animation",x,y});
        }else for(auto& cue:citySounds)
            if(cue.k==k&&string_view(cue.action)=="idle_stage4"&&due(cue.at))audio.play(cue.sound);
        if(p.age>=puffTime+duration("puffshroom/idle_stage4"))p.hp=0;
        return;
    }
    if(p.anim.empty()){
        if(k==44||k==47||k==49||p.cool>0)return;
        if(k==42||k==43||k==45){
            if(!any_of(enemies.begin(),enemies.end(),inReach))return;
            if(k==42){
                for(auto& e:enemies)if(inReach(e))hurt(e,p.hp>s.hp?durianPF:s.damage);
                p.cool=s.hi;
                play("attack_start"+string(p.wear()?"_damage":"")+(p.wear()>1?to_string(p.wear()):""));
            }else play("attack");
            return;
        }
        if(k==48){if(nearToad())play("attack");return;}
        if(k==40&&p.form()==3)return;
        double goal=target(p);
        if(goal>=1450||(k==46&&goal-x>puffRange*cw/64))return;
        play(k==40?"attack"+to_string(p.form()):k==46?"special_stage"+to_string(1+int(p.age*3/puffTime)):"attack");
        return;
    }
    auto tr=lookup(p.key());
    if(!tr)return;
    for(auto& cue:citySounds)if(cue.k==k&&p.anim==cue.action&&due(max(dt,cue.at)))audio.play(cue.sound);
    bool release=due(tr->release()),finish=t+1.e-8>=tr->duration();
    if(k==40){
        if(!pf){
            if(p.form()==1?(due(stingFirst)||due(stingNext)):due(stingSingle))shots.push_back(shot(s.speed,s.damage));
        }else{
            if(p.anim.starts_with("plantfood")&&due(stingLaser))p.released=true;
            if(p.released&&(p.interval-=dt)<=0){
                p.interval=.25;
                for(auto& e:enemies)if(e.targetable()&&e.row==r&&e.x>=x-26)hurt(e,stingDamage);
                if(boss.inLane(r))hitBoss(stingDamage);
            }
            if(finish&&p.anim.starts_with("plantfood")){play("loop_plantfood"+to_string(p.form()));p.released=true;return;}
            if(p.anim.starts_with("loop_")){
                if(t<stingTime)return;
                play("end_plantfood"+to_string(p.form()));p.burst=0;return;
            }
        }
    }else if(k==41&&release){
        for(int j=0;j<5;++j)if(pf||j==r){
            Plant aim=p;aim.r=j;
            auto q=shot(0,pf?akeeBigDamage:s.damage);q.r=j;q.goal=target(aim);
            if(q.goal<1450)shots.push_back(q);
        }
    }else if(k==42&&finish){
        if(p.anim.starts_with("attack_start")){play("attack_loop"+p.anim.substr(12));return;}
        if(p.anim.starts_with("attack_loop")){play("attack_end"+p.anim.substr(11));return;}
    }else if(k==43){
        if(release){
            if(pf)effects.push_back({"stallPF/animation",x,y});
            for(auto& e:enemies)if(e.targetable()&&(pf||hypot((e.x-x)/cw,e.row-r)<=stallRadius)){
                e.stalled=pf?stallPFTime:stallTime;e.chill=max(e.chill,e.stalled);
            }
        }
        if(finish&&!pf)p.hp=0;
    }else if(k==45){
        if(p.anim=="attack"){
            if(release)for(auto& e:enemies)if(e.targetable()&&hypot((e.x-x)/cw,e.row-r)<=lavaRadius)hurt(e,lavaDamage);
            if(due(lavaAt))lavaPits.push_back({p.c,r});
            if(finish)p.hp=0;
        }else if(p.anim=="plantfood_on"&&finish){play("plantfood");return;}
        else if(p.anim=="plantfood"){
            if((p.interval-=dt)<=0){
                p.interval=crackRate;
                for(auto& e:enemies)if(e.targetable()&&e.row==r&&!e.airborne())hurt(e,crackDamage);
                if(boss.inLane(r))hitBoss(crackDamage);
            }
            if(t<crackTime)return;
            play("plantfood_off");return;
        }
    }else if(k==46){
        if(p.anim=="plantfood_on"&&finish){play("plantfood");return;}
        if(p.anim=="plantfood"){
            if((p.interval-=dt)<=0&&p.growth<s.rapid){
                shots.push_back(shot(s.speed,s.damage));p.interval+=puffBurst/s.rapid;++p.growth;
            }
            if(t<puffBurst)return;
            play("plantfood_off");return;
        }
        if(!pf&&release)shots.push_back(shot(s.speed,s.damage));
    }else if(k==47){
        if(p.anim=="plantfood_on"&&finish){play("plantfood");return;}
        if(p.anim=="plantfood"&&finish){
            for(auto& e:enemies)if(inReach(e)){
                effects.push_back({"beanSun/animation",e.x,cy(r)});
                effects.push_back({"beanFlash/animation",e.x,cy(r),-35./30});
                e.beanSunLeft=int(beanPFLimit);payBean(e,(e.hp+e.armor)*beanPFMult);
                e.beanSunLeft=0;hurt(e,e.hp+e.armor);p.hp=0;break;
            }
        }
    }else if(k==48){
        string root=pf?"plantfood":"attack";
        if(p.anim==root&&release){
            for(int n=0;n<(pf?toadMax:1);++n){
                auto e=nearToad();if(!e)break;
                double reach=duration("toadstool/"+root)-t;
                effects.push_back({"tongue/tongue_base",(e->x+x)/2,(cy(e->row)+y)/2-26,0,e->x-x,cy(e->row)-y,reach});
                effects.push_back({"tongueTip/tongue_base",e->x,cy(e->row)-26,0,0,0,reach});
                if(e->b->id.ends_with("gargantuar")){hurt(*e,pf?toadPFTongueSlapDamage:toadNormalTongueSlapDamage);break;}
                hurt(*e,e->hp+e->armor);++p.growth;
            }
        }
        if(p.anim==root&&finish&&p.growth){play(pf?"pantfood_grab":"attack_grab");return;}
        if(p.anim.ends_with("_grab")&&finish){play(root+"_loop chew");return;}
        if(p.anim.ends_with("_loop chew")){
            if(t<(pf?toadPFChewTimeSeconds:toadNormalChewTimeSeconds))return;
            play(root+"_swallow");return;
        }
        if(p.anim.ends_with("_swallow")&&release){
            for(int i=0;i<p.growth;++i)drop(x,y,int(pf?toadPFAmountOfSunProducedPerZombie:toadNormalAmountOfSunProducedPerZombie));
            p.growth=0;
        }
    }else if(k==49){
        if(!pf&&release)shots.push_back(shot(magSpeed,magDamage));
        double ox=x+15*cw/64,oy=y-30*rh/76;
        if(p.anim=="plantfood_on"&&finish){
            double start=duration("magOrigin/start");
            effects.push_back({"magOrigin/start",ox,oy});
            effects.push_back({"magOrigin/idle",ox,oy,-start,0,0,magTime-start});
            play("plantfood");return;
        }
        if(p.anim=="plantfood"){
            if((p.interval-=dt)<=0){
                p.interval=magPulse/magDPS;Enemy* closest=nullptr;double range=magDistance*cw/64;
                for(auto& e:enemies)if(e.targetable()&&hypot(e.x-x,cy(e.row)-y)<range){
                    range=hypot(e.x-x,cy(e.row)-y);closest=&e;
                }
                if(closest){
                    double tx=closest->x,ty=cy(closest->row)-26;
                    effects.push_back({"magBeam/idle",(tx+ox)/2,(ty+oy)/2,0,tx-ox,ty-oy,p.interval});
                    effects.push_back({"magFlash/idle",tx,ty});
                    hurt(*closest,magPulse);
                }
            }
            if(t<magTime)return;
            play("plantfood_off");return;
        }
    }
    if(finish){play("");p.burst=0;p.released=false;}
}
