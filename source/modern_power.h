// Included inside Game. Dialogue and gesture timers use the board's fixed clock.
const StoryLine* story=nullptr;
int linesLeft=0;
bool retry=false;
double lineAge=0,actorAge[3]={},advanceDelay=0;
int speakersMask=0,leaving=0;
static constexpr const char* actorRig[]={"narrDave/anim_","narrPenny/anim_","narrZomboss/anim_"};
static constexpr const char* arrivals[]={"Play_CrazyDave_Enter","Play_VO_TimeMachine_Arrive","Play_Zomb_WildWest_Zomboss_Enter"};
static constexpr const char* departures[]={"Play_CrazyDave_Leave","Play_VO_TimeMachine_Away","Play_Zomb_WildWest_Zomboss_Exit"};
void stopStory(){
    audio.stopCue(audio.speech);
    story=nullptr;linesLeft=speakersMask=leaving=0;
}
void say(){
    advanceDelay=.05;
    audio.stopCue(audio.speech);
    // More than one actor can stay on the lawn across a speaker change.
    int exit=speakersMask&story->exit,enter=story->enter&~speakersMask;
    speakersMask=(speakersMask&~exit)|story->enter;
    leaving=(leaving|exit)&~speakersMask;
    for(int i=0;i<3;++i)if((enter|exit)&(1<<i)){
        actorAge[i]=0;
        audio.play((enter&(1<<i))?arrivals[i]:departures[i]);
    }
    int i=story->speaker;
    lineAge=min(0.,actorAge[i]-duration(string(actorRig[i])+"enter"));
    if(lineAge==0)audio.play(story->voice);
}
void narrate(Dialogue scene){
    if(!scene.count)return;
    story=conversations+scene.offset;linesLeft=scene.count;
    say();
}
// The five teaching modules run before the ordinary seed bank or gallery.
// Their temporary targets never contribute to WaveManager or challenge totals.
enum class Phase {Arrival,Ready,Volley,Target,Praise,Retry};
Phase phase=Phase::Arrival;
double phaseTime=0;
int savedSun=0;
bool cannonPraise=false;
bool inLesson()const{return lesson>Lesson::Next;}
void setPhase(Phase p){phase=p;phaseTime=0;}
void lessonEnemy(int r){
    const auto& id=stage().lessonEnemy;
    spawn(id,r,lesson==Lesson::Banana?cx(6):leftX+(820+pick(40)-200)*cw/64);
}
void resetExercise(bool keepPlants=false){
    selected=-1;food=0;age=0;sun=savedSun;groan=5;bananaNotice=0;
    enemies.clear();shots.clear();drops.clear();effects.clear();pulses.clear();collecting.clear();bankSuns.clear();
    serial=waveStart=waveEnd=0;resetWaves(0);
    cannonShots=0;killTimes.clear();
    // A successful demonstration leaves the surviving plants and mine cart in place.
    if(keepPlants)return;
    plants.clear();tilesOnBoard=stage().terrain;
    if(lesson==Lesson::Banana){resetBeach(stage());prepareLawn();}
}
void setupExercise(){
    setPhase(Phase::Arrival);
    switch(lesson){
    case Lesson::Cannon:
        plant(1,2,20);narrate(cannonWelcome);break;
    case Lesson::Cart:
        plant(2,2,0);setPhase(Phase::Ready);break;
    case Lesson::Grass:
        plant(1,2,49);break;
    case Lesson::Banana:
        lessonEnemy(3);
        if(lookup("beach/idle"))enemies.back().perform("idle");
        setPhase(Phase::Target);break;
    default:break;
    }
}
bool startExercise(){
    const auto& s=stage();
    if(retry||s.exercise.empty()||done.contains(s.id))return false;
    if(s.exercise=="Cart")lesson=Lesson::Cart;
    else if(s.exercise=="Grass")lesson=Lesson::Grass;
    else if(s.exercise=="Tile")lesson=Lesson::Tile;
    else if(s.exercise=="Banana")lesson=Lesson::Banana;
    else if(s.exercise=="Cannon")lesson=Lesson::Cannon;
    else return false;
    savedSun=sun;
    setupExercise();
    return true;
}
void leaveExercise(bool skip){
    stopStory();
    bool cannon=lesson==Lesson::Cannon;
    resetExercise(!skip&&!cannon);
    lesson=Lesson::Off;
    if(cannon){
        gallery=true;
        cannonPraise=!skip;
        beginBattle();
    }else openChooser();
}
void retryExercise(){
    resetExercise();
    setPhase(Phase::Retry);
    if(lesson==Lesson::Cannon)narrate(cannonRetry);
    else if(lesson==Lesson::Tile)narrate(tileRetry);
    else if(lesson==Lesson::Grass)narrate(grassRetry);
    else setupExercise();
}
bool lessonInput(int c,int r){
    if(phase==Phase::Praise||phase==Phase::Retry||phase==Phase::Arrival)return false;
    if(lesson==Lesson::Cart)return c==2;
    if(lesson==Lesson::Tile)return selected==-3&&c==1&&(r==0||r==2);
    if(lesson==Lesson::Cannon||lesson==Lesson::Grass)return c==1&&r==2;
    if(lesson==Lesson::Banana){
        auto p=at(1,2);
        if(!p)return false;
        if(c==1&&r==2)return true;
        if(p->anim=="ready_idle")for(auto& e:enemies)
            if(!e.dead&&r==e.row&&c==int(floor((e.x-leftX)/cw)))return true;
    }
    return false;
}
void tickExercise(){
    phaseTime+=dt;
    if(phase==Phase::Arrival){
        if(lesson==Lesson::Tile){
            for(int r:{2,0})if(age+1e-8>=(r?1.25:1.75)&&!at(1,r)){
                plant(1,r,0);effects.push_back({"mowerSpawn/animation",cx(1),cy(r)});
            }
            if(age+1e-8>=2){food=1;setPhase(Phase::Ready);}
        }else if(lesson==Lesson::Grass&&age+1e-8>=2){
            sun=100;lessonEnemy(2);setPhase(Phase::Target);
        }
    }else if(phase==Phase::Volley&&phaseTime+1e-8>=6){
        food=1;lessonEnemy(0);lessonEnemy(2);setPhase(Phase::Target);
    }else if(phase==Phase::Target){
        if(any_of(plants.begin(),plants.end(),[](auto& p){return p.hp<=0;})||
            any_of(enemies.begin(),enemies.end(),[](auto& e){return !e.dead&&e.x<=leftX-80*cw/64;})){
            retryExercise();return;
        }
        if(none_of(enemies.begin(),enemies.end(),[](auto& e){return !e.dead;})){
            if(lesson==Lesson::Cannon){leaveExercise(false);return;}
            setPhase(Phase::Praise);selected=-1;
        }
    }else if(phase==Phase::Praise&&phaseTime+1e-8>=(lesson==Lesson::Banana?2.:5.))leaveExercise(false);
}
void nextLine(bool skip=false){
    if(!story||(!skip&&advanceDelay>1e-8))return;
    if(!skip&&--linesLeft){
        ++story;
        say();return;
    }
    if(!skip)for(int i=0;i<3;++i)if(speakersMask&(1<<i))audio.play(departures[i]);
    stopStory();
    if(page==Page::Won)return;
    if(inAssist()){nextAssist();return;}
    if(inLesson()){
        if(phase==Phase::Retry)setupExercise();
        else if(lesson==Lesson::Cannon){lessonEnemy(2);setPhase(Phase::Target);}
    }else if(lesson==Lesson::Next)leaveLesson(false);
    else if(lesson==Lesson::Off){
        if(stage().choose){if(!startExercise())openChooser();}
        else if(!planning&&!stage().boss)startHorde();
    }
}

