// Inside Game. Enemy animation clocks advance on the same simulation ticks as projectiles.
void initFutureEnemy(Enemy& e){
    auto& id=e.b->id;
    if(id=="disco_mech")e.skill=futureDanceCountdown;
    if(id=="future_protector")e.skill=0;
    if(id=="future_gargantuar")e.skill=futureEyeLaserDelayBetweenShots;
    if(id=="future_jetpack_disco")e.perform("enter");
}
void futureCues(const Enemy& e,double before,double after){
    auto& id=e.b->id;
    auto play=[&](const auto& cues){
        if(e.silhouette)return;
        auto key=e.key();string_view clip(key);clip.remove_prefix(id.size()+1);
        playFoeCues(cues,clip,before,after,!e.dead&&e.action.empty()?duration(key):0);
    };
    if(id=="future_imp")play(future_impCues);
    else if(id=="mech_cone")play(mech_coneCues);
    else if(id=="football_mech")play(football_mechCues);
    else if(id=="future_jetpack")play(future_jetpackCues);
    else if(id=="future_jetpack_disco")play(future_jetpack_discoCues);
    else if(id=="future_gargantuar"){
        play(future_gargantuarCues);
        if(before<=0&&e.dead&&e.action.starts_with("laser_"))audio.play("Play_Zomb_Future_Gargantuar_Mvmt_Attack_DeathRay_End");
    }
    else if(id=="future_protector"){
        play(future_protectorCues);
        if(before<=0&&e.dead&&e.shield>0)audio.play("Play_Zomb_Future_Protector_Shield_Stop");
        if(before<=0)audio.play(e.dead||e.eating||!e.action.empty()?"Play_Zomb_Future_Protector_Walk_Stop":"Play_Zomb_Future_Protector_Walk_Start");
    }else if(id=="disco_mech"){
        play(disco_mechCues);
        if(before<=0&&e.dead&&e.action.starts_with("dance_"))audio.play("Play_Zomb_Future_Disco_Music_Stop");
    }
}
bool empTarget(const Enemy& e){
    auto& id=e.b->id;
    return id=="future_imp"||id=="mech_cone"||id=="football_mech"||id=="disco_mech"||
        id=="future_protector"||id=="future_gargantuar";
}
void dropShield(Enemy& e){
    if(e.shield>0)audio.play("Play_Zomb_Future_Protector_Shield_Stop");
    e.shield=0;e.skill=futureShieldReactivationDelay;
    e.perform("shield_end");
}
void disableMech(Enemy& e,double duration){
    if(e.dead||!empTarget(e))return;
    if(e.action.starts_with("shield_"))dropShield(e);
    if(e.action.starts_with("dance_")){
        audio.play("Play_Zomb_Future_Disco_Music_Stop");
        e.skill=futureDanceCountdown;
    }
    if(e.action.starts_with("laser_"))audio.play("Play_Zomb_Future_Gargantuar_Mvmt_Attack_DeathRay_End");
    if(e.emp<=0)e.perform("stun_start");
    e.emp=max(e.emp,duration);
}
bool shieldHit(Shot& q,double prev){
    if(q.x<=prev)return false;
    Enemy* first=nullptr;
    for(auto& e:enemies)if(e.shield>0&&!e.dead&&abs(q.r-e.row)<=futureShieldSizeY/2){
        if(e.freeze>0||e.gas>0){dropShield(e);continue;}
        double edge=e.x-cw*futureShieldSizeX*.5;
        if(prev<=edge&&q.x>=edge&&(!first||first->x>e.x))first=&e;
    }
    if(!first)return false;
    if(first->shield<=q.damage)dropShield(*first);
    else first->shield-=q.damage;
    return true;
}
void futureRelease(size_t i){
    // Spawn may reallocate enemies. Keep only values across each insertion.
    int row=enemies[i].row;double x=enemies[i].x;
    if(enemies[i].b->id=="disco_mech"){
        for(int d:{-1,1}){
            if(row+d>=0&&row+d<5)spawn("future_jetpack_disco",row+d,x);
            spawn("future_jetpack_disco",row,x+d*cw);
        }
    }else if(enemies[i].b->id=="future_gargantuar"){
        double from=x+futureImpX*.64;
        spawn("future_imp",row,from);
        auto& imp=enemies.back();imp.perform("fly");
        imp.impFrom=from;imp.impTo=cx(futureImpTargetColumn);imp.impY=futureImpZ*.64;
        imp.impHeight=futureImpApex*.64;imp.landing=futureImpFlightTime;
    }
}
bool futureMeal(Enemy& e,Plant& meal){
    if(e.b->id=="future_jetpack"||e.b->id=="future_jetpack_disco"){
        if(meal.k==27)return false; // Tall-nut is the only campaign plant with Height=tall.
        e.perform("fly_up");return true;
    }
    if(e.b->id!="football_mech"&&e.b->id!="future_gargantuar")return false;
    e.smashColumn=meal.c;e.perform("eat");return true;
}
// ZS_JP_JumpingOverEntity, 13.6.3 ARM64 0x175b894. Only the raised
// loop moves forward. Recheck for a gap or a tall blocker each tick.
bool futureJetpack(Enemy& e){
    if(e.action=="fly_up"||e.action=="fly_down"){
        if(e.time+1e-9>=duration(e.key()))e.perform(e.action=="fly_up"?"up_idle":"");
        return true;
    }
    if(e.action!="up_idle")return false;
    auto p=mealTarget(e);
    auto barrier=holoShield(e.x,biteReach(e));
    if(!p||p->k==27||(barrier&&barrier->c>=p->c))e.perform("fly_down");
    else e.x+=walkSpeed(e)*dt*cw/64;
    return true;
}
void footballPush(Enemy& e){
    audio.play("Play_Zomb_Future_Football_Mvmt_Attack");
    int from=e.smashColumn;
    for(;from>=0;--from){
        auto p=at(from,e.row);
        if(!p)break;
        if(p->burst>0||p->toss>0)return;
    }
    // Move the leftmost plant first so a contiguous line only shifts once.
    for(int c=from+1;c<=e.smashColumn;c++){
        auto p=at(c,e.row);
        if(c==0||stone(c-1,e.row)){
            p->hp=0;audio.play("Play_Zomb_Future_Football_Mvmt_Fling");
            if(p->guarded)finish(false);
        }else{p->tossFrom=c;p->toss=.6;p->c=c-1;}
    }
}
bool futureShield(Enemy& e){
    if(e.action.empty()){
        if(e.skill>0||e.eating||e.x>cx(futureShieldActivationColumn))return false;
        e.perform("shield_start");
    }else if(e.action=="shield_start"&&e.time>=duration(e.key())){
        e.shield=futureShieldHP;e.perform("shield_idle");
        audio.play("Play_Zomb_Future_Protector_Shield_Start");
    }else if(e.action=="shield_end"&&e.time>=duration(e.key()))e.perform("");
    return true;
}
bool futureDance(Enemy& e){
    if(e.action.empty()){
        if(e.skill>0||e.eating||e.x>cx(8)+cw*.5)return false;
        e.perform("dance_start");
    }else if(e.action=="dance_start"){
        // The bank delays its intro 6.3 s from the beginning of the countdown.
        if(!e.acted&&e.time+futureDanceCountdown>=6.3){
            e.acted=true;audio.play("Play_Zomb_Future_Disco_Intro");
        }
        if(e.time>=duration(e.key()))e.perform("dance_idle");
    }else if(e.action=="dance_idle"){
        if(e.time>=futureSummonDuration&&!e.acted){++e.impsPending;e.acted=true;}
        if(e.time>=futureDanceDuration){
            audio.play("Play_Zomb_Future_Disco_Music_Stop");e.perform("dance_end");
        }
    }else if(e.action=="dance_end"&&e.time>=duration(e.key())){e.perform("");e.skill=futureDanceCountdown;}
    return true;
}
double sweepX(const Enemy& e){
    double f=clamp((e.time-futureEyeLaserWarmUpTime)/futureEyeLaserSweepTime,0.,1.);
    return cx(e.smashColumn)+(f-.5)*futureEyeLaserSweepLength*.64;
}
bool futureGarg(Enemy& e){
    if(e.action.empty()){
        if(!e.released&&e.hp<=e.b->hp*futureThrowHP&&e.x>leftX+(futureMinPosXThrowImp-200)*cw/64){
            e.perform("fire");return true;
        }
        if(e.skill<=0){
            int n=0;
            for(auto& p:plants)if(p.hp>0&&p.r==e.row){
                double distance=e.x-cx(p.c);
                if(distance>=futureEyeLaserMinDistance*.64&&distance<=futureEyeLaserMaxDistance*.64&&pick(++n)==0)e.smashColumn=p.c;
            }
            if(n){e.perform("laser_start");e.skill=futureEyeLaserDelayBetweenShots;return true;}
        }
        return false;
    }
    if(e.action=="laser_idle"){
        double active=e.time-futureEyeLaserWarmUpTime;
        double span=min(active,dt)-max(0.,active-futureEyeLaserSweepTime);
        if(span>0){
            double damage=futureEyeLaserTotalDamage*span/futureEyeLaserSweepTime;
            if(auto barrier=holoShield(e.x,e.x-sweepX(e)))damageHolo(*barrier,damage);
            else if(auto p=at(e.smashColumn,e.row);p&&p->burst<=0)p->hp-=damage;
        }
        if(active>=futureEyeLaserSweepTime){
            audio.play("Play_Zomb_Future_Gargantuar_Mvmt_Attack_DeathRay_End");e.perform("laser_end");
        }
        return true;
    }
    if(e.time<duration(e.key()))return true;
    if(e.action=="eat"||e.action=="smash_left"){
        if(auto barrier=holoShield(e.x,e.x-cx(e.smashColumn)))damageHolo(*barrier,futureSmashDamage);
        else if(auto p=at(e.smashColumn,e.row);p&&p->burst<=0)p->hp-=futureSmashDamage;
        e.perform(e.action=="eat"?"smash_left":"smash_right");
    }else if(e.action=="fire"){e.perform("cannon_fire");e.released=true;++e.impsPending;}
    else if(e.action=="laser_start")e.perform("laser_idle");
    else e.perform("");
    return true;
}
bool futureAction(Enemy& e){
    auto& id=e.b->id;
    if(e.action=="fall"){e.perform("impact");return true;}
    futureCues(e,e.time-dt,e.time);
    if(e.action.starts_with("stun_")){
        e.emp=max(0.,e.emp-dt);
        if(e.action=="stun_end"){
            if(e.time>=duration(e.key()))e.perform("");
        }else if(!e.emp)e.perform("stun_end");
        else if(e.action=="stun_start"&&e.time>=duration(e.key()))e.perform("stun_idle");
        return true;
    }
    if(id=="future_imp"){
        if(e.action=="fly"){
            double f=min(1.,e.time/e.landing);
            e.x=e.impFrom+(e.impTo-e.impFrom)*f;
            if(f>=1)e.perform("impact");
            return true;
        }
        if(e.action=="impact"||e.action=="transition"){
            if(e.time>=duration(e.key()))e.perform(e.action=="impact"?"transition":"");
            return true;
        }
    }
    if(id=="future_protector")return futureShield(e);
    if(id=="disco_mech")return futureDance(e);
    if(id=="future_gargantuar")return futureGarg(e);
    if(id=="future_jetpack"||id=="future_jetpack_disco")return futureJetpack(e);
    if(id=="football_mech"&&e.action=="eat"){
        if(!e.acted&&e.time>=futurePushTime){e.acted=true;footballPush(e);}
        if(e.time>=duration(e.key()))e.perform("");
        return true;
    }
    return false;
}
void drawForceField(const Enemy& e){
    float w=float(cw*futureShieldSizeX),h=float(rh*futureShieldSizeY);
    float x=float(e.x),y=float(cy(e.row))-28,l=x-w/2,t=y-h/2;
    float a=.6f+.35f*float(e.shield/futureShieldHP);
    auto save=screen;
    box(l,t,w,h,0x18d5ff,9,.08f*a);
    // The source shield has a left edge and two left corners. Reflect the
    // corners and rotate the edge, keeping their glow widths unchanged.
    for(float sign:{1.f,-1.f}){
        auto flip=D2D1::Matrix3x2F::Scale(sign,1,D2D1::Point2F(x,y));
        rt->SetTransform(flip*save);
        pic("forceCORNER",l-10,t-10,21,21,a);
        pic("forceBOTTOM_CORNER",l-10,t+h-11,21,21,a);
        pic("forceSIDE",l-10,t+11,21,h-22,a,false);
        rt->SetTransform(D2D1::Matrix3x2F::Rotation(90*sign,D2D1::Point2F(x,y))*save);
        pic("forceSIDE",x-h/2-10,y-w/2+11,21,w-22,a,false);
    }
    rt->SetTransform(save);
}
void drawFutureFoes(){
    for(auto& e:enemies)if(!e.dead&&e.delay<=0){
        if(e.shield>0&&e.freeze<=0&&e.gas<=0)drawForceField(e);
        if(e.b->id!="future_gargantuar"||!e.action.starts_with("laser_"))continue;
        auto track=lookup(e.key());
        if(!track)continue;
        double frame=e.time*track->fps;
        size_t start=e.action=="laser_idle"?futureEyeIdle:e.action=="laser_end"?futureEyeEnd:0;
        size_t i=size_t(frame)%track->frames.size();
        auto& eye=futureEye[start+i];
        if(!eye[0])continue;
        auto& next=futureEye[start+(i+1)%track->frames.size()];
        double t=next[0]&&(i+1<track->frames.size()||track->loop)?frame-floor(frame):0;
        float size=zombieSize(e);
        float x=float(e.x+e.b->art.dx(lerp(eye[0],next[0],t))*size*(e.reverse?-1:1));
        float y=float(cy(e.row)+zombieBase+e.slide-e.lift+e.b->art.dy(lerp(eye[1],next[1],t))*size);
        // All three laser PAMs use a centered 390 x 390 canvas.
        constexpr LawnArt center{97.5,97.5};
        if(e.action=="laser_idle"&&e.time>=futureEyeLaserWarmUpTime){
            float tx=float(sweepX(e)),ty=float(cy(e.row))+12;
            if(auto barrier=holoShield(e.x,e.x-tx))tx=float(cx(barrier->c));
            float dx=tx-x,dy=ty-y;
            auto save=screen;
            screen=D2D1::Matrix3x2F::Scale(hypotf(dx,dy)/(390*lawnScale),size)*
                D2D1::Matrix3x2F::Rotation(atan2f(dy,dx)*57.29578f)*
                D2D1::Matrix3x2F::Translation((x+tx)*.5f,(y+ty)*.5f)*save;
            lawnPose(center,"mechBEAM/laser_beam",e.time,0,0);
            screen=save;rt->SetTransform(screen);
            lawnPose(center,"mechSCORCH/laser_hit",e.time,tx,ty,size);
        }
        auto glow="mechBASE/"+e.action;
        if(e.action=="laser_idle"||e.time<duration(glow))lawnPose(center,glow,e.time,x,y,size);
    }
}
