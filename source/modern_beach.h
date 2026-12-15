// StartingWaveLocation and absolute changes count flooded columns from the right.
double sea=0,seaFrom=0,seaTime=0;
int seaTo=0,highTide=0;
vector<Cell> newPads;
struct Fin {int c,r;double age;bool struck=false;};
vector<Fin> fins;
void resetBeach(const Stage& s){
    sea=seaFrom=seaTo=highTide=s.tide;seaTime=0;
    newPads.clear();fins.clear();resetBeachFoes();
    if(world==10)for(auto& w:s.waves)highTide=max(highTide,w.tide);
}
bool water(int c)const{return world==10&&c>=0&&c+.5>=9-sea;}
bool pad(int c,int r){return at(c,r,true)!=nullptr;}
void splash(int c,int r){effects.push_back({"splash/water_splash_01",cx(c),cy(r)+25});}
void changeTide(int n){
    if(n==seaTo)return;
    seaFrom=sea;seaTo=n;seaTime=0;
    audio.play(n>sea?"Play_Amb_Beach_Tide_Increase":"Play_Amb_Beach_Tide_Decrease");
}
void tickTide(){
    if(sea!=seaTo){
        seaTime+=dt;
        double f=min(1.,seaTime/duration("breakers/wave_crash"));
        sea=f==1?seaTo:seaFrom+(seaTo-seaFrom)*f*f*(3-2*f);
    }
    for(auto& p:plants)if(p.hp>0&&p.k!=15&&p.k!=32&&p.k!=37&&p.k!=75){
        if(!water(p.c)||p.toss>0||pad(p.c,p.r)){p.drown=0;continue;}
        if(p.drown==0)effects.push_back({"drown/animation",cx(p.c),cy(p.r)+26});
        p.drown+=dt;
        if(p.drown>=duration("drown/animation")){p.hp=0;splash(p.c,p.r);}
    }
}
void growPad(Plant& p){
    if(p.burst>0){
        if((p.burst-=dt)<=0){newPads.push_back({p.c,p.r});p.anim.clear();p.time=p.burst=0;}
    }else if(p.time+1e-8>=duration(p.key())){
        // The PAM's "water" clip is for the garden. Only an occupied pad
        // can roll idle4, and only a floating pad can bubble during idle5.
        unsigned occupied=at(p.c,p.r)?30:0;
        unsigned roll=idleRoll(p)%(640+occupied+(water(p.c)?20:0));
        p.time=0;
        p.anim=roll<600?"":roll<630?"idle2":roll<640?"idle3":roll<640+occupied?"idle4":"idle5";
    }else if(p.anim=="idle5"&&p.time+1e-8>=.6&&p.time-dt+1e-8<.6)audio.play("Play_Plant_LilyPad_Bubbles");
}
void spreadPads(){
    for(auto [c,r]:newPads)for(auto [dc,dr]:array<Cell,4>{{{-1,0},{1,0},{0,-1},{0,1}}})
        if(openTile(c+dc,r+dr,15)){plant(c+dc,r+dr,15);splash(c+dc,r+dr);}
    newPads.clear();
    if(stage().plantLimit>=0&&plantCount()>stage().plantLimit)finish(false);
}