enum {Snow, Flick, Zap, Flame, PowerShuffle, PowerShovel};
struct Gesture {
    int kind=-1;
    bool held=false,burning=false;
    double left=0,x=0,y=0,fromX=0,fromY=0,wait=0;
    int contact=0;
} power;
struct SnowShot {
    double start,goal,y,flight,gravity,scale;
    int image;
    double t=0;
    double x()const{return start+(goal-start)*t/flight;}
    double height()const{return gravity*t*(flight-t)*.5;}
};
vector<SnowShot> iceShots;
double lastIceHit=-1;
#include "modern_assist.h"
struct FireCell {int c,r;double born,expires;};
vector<FireCell> fires;
void stopTorch(){
    if(!power.burning)return;
    power.burning=false;audio.stopCue(audio.wizard);audio.play("powerFlameStop");
}
void heatLawn(){
    auto& p=power;
    if(!p.burning){
        p.burning=true;
        audio.play("flameTorch"+to_string(sceneryRng()%3));audio.play("powerFlameLoop");
    }
    double radius=fireRule.radius*64;
    auto nearFire=[&](double x,double y,double w=0.,double h=0.){
        double dx=max(0.,abs(x-p.x)-w),dy=max(0.,abs(y-p.y)-h);
        return dx*dx+dy*dy<=radius*radius;
    };
    for(auto& e:enemies)if(e.targetable()){
        auto b=zone(e);
        if(!nearFire(b.midX(),b.midY(),b.w*.5,b.h*.5))continue;
        e.freeze=e.chill=0;
        hurt(e,dt*(e.cube>0?fireRule.warm:fireRule.dps),DeathFx::Ash);
    }
    for(auto& a:plants)if((a.ice>0||a.frost)&&nearFire(boardX(cx(a.c)),boardY(cy(a.r)))){
        if(a.ice<=fireRule.warm*dt)thaw(a.c,a.r);
        else a.ice-=fireRule.warm*dt;
    }
    for(auto& g:graves)if(g.hp>0&&nearFire(boardX(cx(g.c)),boardY(cy(g.r))))g.hp-=fireRule.warm*dt;
    if(stage().boss)for(int i=0;i<5;++i)
        if(boss.inLane(i)&&nearFire(boardX(boss.x),boardY(cy(i)),boss.halfWidth()*64/cw,38)){
            hitBoss((boss.crust>0?fireRule.warm:fireRule.dps)*dt*boss.powerDamageScale());break;
        }
    int c=int((p.x-200)/64),r=int((p.y-160)/76);
    int count=0;FireCell* oldest=nullptr;
    for(auto& fire:fires)if(fire.expires>age){
        if(fire.c==c&&fire.r==r){fire.expires=age+fireRule.duration;return;}
        if(!oldest||fire.expires<oldest->expires)oldest=&fire;
        ++count;
    }
    if(count>=fireRule.limit&&oldest)oldest->expires=age;
    if(fires.empty()||age-fires.back().born>=.1)audio.play("Play_Zomb_DarkAges_Zomboss_Fireball_Impact_01",.34f);
    fires.push_back({c,r,age,age+fireRule.duration});
}
void tickFires(){
    for(auto& f:fires)if(f.expires>age)for(auto& e:enemies)
        if(e.row==f.r&&e.targetable()&&abs(e.x-cx(f.c))<cw*.5)
            hurt(e,fireRule.floorDps*dt,DeathFx::Ash);
    erase_if(fires,[&](auto& f){return age>=f.expires+duration("fireCell/animation3");});
}
void releasePower(){
    stopTorch();
    power.held=false;power.contact=0;
    audio.stopCue(audio.wizard);
}
void endPower(){
    releasePower();power={};
}
void pickPower(int k){
    if(!showPowers()||age<0||story||inAssist()||power.left>0)return;
    if(match&&(slideTime>0||matchDirty))return;
    bool cancel=power.kind==k;
    endPower();
    if(cancel)return;
    if(!stage().unlimitedPowers&&host.wallet.balance<powerRules[k].cost){denied=2;return;}
    denied=0;
    if(selected==-3)audio.play("foodDisarm");
    selected=-1;power.kind=k;
    if(match)held=-1;
    audio.play(k>=PowerShuffle?"Play_UI_MiniGame_Beghouled_Click":"Play_UI_PowerUp_Menu_Select");
    if(k==PowerShuffle)reshuffle();
}
bool activatePower(){
    if(power.left>0)return true;
    if(!stage().unlimitedPowers&&!payAssist(-powerRules[power.kind].cost)){endPower();return false;}
    if(inZone)++zonePowers;
    power.left=powerRules[power.kind].duration;
    if(power.kind==Snow)audio.play("Play_UI_PowerUp_SnowBall_Start");
    return true;
}
// Gesture distances are in 64 x 76 board units, independent of field zoom.
static double boardX(double x){return (x-leftX)*64/cw+200;}
static double boardY(double y){return (y-topY)*76/rh+160;}
static double viewX(double x){return leftX+(x-200)*cw/64;}
static double viewY(double y){return topY+(y-160)*rh/76;}
static double targetY(const Enemy& e){return zone(e).midY();}
static double powerHP(const Enemy& e){return e.b->hp+(e.armor>0?e.b->armor:0);}
Enemy* powerTarget(double x,double y,double radius,int lane=-1,double extraX=0,double extraY=0){
    Enemy* nearest=nullptr;double best=1e12;
    for(auto& e:enemies){
        if(lane>=0&&e.row!=lane)continue;
        if(!e.targetable()&&!(e.flick.time>0&&!e.flick.off&&!e.dead))continue;
        auto b=zone(e);
        double dx=abs(b.midX()-x),dy=abs(b.midY()-y);
        double h=max(0.,dx-.5*b.w),v=max(0.,dy-.5*b.h);
        if(lane>=0?(h>radius+extraX||v>radius+extraY):h*h+v*v>radius*radius)continue;
        double d=dx*dx+dy*dy;
        if(d<best){nearest=&e;best=d;}
    }
    return nearest;
}
void powerDown(double x,double y){
    power.held=true;
    power.x=power.fromX=boardX(x);power.y=power.fromY=boardY(y);
}
void powerMove(double x,double y,bool up=false){
    if(!power.held)return;
    power.x=boardX(x);power.y=boardY(y);
    if(power.kind==Flick){
        double dx=power.x-power.fromX,dy=power.y-power.fromY,len=hypot(dx,dy);
        if(len>(up?25:100)&&swipe(dx/len,dy/len))up=true;
    }
    if(up)releasePower();
}
bool swipe(double nx,double ny){
    bool hit=false,off=false;
    for(auto& e:enemies){
        auto& f=e.flick;
        if(f.off||e.dead||(!f.time&&!e.targetable()))continue;
        auto b=zone(e);
        double x=b.midX(),y=b.midY();
        if(b.x+b.w<min(power.x,power.fromX)||b.x>max(power.x,power.fromX)||
           b.y+b.h<min(power.y,power.fromY)||b.y>max(power.y,power.fromY)||
           abs((x-power.fromX)*ny-(y-power.fromY)*nx)>(f.time?80:40))continue;
        if(!hit&&!activatePower())return false;
        bool flying=f.time>0;
        hit=true;f.off=flying&&nx>0;off|=f.off;
        f.time=1.25;f.z=e.lift;
        f.x=e.x;f.offset=e.slide;
        e.perform("");e.bite=0;
        if(!f.off){
            f.x=clamp(e.x+(abs(nx)>.5?copysign(cw,nx):0.),leftX,leftX+9*cw+stage().flickEdge*cw/64);
            int row=clamp(e.row+(ny>.5)-(ny<-.5),0,4);
            f.offset+=(e.row-row)*rh;e.row=row;e.slide=f.offset;
        }
    }
    if(hit){
        audio.play(off?"Play_UI_PowerUp_Flick_Secondary":"Play_UI_PowerUp_Flick");
        effects.push_back({"flickPower/animation",viewX(power.fromX),viewY(power.fromY),0,nx,ny});
    }
    return hit;
}
void moveFlick(Enemy& e){
    auto& f=e.flick;
    e.time+=dt;
    if(f.off){
        e.x+=dt*400*cw/64;e.lift=max(f.z,150*rh/76);
        if(e.x>leftX+11*cw+stage().flickEdge*cw/64){
            e.x=min(e.x,1195.);hurt(e,50000);e.silhouette=true;
        }
        return;
    }
    f.time=max(0.,f.time-dt);
    double q=f.time/1.25;
    e.x+=(f.x-e.x)*dt/(dt+f.time);
    e.slide=f.offset*q;
    e.lift=f.z*q+150*rh/76*.5*f.time*(1.25-f.time)/(.625-.125*1.25*1.25);
}
void tickPower(){
    auto& p=power;
    bool inside=p.x>=200&&p.x<200+64*9&&p.y>=160&&p.y<540;
    if(p.held&&p.kind==Flame){
        if(inside){if(!activatePower())return;heatLawn();}
        else stopTorch();
    }else if(p.held&&p.kind!=Flick){
        Enemy* victim=inside?powerTarget(p.x,p.y,p.kind==Zap?112:128):nullptr;
        if(victim&&!activatePower())return;
        if(p.kind==Zap){
            if(victim){
                if(!audio.wizard)audio.play("Play_UI_PowerUp_WizardFinger");
                double dps=max(zapDamageDPS,min(zapMaxDamageDPS,powerHP(*victim)*zapMinZombieDamagePctAsDPS));
                hurt(*victim,dps*min(p.left,dt),DeathFx::Shock);
            }else audio.stopCue(audio.wizard);
            p.contact=victim?victim->number:0;
        }else if(p.left>0&&p.wait<=1e-8){
            double t=roll(.6,.7);
            iceShots.push_back({roll(-180,-20),p.x,191.+76*clamp(floor((p.y-160)/76),0.,4.),t,
                                roll(550,700)/(.5*t-.125*t*t),roll(1.35,1.45),pick(3)});
            p.wait=snowGap;audio.play("Play_UI_PowerUp_SnowBall_Fire",.36f);
        }
    }
    if(!fires.empty())tickFires();
    if(p.wait>0)p.wait-=dt;
    if(p.left>0&&(p.left-=dt)<1e-8){
        if(p.kind<PowerShuffle)audio.play("Play_UI_PowerUp_Menu_TimeUp");
        endPower();
    }
    erase_if(iceShots,[&](SnowShot& shot){
        // Sweep the 30x30 box between poses. Altitude never changes the shot's lane.
        double x0=shot.x(),y0=shot.y-shot.height();
        int lane=int((shot.y-160)/76);
        shot.t=min(shot.flight,shot.t+dt);
        double x=shot.x(),y=shot.y-shot.height();
        auto hit=powerTarget((x0+x)/2,(y0+y)/2,15,lane,abs(x-x0)/2,abs(y-y0)/2);
        if(!hit&&shot.t<shot.flight)return false;
        if(hit){
            hit->chill=snowChill;
            hurt(*hit,max(snowBaseDamage,min(snowMaxDamage,snowMinZombieDamagePct*powerHP(*hit))));
        }
        for(auto& e:enemies)if(&e!=hit&&e.row==lane&&e.targetable()&&
            hypot(zone(e).midX()-x,targetY(e)-y)<=snowSplashRadius)hurt(e,snowSplashDamage);
        effects.push_back({string("icePower/animation")+(shot.image?to_string(shot.image+1):""),viewX(x),viewY(y)});
        if(age-lastIceHit>=snowImpactSoundThrottleTimer){
            lastIceHit=age;audio.play("Play_UI_PowerUp_SnowBall_Impact");
        }
        return true;
    });
}
