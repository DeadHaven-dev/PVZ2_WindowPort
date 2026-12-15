// Inside Game. Tide and status changes share the main 60 Hz simulation clock.
struct SquidShot {double x;int row,c,r;double t=0;};
vector<SquidShot> squids;
void resetBeachFoes(){squids.clear();}
bool isOctopus(int c,int r){
    auto obj=stone(c,r);return obj&&obj->kind==7;
}
bool beachCanHit(const Enemy& e,int k,bool pf=false)const{
    if(!e.submerged||e.eating)return true;
    return unsigned(k)<std::size(snorkelHits)&&(snorkelHits[k]==1||(pf&&snorkelHits[k]==2));
}
void beachCues(const Enemy& e,double before,double after){
    auto& id=e.b->id;
    if(id!="beach_fisherman"&&id!="beach_gargantuar"&&id!="beach_surfer"&&id!="beach_octopus")return;
    string key=e.key();
    if(e.action=="cast_loop"&&!e.dead&&before>=dt*.5)return; // Single-frame hold.
    double len=duration(key),t=fmod(max(0.,before),len),end=t+after-before;
    for(auto& cue:beachFoeCues)if(((t<=cue.time&&cue.time<end)||cue.time+len<end)&&key==cue.clip)
        audio.play(cue.event);
}
void initBeachEnemy(Enemy& e){
    auto& id=e.b->id;
    if(id=="beach_octopus")e.skill=roll(octoTimeBeforeFirstMin,octoTimeBeforeFirstMax);
    if(id=="beach_fisherman"){e.x=cx(9);e.perform("intro");}
    if(id=="beach_surfer"){
        // Both armor definitions describe the same board in different poses.
        e.armor=boardHP;
        e.perform(water(clamp(int((e.x-leftX)/cw),0,8))?"surf_idle":"walk_board");
    }
}
int boardWear(double hp)const{return clamp(1+int((1-hp/boardHP)*5),1,5);}
void boardChips(int wear,double x,int r){
    effects.push_back({"beachSplinters/animation"+(wear==1?string() : to_string(wear)),x,cy(r)});
    audio.play("Play_Zomb_Beach_Surfer_Board_Impact_0"+to_string(wear));
}
bool beachArmor(Enemy& e,double amount){
    if(e.b->id!="beach_surfer"||e.released)return false;
    bool pass=e.action=="surf_idle";
    double left=max(0.,e.armor-amount);
    if(left<=0||boardWear(e.armor)!=boardWear(left))boardChips(boardWear(e.armor),e.x,e.row);
    if(!left){e.released=true;e.perform("");}
    if(pass)e.armor=left;
    return pass;
}
void beachBreak(const Grave& g){
    if(g.kind==6)boardChips(5,cx(g.c),g.r);
    if(g.kind==7){
        effects.push_back({"beachSquid/die",cx(g.c),cy(g.r)});
        audio.play("Play_Zomb_Beach_Octo_Die");
    }
}
Plant* beachTarget(int c,int r){
    auto p=at(c,r);
    if(!p||p->hp<=0||p->burst>0||p->wizard||p->toss||p->k==75||p->k==12||p->k==11||
       p->k==31||p->k==36||p->k==51||p->k==53||p->anim=="projector_idle"||
       p->anim=="die"||neonHidden(*p)||stone(c,r))return nullptr;
    return p;
}
void beachFoesTick(){
    for(auto& g:graves)if(g.kind==6||g.kind==7){
        g.age+=dt;
        if(g.kind==6){
            if(g.hp>0&&g.wear<boardWear(g.hp)){
                boardChips(g.wear,cx(g.c),g.r);g.wear=boardWear(g.hp);
            }
        }else if(!at(g.c,g.r))g.hp=0;
        else if(g.age>=duration("beachSquid/animation2")&&!g.timer){
            g.timer=1;audio.play("Play_Zomb_Beach_Octopus_Attack_Plant_Squeeze");
        }
        if(mower[g.r]>371&&abs(mower[g.r]-cx(g.c))<40)g.hp=0;
    }
    erase_if(squids,[&](SquidShot& s){
        if((s.t+=dt)<octoTimeUntilHit)return false;
        if(beachTarget(s.c,s.r)){
            graves.push_back({s.c,s.r,squidHP,0,0,7});
            audio.play("Play_Zomb_Beach_Octopus_Attack_Plant");
        }
        return true;
    });
}
bool octoCast(Enemy& e){
    if(e.action=="toss"){
        auto clip=lookup(e.key());
        if(!e.acted&&e.time>=clip->release()){
            squids.push_back({e.x,e.row,e.smashColumn,e.danceRow});e.acted=true;
        }
        if(e.time>=clip->duration())e.perform("");
        return true;
    }
    if(e.skill>0||e.eating||e.x>1240||!e.action.empty())return false;
    // Do not throw a second squid onto an already covered or targeted plant.
    int n=0;
    for(auto& p:plants)if(cx(p.c)<e.x&&beachTarget(p.c,p.r)==&p&&
        none_of(squids.begin(),squids.end(),[&](auto& s){return p.c==s.c&&p.r==s.r;})){
        if(!pick(++n)){e.smashColumn=p.c;e.danceRow=p.r;}
    }
    if(!n){e.skill=.25;return false;}
    e.skill=roll(octoTimeBetweenMin,octoTimeBetweenMax);
    e.perform("toss");return true;
}
void hookPlant(Enemy& e){
    int c=e.smashColumn;
    if(holoShield(e.x,e.x-cx(c)))return;
    auto p=beachTarget(c,e.row);
    if(!p)return;
    if(p->k==37){guacCharge(*p);return;}
    if(c>=8||at(c+1,e.row)||stone(c+1,e.row)){p->hp=0;return;}
    p->toss=.6;p->tossFrom=c;++p->c;
}
double hookCastTime(const Enemy& e)const{return (9-e.smashColumn)*fisherCastTimePerGridSquare;}
double hookReelTime(const Enemy& e)const{return (9-e.smashColumn)*fisherReelTimePerGridSquare;}
bool fishTick(Enemy& e){
    e.x=cx(9);
    if(!water(8)){hurt(e,50000);return true;}
    if(e.action=="intro"&&e.time<=dt){
        effects.push_back({"fisherBubbles/animation",e.x,cy(e.row)+27});
        audio.play("Play_Zomb_Beach_Fisher_Bubbles");
    }
    if(e.action=="idle"){
        if(!stage().boss&&wave==stage().waves.size()&&none_of(enemies.begin(),enemies.end(),
                [](auto& z){return !z.dead&&!z.hypnotized&&z.b->id!="beach_fisherman";})){
            hurt(e,50000);return true;
        }
        if(e.skill<=0){
            e.skill=.25;
            for(int d=fisherCastingAreaMinRange;d<=fisherCastingAreaMaxRange;d++){
                int c=8-d;
                if(!beachTarget(c,e.row))continue;
                auto shield=holoShield(e.x,e.x-cx(c));
                e.smashColumn=shield?shield->c:c;e.perform("cast");break;
            }
        }
    }else if(e.action=="cast_loop"){
        if(e.time>=hookCastTime(e)&&!e.acted){
            e.acted=true;audio.play("Play_Zomb_Beach_Fisher_Hook_Impact");
        }
        if(e.time>=hookCastTime(e)+fisherDelayBeforeReeling)e.perform("reel");
    }else if(e.action=="cast"){
        if(e.time>=duration(e.key()))e.perform("cast_loop");
    }else{
        if(e.action=="reel"&&!e.acted&&e.time>=hookReelTime(e)){
            hookPlant(e);e.acted=true;
        }
        if(e.time>=duration(e.key())){e.perform("idle");e.skill=fisherDelayBetweenCasting;}
    }
    return true;
}
bool rideBoard(Enemy& e,bool wet){
    double dist=biteReach(e)-boardSurfboardAttackRectOffsetX*cw/64;
    if(e.action=="slam"){
        auto clip=lookup(e.key());
        if(!e.acted&&e.time>=clip->release()){
            int c=e.smashColumn,r=e.row;
            if(auto shield=holoShield(e.x,dist))damageHolo(*shield,boardHP);
            else if(auto p=at(c,r);!p||p->burst<=0){
                if(p)p->hp=0;
                if(auto lily=at(c,r,true))lily->hp=0;
                if(!stone(c,r))graves.push_back({c,r,e.armor,0,0,6,0,0,boardWear(e.armor)});
            }
            e.armor=0;e.released=e.acted=true;
        }
        if(e.time>=clip->duration())e.perform("");
        return true;
    }
    if(e.released)return false;
    if(e.action=="surf_transition"){
        if(e.time>=duration(e.key()))e.perform("walk_board");
        return true;
    }
    if(e.action!="walk_board"&&e.action!="surf_idle")return false;
    int c=clamp(int((e.x-dist-leftX+cw*.5)/cw),0,8);
    bool contact=(at(c,e.row)||pad(c,e.row))&&abs(e.x-cx(c))<=dist;
    auto shield=holoShield(e.x,dist);
    if(e.action=="surf_idle"&&(!wet||contact||shield))e.perform("surf_transition");
    else if(e.action=="walk_board"&&(contact||shield)){
        e.smashColumn=shield?shield->c:c;e.perform("slam");
    }else e.x-=dt*cw*e.b->speed*e.rate*(e.action=="surf_idle"?boardSurfSpeedMultiplier:1);
    return true;
}
bool beachAction(Enemy& e){
    auto& id=e.b->id;
    beachCues(e,e.time-dt,e.time);
    if(id=="beach_fisherman")return fishTick(e);
    if(id=="beach_octopus")return octoCast(e);
    if(id=="beach_surfer"||id=="beach_snorkel"){
        bool wet=e.x>=leftX&&water(clamp(int((e.x-leftX)/cw),0,8));
        if(id=="beach_surfer")return rideBoard(e,wet);
        e.submerged=wet&&!e.eating;
    }
    if(id=="beach_imp"&&e.action=="fly"&&e.landing>0){
        double f=min(1.,e.time/e.landing);
        e.x=e.impFrom+(e.impTo-e.impFrom)*f;
        if(f>=1)e.perform("land");
        return true;
    }
    if(id!="beach_gargantuar")return false;
    if(e.action.empty()){
        if(!e.released&&e.hp<=e.b->hp*beachThrowHP&&e.x>leftX+(beachMinPosXThrowImp-200)*cw/64){
            e.perform("fire");return true;
        }
        if(auto barrier=holoShield(e.x,biteReach(e))){
            e.smashColumn=barrier->c;e.perform("eat");return true;
        }
        return false;
    }
    if(e.time<duration(e.key()))return true;
    if(e.action=="eat"){
        if(auto shield=holoShield(e.x,e.x-cx(e.smashColumn)))damageHolo(*shield,beachSmashDamage);
        else{
            auto p=at(e.smashColumn,e.row);
            if(!p)p=at(e.smashColumn,e.row,true);
            if(p&&p->burst<=0)p->hp-=p->k==68?primalSmash:beachSmashDamage;
        }
        e.perform("smash_left");
    }else if(e.action=="fire"){e.perform("cannon_fire");e.released=true;++e.impsPending;}
    else e.perform("");
    return true;
}
void beachRelease(size_t i){
    auto& e=enemies[i];
    if(e.b->id!="beach_gargantuar")return;
    double from=e.x+beachImpX*.64;
    spawn("beach_imp",e.row,from);
    auto& imp=enemies.back();imp.perform("fly");
    imp.impFrom=from;imp.impTo=cx(beachImpTargetColumn);imp.impY=beachImpZ*.64;
    imp.impHeight=beachImpApex*.64;imp.landing=beachImpFlightTime;
}
void drawBeachObjects(int row){
    for(auto& g:graves)if(g.r==row&&g.hp>0){
        if(g.kind==6){
            bool drop=g.age<duration("beachBoard/animation2");
            string clip=drop?"animation2":g.wear==1?"undamaged":"damage"+to_string(g.wear-1);
            pose("beachBoard/"+clip,g.age,cx(g.c),cy(row)-8,1,g.wear);
        }else if(g.kind==7){
            double t=g.age-duration("beachSquid/animation2");
            pose(t<0?"beachSquid/animation2":g.hp>squidHP/2?"beachSquid/animation3":"beachSquid/animation4",
                 t<0?g.age:t,cx(g.c),cy(row));
        }
    }
    for(auto& s:squids)if(s.r==row){
        double f=s.t/octoTimeUntilHit;
        double x=s.x+(cx(s.c)-s.x)*f;
        double y=cy(s.row)+(cy(row)-cy(s.row))*f-(1-f)*(octoOffset+4*f*octoApexHeight)*.64;
        pose("beachSquid/animation",s.t,x,y);
    }
}
void drawFishingLine(const Enemy& e,float x,float y){
    if(e.dead||(e.action!="cast_loop"&&e.action!="reel"))return;
    bool reel=e.action=="reel";
    auto track=lookup(e.key());
    double ticks=e.time*track->fps;
    auto i=size_t(ticks)%track->frames.size(),start=size_t(reel?rod_reel:rod_cast_loop);
    auto& point=rodTip[start+i];
    auto& next=rodTip[start+min(i+1,track->frames.size()-1)];
    float size=zombieSize(e);
    float ax=x+float(e.b->art.dx(lerp(point[0],next[0],ticks-floor(ticks))))*size;
    float ay=y-42+zombieBase+float(e.b->art.dy(lerp(point[1],next[1],ticks-floor(ticks))))*size;
    double f=reel?1-min(1.,e.time/hookReelTime(e)):min(1.,e.time/hookCastTime(e));
    if(f<=0)return;
    float bx=float(ax+(cx(e.smashColumn)-ax)*f),by=float(ay+(cy(e.row)-ay)*f-170*f*(1-f));
    brush->SetColor(D2D1::ColorF(0xfff8cb,.92f));
    rt->DrawLine(D2D1::Point2F(ax,ay),D2D1::Point2F(bx,by),brush.Get(),1.8f);
    pose("fisherHook/animation",e.time,bx,by);
}
void drawBeachEnemy(const Enemy& z,float x,float foot,bool wet,float charge){
    auto& id=z.b->id;
    bool fisher=id=="beach_fisherman",giant=id=="beach_gargantuar",imp=id=="beach_imp";
    bool wading=wet&&!z.arriving()&&!fisher&&!z.action.starts_with("surf_");
    bool snorkel=z.submerged&&!z.eating&&!z.dead;
    float depth=snorkel?128.f:giant?61.f:imp?31.f:58.f;
    float surface=foot-18;
    bool emerge=z.emerge>0&&!z.dead;
    if(wading||emerge){
        float offset=emerge?float(clamp(z.emerge*2,0.,1.)*(giant?224:170)):0.f;
        rt->PushAxisAlignedClip(D2D1::RectF(-260,-260,1750,surface),D2D1_ANTIALIAS_MODE_ALIASED);
        zombiePose(z,x,surface+(wading?depth:18)+offset,z.gear(),1,!z.dead&&z.flash>0,charge);
        rt->PopAxisAlignedClip();
        if(!z.dead)pose(giant?"ripGARGANTUAR/ripple":imp?"ripIMP/ripple":"ripple/ripple",
            age+z.number*.18,x-(snorkel?30.f:0.f),surface+11);
    }else{
        bool lineOut=!z.dead&&(z.action=="cast_loop"||(z.action=="reel"&&z.time<hookReelTime(z)));
        zombiePose(z,x,foot,fisher?int(!lineOut):z.gear(),1,!z.dead&&z.flash>0,charge);
        if(fisher)drawFishingLine(z,x,foot);
    }
}