// Sharktronic Sub. Each phase uses its own imported attack weights and repeat ranges.
void clearFan(){
    for(auto& p:plants)p.pull=0;
    if(boss.clip.starts_with("suction_"))audio.stopCue(audio.dragon);
    if(boss.stunned()){audio.stopCue(audio.shield);audio.stopCue(audio.neonStun);}
}
void sharkStun(bool tangled){
    clearFan();boss.repeat=0;boss.play(tangled?"tangled_on":"stun_start");
}
void sharkDive(bool retreat){
    auto& b=boss;auto& grid=b.script->grid;
    clearFan();
    if(retreat)b.repeat=0;
    int col=grid.maxCol,lane=1+pick(4);
    if(!retreat){
        vector<Cell> occupied;
        for(auto& p:plants)if(p.hp>0&&p.c>=9-highTide&&p.c<=grid.maxCol)occupied.push_back({p.c,p.r});
        if(!occupied.empty()){
            auto target=occupied[pick(int(occupied.size()))];col=target.c;lane=clamp(target.r+pick(2),1,4);
        }
    }
    b.move("submerge",cx(col),lane,duration("shark/submerge")+(retreat?sharkWait:(boss.redux?remixShark:sharkRules)[b.phase].dive));
}
void launchSharks(){
    vector<Cell> targets;
    for(auto& p:plants)if(p.hp>0&&water(p.c)&&!(p.k==15&&at(p.c,p.r)))targets.push_back({p.c,p.r});
    shuffle(targets.begin(),targets.end(),rng);
    size_t priority=targets.size();
    for(int c=9-highTide;c<9;++c)for(int r=0;r<5;++r)
        if(!at(c,r)&&!pad(c,r))targets.push_back({c,r});
    shuffle(targets.begin()+priority,targets.end(),rng);
    for(int i=0;i<min(int(targets.size()),(boss.redux?remixShark:sharkRules)[boss.phase].count);++i)
        fins.push_back({targets[i].c,targets[i].r,-roll(0,finDelay)});
}
void sharkAction(int move){
    auto& b=boss;b.steps=move;b.spawned=false;b.interrupted=0;
    if(move==0)sharkDive(false);
    if(move==1||move==3)b.play("spawn");
    if(move==2)b.play("suction_on");
}
void tickShark(double length){
    auto& b=boss;auto& a=(boss.redux?remixShark:sharkRules)[b.phase];auto& clip=b.clip;
    for(auto& f:fins){
        f.age+=dt;
        if(f.struck||f.age<finAppear+finDive+finWait)continue;
        f.struck=true;splash(f.c,f.r);
        for(auto& p:plants)if(p.c==f.c&&p.r==f.r&&p.burst<=0)p.hp=0;
    }
    erase_if(fins,[&](auto& f){return f.age>=finAppear+finDive+finWait+duration("fin/attack");});
    if(clip=="submerge")b.t=min(b.t,length-.001);
    if(clip=="spawn"&&!b.spawned&&b.t>=a.spawn.begin){
        b.spawned=true;
        if(b.steps==3)launchSharks();
        else{
            auto first=enemies.size();summonWave(a.spawn);
            for(auto i=first;i<enemies.size();++i)enemies[i].x+=b.x-cx(b.script->grid.col);
        }
    }
    if(clip=="suction_loop"){
        for(auto& p:plants)if(p.hp>0&&b.covers(p.r)&&water(p.c)&&p.burst<=0&&cx(p.c)<=b.x){
            double d=(b.x-cx(p.c))/cw-p.pull;
            p.pull+=dt/(a.base+a.linear*d+a.square*d*d);
            if(cx(p.c)+cw*p.pull<b.x-20)continue;
            audio.play("Play_Zomb_Beach_Zomboss_Plant_Pulled_Impact");
            effects.push_back({p.r==int(b.row)?"fanPull/animation3":"fanPull/animation2",b.x,cy(p.r)});
            p.hp=0;
            if(p.k==75){sharkStun(true);return;}
        }
    }
    if(clip=="die"){
        double f=min(1.,b.clock/b.span);
        b.x=b.x0+(b.x1-b.x0)*f;b.row=b.r0+(b.r1-b.r0)*f;
    }
    if(b.clock<(b.span>0?b.span:length))return;
    if(clip=="idle"){
        auto& weights=b.rule().weights;
        int i=discrete_distribution<int>(weights,weights+4)(rng);
        b.repeat=a.lo[i]+pick(a.hi[i]-a.lo[i]+1);sharkAction(i);return;
    }
    if(clip=="submerge"){
        b.x=b.x1;b.row=b.r1;
        for(auto& p:plants)if(b.covers(p.r)&&cx(p.c)>=b.x&&cx(p.c)<b.x+3*cw&&p.burst<=0)p.hp=0;
        for(auto& e:enemies)if(b.covers(e.row)&&e.x>=b.x&&e.x<b.x+3*cw)hurt(e,50000);
        b.play("emerge");return;
    }
    if(clip=="suction_on"){b.play("suction_loop",a.fan);return;}
    if(clip=="suction_loop"){clearFan();b.play("suction_off");return;}
    if(clip=="tangled_on"){b.play("tangled_loop",kelpStun);return;}
    if(clip=="tangled_loop"){b.play("tangled_off");return;}
    if(clip=="stun_start"){b.play("stun_loop",b.rule().stun);return;}
    if(clip=="stun_loop"){b.play("stun_end");return;}
    if(clip=="die"){b.play("die_talk");return;}
    if(clip=="die_talk"){b.play("die_exit");return;}
    if(clip=="die_exit"){finish(true);return;}
    if(b.repeat>0){--b.repeat;sharkAction(b.steps);return;}
    bossIdle();
}
void drawShark(float foot){
    auto& b=boss;
    if(b.clip=="suction_loop"){
        pose("fanWind/animation",b.t,b.x-235,foot-94);
        for(auto& p:plants)if(p.pull>0&&p.hp>0)
            pose("fanPull/animation",b.t,cx(p.c)+cw*p.pull-42,cy(p.r));
    }
    pose(b.rig+b.clip,b.t,b.x+cw,foot,1,-((1<<b.rule().damage)-1),1,b.flash>0);
    for(auto& f:fins)if(f.age>=0){
        double t=f.age-finAppear;
        float x=cx(f.c),y=cy(f.r);
        if(t<0)pose("fin/walk",f.age,x+float(-t/finAppear*finDistance*cw),y);
        else if(t<finDive)pose("fin/submerge",t/finDive*duration("fin/submerge"),x,y);
        else if(f.struck)pose("fin/attack",t-finDive-finWait,x,y);
    }
}
