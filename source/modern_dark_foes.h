// Included in Game. Every timed action follows its 13.6.3 PAM and simulation clock.
void darkCues(const Enemy& e,double before,double after){
    auto play=[&](const auto& cues){
        auto key=e.key();string_view clip(key);clip.remove_prefix(e.b->id.size()+1);
        double len=duration(key),t=fmod(max(0.,before),len),end=t+after-before;
        for(auto& cue:cues)if(clip==cue.clip&&((t<=cue.time&&cue.time<end)||cue.time+len<end))audio.play(cue.event);
    };
    auto& id=e.b->id;
    if(id=="dark_king")play(dark_kingCues);
    else if(id=="dark_juggler")play(dark_jugglerCues);
    else if(id=="dark_wizard")play(dark_wizardCues);
    else if(id=="dark_gargantuar")play(dark_gargantuarCues);
    else if(id=="dark_imp_dragon")play(dark_imp_dragonCues);
}
void initDarkEnemy(Enemy& e){
    if(e.b->id=="dark_wizard")e.skill=roll(darkTimeBeforeFirstMin,darkTimeBeforeFirstMax);
    if(e.b->id=="dark_king"){
        int c=clamp(int((e.x-leftX)/cw),0,8);
        auto busy=[&](int col){
            return any_of(enemies.begin(),enemies.end(),[&](auto& k){
                return &k!=&e&&!k.dead&&k.row==e.row&&k.b==e.b&&k.x==cx(col);
            });
        };
        while(c>0&&busy(c))--c;
        e.x=cx(c);e.perform("intro");
    }
}
bool darkTile(int c,int r,int k){
    if(auto p=at(c,r);p&&p->wizard)return false;
    if(k==9||k==21||k==53||k==54)return true;
    for(auto& e:enemies)if(!e.dead&&e.delay<=0&&e.b->id=="dark_king"&&e.row==r&&abs(e.x-cx(c))<cw*.5)return false;
    return true;
}
void darkDeath(Enemy& e){
    if(e.b->id=="dark_juggler"&&e.action.starts_with("spin"))audio.play("Play_Zomb_DarkAges_Jester_Spindown");
    if(e.b->id=="dark_wizard")for(auto& p:plants)if(p.wizard==e.number){
        p.wizard=0;p.sheepTime=0;
        effects.push_back({"sheep/animation2",cx(p.c),cy(p.r)+40});
        audio.play("Play_Zomb_DarkAges_Sheep_Explosion");
    }
}
void darkTick(){
    if(stage().boss||wave!=stage().waves.size())return;
    for(auto& e:enemies)if(!e.dead&&!e.hypnotized&&e.b->id!="dark_king")return;
    for(auto& e:enemies)if(!e.dead&&!e.hypnotized&&e.delay<=0&&e.b->id=="dark_king")hurt(e,e.hp+e.armor);
}
void darkKing(Enemy& e){
    if(e.action=="intro"){
        if(!e.acted&&e.time>=dark_hit_ground){
            e.acted=true;
            if(auto p=at(int((e.x-leftX)/cw),e.row);p&&p->burst<=0)p->hp=0;
        }
        if(e.time>=duration(e.key())){e.perform("idle");e.skill=darkDelayBetweenKnightings;}
        return;
    }
    if(e.action=="special"){
        if(!e.acted&&e.time>=dark_knight){
            e.acted=true;
            for(auto& z:enemies)if(z.number==e.smashColumn&&z.targetable()){
                z.b=&breeds.at("dark_armor3");z.armor=z.b->armor;
                bool first=pick(2)!=0;
                effects.push_back({first?"crown/animation":"crown/animation2",z.x,cy(z.row)+35});
                audio.play(first?"Play_Zomb_DarkAges_King_HatSwitch_01":"Play_Zomb_DarkAges_King_HatSwitch_02");
                break;
            }
        }
        if(e.time>=duration(e.key())){e.perform("idle");e.skill=darkDelayBetweenKnightings;}
        return;
    }
    if(e.skill<=0){
        int n=0;
        for(auto& z:enemies)if(z.b->id=="dark"&&z.targetable()&&z.b->gear<=3&&
                (z.b->gear!=3||!z.armor)&&abs(z.row-e.row)<=darkKnightingAreaY/2&&
                z.x<=e.x+cw*.5&&z.x>e.x-(darkKnightingAreaX-.5)*cw){
            if(pick(++n)==0)e.smashColumn=z.number;
        }
        if(n){e.perform("special");return;}
    }
    if(e.time>=duration(e.key()))e.perform(e.action=="idle"?"idle2":"idle");
}
// Bind a curse to the individual wizard so overlapping casts expire independently.
pair<string,double> sheepClip(double time){
    double intro=duration("sheep/animation");
    if(time<intro)return {"sheep/animation",time};
    double a=duration("sheep/idle"),b=duration("sheep/idle2");
    double t=fmod(time-intro,a+b+duration("sheep/idle3"));
    if(t<a)return {"sheep/idle",t};
    if(t<a+b)return {"sheep/idle2",t-a};
    return {"sheep/idle3",t-a-b};
}
void growSheep(Plant& p){
    auto [key,t]=sheepClip(p.sheepTime);
    p.sheepTime+=dt;
    for(auto& cue:darkSheepCues)if(key.c_str()+6==string_view(cue.clip)&&t<=cue.time&&t+dt>cue.time)audio.play(cue.event);
}
void drawSheep(const Plant& p){
    auto [key,t]=sheepClip(p.sheepTime);
    pose(key,t,cx(p.c),cy(p.r)+28+darkSheepOffset*.64);
}
void drawWizardBolt(const Enemy& e){
    double t=e.time-lookup("dark_wizard/sheep")->release();
    if(t<0||t>=duration("wizardBolt/animation"))return;
    float x=float(e.x)-46,y=float(cy(e.row))-64,dx=float(cx(e.smashColumn))-x,dy=float(cy(e.danceRow))-y;
    auto save=screen;
    screen=D2D1::Matrix3x2F::Scale(hypotf(dx,dy)/119,1)*
        D2D1::Matrix3x2F::Rotation(atan2f(dy,dx)*57.29578f)*
        D2D1::Matrix3x2F::Translation(x,y)*save;
    pose("wizardBolt/animation",t,59.5f,18);
    screen=save;rt->SetTransform(screen);
}
bool darkWizard(Enemy& e){
    auto eligible=[&](const Plant& p){
        return !p.wizard&&p.hp>0&&p.burst<=0&&p.k!=11&&p.k!=15&&p.k!=21&&p.k!=51&&p.k!=53&&p.k!=54;
    };
    if(e.action=="sheep"){
        auto track=lookup(e.key());
        if(!e.acted&&e.time>=track->release()){
            e.acted=true;
            if(auto p=at(e.smashColumn,e.danceRow);p&&eligible(*p)){
                p->wizard=e.number;p->sheepTime=0;
                effects.push_back({"wizardHit/idle",cx(p->c),cy(p->r)+40});
            }
        }
        if(e.time>=track->duration()){e.perform("");e.skill=roll(darkTimeBetweenMin,darkTimeBetweenMax);}
        return true;
    }
    if(e.skill>0||e.eating||e.x>cx(8)+cw*.5)return false;
    int n=0;
    for(auto& p:plants)if(eligible(p)&&cx(p.c)<e.x&&pick(++n)==0){e.smashColumn=p.c;e.danceRow=p.r;}
    if(!n)return false;
    e.perform("sheep");audio.play("Play_RaZombie_WandActivate");return true;
}
// Reuse each caught shot. Positive jester is a live holder, negative is a
// released projectile. No references to enemies survive vector reallocations.
bool juggleCatch(Shot& q,Enemy& e){
    if(e.b->id!="dark_juggler"||!e.targetable()||e.freeze>0||e.gas>0||e.shotsFired>=darkMaxProjectilesToJuggle)return false;
    if(q.k==39||q.k==49||(q.k==37&&q.boost))return false;
    if(!q.butter&&atan2(abs(q.vy),q.speed)*57.29578>darkCatchArcDegrees*.5)return false;
    if(!e.shotsFired||e.action=="spindown"){
        e.perform("spinup");audio.play("Play_Zomb_DarkAges_Jester_Spinup");
    }
    ++e.shotsFired;
    q.jester=e.number;q.flight=0;q.wait=0;q.origin=e.x;q.startY=q.y;q.r=e.row;
    return true;
}
bool juggleFood(Plant& p,Enemy& e){
    Shot q{p.k,e.row,e.x,cy(e.row)-40,cx(p.c),cy(p.r),e.x,0,p.k==4?200.:40.,0};
    q.butter=p.k==6;q.boost=true;
    if(!juggleCatch(q,e))return false;
    shots.push_back(q);return true;
}
bool juggleTravel(Shot& q){
    if(q.jester>0){
        auto it=find_if(enemies.begin(),enemies.end(),[&](auto& z){return z.number==q.jester;});
        if(it==enemies.end()||!it->targetable())return true;
        auto& e=*it;
        if(e.freeze>0||e.gas>0)return false;
        q.flight+=dt;
        if(q.butter){
            double f=min(1.,q.flight/darkProjectileBounceTime);
            q.x=q.origin-f*darkProjectileBounceDistance*.64;
            q.y=q.startY+75*f-4*f*(1-f)*darkProjectileBounceHeight*.64;
            if(f<1)return false;
            --e.shotsFired;return true;
        }
        q.x=e.x-22-30*cos(q.flight*8);q.y=cy(e.row)-darkLaunchHeight*.64-42*abs(sin(q.flight*8));
        if(q.flight<darkJuggleLaunchDelay)return false;
        --e.shotsFired;q.jester=-q.jester;q.speed=-darkLaunchSpeed*cw/64;q.vy=0;
        q.x=e.x-18;q.y=cy(e.row)-darkLaunchHeight*.64;
    }
    double prev=q.x;q.x+=q.speed*dt;
    if(auto barrier=holoShield(prev,prev-q.x)){damageHolo(*barrier,q.damage);return true;}
    auto b=projectileBounds(q);
    for(auto& p:plants)if(!p.wizard&&p.r==q.r&&p.hp>0){
        auto box=plantZone(p);
        if(viewX(box.x+box.w)<q.x-b.left||viewX(box.x)>prev+b.right)continue;
        if(p.k==12||p.k==36)continue;
        if(p.burst<=0){
            if(p.k==52)biteHolo(p,q.damage);
            else p.hp-=q.damage;
        }
        if(q.k>=0&&q.k<28)projectileHit(q,q.x);
        else{effects.push_back({"splat/animation",cx(p.c),q.y+20});fx("splat",3);}
        return true;
    }
    return q.x<leftX-50;
}
bool darkJester(Enemy& e){
    if(!e.action.starts_with("spin"))return false;
    if(e.action=="spindown"){
        if(e.time>=duration(e.key()))e.perform("");
    }else if(!e.shotsFired){
        e.perform("spindown");audio.play("Play_Zomb_DarkAges_Jester_Spindown");
    }else if(e.action=="spinup"){
        if(e.time>=duration(e.key()))e.perform("spin");
    }else if(e.action=="spin"){
        if(e.time>=duration(e.key()))e.perform("spin_walk");
    }else{
        e.x-=dt*cw*e.b->speed*e.rate*darkMoveSpeedMultiplierWhileJuggling;
    }
    return true;
}
bool darkGarg(Enemy& e){
    if(e.action.empty()){
        if(!e.released&&e.hp<=e.b->hp*darkThrowHP&&e.x>leftX+(darkMinPosXThrowImp-200)*cw/64){
            e.perform("fire");return true;
        }
        return false;
    }
    if(e.time<duration(e.key()))return true;
    if(e.action=="eat"){
        if(auto barrier=holoShield(e.x,e.x-cx(e.smashColumn)))damageHolo(*barrier,darkSmashDamage);
        else if(auto p=at(e.smashColumn,e.row);p&&!p->wizard&&p->burst<=0)p->hp-=darkSmashDamage;
        e.perform("smash_left");
    }else if(e.action=="fire"){e.perform("cannon_fire");e.released=true;++e.impsPending;}
    else e.perform("");
    return true;
}
void darkRelease(size_t i){
    auto& e=enemies[i];
    if(e.b->id!="dark_gargantuar")return;
    double from=e.x+darkImpX*.64;
    spawn("dark_imp",e.row,from);
    auto& imp=enemies.back();imp.perform("fly");
    imp.impFrom=from;imp.impTo=cx(darkImpTargetColumn);imp.impY=darkImpZ*.64;
    imp.impHeight=darkImpApex*.64;imp.landing=darkImpFlightTime;
}
bool darkAction(Enemy& e){
    darkCues(e,e.time-dt,e.time);
    auto& id=e.b->id;
    if(id=="dark_king"){darkKing(e);return true;}
    if(id=="dark_wizard")return darkWizard(e);
    if(id=="dark_juggler")return darkJester(e);
    if(id=="dark_gargantuar")return darkGarg(e);
    if((id=="dark_imp"||id=="dark_imp_dragon")&&e.action=="fly"&&e.landing>0){
        double f=min(1.,e.time/e.landing);
        e.x=e.impFrom+(e.impTo-e.impFrom)*f;
        if(f>=1)e.perform("land");
        return true;
    }
    return false;
}
