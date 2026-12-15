// Append duplicates after the plant update to keep references valid.
int newBeans=0,newMines=0;
void chiliBean(Plant& p){
    if(p.burst>0){
        p.burst-=dt;
        if(!p.released&&p.time>=lookup(p.key())->release()){
            p.released=true;newBeans+=2;
        }
        if(p.burst>0)return;
        audio.play("Play_Plant_ChiliBean_Nitro_End");
        p.anim.clear();p.time=0;
    }else if(p.time>=duration(p.key())){
        int variant=pick(131); // IdleAnimationWeights 100, 30, 1.
        p.growth=variant<100?0:variant<130?1:2;p.time=0;
    }
}
void duplicatePlants(int k,int& pending){
    vector<Cell> free;
    for(int r=0;r<5;++r)for(int c=0;c<9;++c)if(openTile(c,r,k))free.push_back({c,r});
    shuffle(free.begin(),free.end(),rng);
    if(k==3||k==71)stable_partition(free.begin(),free.end(),[](Cell v){return v.c>=minePreferred;});
    for(auto [c,r]:free){
        if(!pending)break;
        --pending;plant(c,r,k);
        if(k==3||k==71){
            auto& mine=plants.back();mine.age=seeds[k].arm;mine.growth=1;
            mine.anim=k==71?"plantfood2":"recover";mine.cool=0;
        }
        effects.push_back({"soil/animation",cx(c),cy(r)+38});
    }
    pending=0;
    if(stage().plantLimit>=0&&plantCount()>stage().plantLimit)finish(false);
}
void eatChili(Plant& p,Enemy& eater){
    audio.play("Play_ChiliBean_Fart");
    p.hp=0;
    effects.push_back({"chiliGas/animation",eater.x,cy(eater.row)});
    for(auto& e:enemies)if(e.row==eater.row&&e.targetable()&&!e.airborne()&&
        (e.x-eater.x)*(eater.reverse?-1:1)>0){e.gas=chiliStun;e.stunAge=0;e.chiliGas=true;}
    hurt(eater,eater.hp+eater.armor);
}

void podVolley(Plant& p){
    auto& s=seeds[p.k];
    auto due=[&](double t){return p.time+1e-7>=t&&p.time-dt+1e-7<t;};
    auto launch=[&](double x,double y,bool food){
        Shot q{24,p.r,x,y,x,y,0,(food?podSpeed:s.speed)*cw/64,food?podDamage:s.damage,0};
        q.boost=food;shots.push_back(q);
        if(food)audio.play("Play_PeaPod_Fire_PF");else fx("shoot",2);
    };
    auto muzzle=[&](double u,double v,bool food){
        launch(cx(p.c)+s.art.dx(u),cy(p.r)+plantBase+s.art.dy(v),food);
    };
    if(p.burst>0){
        double start=duration("peapod/plantfood_on");
        for(double t:podFoodTimes)if(due(start+t))
            muzzle(257,159,true);
        if(due(start+duration(p.key())))audio.play("Play_PeaPod_Descend_PF");
    }else{
        // threepeater_spit anchors on the five use_action frames of the Pea Pod PAM.
        constexpr int mouths[][2]={{221,219},{191,203},{258,207},{226,181},{223,145}};
        for(int i=0;i<=p.growth;++i)if(due(podTimes[p.growth][i]))
            muzzle(mouths[i][0],mouths[i][1],false);
    }
}

// Spikeweed PlantProperties in the 13.6.3 bundle. Ground spikes pulse across the lane,
// while the saw at the plant deals continuous damage to enemies pulled onto it.
void spikeweedFood(Plant& p){
    p.burst=4.;
    audio.play("Play_SpikeWeed_PF");
    for(int c=0;c<9;++c)
        effects.push_back({"spikeFood/action",cx(c),cy(p.r)-5*rh/76,0,0,0,p.burst});
}
void spikeweedPull(Plant& p){
    constexpr double cooldown=.25,spikeDamage=20,sawDPS=100,step=4*cw*dt;
    bool pulse=p.interval<=-1.e-8;
    if(pulse)p.interval+=cooldown;
    double x=cx(p.c);
    for(auto& e:enemies)if(e.row==p.r&&e.targetable()&&!e.airborne()&&e.x<=1290){
        if(!e.cube)e.x+=clamp(x-e.x,-step,step);
        double damage=(pulse?spikeDamage:0)+(abs(x-e.x)<cw*.5?sawDPS*dt:0);
        if(damage>0)hurt(e,damage);
    }
    if(pulse&&boss.inLane(p.r))hitBoss(spikeDamage,true);
}

