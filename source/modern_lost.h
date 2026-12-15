// Inside Game. A trigger is distinct from its traveling hazard: a later
// trap can fire while a boulder is still crossing the board.
enum class HazardType {Rock,Fire,Bag};
struct Hazard {
    HazardType type;
    int c,r;
    double height=0,v=0,gravity=0,time=0;
    int next=0;
};
vector<Hazard> hazards;

void goldTick(Terrain& t){
    if(!at(t.c,t.r)){t.offset=0;t.hi=0;return;}
    if(t.offset>0)return;
    if(!t.lo||t.hi){
        drop(cx(t.c),cy(t.r),t.lo?goldYield:goldFirst);
        t.lo=1;
    }
    t.hi=1;t.offset=goldPeriod;
}
void triggerTrap(Terrain& t){
    if(t.offset>0)return;
    audio.play("Play_LostCity_Trap_TriggerPlate");
    if(t.id=="flame_spreader_trap"){
        audio.play("Play_LostCity_Trap_Flame_Start");
        t.offset=fireRecharge;
        hazards.push_back({HazardType::Fire,t.c,t.r});
    }else{
        audio.play("Play_LostCity_Trap_Boulder_Start");
        t.offset=stage().boss?bossRockRecharge:rockRecharge;
        hazards.push_back({HazardType::Rock,t.c,0,rockHeight,roll(rockMotion[1],rockMotion[0]),roll(rockMotion[3],rockMotion[2])});
    }
}
void trapHit(int c,int r){
    if(auto p=at(c,r);p&&p->burst<=0)p->hp=0;
    if(auto g=stone(c,r))g->hp=0;
    for(auto& e:enemies)if(e.targetable()&&e.row==r&&abs(e.x-cx(c))<=cw*.64)hurt(e,rockDamage);
}
void lostTick(){
    for(auto& g:graves)if(g.hp>0){
        if(g.age==0)g.timer=roll(tentMin,tentMax);
        g.age+=dt;
        if(mower[g.r]>371&&mower[g.r]<1400&&abs(mower[g.r]-cx(g.c))<cw*.55){g.hp=0;continue;}
        if((g.timer-=dt)>0)continue;
        g.timer=roll(tentMin,tentMax);
        int value=pick(100);
        for(auto& [id,w]:tentPool)if((value-=w)<0){
            spawn(id,g.r,cx(g.c)+tentOffset*.64);enemies.back().perform("tent");break;
        }
    }
    for(auto& t:tilesOnBoard){
        if(t.id=="goldtile"){
            goldTick(t);continue;
        }
        if(t.id=="mold"||t.offset>0)continue;
        if(at(t.c,t.r)||any_of(enemies.begin(),enemies.end(),[&](const auto& e){
            return e.targetable()&&!e.airborne()&&e.row==t.r&&abs(e.x-cx(t.c))<trapWidth*.5*cw/64;
        }))triggerTrap(t);
    }
    // Complete a sandbag before queuing its fire to avoid modifying the
    // hazards vector inside erase_if.
    int fireRow=-1;
    erase_if(hazards,[&](Hazard& h){
        h.time+=dt;
        if(h.type==HazardType::Fire){
            if(h.next<=max(h.c,8-h.c)&&h.time>=h.next*fireStep){
                for(int c:{h.c-h.next,h.c+h.next})if(c>=0&&c<9){
                    trapHit(c,h.r);
                    effects.push_back({"trapFire/idle",cx(c),cy(h.r)+45});
                    if(!h.next)break;
                }
                ++h.next;
            }
            if(h.next>max(h.c,8-h.c)){audio.play("Play_LostCity_Trap_Flame_Stop");return true;}
            return false;
        }
        h.v+=h.gravity*dt;h.height+=h.v*dt;
        if(h.height<=0){
            if(h.type==HazardType::Bag){
                fireRow=h.r;effects.push_back({"sandbag/hit",cx(h.c),cy(h.r)+34});return true;
            }
            h.height=0;
            if(h.v<-20)audio.play("Play_LostCity_Trap_Boulder_Rolling_Bounce");
            h.v=-h.v*rockBounce;
            if(!h.next){h.next=1;h.time=0;}
        }
        if(h.next){
            while(h.r<5&&h.time*rockSpeed>=h.r*rh)trapHit(h.c,h.r++);
            if(h.time*rockSpeed>=5*rh){audio.play("Play_LostCity_Trap_Boulder_Rolling_Stop");return true;}
        }
        return false;
    });
    if(fireRow>=0)for(auto& t:tilesOnBoard)if(t.r==fireRow&&t.id=="flame_spreader_trap")triggerTrap(t);
}
void gondolaAction(){
    auto& b=boss;
    auto& choices=gondolaActions[b.phase];
    int total=0;
    for(auto& a:choices)total+=a.weight;
    int choice=pick(total);
    for(auto& a:choices)if((choice-=a.weight)<0){
        b.action=&a;
        if(a.clip=="air_strike"){b.play(a.clip);return;}
        int r=a.top+pick(a.rows),c=a.column;
        if(a.clip=="sandbag_drop"){
            for(int tries=0;tries<5;++tries){
                if(none_of(tilesOnBoard.begin(),tilesOnBoard.end(),[&](auto& t){
                    return t.r==r&&t.id=="flame_spreader_trap"&&t.offset>0;
                }))break;
                r=(r+1)%5;
            }
        }
        // The drop can target either row beneath the two-row basket.
        b.dropRow=r;
        double lane=a.clip=="sandbag_drop"?max(b.script->grid.rows-1,r):r+1;
        double distance=hypot(cx(c)-b.x,(lane-b.row)*rh);
        if(distance<1){b.play(a.clip);return;}
        b.move(lane<b.row?"float_up":"float_down",cx(c),lane,distance/(a.speed*cw/64));
        return;
    }
}
void gondolaDrop(){
    auto& b=boss;auto& a=*b.action;
    int budget=a.low+pick(a.high-a.low+1);
    int count=0;
    while(budget>0){
        vector<string> pool;
        for(auto& id:a.types)if(breeds.at(id).points>0&&breeds.at(id).points<=budget)pool.push_back(id);
        if(pool.empty())break;
        auto& type=pool[pick(int(pool.size()))];
        budget-=int(breeds.at(type).points);
        int r=clamp(int(b.row)-1,0,5-a.lanes)+count%a.lanes;
        spawn(type,r,b.x+roll(-16,16),count*a.delay);
        auto& e=enemies.back();e.lift=135+(r-round(b.row))*rh*.5;e.fallSpeed=a.dropSpeed*cw/64;
        if(!count&&++b.volley%a.foodInterval==0)e.food=true;
        ++count;
    }
    b.play("zombie_drop_loop",max(.5,count*a.delay));
}
void gondolaPilots(){
    auto& a=*boss.action;
    int start=pick(5);
    for(int j=0;j<a.high;++j)
        spawn(a.types.front(),(start+j)%5,cx(a.column+pick(a.low-a.column+1)),a.delay);
    boss.play("air_strike_loop",a.delay);
}