struct Chain {
    double x,y;int row;
    double wait=0;int count=0;
    array<int,1+reedBounces> hit{};
};
struct Storm {double x,y,time=0,wait=0;int target=-1;};
vector<Chain> chains;
vector<Storm> clouds;
void lightning(){
    // Both lanes of the mech conduct a bolt, but they share target number 0.
    struct Target {int number,row;double x;Enemy* enemy;};
    auto nearest=[&](double x,double y,double height,int locked,auto eligible){
        Target target{-1};double best=1e9;
        auto consider=[&](Target t){
            if(!eligible(t))return;
            double dx=t.x-x,dy=cy(t.row)-height-y;
            double distance=dx*dx+dy*dy;
            if(locked>=0&&target.number==locked&&t.number!=locked)return;
            if(distance<best||(t.number==locked&&target.number!=locked)){target=t;best=distance;}
        };
        for(auto& e:enemies)if(e.targetable()&&e.x<1240)consider({e.number,e.row,e.x,&e});
        if(boss.vulnerable())for(int r=0;r<5;++r)if(boss.covers(r))consider({0,r,boss.x,nullptr});
        return target;
    };
    auto strike=[&](double x,double y,Target t,bool cloud){
        double tx=t.x,ty=cy(t.row)-20;
        // Vary the flash without consuming the wave/spawn random stream.
        unsigned flash=unsigned(t.number)+unsigned(age*10);
        static constexpr const char* hits[]={"reedHit/idle","reedHit/idle2","reedHit/idle3","reedHit/idle4"};
        if(cloud&&abs(tx-x)<1)effects.push_back({flash%2?"cloudStrike/attack":"cloudStrike/attack2",tx,ty});
        else{
            static constexpr const char* bolts[]={"reedDefault/animation","reedBolt/animation2","reedBolt/animation3",
                                                 "reedBolt/animation","reedDefault/animation2","reedDefault/animation3"};
            static constexpr const char* arcs[]={"cloudBolt/animation","cloudBolt/animation2","cloudBolt/animation3"};
            effects.push_back({cloud?arcs[flash%3]:bolts[flash%6],(tx+x)/2,(ty+y)/2,0,tx-x,ty-y,reedDecay});
        }
        effects.push_back({hits[flash%4],tx,ty});
        double damage=cloud?cloudDamage:seeds[25].damage;
        if(t.enemy)hurt(*t.enemy,damage,DeathFx::Shock);else hitBoss(damage);
    };
    erase_if(chains,[&](Chain& a){
        a.wait-=dt;if(a.count&&a.wait>1e-7)return false;
        auto next=nearest(a.x,a.y,20,-1,[&](Target t){
            if(abs(t.row-a.row)>1)return false;
            if(!a.count)return t.x-a.x>=-42;
            return abs(t.x-a.x)<=2*cw&&find(a.hit.begin(),a.hit.begin()+a.count,t.number)==a.hit.begin()+a.count;
        });
        if(next.number<0)return true;
        strike(a.x,a.y,next,false);
        a.x=next.x;a.row=next.row;a.y=cy(a.row)-20;a.wait=reedDelay;
        a.hit[a.count++]=next.number;
        return a.count==int(a.hit.size());
    });
    erase_if(clouds,[&](Storm& c){
        c.time+=dt;c.wait-=dt;
        if(c.time>=cloudDuration)return true;
        if(c.time<duration("reedCloud/plant")||c.time>cloudDuration-duration("reedCloud/die"))return false;
        auto target=nearest(c.x,c.y,105,c.target,[](Target){return true;});
        if(target.number<0)return false;
        c.target=target.number;
        double dx=target.x-c.x,dy=cy(target.row)-105-c.y;
        double step=cloudSpeed*cw/64*dt,dist=sqrt(dx*dx+dy*dy);
        if(dist>step){c.x+=dx*step/dist;c.y+=dy*step/dist;}
        else if(c.wait<=1.e-7){
            strike(c.x,c.y,target,true);c.wait=cloudCooldown;
            c.x=target.x;c.y=cy(target.row)-105;
            audio.play("Play_LightningReed_Electrocute_PF");
        }
        return false;
    });
}
