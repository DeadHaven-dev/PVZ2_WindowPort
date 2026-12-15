#pragma once
struct BodyRect {
    int x,y,w,h;
    double midX()const{return x+w*.5;}
    double midY()const{return y+h*.5;}
    bool overlaps(BodyRect b)const{return x<b.x+b.w&&x+w>b.x&&y<b.y+b.h&&y+h>b.y;}
};
// Actor art has two PAM coordinates per lawn unit. Use one uniform
// magnification, even though the desktop grid rounds its row pitch.
constexpr double leftX=427,topY=201,cw=82,rh=96,dt=1./60.;
constexpr float lawnScale=float(cw/128),plantBase=float(14*rh/76),zombieBase=float(24*rh/76);
struct LawnArt {
    double x,y,shadowX,shadowY,width,height;
    double dx(double u)const{return (u-2*x)*lawnScale;}
    double dy(double v)const{return (v-2*y)*lawnScale;}
};
struct Seed {string id;double cost,hp,recharge,initial,lo,hi,arm,damage,speed,rapid,suns,dx,dy;BodyRect adjust{},trigger{};LawnArt art{};};
struct Footprint {int w,h,cw,ch,x,y;};
struct Breed {string id;double hp,armor,speed,dps,points,gear;BodyRect hit,attack;string eatSound;bool canCarryFood=true;Footprint street;LawnArt art{};double speedVariance;bool magnetic;double hypnoX=0,hypnoY=63;
    bool impVoice=false;
    const char *idleCue="",*damageCue="",*ashCue="",*shockCue="";
};
struct StreetPlan {double out,back;bool skip;int blocked[10];vector<string> lineup;};
struct EarlyGiant {
    const char* imp;double dx,z,apex,flight;int target;
    double threshold,minX,smashDamage,smashTime,throwTime;
};
struct Cell {int c,r;};
struct CannonBonus {int kills,multiplier;const char* cue;};
struct UniverseIcon {const char* image;int difficulty,x,y;bool night;};
struct MapMotion {double delayMin,delayMax;bool afterBoss;vector<const char*> clips;};
struct Island {
    int world;const char* key;double x,y,degrees;bool flip;double sx,sy;int depth;double rate;int motion;
};
struct MapPoint {
    float c,r;
    constexpr MapPoint(double x,double y):c(float(x)),r(float(y)){}
};
struct MapDay {int wi,day;const char *id,*badge;MapPoint pos;int stage;};
struct MapDecor {int world;const char* key;double x,y;const char* parent;};
struct Start {int c,r,k;bool guarded=false;};
struct Portal {int c,r;string id;vector<string> roster;};
struct Terrain {int c,r;string id;int lo,hi;double offset=0,delay=.25;};
struct Spawn {string id;int row,lo,hi;double delay;bool storm=false;double fall=0;bool ambush=false,ground=false,stagger=false;int group=0;bool food=false;};
struct ShotRange {double lo,hi;};
struct ShotImpact {ShotRange dx,dy;const char* cue;double throttle;};
struct ShotArt {
    const char *flight,*hit,*cue;
    LawnArt pivot;
    ShotRange scale,rotation,spin,dx,dy;
    double throttle;
    bool feet;
};
struct ShotBounds {double left,right,top,bottom;};
struct Lob {double seconds,height,damage,splash,radius=0,timeSpread=0,heightSpread=0;};
struct Coconut {double maxSpeed,splash,foodSpeed,foodSplash,explodeX,minScale,pushCount;};
struct NightWave {vector<Cell> positions;vector<int> kinds;vector<string> zombies;double wait;bool suppressIfEmpty=true;};
struct GraveStart {int c,r,kind;};
struct Potions {int initial,limit;double lo,hi;};
struct DragonRule {double variance,fireTime,fillTime,interrupt,lobTime;int first;double magnet;int minBalls,maxBalls,minImps,maxImps;};
struct DinoArrival {const char* species;int row,duration;};
struct Wave {bool flag;int food;double budget;vector<Spawn> spawn;vector<Cell> stones;vector<Portal> portals;int packet=-1;vector<int> winds;vector<NightWave> night;const char* genre="";vector<DinoArrival> dinosaurs;int tide=-1;};
struct PacketRule {double weight;int minCount,maxCount;double minFactor,maxFactor;int fromWave,untilWave,maxDelivered;double countCooldown;bool boosted=false;};
struct BeltDelay {int maxPackets;double delay;};
struct BossGrid {int col,row,reserved,deathCol,deathRow,minCol,maxCol,rows,stones;};
struct BossJump {double height,time,rate;};
struct BossCue {const char* clip;double time;const char* event;};
struct ImpVolley {
    const char* type;double delay,interrupt;int count;double time,variance,height;int first,last;
    int repeatMin,repeatMax;
};
struct SummonChoice {int weight=0,low=0,high=0;vector<string> pool;};
struct BossPhase {
    double hp,rate,idleMin,idleMax,stun,stunScale,chill;
    int damage,weights[5];double vertical;int minSteps,maxSteps,low,high;
    vector<string> pool;double charge,cooldown,windup,rush,interrupt,backup,overshoot,startRate,endRate;
    const char* rushSound;
    int first,last,range,plantWeight,emptyWeight;double hitTime,speed;const char* whistle;
    ImpVolley imps;int minWaves,maxWaves,railWeight,rocketCount,halfDamage,tileWeight;SummonChoice alt{};
};
struct GondolaAction {
    string clip;int weight;double speed;int column,top,rows,low=0,high=0;
    vector<string> types;double dropSpeed=0;int lanes=0,foodInterval=0;double delay=0;
};
struct BossScript {
    BossGrid grid;vector<BossPhase> phases;BossJump jumps[2];vector<BossCue> cues;double fireAt;LawnArt art{};
    double muzzleX=0,muzzleY=0;
};
struct JamRule {const char* id;double speed;};
struct ConcertAction {
    int weight,repeatMin,repeatMax;double drop,clear;
    int first,last,plantWeight,nearWeight,emptyWeight,low,high;double begin,end;
    int food,variance,offset;vector<string> pool;
};
struct ConcertSet {const char *jam,*clip;int half;vector<ConcertAction> moves;};
struct RexAction {
    struct Summon {
        int low,high;double begin,end;int food,variance,offset;vector<string> pool;
    };
    int weight,repeatMax;const char* species;Summon spawn;
    int first,last,range,plantWeight,emptyWeight,minRockets,maxRockets;
    double hitTime,speed,fireTime,fillTime,interrupt;const char* whistle;
};
struct SharkRule {
    RexAction::Summon spawn;int lo[4],hi[4];double dive,fan,interrupt,base,square,linear;int count;
};
struct SunBombRules {double plantRadius,plantDamage,zombieRadius,zombieDamage;};
struct PowerRule {double duration;int color[4],cost;};
struct FlameRule {double radius,dps,warm,duration;int limit;double floorDps;};
struct StoryLine {const wchar_t* words;const char* voice;int speaker,enter,exit;};
struct Dialogue {int offset,count;};
struct Stage {
    int wi,day;string id,world;int lanes;double sun;string reward;
    double first,low,high,mult,drop,base,range,inc,cap;bool belt,choose,boss;
    vector<int> deck;vector<PacketRule> packets;vector<BeltDelay> delays;
    vector<Start> init;vector<GraveStart> graves;
    vector<int> planks;vector<string> pool;vector<Terrain> terrain;int tide;
    int standFood,graveCount,graveLo,graveHi;
    int killCount,killSeconds,sunGoal,sunLimit,lossLimit;double flowers;bool saveMowers,corral;string musicType;vector<Portal> frozen;bool preset;vector<Wave> waves;
    int plantLimit;SunBombRules bomb;Potions potions;int foul;vector<int> loans;bool buried,unlimitedMowers,hasMowers,foodIntro,unlimitedPowers;
    Dialogue firstIntro,replayIntro,firstOutro,replayOutro;
    bool firstMap,replayMap;string forceNext,exercise,lessonEnemy;
    StreetPlan street;
    int markers;bool loot;int powerSet;Dialogue assistIntro;bool unlocksPowers;int flickEdge;double beltSpeed;int corralPrompt;bool corralTutorial;
};
struct Rematch {int arena;const BossScript* script;Stage level;};
struct RiftRule {double low,high,offset;vector<string> pool;};
struct MatchRound {int threshold;double delay;vector<string> pool;};
struct MatchRules {
    int goal;vector<int> initial;vector<pair<int,int>> upgrades;vector<MatchRound> rounds;map<int,int> prices;
};
struct CoinRule {int value;double scale,life,fade,radius;};
struct SunRule {int value;double scale,radius;};
struct LootRule {int kind,lo,hi,period;};
struct VictoryTiming {double drop,smallScale,full,bump,span;};
struct CoinShower {int count;double start,gap,height,dx,rise,time,flight,delay;};
struct PacketArt {const char* frame;float x,y;int frameY;bool premium;};
#include "campaign.h"

WorldStats worldStats(int world,const Clears& wins){
    WorldStats result;
    for(const auto& s:itinerary)if(s.wi==world){
        ++result.total;
        result.won+=int(wins.count(s.id));
    }
    return result;
}

double cx(int c){return leftX+(c+.5)*cw;}
double cy(int r){return topY+(r+.5)*rh;}
struct Plant {
    int c,r,k;double hp,age=0,cool=0,time=0,burst=0,interval=0,ice=0;
    string anim;bool released=false;int growth=0;
    bool guarded=false;
    int paid=0;double heat=.5,frost=0,frozenAt=-2;
    double barrier=0,barrierAge=0,priorHp=0;
    double toss=0;int tossFrom=0;
    int wizard=0;double sheepTime=0;
    bool uprooted=false,revived=false;
    bool lovestruck=false;double drown=0,pull=0,shadow=0,parrotHeight=0;
    vector<int> aimed;
    int rearShots=0;
    int idleTake=0,idleCount=0;
    string idleBase;
    double idleBegan=0,idleUntil=0,foodAt=-1;
    void idleVariant(string& id,int take)const{
        if(!take)return;
        char digit=char('1'+take);
        if(k==40||k==67)id.back()=digit;
        else if(k==66&&growth)id+=digit;
        else id.insert(seeds[k].id.size()+5,1,digit);
    }
    void idleLabel(string& id)const{
        if(id==idleBase)idleVariant(id,idleTake);
    }
    int form()const{return 1+(c>stingForms[0].last)+(c>stingForms[1].last);}
    int wear()const{return clamp(3-int(hp*4/seeds[k].hp),0,3);}
    string key() const{
        string id=seeds[k].id+"/";
        if((k==23||k==24)&&growth&&anim.empty())return id+"idle"+to_string(growth+1);
        if(!anim.empty())return id+anim;
        if(k==40){
            if(form()!=3)return id+"idle"+to_string(form())+"_1";
            int d=clamp(3-int(hp*4/stingForms[2].hp),0,3);
            return id+(d?"idle3_dmg"+to_string(d)+"_1":"idle3_1");
        }
        if(k==52&&anim.empty()&&wear())return id+(wear()==1?"damage":"damage2");
        if((k==2||k==42||k==68)&&wear())return id+(wear()==1?"damage":"damage"+to_string(wear()));
        if(k==46)return id+"idle_stage"+to_string(min(4,1+int(age*3/puffTime)));
        if(k==90)return id+"idle_above";
        if(k==30)return id+"idle_leaves"+to_string(3-growth);
        if(k==20&&cool>0)return id+"recover";
        if(k==27&&hp<seeds[k].hp*2/3)return id+(hp<seeds[k].hp/3?"damage2":"damage");
        if(k==3&&age<seeds[k].arm)return id+"plant_idle";
        if(k==13)return id+"idle_stage"+to_string(1+growth);
        if(k==59&&wear())return id+"idle_damage"+to_string(wear());
        if(k==63&&hp<seeds[k].hp*2/3)return id+(hp<seeds[k].hp/3?"idle_damage2":"idle_damage");
        if(k==66&&growth)return id+"idle_plantfood";
        if(k==67)return id+(cool>8?"idle1_1":cool>4?"idle2_1":cool>0&&!growth?"idle3_1":"idle4_1");
        return id+"idle";
    }
};
struct Enemy {
    int number,row;const Breed* b;double x,hp,armor,delay,rate;
    double time=0,freeze=0,bite=0,skill=7,flash=0;
    bool food=false,eating=false,dead=false,buttered=false;
    bool silhouette=false,introduced=false;
    int coin=0;
    int speedPotions=0,powerPotions=0;
    string action;bool acted=false;
    double stormGoal=0,landing=0;
    double flightD=0,flightY=0;
    int shotsFired=0,impsPending=0;
    double impFrom=0,impTo=0,impHeight=0,impY=75;
    double bounce=0,bounceSpan=beanKnockbackTime,bounceHeight=beanKnockbackHeight;
    bool reverse=false,doused=false,plate=false;
    bool released=false;
    double chickTimer=0;
    double sunCredit=0,stalled=0;int beanSunLeft=0;
    int danceRow=0,smashColumn=0;
    double gas=0,chill=0,cube=0,bounceDistance=beanKnockbackOffset,slide=0;int lastSlider=-1,dodoRollX=744;
    double stunAge=0,beanAge=0;
    bool chiliGas=false;
    double lift=0,fallSpeed=0,shield=0,emp=0,wind=0;
    bool carried=false,stampede=false,submerged=false,fromGround=false;double emerge=0;
    double tossLeft=0;
    int tossLane=0,ramColumn=-1;
    struct Flick {double time=0,x=0,offset=0,z=0;bool off=false;} flick;
    bool arriving(bool throughStorm=false)const{return flick.time>0||emerge>0||carried||tossLeft>0||lift>0||action=="fall"||bounce>0||(!throughStorm&&stormGoal>0)||action.starts_with("swing ")||action=="enter"||(action=="fly"&&b->id!="modern_balloon")||action=="hang_drop"||action=="tent";}
    bool hypnotized=false;
    bool jamming=false;
    double kicked=0,trail=0;
    double warp=0,garlic=0,poison=0,shrink=0;bool contagious=false;
    int origin=0,blocks=0,stolenSun=0,captain=0,claimedSun=0;
    int camelPanel=0,camelAhead=0;
    const EarlyGiant* earlyGiant()const{
        if(b->id=="egypt_gargantuar")return &egyptGiant;
        if(b->id=="pirate_gargantuar")return &pirateGiant;
        if(b->id=="cowboy_gargantuar")return &cowboyGiant;
        return nullptr;
    }
    bool targetable(bool throughStorm=false)const{return !dead&&!hypnotized&&delay<=0&&!arriving(throughStorm)&&!warp;}
    bool airborne()const{
        if(action=="fly"&&(b->id=="eighties_imp"||b->id=="modern_superfanimp"||b->id=="tutorial_imp"))return true;
        return (b->id=="modern_balloon"&&!released)||kicked>0||(b->id=="lostcity_bug"&&!released)||
            action.starts_with("hang_")||action.starts_with("fly_")||b->id=="seagull"||
            b->id=="future_jetpack"||b->id=="future_jetpack_disco"||b->id=="pirate_captain_parrot";
    }
    void perform(string next){
        action=std::move(next);time=0;acted=false;eating=false;
    }
    string key() const{
        string id=b->id;
        if(id=="chicken")return dead?"chicken/feather_burst":plate?"chicken/chicken_bucket":eating?"chicken/idle2":"chicken/idle";
        if(id=="iceage_weasel")return id+(dead?"/weasel_die":eating?"/eat_loop":"/walk");
        if(id=="lostcity_bug"){
            if(dead)return id+(doused?"/die_bug_zombie":"/die_bug");
            if(action.empty()&&!released)return id+"/fly";
        }
        if(id=="barrelroller"&&armor<=0)return id+(dead?"/die2":eating?"/eat2":"/walk2");
        if(dead&&id=="lostcity_lostpilot"&&airborne())return id+"/hang_die";
        if(dead&&id=="lostcity_excavator"&&armor>0)return id+"/die_shovel";
        if(dead&&id=="beach_surfer"&&!released)return id+(action.starts_with("surf_")?"/surf_die":"/die_board");
        if(dead&&id=="modern_balloon"&&!released)return id+"/die_balloon_zombie";
        if(dead)return id+"/die";
        if(id=="future_imp"&&action=="fly")return id+"/drop";
        if(action=="iceblock")return id+"/idle";
        if(!action.empty())return id+"/"+action;
        if(id=="modern_newspaper"&&!released)return id+(eating?"/eat_newspaper":"/walk_newspaper");
        if(id=="modern_balloon"&&!released)return id+(eating?"/eat_fly":"/walk_fly");
        if(id=="modern_allstar"&&!released&&!eating)return id+"/run";
        if(jamming&&!eating){
            if(id=="eighties_punk"||id=="eighties_mc")return id+"/walk_jam";
            if(id=="eighties_breakdancer")return id+"/jam_walk";
        }
        if(id=="iceage_weaselhoarder"&&!released)return id+(eating?"/tree_eat":"/tree_walk");
        if(id=="chicken_farmer"&&!released&&!eating)return "chicken_farmer/walk with chickens";
        if(id=="lostcity_excavator"&&!armor&&!eating)return id+"/walk_no_shovel";
        if(id=="piano")return "piano/play";
        if(id=="pirate_captain_parrot")return id+"/fly";
        if(id=="pharaoh"&&armor<=0)return id+(eating?"/eat_norm":"/walk_norm");
        return id+(eating?"/eat":"/walk");
    }
    int gear()const{
        if(b->id=="explorer")return doused?0:1;
        if(b->id=="pirate_captain")return released?0:1;
        if(b->id=="camel_segment")return 1+camelPanel*3+(hp<b->hp*2/3)+(hp<b->hp/3);
        if(b->id=="pharaoh"&&armor>0)return 1+(armor<b->armor*2/3)+(armor<b->armor/3);
        if(b->id=="egypt_gargantuar"||b->id=="pirate_gargantuar")return released?0:1;
        if(b->id=="modern_newspaper")return armor<=0?0:1+(armor<paperWear1)+(armor<paperWear2);
        if(b->id=="tutorial_gargantuar")return released?0:1;
        if(b->id=="beach_fisherman")return 1;
        if(b->id=="beach_surfer")return released?0:1+clamp(int((1-armor/boardHP)*5),0,4);
        if(b->id=="beach_gargantuar"||b->id=="future_gargantuar"||b->id=="dark_gargantuar"||b->id=="eighties_gargantuar"||b->id=="dino_gargantuar")return released?0:1;
        if(b->id=="dino"&&b->gear==3&&armor>0)return 7+(armor<b->armor*.67)+(armor<b->armor*.33);
        if(b->id=="future_protector"||b->id=="football_mech"||b->id=="mech_cone"||b->id=="disco_mech")
            return clamp(1+int((1-hp/b->hp)*6),1,6);
        if(b->id=="iceage_gargantuar")return -(7&~((1<<shotsFired)-1));
        if(b->id=="iceage_dodo")return -(hp>b->hp*2/3?1:hp>b->hp/3?2:4);
        if(b->id=="cowboy_gargantuar"||b->id=="lostcity_gargantuar")return released?0:1;
        if(b->id=="lostcity_bug")return -((hp<=b->hp*lostDamageFraction?8:0)|(armor<=0?0:b->gear==1?1:4));
        if(b->id=="west_bull"||b->id=="west_bull_veteran")return -((released?0:8)|(hp>b->hp*2/3?1:hp>b->hp/3?2:4));
        if(b->id=="poncho")return armor<=0?0:!plate||armor>plateHP?4:1+(armor<plateHP*.666)+(armor<plateHP*.333);
        if(b->id=="prospector")return reverse?0:doused?4:1+(skill<minerLaunchCountdown*.67)+(skill<minerLaunchCountdown*.33);
        if(armor<=0||!b->gear)return 0;
        return 1+3*min(2,int(b->gear)-1)+(armor<b->armor*.67)+(armor<b->armor*.33);
    }
};
struct Shot {
    int k,r;double x,y,origin,startY,goal,speed,damage,wait;
    bool butter=false;set<int> hits;
    const Lob* lob=nullptr;double flight=0;
    double vy=0;bool boost=false,reflected=false;
    int jester=0;
    bool punk=false;
    double animAge=0;
    int lobTarget=-1;
    double ground=0,groundSpeed=0,gravity=0;
    float size=0,angle=0,spin=0;
    const ShotArt& art()const{
        switch(k){
            case 4:return boost?artMegaCabbageDefault:artCabbageDefault;
            case 5:return artBloomerangDefault;
            case 6:return butter?artButterDefault:artKernelDefault;
            case 7:case 22:return damage==giantDamage?artGiantPeaDefault:artPeaDefault;
            case 14:return boost?artPrimalPeashooterPlantfoodPea:artPrimalPeashooterPea;
            case 17:return lob==&megaMelon?artMegaMelonDefault:artMelonDefault;
            case 19:return artThreepeaterPeaDefault;
            case 20:return boost?artPlantfoodCannonballDefault:artCannonballDefault;
            case 24:return boost?artPeapodPlantfoodPea:artPeaDefault;
            case 26:return lob==&megaWinter?artWinterMegaMelonDefault:artWinterMelonDefault;
            default:return artPeaDefault;
        }
    }
};
struct Pickup {
    double x,y,end,age;int value;bool bomb=false;
    double vx=0,vy=0,vz=0;
    double life=0,pullTime=0;
    int claimant=0;
    void release(){
        claimant=0;pullTime=age=0;
        end=max(y,end);
    }
    const SunRule& sunRule()const{
        for(auto& rule:sunRules)if(rule.value==value)return rule;
        return sunRules[2];
    }
    // Plant Food uses the normal sun's scale and collection radius.
    double radius()const{return bomb?52:sunRule().radius*cw/64;}
    static constexpr double left=leftX, right=leftX+9*cw;
    void fall(){
        if(!value&&!bomb&&vx){
            x+=vx*dt;
            if(x<left){x=2*left-x;vx=-vx;}
            if(x>right){x=2*right-x;vx=-vx;}
            y-=vz*dt;vz-=780*dt;
            if(y>=end&&vz<0){
                y=end;
                if(vz<-155){vz*=-.56;vx*=.76;}
                else vx=vz=0;
            }
            return;
        }
        if(y>=end&&!vz)return;
        if(vz){
            // Collectable advances the position before applying gravity.
            x+=vx*dt*cw/64;end+=vy*dt*rh/76;y+=(vy-vz)*dt*rh/76;
            vz-=600*dt;
            if(y>=end&&vz<0){y=end;vz=0;}
        }else y=min(end,y+dt*(value?67*rh/76:98));
    }
};
struct Effect {
    string id;double x,y,age=0,dx=0,dy=0,lifetime=0;
    const LawnArt* actor=nullptr;
    static Effect plantAction(int k,const char* clip,double x,int r){
        // Instant plants use the same PAM origin and scale as their placement ghost.
        return {seeds[k].id+"/"+clip,x,cy(r)+plantBase,0,0,0,0,&seeds[k].art};
    }
    bool behind()const{
        return id=="cherryRear/explosion"||id=="kaleBack/attack"||id.starts_with("puddle/")||id=="stormBack/outro"||id=="snowBack/outro";
    }
};
struct Grave {
    int c,r;double hp=graveHP,timer=0,age=0;int kind=0;double slide=0,rest=0;int wear=1;bool eaten=false;
    int damageStage()const{return clamp(int((graveHP-hp)*graveStates/graveHP),0,graveStates-1);}
};
enum class Page {Title,News,Worlds,Days,Zone,Chooser,Play,Paused,Won,Lost};
struct Game:Paint {
    Sound audio;
    mt19937 rng{random_device{}()};
    minstd_rand attackRng{random_device{}()};
    double shotDelay(int k,bool initial){
        return uniform_real_distribution<double>(initial?firstAction[k]:seeds[k].lo,seeds[k].hi)(attackRng);
    }
    double roll(double a,double b){return uniform_real_distribution<double>(a,b)(rng);}
    int pick(int n){return uniform_int_distribution<int>(0,n-1)(rng);}
    int soundPick(int count){return uniform_int_distribution<int>(0,count-1)(audio.soundRng);}
    void fx(const string& key,int count){audio.play(key+to_string(soundPick(count)));}
    Page page=Page::Title;
    int world=0,level=0,news=0;
    Clears done;
    Host host;
    void mapAudio(bool enabled){if(host.playMap)host.playMap(enabled && !audio.mute);}
    bool skippedTutorial=false;
    fs::path save;
    const Rematch* rematch=nullptr;
    const Stage& stage()const{return inZone?zoneStage:rematch?rematch->level:stages[level];}
    // Practice has its own sequence. Adventure includes preview stops so a
    // missing day cannot silently unlock the next world on an older save.
    int nextStop(int wi)const{
        int end=wi?int(std::size(itinerary)):daysPerWorld[0];
        for(int i=wi?daysPerWorld[0]:0;i<end;++i)
            if(!done.contains(itinerary[i].id))return i;
        return -1;
    }
    bool unlocked(int stop,int next)const{
        auto& day=itinerary[stop];
        return day.stage>=0&&(stop==next||done.contains(day.id));
    }
    bool unlocked(int stop)const{
        return stop>=0&&stop<int(std::size(itinerary))&&unlocked(stop,nextStop(itinerary[stop].wi));
    }
    int next()const{
        for(int n=0;n<int(std::size(stages));++n)if(!done.count(stages[n].id))return n;
        return 0;
    }
    void profile(int slot=0){
        if(audio.testing)return;
        wchar_t dir[MAX_PATH]{};
        if(SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,dir))){
            save=oldProgressFile(dir,slot);
            skippedTutorial=importClears(save,done,&pinatas,&host.wallet,&zones);
            if(int coins=payStampSets(pinatas)){
                host.wallet.balance=min(100000000,host.wallet.balance+coins);
                saveProgress();
            }
        }
    }
    bool firstClear=false;
    int sunProduced=0,sunSpent=0,plantsLost=0;
    vector<double> killTimes;
    int killProgress()const{
        // Freeze the counter once a full set falls within the rolling window.
        if(int(killTimes.size())==stage().killCount)return stage().killCount;
        return int(killTimes.end()-lower_bound(killTimes.begin(),killTimes.end(),age-stage().killSeconds-1e-7));
    }
#include "modern_cannon.h"
    bool objectivesMet()const{return (!gallery||cannonScore>=cannonGoal)&&killProgress()>=stage().killCount&&sunProduced>=stage().sunGoal;}
    string jam,scheduledJam;
    double jamSpeed=1,ballad=0,jamAt=0;
    int lights=0,previousLights=0;
    void setJam(const string& genre){
        if(jam==genre)return;
        jam=genre;jamSpeed=1;previousLights=lights;lights=0;jamAt=age;
        for(auto& j:jamRules)if(jam==j.id){jamSpeed=j.speed;lights=int(&j-jamRules)+1;}
        audio.jam(jam);
    }
    void setBallad(double length){ballad=length;setJam("jam_ballad");}
    string battleMusic()const{
        auto& s=stage();
        // Only MiniGameMusicEnableList's level and win pairs are imported.
        if(s.musicType.empty())return s.world;
        auto clip=s.world+s.musicType;
        return audio.clips.contains(clip)&&audio.clips.contains(clip+"Win")?clip:s.world;
    }
    string preGameMusic()const{
        auto& s=stage();
        if(s.boss)return ""; // All boss definitions set LoadDefaultMusic=false.
        auto cue=battleMusic();
        // PreGame switch 0x15483d56 stays on the level track for these modes.
        if(!world||world==8||cue!=s.world)return cue;
        return s.world+"PreGame";
    }
    string resultMusic(bool won)const{
        auto& s=stage();
        if(s.boss){
            if(won)return boss.concert()?"eightiesWin":"bossWin";
            // Set_Switch_Zomboss_Lose uses a separate world table (923164207).
            if(boss.ice())return "egyptLoss";
            if(boss.shark())return "tutorialLoss";
            if(boss.rex())return "dinoBossLoss";
        }
        if(!won)return s.world+"Loss";
        return world?battleMusic()+"Win":"";
    }
    void finish(bool win){
        endPower();stopStory();resetAssist();
        if(win&&!objectivesMet())win=false;
        firstClear=false;showingPrize=false;prizeTime=-1;
        page=win?Page::Won:Page::Lost;audio.track("");
        audio.track(resultMusic(win));
        if(inZone){zoneResult(win);fast=false;return;}
        settleCoins(win);
        if(!win)return;
        firstClear=done.insert(stage().id).second;
        rewardBalance=host.wallet.balance;
        // Queue the loose coins and mower bonus before the profile commits the clear.
        beginReward();
        awardPrize();
        if(firstClear&&host.record)host.record(stage().id);
        else if(host.account)account();
        saveProgress();
        fast=false;
        selected=-1;
        shots.clear();drops.clear();collecting.clear();bankSuns.clear();
    }
    int nextLesson()const{
        if(skippedTutorial)return -1;
        for(auto& s:stages)if(s.wi!=0&&done.count(s.id))return -1;
        int i=next();
        return stages[i].wi==0&&!done.count(stages[i].id)?i:-1;
    }
    bool saveProgress(){
        if(save.empty())return false;
        error_code ec;fs::create_directories(save.parent_path(),ec);
        auto tmp=save;tmp+=L"."+to_wstring(GetCurrentProcessId())+L".tmp";
        ofstream f(tmp);if(skippedTutorial)f<<"skip-tutorial\n";
        for(auto& id:done)f<<id<<"\n";
        auto& w=host.wallet;
        f<<"PVZ2-W1 "<<w.balance<<" "<<w.thirds<<" "<<w.seed<<" "<<w.introPaid<<prizesText(pinatas)<<zonesText(zones)<<"\n";
        f.close();
        if(f&&MoveFileExW(tmp.c_str(),save.c_str(),MOVEFILE_REPLACE_EXISTING))return true;
        fs::remove(tmp,ec);return false;
    }
    vector<Plant> plants;
    vector<Enemy> enemies;
    vector<Shot> shots;
    vector<Pickup> drops;
    vector<Effect> effects;
    vector<Grave> graves;
    vector<Terrain> tilesOnBoard;
    struct Rift {int c,r;vector<string> ids;const RiftRule* rule;double time=0,wait=0;bool closing=false;};
    vector<Rift> portals;
    array<double,5> mower;
    vector<double> cooldown;
    vector<int> deck,available;
    // ConveyorSeedBank has nine packet positions. Each one moves independently
    // until it reaches its slot, including after the player removes a packet.
    static constexpr int beltSlots=9;
    // Match the 1.20x lawn zoom while keeping packet number nine above the HUD.
    static constexpr float foodScale=1.20f, foodTop=768-88*foodScale;
    static constexpr float beltBottom=foodTop-1, beltStart=87, beltStep=(beltBottom-beltStart-1)/beltSlots;
    double beltOffset=0;
    vector<double> beltPositions;
    float packetStep()const{return stage().belt?beltStep:min(75.f,(beltBottom-98-3)/max(1,int(deck.size())));}
    float packetWidth()const{return packetStep()*119/75;}
    float packetY(int j)const{
        return j<beltPositions.size()?float(beltPositions[j]):(stage().belt?beltStart:98.f)+j*packetStep();
    }
    bool boostedPacket(int k)const{
        auto& s=stage();
        for(size_t i=0;i<s.packets.size();++i)if(s.deck[i]==k&&s.packets[i].boosted)return true;
        return false;
    }
    void deliverPacket(int k){
        deck.push_back(k);cooldown.push_back(0);
        beltPositions.push_back(beltPositions.empty()?beltBottom:max(double(beltBottom),beltPositions.back()+beltStep));
    }
    void movePackets(){
        double step=stage().beltSpeed*rh/76*dt;
        beltOffset=fmod(beltOffset+step,18.);
        for(size_t j=0;j<beltPositions.size();++j)
            beltPositions[j]=max(double(beltStart+j*beltStep),beltPositions[j]-step);
    }
    double elapsed=0,age=0,sunTimer=0,waveTimer=0,waveAge=0,threshold=0,beltTimer=0,groan=0;
    bool waveWarning=false,corralWaiting=false;
    int waveHealth=0,notice=-1;
    float wavePercent=0;
    static constexpr double stormDuration=7.,stormDistance=600*cw/64;
    bool stormPlaying=false;
    double noticeAge=0;
    void announce(int key){notice=key;noticeAge=0;}
    void resetWaves(double first){
        waveTimer=first;waveAge=threshold=waveHealth=wavePercent=0;
        waveWarning=corralWaiting=false;announce(-1);
    }
    struct LaneHistory {int last=0,previous=0;double mowerAt=-1;};
    array<LaneHistory,5> lanes{};
    int serial=0,wave=0,food=0,sun=0,selected=-1,skyCount=0;
    int waveStart=0,waveEnd=0;
    // Resolve first-clear bonuses once per visit, including on replays and profile changes.
    set<string_view> upgrades;
    enum class Lesson {Off,Intro,Feed,Volley,Pickup,Next,Cannon,Cart,Tile,Grass,Banana};
    Lesson lesson=Lesson::Off;
    int foodSlots=3;
    int foodPixels()const{return 206-24*(5-foodSlots);}
    int foodWidth()const{return int(foodPixels()*foodScale+.5f);}
    static constexpr float foodX=43*foodScale,foodY=768-44*foodScale;
    static constexpr float leafZoom=float(sunRules[2].scale);
    unsigned leafSerial=0;
    struct LeafFlight {double x,y,start;int slot;double phase=0;};
    vector<LeafFlight> collecting;
    struct SunFlight {double x,y,start,scale;};
    vector<SunFlight> bankSuns;
    static constexpr double bankFlight=.45;
    void spendFood(){
        --food;selected=-1;
        for(auto& f:collecting)if(f.slot==food)f.slot=-1;
        audio.play("food");
    }
#include "modern_loot.h"
#include "modern_rewards.h"
#include "modern_street.h"
#include "modern_zone.h"
    // The shared track still frames menus. Translate
    // its origin so the authored ArtCenter stays fixed through every clip.
    void lawnPose(const LawnArt& a,string_view key,double time,float x,float y,float size=1,int gear=0,float alpha=1,bool flash=false,float charge=0){
        auto t=lookup(key);if(!t||alpha<=0)return;
        drawPose(*t,time,x+float(a.dx(t->pivotX))*size,y+float(a.dy(t->pivotY))*size,
            size*lawnScale/t->scale,gear,alpha,flash,t->loop,charge);
    }
    static float zombieSize(const Enemy& z){return violetScale(z)*(1+.08f*z.powerPotions);}
    void zombiePose(const Enemy& z,float x,float foot,int gear,float alpha=1,bool flash=false,float charge=0){
        // break_power is only the shell, chunks and dust. The exposed mummy
        // stays visible under the effect until the faster walk takes over.
        if(z.action=="break_power"&&!z.dead&&z.b->id=="pharaoh")
            lawnPose(z.b->art,"pharaoh/idle_norm",z.time,x,foot-42+zombieBase,zombieSize(z),0,alpha,flash,charge);
        lawnPose(z.b->art,z.key(),z.time,x,foot-42+zombieBase,zombieSize(z),gear,alpha,flash,charge);
    }
    bool fast=false,planning=false;
    bool row(int r)const{return r>=0&&r<5&&abs(r-2)<=stage().lanes/2;}
    // 13.6.3 uses integer lawn units at the plant and zombie pivots.
    // Round the translated edge, not the center, including odd-width camel panels.
    static int edge(const Enemy& e,BodyRect b){
        return int(boardX(e.x)-b.w/2+(e.reverse?-b.x:b.x));
    }
    static double hitX(const Enemy& e){return viewX(edge(e,e.b->hit)+.5*e.b->hit.w);}
    static double halfHit(const Enemy& e){return e.b->hit.w*cw/128;}
    static BodyRect zone(const Enemy& e,bool attack=false){
        auto b=attack?e.b->attack:e.b->hit;
        b.x=edge(e,b);
        b.y=int(222+76*e.row+(e.slide-e.lift)*76/rh-b.h+b.y);
        auto& id=e.b->id;
        if(!attack){
            if(e.shrink>0){
                double less=b.h*(1-violetScale(e));
                b.y=int(b.y+less);b.h=int(b.h-less);
            }
            if((id=="iceage_dodo"&&e.action.starts_with("fly_"))||
               ((id=="future_jetpack"||id=="future_jetpack_disco")&&e.action=="up_idle")){
                b.y-=80;b.h+=80;
            }
        }else if(id=="beach_surfer"&&!e.released)b.x+=int(boardSurfboardAttackRectOffsetX);
        else if(id=="lostcity_lostpilot"&&e.action.starts_with("hang_"))b.y+=int(lostHangingAttackRectOffsetY);
        else if(id=="explorer"&&!e.doused)b.x+=int(e.reverse?explorerMaxTorchReach:-explorerMaxTorchReach);
        return b;
    }
    static BodyRect plantZone(const Plant& p){
        auto b=seeds[p.k].adjust;
        return {232+64*p.c-25+b.x,222+76*p.r-64+b.y,51+b.w,64+b.h};
    }
    static void freezeLettuce(Enemy& e,double duration){
        e.freeze=max(e.freeze,duration);
        e.buttered=false;
        if(e.b->id=="explorer")e.doused=true;
    }
    static bool triggered(const Plant& p,const Enemy& e){
        auto b=seeds[p.k].trigger;
        b.x+=232+64*p.c;b.y+=212+76*p.r;
        return b.overlaps(zone(e));
    }
    static double biteReach(const Enemy& e){return (26+e.b->attack.w/2-e.b->attack.x)*cw/64;}
    static double zombieBiteDamage(const Enemy& e){
        return dt*e.b->dps*(e.b->id=="modern_newspaper"&&e.released?paperEnragedDamageScale:1.);
    }
    void chew(Enemy& e,bool soft=false){
        if(!e.eating){e.eating=true;e.time=e.bite=0;}
        // Health drains every active tick. Sound has its own one-second clock.
        if(e.bite>1e-8)return;
        e.bite=1;
        if(e.b->id=="eighties_8bit")audio.play("Play_Zomb_Eighties_8Bit_Chomp");
        else audio.play(soft?"Play_Chomp_Soft":"Play_Chomp");
        if(!e.b->eatSound.empty())audio.play(e.b->eatSound);
    }
    bool plank(int r)const{return count(stage().planks.begin(),stage().planks.end(),r)>0;}
    double firstSun(int k){
        // PlantSunflower, Twin and Sun-shroom replace the first timer in
        // the property callback. Moonflower uses the action's full window.
        double high=seeds[k].hi;
        return k==84?roll(firstAction[k],high):roll(high*.125,high*.5);
    }
    Plant makePlant(int c,int r,int k){
        Plant p{c,r,k,seeds[k].hp};
        if(k==40)p.hp=stingForms[p.form()-1].hp;
        p.cool=k==1||k==13||k==16||k==70?firstSun(k):firstAction[k];
        if(k==20)p.cool=0; // Manual cannon starts ready.
        if(k==11||k==21)p.anim="attack";
        if(k==3){p.anim="plant";p.released=true;}
        if(k==61)p.anim="down";
        if(k==62||k==65||k==69||k==72)p.anim="attack";
        if(k==71)p.anim="plant";
        if(k>=74)p.cool=0;
        if(k>=84&&k<=90)todayStart(p);
        if(timedShot[k])p.cool=shotDelay(k,true);
        return p;
    }
    // DirtSpawnEffectName follows the active stage, including rematches.
    void groundBurst(int c,int r,double delay=0){
        const char* clip=world==2?"risePlank/tomb_dirt_anim":world==6?"riseFuture/tomb_dirt_anim":
            (world==0||world==5||world==8||world==9||world==11)?"riseGrass/tomb_dirt_anim":"riseDirt/tomb_dirt_anim";
        effects.push_back({clip,cx(c),cy(r),-delay});
    }
    void plant(int c,int r,int k){
        if(k!=65&&k!=15&&c>=0&&c<9&&r>=0&&r<5)fallen[c][r]=0;
        plants.push_back(makePlant(c,r,k));
        if(k==11)audio.play("Play_GraveBusterChomp");
    }
    Plant* at(int c,int r,bool pad=false){
        for(auto& p:plants)if(p.hp>0&&p.c==c&&p.r==r&&(p.k==15)==pad)return &p;
        return nullptr;
    }
    Grave* stone(int c,int r){
        for(auto& g:graves)if(g.c==c&&g.r==r&&g.hp>0)return &g;
        return nullptr;
    }
    int traySize()const{
        int slots=upgrades.contains("upgrade_7_slots")?7:6;
        return min(slots,int(available.size()));
    }
    void pickSeed(int k){
        if(page!=Page::Chooser||pan!=Pan::Picking)return;
        auto& pool=available;
        if(find(pool.begin(),pool.end(),k)==pool.end())return;
        auto it=find(deck.begin(),deck.end(),k);
        if(it!=deck.end()){deck.erase(it);audio.play("unseed");}
        else if(deck.size()<traySize()){deck.push_back(k);audio.play("seed");}
    }
    void start(int n){
        if(n>=0&&n<int(std::size(stages))&&unlocked(stageDay[n]))loadStage(n);
    }
    void loadStage(int n,bool restart=false,bool zone=false){
        if(n<0||n>=int(std::size(stages)))return;
        if(page==Page::Days){mapAudio(false);audio.play("Play_UI_Map_Select_Level");}
        inZone=zone;zoneBought=zonePowers=0;
        level=n;rematch=nullptr;retry=restart;
        const auto& node=stages[n];
        if(!zone&&node.wi==11&&node.boss){
            int count=0;
            for(auto& fight:rematches)if(fight.level.day==node.day&&pick(++count)==0)rematch=&fight;
        }
        auto& s=stage();world=rematch?rematch->arena:s.wi;audio.pause(false);
        impactUntil.clear();audio.stopCue(audio.storm);stormPlaying=false;
        audio.stopCue(audio.ambience);
        audio.stopCue(audio.conveyor);beltPositions.clear();beltOffset=0;
        gallery=s.exercise=="Cannon";cannonPraise=false;bananaNotice=0;
        cannonScore=cannonShots=comboKills=comboPoints=0;comboAge=0;
        match=!zone&&world==11&&matchGames.contains(s.day)?&matchGames.at(s.day):nullptr;
        matches=0;held=-1;cascade=0;matchDirty=false;slideTime=0;
        plants.clear();enemies.clear();shots.clear();drops.clear();effects.clear();graves.clear();portals.clear();
        chains.clear();clouds.clear();newBeans=newMines=0;lavaPits.clear();
        fallen={};newCelery=newPrimals=0;
        dinos.clear();resetBeach(s);
        hazards.clear();
        snowballs.clear();winds.clear();melts.clear();
        delivered.assign(s.packets.size(),0);blockedUntil.assign(s.packets.size(),0);
        pulses.clear();turnips=0;seedFocus=-1;
        showingPrize=false;prizeTime=-1;
        tilesOnBoard=s.terrain;deck.clear();cooldown.clear();
        fast=false;serial=skyCount=wave=food=0;sun=int(s.sun);selected=-1;
        planning=false;age=0;lesson=Lesson::Off;
        setPan(Pan::Off);crowd.clear();
        stopStory();endPower();resetAssist();iceShots.clear();fires.clear();lastIceHit=-1;
        powersEarned=host.assist&&any_of(std::begin(stages),std::end(stages),[&](auto& clear){
            return clear.unlocksPowers&&done.contains(clear.id);
        });
        sunProduced=sunSpent=plantsLost=0;killTimes.clear();
        upgrades.clear();collecting.clear();bankSuns.clear();
        coins.clear();coinSlots.clear();entered=false;payout=0;rewardAge=0;lastDefeatX=880;lastDefeatY=414;
        if(world)for(const auto& prize:stages)
            if(prize.reward.starts_with("upgrade_")&&done.contains(prize.id))upgrades.insert(prize.reward);
        foodSlots=3+int(host.gardenUpgrades&&upgrades.contains("upgrade_pf_slots_lvl1"));
        if(host.gardenUpgrades&&!s.belt&&s.standFood<0&&upgrades.contains("upgrade_starting_sun_lvl1"))sun+=25;
        available.clear();
        page=Page::Play;
        mower.fill(1400);boss={};lanes={};resetZombieSounds();
        resetWaves(0);
        bool demo=s.foodIntro&&!retry&&!done.contains(s.id);
        if(!demo)prepareLawn();
        if(s.choose){
            for(int k:s.deck)if(k<5||s.preset||done.contains(unlockDay[k])||
                count(s.loans.begin(),s.loans.end(),k))available.push_back(k);
            audio.track(preGameMusic());
            if(host.assist&&s.assistIntro.count&&s.id==foodUnlock&&!done.contains(s.id)){
                assistStep=AssistStep::Wait;countFrom=host.wallet.balance;return;
            }
            if(demo){
                lesson=Lesson::Intro;food=3;
                plant(2,2,0);narrate(foodWelcome);
            }else if(!retry)narrate(done.contains(s.id)?s.replayIntro:s.firstIntro);
            if(!story&&!startExercise())openChooser();
            return;
        }
        if(gallery&&startExercise()){
            gallery=false;audio.track(battleMusic());return;
        }
        if(!s.belt||s.corral)deck=s.deck;
        if(s.corral)for(int j=0;j<deck.size();++j)beltPositions.push_back(beltStart+j*beltStep);
        if(gallery)enterBattle();
        else{
            if(!quickEntry)audio.track(preGameMusic());
            openChooser();
        }
    }
    void leaveLesson(bool skip){
        if(inLesson()){leaveExercise(skip);return;}
        if(lesson==Lesson::Off||(!skip&&lesson!=Lesson::Next))return;
        enemies.clear();effects.clear();shots.clear();drops.clear();collecting.clear();bankSuns.clear();
        plants.clear();serial=0;age=0;selected=-1;fast=false;lesson=Lesson::Off;
        stopStory();
        if(skip)food=0;
        else{
            // StandardLevelIntro retains the Peashooter and adds only these two nuts.
            plant(2,2,0);plant(5,1,2);plant(5,3,2);
        }
        prepareLawn();
        openChooser();
    }
    // Keep the authored opening once across the conversation and seed selection.
    void prepareLawn(){
        auto& s=stage();
        for(auto p:s.init){if(s.buried){fallen[p.c][p.r]=p.k+1;continue;}plant(p.c,p.r,p.k);plants.back().guarded=p.guarded;}
        for(auto& t:tilesOnBoard)if(t.id=="ice")if(auto p=at(t.c,t.r))p->ice=iceHP;
        for(auto& z:s.frozen){
            spawn(z.id,z.r,cx(z.c));auto& e=enemies.back();
            e.perform("iceblock");e.cube=iceHP;
        }
        for(auto g:s.graves)graves.push_back({g.c,g.r,g.kind==5?speakerHP:world==7?double(darkGraveHP):graveHP,0,0,g.kind});
        if(s.graveCount>0){
            vector<Cell> freeCells;
            for(int r=0;r<5;++r)for(int c=s.graveLo;c<=s.graveHi;++c)
                if(!at(c,r)&&!stone(c,r))freeCells.push_back({c,r});
            shuffle(freeCells.begin(),freeCells.end(),rng);
            for(auto cell:freeCells){
                if(int(graves.size())>=s.graveCount)break;
                graves.push_back({cell.c,cell.r,world==7?double(darkGraveHP):graveHP});
            }
        }
        resetNight();jam.clear();scheduledJam.clear();ballad=0;jamSpeed=1;
        lights=previousLights=0;rays.clear();concertAction=nullptr;
    }
    void beginBattle(){
        if(stage().choose){
            if(page!=Page::Chooser||pan!=Pan::Picking||deck.size()!=traySize())return;
            if(!quickEntry){
                audio.play("letsRock");
                audio.play("rockVoice"+to_string(sceneryRng()%4));
                audio.play("chooserDown");
                setPan(Pan::Dismiss);return;
            }
        }
        enterBattle();
    }
    void enterBattle(){
        auto& s=stage();
        setPan(Pan::Off);crowd.clear();
        page=Page::Play;
        planning=s.standFood>=0;
        if(planning)food=min(foodSlots,s.standFood);
        cooldown.clear();for(int k:deck)cooldown.push_back(planning?0:seeds[k].initial*s.mult);
        waveStart=waveEnd=serial;
        lanes={};resetWaves(s.first);sunTimer=s.drop;beltTimer=0;resetZombieSounds();
        mower.fill(s.hasMowers?371:1400);boss={};sinceFood=0;
        if(inZone){
            auto& z=zones.at(world);
            food=min(foodSlots,z.food);
            for(int r=0;r<5;++r)if(!(z.mowers&(1<<r)))mower[r]=1400;
        }
        for(int r=0;r<5;r++)if(row(r)&&mower[r]==371)
            effects.push_back({"mowerSpawn/animation",371,cy(r)});
        if(s.boss)boss.init(world,rematch);
        if(gallery){
            sun=0;
            for(int i=0;i<5;++i)if(cannonRows[i])plant(1,i,20);
        }
        if(match)startMatch();
        reserveCoins();
        audio.track(s.boss?boss.music():battleMusic());
        audio.lawnAmbience(s.world);
        if(s.belt)audio.play("Play_UI_Game_Conveyor_Arrive");
        if(showPowers()&&s.assistIntro.count&&s.id!=foodUnlock&&!done.contains(s.id)){
            assistStep=AssistStep::PowerIntro;narrate(s.assistIntro);return;
        }
        if(!s.choose&&!retry)narrate(done.contains(s.id)?s.replayIntro:s.firstIntro);
        if(gallery){
            waveTimer=2;
            age=cannonPraise?0:-3.32;
        }else if(!story&&!s.boss&&!planning)startHorde();
    }
    void startHorde(){
        planning=false;selected=-1;age=-1.82;audio.play("ready");
    }
    // Only random entries advance the board's two most recent row intervals.
    // Repeated rows remain possible. A recently used mower reduces their weight.
    int pickLane(const Breed& b){
        array<double,5> weights{};
        double sum=0;
        bool deck=world==2&&!stage().planks.empty()&&stage().planks.size()<5;
        bool gap=b.id=="seagull"||b.id=="swashbuckler"||b.id=="pelican"||b.id=="cannon";
        for(int r=0;r<5;++r){
            if(!row(r)||(deck&&plank(r)==gap))continue;
            if(world==6&&b.id=="disco_mech"&&(r==0||r==4))continue;
            double since=age-lanes[r].mowerAt;
            bool spent=lanes[r].mowerAt>=0&&since>0&&since<mowerCooldown;
            weights[r]=spent?(since<mowerImmunity?.01:since/mowerCooldown):1.;
            sum+=weights[r];
        }
        double total=0;
        for(int r=0;r<5;++r)if(weights[r]){
            auto& h=lanes[r];
            double p=weights[r]/sum;
            ++h.last;++h.previous;
            weights[r]=p*clamp(.75*(2*p*h.last-1)+.25*(p*h.previous-1),.01,100.);
            total+=weights[r];
        }
        double draw=roll(0,total);
        int lane=2;
        for(int r=0;r<5;++r)if(weights[r]){
            lane=r;
            if((draw-=weights[r])<0)break;
        }
        auto& h=lanes[lane];h.previous=h.last;h.last=0;
        return lane;
    }
    void spawn(string name,int r,double x,double delay=0){
        auto& b=breeds.at(name);
        if(r<0||r>=5)r=pickLane(b);
        if(b.id=="swashbuckler")x=cx(swashbucklerMinLandingColumn+pick(swashbucklerMaxLandingColumn-swashbucklerMinLandingColumn+1));
        enemies.push_back({++serial,r,&b,x,b.hp,b.armor,delay,b.speedVariance?roll(1-b.speedVariance,1+b.speedVariance):1.});
        if(b.id=="tomb_raiser")enemies.back().skill=tomb_raiserTimeBetweenRaisings;
        if(b.id=="pirate_captain")enemies.back().skill=pirate_captainParrotCooldown;
        if(b.id=="cannon"){
            enemies.back().x=1460;
            enemies.back().skill=cannonTimeToWalkInToPosition;
        }
        if(b.id=="prospector")enemies.back().skill=minerLaunchCountdown;
        if(b.id=="chicken")enemies.back().plate=roll(0,1)<westBucketPercentage;
        if(b.id=="poncho"){
            auto& e=enemies.back();
            e.plate=name=="poncho_plate"||(name=="poncho"&&roll(0,1)<plateChance);
            e.armor=ponchoHP+(e.plate?plateHP:0);
        }
        if(b.id=="piano")enemies.back().skill=0;
        if(b.id=="swashbuckler")enemies.back().perform(world==2&&roll(0,1)<swashbucklerFallIntoDrinkChance?"swing failure":"swing success");
        if(b.id=="future_jetpack")enemies.back().perform("enter");
        auto& foe=enemies.back();
        foe.origin=world==11?nativeEra(b.id):world;
        if(name.starts_with("iceage_troglobite_"))foe.blocks=name.ends_with("1block")?1:2;
        if(foe.origin==11||b.id=="west_bull_veteran")initTodayEnemy(foe);
        if(foe.origin==4)initIceEnemy(enemies.back());
        if(foe.origin==5)initLostEnemy(enemies.back());
        if(foe.origin==6)initFutureEnemy(enemies.back());
        if(foe.origin==7)initDarkEnemy(enemies.back());
        if(foe.origin==8)initNeonEnemy(enemies.back());
        if(foe.origin==10)initBeachEnemy(enemies.back());
    }
#include "modern_zombie_audio.h"
#include "modern_ice_foes.h"
#include "modern_lost_foes.h"
#include "modern_future_foes.h"
#include "modern_dark_foes.h"
#include "modern_neon_foes.h"
#include "modern_jurassic_foes.h"
#include "modern_beach_foes.h"
#include "modern_today_foes.h"
#include "modern_future.h"
#include "modern_frost.h"
#include "modern_boss.h"
    // Native wave progress counts current attackers, not their attached armor.
    // Newspapers add their shield, and a rolled barrel is a separate actor there.
    int waveHp(const Enemy& e)const{
        if(e.number<=waveStart||e.number>waveEnd||e.dead||e.hypnotized||e.delay>0)return 0;
        return max(0,int(e.hp+((e.b->id=="modern_newspaper"||e.b->id=="barrelroller")?e.armor:0)));
    }
    void sendWave(){
        auto& s=stage();auto& w=s.waves.at(wave++);
        // Storm groups keep arriving during a flag warning. Release the rest
        // only when the following wave actually starts.
        for(auto& e:enemies)if(e.delay>0&&(e.stormGoal>0||e.lift>0||e.action=="hang_drop"||e.emerge>0))e.delay=0;
        waveStart=serial;
        waveWarning=false;
        for(auto& [species,row,waves]:w.dinosaurs)sendDino(species,row,waves);
        if(w.tide>=0)changeTide(w.tide);
        if(*w.genre){scheduledJam=w.genre;if(ballad<=0)setJam(scheduledJam);}
        if(s.corral&&wave>1){
            // ModifyConveyor changes the seed type. The corral deals one
            // packet every round, including rounds without a change.
            int i=wave-1;
            while(i>0&&s.waves[i].packet<0)--i;
            deliverPacket(s.waves[i].packet<0?s.deck.front():s.waves[i].packet);
            // Hold the new wave for placement. A full track must not trap
            // the player in a round with no legal destination.
            corralWaiting=any_of(tilesOnBoard.begin(),tilesOnBoard.end(),
                [&](auto& t){return t.id=="cart"&&!at(t.c,t.r);});
        }
        if(wave==1)audio.play("warn",.85f);
        if(w.flag){
            audio.play("siren",.55f);
            if(wave==s.waves.size())announce(1);
        }
        if(!w.winds.empty())startWind(w.winds);
        if(w.flag&&world>=1&&world!=8&&battleMusic()==s.world)
            audio.track(s.world+(wave==s.waves.size()?"Final":"Flag"));
        size_t gridSlot=w.spawn.size();
        for(auto& action:w.night){
            nightWave(action,gridSlot);
            gridSlot+=action.zombies.size();
        }
        for(auto& p:w.portals)openRift(p);
        for(auto g:w.stones)if(!at(g.c,g.r)&&!stone(g.c,g.r)){
            groundBurst(g.c,g.r);
            graves.push_back({g.c,g.r});
        }
        array<double,5> spacing{};
        array<array<bool,9>,5> stormUsed{};
        array<int,5> stormRows{};
        int spawnGroup=-1,stormGroup=-1,rowsLeft=0,dropGroup=-1,dropRow=0;
        const double camelStep=camelSpacing*cw/64;
        size_t slot=0;
        auto add=[&](const Spawn& z){
            double x=leftX+(820+breeds.at(z.id).hit.w-200)*cw/64;
            int r=z.row;
            if(z.fall>0||z.ambush){
                if(dropGroup!=z.group){dropGroup=z.group;dropRow=pick(5);}
                r=dropRow;
                dropRow=(dropRow+(z.ambush?2:1))%5;
            }
            if(z.lo<9){
                int lo=max(0,z.lo),hi=clamp(z.hi,lo,8);
                if(z.storm){
                    // A storm draws each lane once, then reuses random lanes.
                    // Each lane keeps its own unused columns across timed groups.
                    if(stormGroup!=z.group){
                        stormGroup=z.group;stormUsed={};rowsLeft=s.lanes;
                        announce(world==4?3:2);
                        audio.play(world==4?"Play_UI_Game_Icestorm":"Play_UI_Game_Sandstorm");
                        for(int i=0;i<rowsLeft;++i)stormRows[i]=i+(5-s.lanes)/2;
                    }
                    if(r<0||r>=5){
                        if(rowsLeft){
                            int index=pick(rowsLeft);
                            r=stormRows[index];stormRows[index]=stormRows[--rowsLeft];
                        }else r=pick(s.lanes)+(5-s.lanes)/2;
                    }
                    int available[9],count=0;
                    for(int c=lo;c<=hi;++c)if(!stormUsed[r][c])available[count++]=c;
                    int col=count?available[pick(count)]:lo+pick(hi-lo+1);
                    stormUsed[r][col]=true;
                    x=cx(col);
                }else x=cx(lo+pick(hi-lo+1));
            }
            if(z.fall>0)x-=10*cw/64;
            spawn(z.id,r,x,z.delay);
            auto& e=enemies.back();
            e.coin=waveCoin(slot++);
            if(gallery){queueGull(e);return;}
            e.food=z.food;
            if(z.ground){
                e.emerge=.5;e.fromGround=true;
                groundBurst(clamp(int((x-leftX)/cw),0,8),e.row,z.delay);
            }
            if(z.ambush){e.emerge=.5;announce(8);}
            if(!z.group&&z.id=="swashbuckler")announce(4);
            if(z.fall>0)announce(world==6?5:6);
            if(z.fall>0&&e.action!="hang_drop"){
                e.lift=600*rh/76;e.fallSpeed=e.lift/z.fall;e.perform("fall");
            }
            if(z.storm){
                e.stormGoal=x;
                e.x=x+stormDistance;
            }
            // Cannons, rope swings and fishermen set their own entry positions.
            if(z.lo>=9&&e.x==x){
                if(spawnGroup!=z.group){
                    spawnGroup=z.group;
                    for(int i=0;i<5;++i)spacing[i]=z.stagger?staggerStart[i]:0.;
                }
                e.x+=(spacing[e.row]+pick(30))*cw/64;
                spacing[e.row]+=80+(z.stagger?staggerBetween[e.row]:0.);
            }
            int segments=z.id=="camel_onehump"?2:z.id=="camel_twohump"?3:z.id=="camel_manyhump"?5:0;
            if(segments){
                int lane=e.row;
                double start=e.x,goal=e.stormGoal;
                for(int j=1;j<=segments;++j){
                    double offset=j*camelStep;
                    spawn("camel_segment",lane,start+offset,z.delay);
                    enemies.back().camelPanel=j==segments?2:1;
                    enemies.back().camelAhead=serial-1;
                    if(z.storm)enemies.back().stormGoal=goal+offset;
                }
            }
        };
        for(auto& z:w.spawn)add(z);
        double budget=w.budget;
        for(int count=0;count<50&&budget>0;count++){
            vector<string> valid;
            for(auto& id:s.pool)if(breeds.at(id).points<=budget)valid.push_back(id);
            if(valid.empty())break;
            string id=valid[pick(int(valid.size()))];budget-=breeds.at(id).points;
            add({id,-1,9,9,0});
        }
        // Freeze the serial range so survivors and later summons cannot change the wave budget.
        waveEnd=serial;waveHealth=0;
        for(auto& z:enemies)waveHealth+=waveHp(z);
        threshold=int(waveHealth*float(roll(s.low,s.high)));
        waveTimer=s.corral?2.:wave<s.waves.size()&&s.waves[wave].flag?45:roll(25,31);
        waveAge=0;
    }
    enum class DeathFx { Normal, Ash, Shock };
    void hurt(Enemy& e,double amount,DeathFx effect=DeathFx::Normal){
        if(e.dead||e.delay>0)return;
        if((world==8||world==11)&&amount<50000&&neonProtected(e))return;
        if(e.cube>0){
            double frozen=min(amount,e.cube);e.cube-=frozen;amount-=frozen;
            if(e.cube>0)return;
            e.perform("");breakIce(e.x,e.row);
            if(amount<=0)return;
        }
        if(e.shrink>0)amount*=violetMultiplier;
        if(e.beanSunLeft>0)payBean(e,min(amount,e.armor+e.hp));
        // BasicCone and BasicBucket belong to the rider. Both are invincible
        // and pass damage through to the bug until the spawn_basic cue.
        bool bypass=e.b->id=="lostcity_bug"||e.b->id=="lostcity_excavator"||(e.origin==10&&beachArmor(e,amount));
        double block=bypass?0:min(e.armor,amount);
        e.armor-=block;e.hp-=amount-block;e.flash=.09;
        if(world==11&&block>0)todayArmor(e);
        if(*e.b->damageCue&&amount>0)audio.play(e.b->damageCue);
        if(block>0&&e.b->id=="barrelroller")audio.play(e.armor>0?"Play_BarrelHit":"Play_BarrelBreak");
        if(block>0&&e.b->id=="pharaoh")
            audio.play(e.armor>0?"Play_Zomb_Egypt_Pharaoh_Impact_Hit":"Play_Zomb_Egypt_Pharaoh_Impact_Break");
        if(block>0&&e.armor==0&&e.b->id=="barrelroller"){
            effects.push_back({"barrelBreak/die",e.x-38,cy(e.row)+42});
            if(amount<50000)e.impsPending=2;
            e.perform("");
        }
        if(e.hp>0){
            if(block>0&&e.armor==0&&e.b->id=="pharaoh"){
                e.rate*=pharaohRunSpeed/e.b->speed;
                e.perform("break_power");
            }
            return;
        }
        if(e.stormGoal>0)endStorm(e);
        e.dead=true;e.time=0;
        lastDefeatX=e.x;lastDefeatY=cy(e.row);
        if(e.coin)dropCoin(e);
        if(e.b->id=="pirate_captain_parrot"||e.b->id=="chicken")audio.play("Play_Bird_Explo");
        if(e.b->id=="camel_segment"){
            audio.play("Play_CamelPanel_Break");
            for(auto& next:enemies)if(next.camelAhead==e.number&&!next.dead){
                next.camelAhead=0;next.camelPanel=0;
            }
        }
        if(e.b->id=="ra")releaseRa(e);
        if(e.b->id=="pirate_captain_parrot"&&e.action=="carry")
            if(auto p=at(e.smashColumn,e.row))p->parrotHeight=0;
        if(effect!=DeathFx::Normal){
            auto cue=effect==DeathFx::Shock?e.b->shockCue:e.b->ashCue;
            if(*cue)audio.play(cue);
        }
        if(effect!=DeathFx::Normal){
            auto& id=e.b->id;
            bool bird=id=="chicken";
            if(!bird||effect==DeathFx::Shock){
                string key=effect==DeathFx::Shock?"shock":"ash";
                if(bird)key+="Bird";
                else if(id.ends_with("_gargantuar"))key+="Garg";
                else if(id=="modern_balloon"&&!e.released)key+="Balloon";
                else if(id=="lostcity_bug"&&!e.released)key+="Bug";
                else if(id=="lostcity_jane")key+="Jane";
                else if(id=="seagull")key+="Gull";
                else if(id=="iceage_dodo"&&effect==DeathFx::Shock)key+="Dodo";
                else if(id=="west_bull"&&effect==DeathFx::Shock)key+="Bull";
                else if(id=="west_bull"||id=="future_mech")key+="Big";
                else if(id.ends_with("_imp")||id=="modern_superfanimp"||id=="dark_imp_dragon")key+="Imp";
                e.silhouette=true;
                effects.push_back({key+"/animation",e.x,cy(e.row)+42+e.slide-e.lift});
            }
        }
        if(e.origin==7)darkDeath(e);
        if(e.origin==8&&e.trail>0)audio.play("Play_Zomb_Eighties_Zombadu_Jam_Sparkle_End");
        if(e.b->id=="lostcity_bug")e.doused=amount>=lostDamageAmountWhichAlsoKillsBasic;
        if(e.b->id=="west_bull")audio.play("Play_Zomb_WildWest_Bull_Death");
        if(e.b->id=="piano")audio.play("Play_Zomb_Piano_Music_Destroy");
        if(int(killTimes.size())<stage().killCount){
            killTimes.erase(killTimes.begin(),killTimes.end()-killProgress());
            killTimes.push_back(age);
        }
        if(e.food){
            dropFood(e.x,cy(e.row));
            if(lesson==Lesson::Volley)lesson=Lesson::Pickup;
        }
    }
#include "modern_power.h"
    // ZombieRaSubSystem works in 3D lawn space. Height is ground minus screen Y.
    // Split the distance of each 30 Hz impulse over two simulation steps.
    static bool pullSun(Pickup& d,const Enemy& z){
        int frame=int(d.pullTime*30+1e-7)+1;
        d.pullTime+=dt;
        if(!((frame>=4&&frame<=7)||(frame>=25&&frame<=28)||
             (frame>=43&&frame<=46)||frame>=55))return false;
        double scale=zombieSize(z);
        double dx=(z.x-d.x)*64/cw-20*scale,dy=(cy(z.row)-d.end)*76/rh;
        double dz=100*scale-(d.end-d.y)*76/rh;
        double dist=sqrt(dx*dx+dy*dy+dz*dz);
        if(dist<=15)return true;
        double amount=min(1.,clamp(frame*(5./30),5.,1000.)*30*dt/dist);
        d.x+=amount*dx*cw/64;
        d.end+=amount*dy*rh/76;
        d.y+=amount*(dy-dz)*rh/76;
        return false;
    }
    void releaseRa(Enemy& z){
        audio.play("Play_RaZombie_Death");
        for(auto& d:drops)if(d.claimant==z.number)d.release();
        z.claimedSun=0;
        int count=(z.stolenSun+sunValue-1)/sunValue;
        for(int i=0;i<count;++i){
            double angle=3.141592653589793*(.5+(i+1.)/(count+1));
            int value=min(z.stolenSun,int(sunValue));
            drops.push_back({z.x,cy(z.row)-56*rh/76,cy(z.row),0,value,false,100*sin(angle),0,-100*cos(angle)});
            z.stolenSun-=value;
        }
    }
    void linkSuns(){
        // Rebuild reserved currency from surviving pickups. A click can remove
        // one between ticks, and two casters must never reserve the same sun.
        bool caster=false;
        for(auto& z:enemies)if(z.b->id=="ra"){z.claimedSun=0;caster=true;}
        bool absorbed=false;
        for(auto& d:drops)if(d.claimant){
            auto it=find_if(enemies.begin(),enemies.end(),[&](auto& z){return z.number==d.claimant;});
            if(it==enemies.end()||!it->targetable()||(it->action!="power_up"&&it->action!="power")){
                d.release();continue;
            }
            if(it->freeze<=0&&it->gas<=0&&pullSun(d,*it)){
                it->stolenSun+=d.value;d.claimant=-1;absorbed=true;
            }else it->claimedSun+=d.value;
        }
        if(!caster)return;
        if(absorbed)erase_if(drops,[](auto& d){return d.claimant<0;});
        for(auto& d:drops){
            if(d.claimant||!d.value||d.bomb||d.life<=1+1e-8||boardY(d.y)<=146)continue;
            Enemy* best=nullptr;
            double distance=1e20;
            for(auto& z:enemies){
                if(z.b->id!="ra"||!z.targetable()||z.freeze>0||z.gas>0||z.action=="power_down"||
                   z.x<cx(0)+30*cw/64||z.x>cx(8)+30*cw/64||
                   z.stolenSun+z.claimedSun+d.value>raMaxClaimedSunCurrency)continue;
                double dx=(z.x-d.x)*64/cw,dy=(cy(z.row)-d.end)*76/rh;
                double r=dx*dx+dy*dy;
                if(r<distance){distance=r;best=&z;}
            }
            if(!best)continue;
            if(best->action.empty()){
                best->perform("power_up");
                // The two events are posted together when the wand is raised.
                audio.play("Play_RaZombie_WandActivate");
                audio.play("Play_RaZombie_SunSuck");
            }
            best->claimedSun+=d.value;
            d.claimant=best->number;
            d.age=d.pullTime=d.vx=d.vy=d.vz=0;
        }
        for(auto& z:enemies)if(z.b->id=="ra"&&!z.dead&&!z.claimedSun&&
            (z.action=="power_up"||z.action=="power"))z.perform("power_down");
    }
    void dropFood(double x,double ground,double height=30){
        // Vary the hops without changing the wave or loot RNG. Keep row one below the HUD.
        x=clamp(x,Pickup::left,Pickup::right);
        double y=max(ground-height,topY+22);
        unsigned phase=++leafSerial*2654435769u;
        double speed=185+(phase>>26);
        bool leftward=x>Pickup::right-cw||(x>Pickup::left+cw&&(phase&1));
        double rise=min(255.,sqrt(1560*max(0.,y-topY-6)));
        drops.push_back({x,y,ground,0,0,false,leftward?-speed:speed,0,rise});
        audio.play("foodDrop");
    }
    void drop(double x,double y,int amount=sunValue){
        if(stage().sunGoal)sunProduced+=amount;
        drops.push_back({x+roll(-25,25),y-60,y+roll(0,24),0,amount});
    }
    pair<float,float> plantGround(const Plant& p)const{
        float x=float(cx(p.c)+p.pull*cw),y=float(cy(p.r));
        if(p.k==11)y+=float(graveOffsetY*rh/76);
        if(match&&slideTime>0){
            int i=p.r*matchCols+p.c;
            x+=float(driftX[i]*slideTime/slideLength);y+=float(driftY[i]*slideTime/slideLength);
        }
        if(world==3||world==11)for(auto& t:tilesOnBoard)if(t.id=="cart"&&t.r==p.r&&t.c==p.c)y+=float(t.offset);
        if(p.toss>0)x+=float((cx(p.tossFrom)-x)*p.toss/.6);
        return {x,y};
    }
    void produceSun(const Plant& p,int amount,bool second=false){
        auto [x,y]=plantGround(p);
        double dx=second?twinSecondX:seeds[p.k].dx,dy=second?twinSecondY:seeds[p.k].dy;
        double ground=y+(p.r==4?4:14)*rh/76-p.parrotHeight;
        if(stage().sunGoal)sunProduced+=amount;
        while(amount>0){
            // SunProducer pays 100 as two ordinary suns. Smaller remainders
            // use the largest available single pickup.
            int value=sunValue;
            if(amount<2*sunValue)for(auto& rule:sunRules)if(amount>=rule.value)value=rule.value;
            drops.push_back({x+dx*cw/64,ground+dy*rh/76,ground,0,value,false,
                             roll(-40,40),p.r==4?0.:5.,roll(170,340)});
            amount-=value;
        }
    }
    double skyDelay(const Stage& s){
        // SunDropper increments the count and caps the base before jitter.
        return min(s.cap,s.base+(++skyCount)*s.inc)+roll(0,s.range);
    }
    static double shotY(int r,double offset){return cy(r)+(14+offset)*rh/76;}
#include "modern_pults.h"
#include "modern_west_plants.h"
#include "modern_ice_plants.h"
#include "modern_lost_plants.h"
#include "modern_future_plants.h"
#include "modern_dark_plants.h"
#include "modern_neon_plants.h"
#include "modern_jurassic_plants.h"
#include "modern_beach_plants.h"
#include "modern_today_plants.h"
#include "modern_today.h"
    bool canFeed(const Plant& p){
        if(p.hp<=0||p.wizard||p.ice>0||p.burst>0)return false;
        if((world==10||world==11)&&isOctopus(p.c,p.r))return false;
        if(seeds[p.k].id.starts_with("tool_"))return false;
        switch(p.k){
            case 11:case 21:case 28:case 33:case 44:case 51:case 53:case 54:
            case 62:case 65:case 69:case 72:return false;
            case 9:return p.anim!="attack"||!p.released;
            case 71:case 75:return p.anim!="attack";
            default:return true;
        }
    }
    void feed(Plant& p){
        if(!canFeed(p))return;
        p.foodAt=p.age;
        if(p.k==15){p.anim="plantfood";p.time=0;p.burst=lilyDuration;audio.play("Play_Plant_LilyPad_PlantFood");return;}
        if(p.k>=84){todayFeed(p);return;}
        if(p.k>=74||p.k==37){beachFeed(p);return;}
        if(p.k==14||p.k>=68){jurassicFeed(p);return;}
        if(p.k>=60){neonFeed(p);return;}
        if(darkPlant(p)){darkFeed(p);return;}
        if(p.k>=50){futureFeed(p);return;}
        p.anim="plantfood";p.time=0;p.burst=2.5;p.interval=0;p.released=true;
        if(!lookup(p.key()))p.anim.clear();
        if(p.k>=40){cityFeed(p);return;}
        if(p.k>=28){iceFeed(p);return;}
        switch(p.k){
            case 23:case 25:
                audio.play(p.k==23?"Play_ChiliBean_PF":"Play_LightningReed_Fire_PF");
                p.burst=duration(p.key());p.released=false;break;
            case 24:
                audio.play("Play_PeaPod_Emerge_PF");
                p.burst=duration("peapod/plantfood_on")+duration(p.key())+duration("peapod/plantfood_off");break;
            case 19:audio.play("Play_Peashooter_Food");p.burst=threeDuration;p.growth=0;break;
            case 22:audio.play("Play_Peashooter_Food");p.burst=splitDuration;p.growth=p.rearShots=0;break;
            case 20:p.burst=duration(p.key());p.released=false;break;
            case 17:audio.play("melonFood");p.burst=duration(p.key());p.growth=0;break;
            case 26:audio.play("Play_Plant_WinterMelon_Nitro");p.burst=duration(p.key());p.growth=0;break;
            case 18:audio.play("Play_SpringBean_PF");p.burst=duration(p.key());p.released=false;break;
            case 0:case 7:
                audio.play("Play_Peashooter_Food");p.burst=p.k==0?peashooterBurst:repeaterBurst;p.growth=0;break;
            case 1:case 16:{
                audio.play(p.k==1?"Play_Plant_Sunflower_Nitro":"twinFood");
                string key=p.key();
                p.burst=duration(key+"_on")+2*duration(key)+duration(key+"_off");
                p.growth=0;break;
            }
            case 5:
                audio.play("Play_Plant_Bloomerang_Nitro");
                p.burst=duration("bloomerang/plantfoodON")+duration(p.key())+duration("bloomerang/plantfoodOFF");
                p.interval=duration("bloomerang/plantfoodON")+lookup(p.key())->release();p.growth=0;break;
            case 8:
                p.interval=duration("bonkchoy/plantfood_on");p.growth=0;
                p.burst=p.interval+3*duration(p.key())+duration("bonkchoy/plantfood_off");break;
            case 2:case 27:
                audio.play("Play_Plant_WallNut_Nitro");
                p.hp=seeds[p.k].hp+(p.k==27?tallShield:wallShield);break;
            case 3:
                audio.play("Play_Plant_Potato_Nitro");
                p.age=seeds[3].arm;p.growth=1;p.released=false;p.anim="plantfood_on";
                p.burst=duration(p.key())+duration("potatomine/plantfood")+duration("potatomine/plantfood_off");break;
            case 12:spikeweedFood(p);break;
            case 4:case 6:case 9:case 10:
                if(p.k==4||p.k==6)audio.play(p.k==4?"Play_Plant_CabbagePult_Nitro":"Play_Plant_KernelPult_Nitro");
                if(p.k==9)audio.play("Play_IcebergLettuce_Freeze_PF");
                if(p.k==10)p.heat=pepperPFDelay;
                p.released=false;p.burst=duration(p.key());p.growth=0;break;
        }
    }
    // Plant Food duplicates use the same board restrictions as a seed packet.
    bool openTile(int c,int r,int k){
        if(!row(r)||c<0||c>=9)return false;
        if(k==65&&!fallen[c][r])return false;
        if(k==69&&(world!=9||!hasDino(r)))return false;
        if(world==7&&(!darkTile(c,r,k)||darkBlocked(c,r,k)))return false;
        if(world==8||world==11)if(auto g=stone(c,r);g&&g->kind==8)return false;
        if(world==9&&stage().boss&&darkBlocked(c,r,k))return false;
        for(auto& t:tilesOnBoard)if(t.c==c&&t.r==r&&t.id=="mold")return false;
        auto& s=stage();
        if(s.boss&&(boss.dying||c>=9-boss.script->grid.reserved||(boss.inLane(r)&&abs(cx(c)-boss.x)<cw*.6)))return false;
        if((world==4||world==11)&&iceSlider(c,r))return false;
        if(world==11&&isOctopus(c,r))return false;
        if(world==10){
            if(k>=79&&k<=83)return c<s.foul;
            if(isOctopus(c,r))return false;
            if(k==15){
                auto host=at(c,r);
                return c>=9-highTide&&!pad(c,r)&&!stone(c,r)&&(!host||!noPad[host->k]);
            }
            if(k==75)return water(c)&&!pad(c,r)&&!at(c,r)&&!stone(c,r);
            if(pad(c,r)&&noPad[k])return false;
        }
        if(k==54||k==56||k==57||k==91)return canPlaceLink(c,r,k);
        if(k==44)return !stone(c,r)&&none_of(tilesOnBoard.begin(),tilesOnBoard.end(),[&](auto& t){return t.c==c&&t.r==r;})
            &&none_of(effects.begin(),effects.end(),[&](auto& e){return e.id=="goldleaf/attack"&&e.x==cx(c)&&e.y==cy(r)+plantBase;});
        if(k==28)return canThaw(c,r);
        if((world==4||world==11)&&cubeAt(c,r))return false;
        auto grave=stone(c,r);
        if(bool(grave)!=(k==11)||(world==2&&c>=5))return false;
        if(grave&&(grave->kind>2||(world!=0&&world!=1&&world!=7&&world!=11)))return false;
        if(auto p=at(c,r)){
            if(k==61&&newCelery)return false;
            if(k!=p->k||p->ice>0||p->burst>0)return false;
            if(k==24)return p->growth<4;
            if(k==30||k==85)return p->growth||(p->hp<seeds[k].hp&&upgrades.contains("upgrade_wallnut_firstaid"));
            return (k==2||k==27||k==42||k==52||k==59||k==61||k==63||k==68)&&p->hp<seeds[k].hp&&upgrades.contains("upgrade_wallnut_firstaid");
        }
        if(world==3||world==11){
            for(auto& t:tilesOnBoard)if(t.id=="cart"&&t.c==c&&r>=t.lo&&r<=t.hi)
                return r==t.r&&k!=15&&k!=45&&k!=78&&k!=90;
            if(s.corral)return false;
        }
        return k!=15&&(!water(c)||pad(c,r)||k==37||k==32);
    }
    static double tickPacket(double remaining){
        // Repeated subtractions can leave a fraction of a tick at zero.
        return remaining<=dt+1e-9?0.:remaining-dt;
    }
    bool canPlant(int c,int r){
        if(selected<0||selected>=int(deck.size())||age<0||cooldown[selected]>0)return false;
        int k=deck[selected];
        return (stage().belt||cost(k)<=sun)&&openTile(c,r,k);
    }
    void use(int c,int r){
        if(c<0||c>=9||!row(r)||age<0)return;
        if(inLesson()){
            if(!lessonInput(c,r))return;
        }else if(lesson!=Lesson::Off&&(lesson!=Lesson::Feed||selected!=-3||c!=2||r!=2))return;
        if(gallery){if(c==1)shootCannon(r);return;}
        if(match){matchCell(c,r);return;}
        auto p=at(c,r);
        if((p&&p->wizard)||((world==10||world==11)&&isOctopus(c,r)))return;
        if(selected==-1&&!planning&&escapeClick(c,r))return;
        if(selected==-1&&!planning&&bananaClick(c,r))return;
        if(selected==-1&&p&&p->k==49&&!planning&&p->ice<=0&&p->anim.empty()&&sun>=magPrice){
            sun-=int(magPrice);cavePose(*p,"attack");return;
        }
        if(selected==-1&&p&&p->k==20&&!planning&&p->ice<=0&&p->cool<=1e-7&&p->burst<=0){
            p->anim="attack";p->time=0;p->released=false;p->cool=seeds[p->k].lo;
            return;
        }
        if(selected==-2){
            if(!p)p=at(c,r,true);
            if(p&&p->guarded){selected=-1;return;}
            if(p){
                int quarters=planning?4:!host.gardenUpgrades?0:int(upgrades.contains("upgrade_sunshovel_lvl1"))+int(upgrades.contains("upgrade_sunshovel_lvl2"));
                sun+=p->paid*quarters/4;
                effects.push_back({water(c)?"splash/water_splash_02":"uproot/animation",cx(c),cy(r)+38});
                p->uprooted=true;p->hp=0;audio.play(water(c)?"Play_UI_Game_Shovel_Dig_Water":"dig");selected=-1;
            }
            return;
        }
        if(selected==-3){
            if(!p)p=at(c,r,true);
            if(planning||!p||food<=0||!canFeed(*p))return;
            spendFood();feed(*p);
            if(lesson==Lesson::Feed)lesson=Lesson::Volley;
            if(lesson==Lesson::Tile&&phase==Phase::Ready)setPhase(Phase::Volley);
            activateLinks(c,r);
            return;
        }
        for(auto& t:tilesOnBoard)if(t.id=="cart"&&t.c==c&&r>=t.lo&&r<=t.hi&&r!=t.r){
            if(selected==-1&&!p){
                if(auto old=at(c,t.r))old->r=r;
                t.offset+=(t.r-r)*rh;t.r=r;audio.play("Play_UI_Game_RailRoadTrack_Move");
                if(lesson==Lesson::Cart&&phase==Phase::Ready){lessonEnemy(3);setPhase(Phase::Target);}
            }
            return;
        }
        if(!canPlant(c,r))return;
        int k=deck[selected];auto& s=stage();int price=s.belt?0:cost(k);
        if(k>=79&&k<=83)bowl(k,c,r);
        else if(k==54||k==56||k==57||k==91)placeLink(c,r,k);
        else if(k==44){
            effects.push_back(Effect::plantAction(k,"attack",cx(c),r));
            for(auto& cue:citySounds)if(cue.k==44)audio.play(cue.sound);
        }
        else if(k==28)hotPotato(c,r);
        else if(p&&(k==30||k==85)){p->hp=seeds[k].hp;p->growth=0;p->time=0;p->anim.clear();}
        else if(p&&k==24){++p->growth;p->paid+=price;p->hp=seeds[k].hp;p->anim.clear();p->time=0;}
        else if(p&&(k==2||k==27||k==42||k==52||k==59||k==61||k==63||k==68))p->hp=seeds[k].hp;
        else{
            plant(c,r,k);plants.back().paid=price;
            if(s.belt&&boostedPacket(k))feed(plants.back());
        }
        sun-=price;
        if(!seeds[k].id.starts_with("tool_")){
            if(water(c)){audio.play("Play_Plant_Water");splash(c,r);}
            else{
                fx("plant",2);
                // Grave Buster's emergence already throws soil and rocks.
                if(k!=11)effects.push_back({"soil/animation",cx(c),cy(r)+38});
            }
        }
        if(s.plantLimit>=0&&plantCount()>s.plantLimit){finish(false);return;}
        if(s.sunLimit>=0&&(sunSpent+=price)>s.sunLimit){finish(false);return;}
        if(world>=5)for(auto& t:tilesOnBoard)if(t.c==c&&t.r==r&&t.id=="goldtile")goldTick(t);
        if(s.belt){
            corralWaiting=false;
            deck.erase(deck.begin()+selected);cooldown.erase(cooldown.begin()+selected);
            if(selected<beltPositions.size())beltPositions.erase(beltPositions.begin()+selected);
        }
        else if(!planning)cooldown[selected]=seeds[k].recharge*s.mult;
        selected=-1;
    }
    // LinearBurst's fire tiles and damage area have different origins.
    double snapBurst(const Plant& p,bool food,bool strike){
        double x=cx(p.c),left=food?snapFoodLeft:snapLeft,right=food?snapFoodRight:snapRight;
        BodyRect area{232+64*p.c+int(left),212+76*p.r+int(snapTop),int(right-left),int(snapHeight)};
        double damage=food?snapFoodDamage:snapDamage,goal=1500;
        if((boss.inLane(p.r-1)||boss.inLane(p.r)||boss.inLane(p.r+1))&&
            boss.x>=x+left*cw/64&&boss.meleeDistance(x)<=right*cw/64){
            goal=boss.x;
            if(strike)hitBoss(damage,food);
        }
        for(auto& e:enemies)if(abs(e.row-p.r)<=1&&e.targetable()&&e.b->id!="dark_imp_dragon"&&
            beachCanHit(e,p.k,food)&&area.overlaps(zone(e))){
            goal=min(goal,e.x);
            if(strike){e.freeze=e.chill=0;hurt(e,damage,DeathFx::Ash);}
        }
        for(auto& g:graves)if(g.hp>0&&g.c>p.c&&abs(g.r-p.r)<=1&&area.overlaps(graveZone(g))){
            goal=min(goal,cx(g.c));
            if(strike)g.hp-=damage;
        }
        return goal;
    }
    void snapTiles(const Plant& p,bool food){
        for(int r=max(0,p.r-1);r<=min(4,p.r+1);++r)if(row(r))
            for(int offset=food?1:0;offset<=(food?3:1)&&p.c+offset<9;++offset)
                effects.push_back({food?"snapFlare/animation":"breath/animation",cx(p.c+offset),cy(r),
                                   food?0:-offset*snapStep,0,0,food?snapFoodLife:snapLife,food?&snapFoodPivot:&snapPivot});
    }
    double target(const Plant& p){
        if(p.k==10)return snapBurst(p,false,false);
        double x=cx(p.c),goal=1500;
        if(boss.inLane(p.r)||(p.k==25&&(boss.inLane(p.r-1)||boss.inLane(p.r+1)))){
            double d=boss.x-x;
            if(p.k==8?boss.meleeDistance(x)<=bonkRight*cw/64:p.k==9||p.k==12?abs(d)<51:d>=-42)goal=boss.x;
        }
        for(auto& e:enemies)if(e.targetable(p.k==0||p.k==7||p.k==19||p.k==22)&&beachCanHit(e,p.k,p.burst>0)&&e.x<1240){
            if(abs(e.row-p.r)>((p.k==19||p.k==25)?1:0))continue;
            double dist=e.x-x;
            if(p.k==3||p.k==8||p.k==9||p.k==12){
                if(!triggered(p,e)||(p.k!=8&&e.airborne()))continue;
            }else if(dist< -42)continue;
            goal=min(goal,e.x);
        }
        if(goal==1500&&p.k!=3&&p.k!=8&&p.k!=9&&p.k!=12&&p.k!=25)
            for(auto& g:graves)if(g.hp>0&&abs(g.r-p.r)<=(p.k==19?1:0)&&g.c>p.c)goal=min(goal,cx(g.c));
        return goal;
    }
    void springBean(Plant& p){
        auto play=[&](string clip){p.anim=std::move(clip);p.time=0;};
        auto eligible=[](const Enemy& e){
            return !e.cube&&e.targetable()&&!e.airborne()&&e.b->id!="cannon"&&e.b->id!="beach_fisherman"&&e.x<=1290;
        };
        auto toss=[](Enemy& e){e.bounce=beanKnockbackTime;e.eating=false;};
        if(p.burst>0){
            if(!p.released&&p.time>=beanImpact){
                for(auto& e:enemies)if(eligible(e))toss(e);
                p.released=true;
            }
            p.burst-=dt;
            if(p.burst<=0){play("");p.cool=0;}
            return;
        }
        if(p.anim=="attack2"){
            if(p.time>=duration(p.key())){play("recover");p.cool=beanAttackRecoveryTime;}
            return;
        }
        if(p.anim=="recover"){
            if(p.cool<=duration("springbean/recover2"))play("recover2");
            return;
        }
        if(p.anim=="recover2"){
            if(p.time>=duration(p.key()))play("");
            return;
        }
        if(p.anim=="attack"){
            if(p.time>=duration(p.key()))play("idle3");
            return;
        }
        bool nearby=false;
        for(auto& e:enemies)if(e.row==p.r&&eligible(e)&&e.b->id!="dino_bully"){
            double dx=(hitX(e)-cx(p.c))*64/cw;
            if(dx+e.b->hit.w*.5<beanArmLeft||dx-e.b->hit.w*.5>beanArmRight)continue;
            nearby=true;
            if(p.anim=="idle3"&&triggered(p,e)){
                play("attack2");toss(e);audio.play("Play_SpringBean_Activate");return;
            }
        }
        if(nearby&&p.anim.empty())play("attack");
        else if(!nearby&&!p.anim.empty())play("");
    }
    void fire(Plant& p,bool boost=false){
        double x=cx(p.c),y=cy(p.r);int k=p.k;auto& s=seeds[k];
        if(k==25){
            audio.play("Play_LightningReed_Fire");
            chains.push_back({x,y-33,p.r});
            return;
        }
        if(k==19){
            int turn=(5*p.growth)%160;
            double angle=min(turn,160-turn)*3.141592653589793/180.;
            for(int side:{-1,0,1})if(boost||row(p.r+side)){
                double start=y-8+(boost?0:side*25*rh/76);
                Shot q{k,p.r,x+20,start,x+20,start,0,s.speed*cw/64,s.damage,0};
                q.boost=boost;
                if(boost&&side)q.speed*=cos(angle);
                q.vy=side*rh/76*(boost?s.speed*sin(angle):200.);
                shots.push_back(q);
            }
            if(!boost)fx("shoot",2);
            return;
        }
        if(k==20){
            double start=x+s.dx*cw/64,py=shotY(p.r,s.dy);
            double speed=boost?coconut.foodSpeed:roll(s.speed,coconut.maxSpeed);
            Shot q{k,p.r,start,py,start,py,leftX+(coconut.explodeX-200)*cw/64,speed*cw/64,s.damage,0};
            q.boost=boost;shots.push_back(q);
            audio.play(boost?"Play_CoconutCannon_PF_Fire":"Play_Coconut_Cannon_Fire");
            return;
        }
        if(k==16){produceSun(p,int(twinSun));produceSun(p,int(twinSun),true);return;}
        if(k==4||k==6||k==17||k==26){firePult(p);return;}
        if(k==1){produceSun(p,int(sunflowerSun));return;}
        if(k==11){
            if(auto g=stone(p.c,p.r)){g->hp=0;g->eaten=true;}
            p.hp=0;
            effects.push_back({"busterDirt/idle",x,y,0,0,0,graveDirtFade});
            return;
        }
        if(k==8){
            // One fist connects on each use_special marker. Respect the side
            // chosen at the start of this swing, even if a closer walker arrives.
            bool back=p.anim=="attack2";
            Enemy* hit=nullptr;
            for(auto& e:enemies)if(e.targetable()&&e.row==p.r&&beachCanHit(e,k,false)){
                double d=e.x-x;
                if((d<0)!=back||!triggered(p,e))continue;
                if(!hit||abs(d)<abs(hit->x-x))hit=&e;
            }
            if(!back&&boss.inLane(p.r)&&boss.meleeDistance(x)<=bonkRight*cw/64&&
               (!hit||boss.meleeDistance(x)<hit->x-x))hitBoss(s.damage);
            else if(hit)hurt(*hit,s.damage);
            audio.play("Play_Plant_BonkChoy_Impact_Final");return;
        }
        if(k==9){
            // The normal enemy action freezes a single walker. Only Plant Food
            // affects the whole board. Let the attack finish after use_action.
            Enemy* hit=nullptr;
            for(auto& e:enemies)if(e.row==p.r&&e.targetable()&&!e.airborne()&&beachCanHit(e,k,false)&&
                triggered(p,e)&&(!hit||e.x<hit->x))hit=&e;
            if(hit)freezeLettuce(*hit,icebergFreeze);
            else if(boss.inLane(p.r)&&abs(boss.x-x)<51)boss.chill=boss.rule().chill;
            audio.play("Play_IcebergLettuce_Freeze");return;
        }
        if(k==10){
            audio.play("Play_SnapDragon");snapTiles(p,false);snapBurst(p,false,true);return;
        }
        if(k==3||k==12){
            if(k==12&&boss.inLane(p.r)&&abs(boss.x-x)<51)hitBoss(s.damage);
            for(auto& e:enemies)if(e.targetable()&&e.row==p.r&&!e.airborne()&&
                (k==3?abs(e.x-x)<mineRadius*cw:triggered(p,e)))hurt(e,k==3?mineDamage:s.damage);
            if(k==3){effects.push_back({"boom/animation",x,y});audio.play("mine");p.hp=0;}
            return;
        }
        double from=x+s.dx*cw/64,py=shotY(p.r,s.dy);
        Shot q{k,p.r,from,py,from,py,0,s.speed*cw/64,s.damage,0};
        if(k==22&&p.anim=="attack3"){splitRear(p);return;}
        shots.push_back(q);
        if(k==7&&!boost){q.wait=.13;shots.push_back(q);}
        if(k==5)shotSound("Play_Plant_Bloomerange_Attack");
        else if(!boost||soundPick(4)==0)fx("shoot",2);
    }
    void splitRear(const Plant& p){
        auto& s=seeds[p.k];
        double x=cx(p.c)-s.dx*cw/64,y=shotY(p.r,s.dy);
        for(double from:{x,x+40*cw/64})
            shots.push_back({p.k,p.r,from,y,from,y,0,-s.speed*cw/64,s.damage,0});
        fx("shoot",2);
    }
    void fireGiant(const Plant& p){
        bool rear=p.k==22;
        audio.play("Play_Repeater_Cannon_Fire");
        double x=cx(p.c)+(rear?rearGiantX:frontGiantX)*cw/64,y=shotY(p.r,rear?rearGiantY:frontGiantY);
        shots.push_back({p.k,p.r,x,y,x,y,0,(rear?-1:1)*giantSpeed*cw/64,giantDamage,0});
    }
    void peaStream(Plant& p,int count,double seconds,int dir=1){
        // 0x13ac4a8 emits only the rounds due. The vertical offsets combine
        // lane motion (+5) and projectile height (-10) on the projected lawn.
        int& fired=dir>0?p.growth:p.rearShots;
        int due=min(count,int((p.time+1e-8)*count/seconds));
        auto& s=seeds[p.k];
        double x=cx(p.c)+dir*s.dx*cw/64;
        while(fired<due){
            double y=shotY(p.r,s.dy+15*sin(10.*fired++));
            double vx=dir*s.speed*cw/64*uniform_real_distribution<double>(1.,1.7)(attackRng);
            shots.push_back({p.k,p.r,x,y,x,y,0,vx,s.damage,0});
        }
    }
    void earlyFood(Plant& p){
        double x=cx(p.c),y=cy(p.r);
        auto& s=seeds[p.k];
        if(p.k==0||p.k==7||p.k==22){
            if(p.anim=="plantfood2"||p.anim=="attack3"){
                if(!p.released&&p.time+1e-7>=lookup(p.key())->release()){
                    fireGiant(p);p.released=true;
                }
                return;
            }
            if(p.k==22){
                peaStream(p,splitFront,splitDuration);
                peaStream(p,splitBack,splitDuration,-1);
            }else peaStream(p,s.rapid,p.k==0?peashooterBurst:repeaterBurst);
            if(p.k!=0&&p.burst<=1e-7){
                p.anim=p.k==7?"plantfood2":"attack3";
                p.released=false;p.time=0;p.burst=duration(p.key());
            }
        }else if(p.k==1||p.k==16){
            auto times=p.k==1?singleSunTimes:twinSunTimes;
            while(p.growth<s.suns&&p.time+1e-7>=times[p.growth]){
                produceSun(p,int(p.k==1?sunflowerSun:twinSun),p.k==16&&p.growth%2);
                ++p.growth;
            }
        }else if(p.k==5&&p.interval<=1e-7&&p.growth<s.rapid){
            for(int direction:{-1,1}){
                Shot q{5,p.r,x,y-10,x,y-10,0,direction*s.speed*cw/64,s.damage,0};
                q.boost=true;shots.push_back(q);
                q.speed=0;q.vy=direction*s.speed*rh/76;shots.push_back(q);
            }
            ++p.growth;p.interval+=1./30;
        }else if(p.k==8&&p.interval<=1e-7&&p.growth<30){
            ++p.growth;p.interval+=bonkFoodInterval;
            BodyRect reach{232+64*p.c+int(bonkFoodLeft),212+76*p.r+int(bonkFoodTop),
                           int(bonkFoodRight-bonkFoodLeft),int(bonkFoodHeight)};
            bool hit=(boss.inLane(p.r-1)||boss.inLane(p.r)||boss.inLane(p.r+1))&&
                     boss.meleeDistance(x)<=bonkFoodRight*cw/64;
            bool defeated=false;
            if(hit)hitBoss(bonkFoodDamage,true);
            for(auto& e:enemies)if(e.targetable()&&abs(e.row-p.r)<=1&&beachCanHit(e,p.k,true)&&reach.overlaps(zone(e))){
                hurt(e,bonkFoodDamage);hit=true;defeated|=e.hp<=0;
            }
            for(auto& g:graves)if(g.hp>0&&abs(g.r-p.r)<=1&&reach.overlaps(graveZone(g))){
                g.hp-=bonkFoodDamage;hit=true;defeated|=g.hp<=0;
            }
            if(!defeated){
                audio.play("Play_Plant_BonkChoy_Nitro");
                if(hit)audio.play("Play_Plant_BonkChoy_Impact_Nitro");
            }
        }else if(!p.released&&(p.k==4||p.k==6||p.k==9||p.k==10)&&p.time+1e-7>=lookup(p.key())->release()){
            p.released=true;
            if(p.k==9){
                if(boss.vulnerable())boss.chill=boss.rule().chill;
                for(auto& e:enemies)if(e.targetable()&&e.x<=1290)freezeLettuce(e,icebergFreezeFood);
            }else if(p.k==10){
                audio.play("Play_Plant_SnapDragon_Nitro_Fire");snapTiles(p,true);
            }else foodVolley(p);
        }
        // Snapdragon's PAM separates use_action on frame 44 from deal_damage on 65.
        if(p.k==10){
            auto due=[&](double time){return p.time+1e-7>=time&&p.time-dt+1e-7<time;};
            if(due(snapStartTime))audio.play("Play_Plant_SnapDragon_Nitro_Start");
            if(due(snapFlapTime))audio.play("Play_Plant_SnapDragon_Nitro_Flap");
            if(due(snapFoodImpact))snapBurst(p,true,true);
        }
    }
    // Keep idle takes out of the attack state machine and spawn RNG. Some
    // variants have different lengths, so switch only on a full PAM loop.
    static int weightedIdle(int k,unsigned n){
        auto& w=idleWeights[k];
        n%=w[0]+w[1]+w[2];
        return int(n>=w[0])+int(n>=w[0]+w[1]);
    }
    static unsigned idleRoll(const Plant& p){
        unsigned n=unsigned(round(p.age/dt))+unsigned(17*p.c+41*p.r+7*p.k);
        n=(n^(n>>16))*0x7feb352du;
        return n^(n>>15);
    }
    // Some PlantAnimRig classes supply their own weights outside the RTON.
    // The last-played selector excludes that take before rolling the next.
    static int idleChoice(int k,int count,int last,unsigned n){
        if(count<=1)return 0;
        if(idleWeights[k][0])return weightedIdle(k,n);
        array<int,4> w={1,1,1,1};
        switch(k){
            case 8:w={10,5,20};break;      // Bonk Choy
            case 18:case 20:w={10,5,1};break;
            case 30:w={20,10,5};break;
            case 40:w={20,10};break;
            case 46:w={80,20};break;
            case 48:w={65,35};break;
            case 49:w={15,3,5};break;
            case 53:w={10,2};break;
            case 74:w={49,47,3,1};break;
        }
        if((k==8||k==18||k==20||k==30||k==40)&&last>=0&&last<count)w[last]=0;
        unsigned total=0;
        for(int i=0;i<count;++i)total+=w[i];
        n%=total;
        for(int i=0;i<count;++i){
            if(n<unsigned(w[i]))return i;
            n-=w[i];
        }
        return 0;
    }
    void animateIdle(Plant& p){
        int k=p.k;
        if(k>=68||k==14||k==15||k==23||k==24||k==37||k==60||k==62||k==65)return;
        if(!p.anim.empty()||p.time<0){
            p.idleBase.clear();p.idleTake=0;p.idleUntil=p.idleBegan=0;return;
        }
        // Damage, charge and growth can switch the family mid-loop.
        bool variable=k==2||k==3||k==13||k==20||k==27||k==30||k==40||k==42||k==46||k==52||k==59||k==63||k==66||k==67;
        if(!variable&&p.time+1e-7<p.idleUntil)return;
        string id=p.key();
        if(id!=p.idleBase){
            p.idleBegan=p.idleBase.empty()?0:p.time;
            p.idleBase=id;p.idleTake=0;p.idleCount=1;
            // Spring Bean's third idle is armed. Citron's second is a charge state.
            int limit=k==18?2:k==38?1:4;
            if(id.find("/idle")!=string::npos)while(p.idleCount<limit){
                string next=id;
                p.idleVariant(next,p.idleCount);
                if(!tracks.contains(next))break;
                ++p.idleCount;
            }
        }else{
            if(p.time+1e-7<p.idleUntil)return;
            p.idleBegan=p.idleUntil;
            p.idleTake=idleChoice(k,p.idleCount,p.idleTake,idleRoll(p));
            p.idleLabel(id);
        }
        p.idleUntil=p.idleBegan+duration(id);
    }
    void grow(Plant& p){
        if(p.lovestruck&&p.burst<=0)return;
        if(p.wizard){growSheep(p);return;}
        if(p.toss>0){p.toss=max(0.,p.toss-dt);p.time+=dt;return;}
        if(p.hp<=0||p.ice>0)return;
        if(p.frost&&int(round(age/dt))%2)return;
        p.age+=dt;p.time+=dt;p.cool-=dt;
        animateIdle(p);
        if(warmPlant(p))warmingPulse(p);
        // Chomper uses the same field for digestion. Pause attack scans while chewing.
        if(!timedShot[p.k]||(p.k==74&&p.anim.starts_with("special"))){growActive(p);return;}
        bool powered=p.burst>0;
        // Android polls on the first tick past the deadline and schedules the
        // next scan even when there is nothing to hit. Keep PAM release separate.
        if(abs(p.cool)<1e-9)p.cool=1e-6;
        bool due=!powered&&p.cool<0;
        double next=due?shotDelay(p.k,false):0;
        growActive(p);
        if(powered&&p.burst<=0)p.cool=shotDelay(p.k,true);
        else if(due&&p.cool<=0)p.cool=next;
    }
    void growActive(Plant& p){
        if(p.k==15){growPad(p);return;}
        if(p.k>=84){todayGrow(p);return;}
        if(p.k>=74||p.k==37){beachGrow(p);return;}
        if(p.k==14||p.k>=68){jurassicGrow(p);return;}
        if(p.k>=60){neonGrow(p);return;}
        if(darkPlant(p)){darkGrow(p);return;}
        if(p.k>=50){futureGrow(p);return;}
        if(p.k>=40){cityGrow(p);return;}
        if(p.k>=28){iceGrow(p);return;}
        if(p.k==11){
            // GraveEatTime starts after the opening pounce, with the first bite.
            if(p.anim=="attack1"&&p.time+1e-7>=graveEatTime){fire(p);return;}
            if(p.anim=="attack"&&p.time+1e-7>=duration("gravebuster/attack")){
                p.anim="attack1";p.time=0;
            }
            return;
        }
        if(p.k==21){
            if(p.time<duration(p.key()))return;
            double x=cx(p.c),y=cy(p.r),damage=seeds[p.k].damage;
            for(auto& e:enemies)if(e.targetable()&&abs(e.row-p.r)<=1&&abs(e.x-x)<=1.5*cw)hurt(e,damage,DeathFx::Ash);
            if(boss.vulnerable()&&abs(boss.x-x)<=1.5*cw&&
               (boss.covers(p.r)||boss.covers(p.r-1)||boss.covers(p.r+1)))hitBoss(damage);
            for(auto& g:graves)if(abs(g.c-p.c)<=1&&abs(g.r-p.r)<=1)g.hp-=damage;
            effects.push_back({"cherryRear/explosion",x,y});
            effects.push_back({"cherryTop/explosion",x,y});
            audio.play("Play_CherryBomb");p.hp=0;return;
        }
        if(p.k==18){springBean(p);return;}
        if(p.k==23){chiliBean(p);return;}
        if(p.k==3&&p.burst>0){
            auto track=lookup(p.key());
            if(p.anim=="plantfood"&&!p.released&&p.time+1e-7>=track->release()){
                newMines+=2;p.released=true;
            }
            if(p.time+1e-7>=track->duration()){
                p.time=0;
                if(p.anim=="plantfood_on")p.anim="plantfood";
                else if(p.anim=="plantfood")p.anim="plantfood_off";
                else{audio.play("Play_Plant_Potato_Nitro_End");p.anim.clear();p.burst=0;}
            }
            return;
        }
        if(p.k==24&&!p.anim.empty())podVolley(p);
        if(p.burst>0){
            p.burst-=dt;p.interval-=dt;
            if(p.k==12)spikeweedPull(p);
            if(p.k==25&&!p.released&&p.time>=lookup(p.key())->release()){
                clouds.push_back({cx(p.c),cy(p.r)-95});
                audio.play("Play_Plant_LightningReed_Nitro_Storm");p.released=true;
            }
            if(p.k==19&&p.time+1e-7>=(p.growth+1)*.06){++p.growth;fire(p,true);}
            if(p.k==20&&!p.released){
                auto track=lookup(p.key());
                if(!track||p.time>=track->release()){fire(p,true);p.released=true;}
            }
            if(p.k==17||p.k==26){
                auto releases=p.k==17?melonReleases:winterReleases;
                int count=int(p.k==17?std::size(melonReleases):std::size(winterReleases));
                if(p.growth<count&&p.time+1e-7>=releases[p.growth]){
                    foodVolley(p,count-p.growth);
                    ++p.growth;
                }
            }
            if(p.k<=10||p.k==16||p.k==22)earlyFood(p);
            if(p.burst>1e-7)return;
            if(p.k==1||p.k==16)p.cool=firstSun(p.k);
            if(p.k==5)audio.play("Play_Plant_Bloomerange_Nitro_LP_End");
            if(p.k==9)p.hp=0;
            p.burst=0;
            p.anim.clear();p.time=0;
            if(timedShot[p.k])return;
        }
        if(!p.anim.empty()){
            auto track=lookup(p.key());
            if(!p.released&&(!track||p.time+1e-7>=track->release())){fire(p);p.released=true;}
            if(p.k==22&&p.anim=="attack2"&&p.time+1e-7>=splitRearRelease&&p.time-dt+1e-7<splitRearRelease)
                splitRear(p);
            if(!track||p.time+1e-7>=track->duration()){
                if(p.k==9&&p.anim=="attack")p.hp=0;
                p.anim.clear();p.time=0;
            }
            else if(!timedShot[p.k]||p.cool>0)return;
        }
        if(p.k==20){
            if(p.cool>0&&p.cool<=duration("coconutcannon/recover2")){
                p.anim="recover2";p.time=duration(p.key())-p.cool;p.released=true;
            }
            return;
        }
        if(p.k==3&&p.growth==0&&p.age+duration("potatomine/recover")>=seeds[3].arm){
            groundBurst(p.c,p.r);
            p.growth=1;p.anim="recover";p.time=0;p.released=true;return;
        }
        if(p.k==2||p.k==27||p.k==15||p.cool>1e-7||p.age+1e-7<seeds[p.k].arm||p.hp<=0)return;
        bool producer=p.k==1||p.k==16;
        bool back=p.k==22&&any_of(enemies.begin(),enemies.end(),[&](auto& e){
            return e.row==p.r&&e.targetable(true)&&e.x<cx(p.c);
        });
        bool front=!producer&&target(p)!=1500;
        if(!producer&&!front&&!back)return;
        auto& s=seeds[p.k];p.time=0;p.released=false;
        if(!timedShot[p.k])p.cool=p.k==8?0:roll(s.lo,s.hi);
        p.anim=producer?"special":p.k==6&&roll(0,1)<butterChance?"attack2":"attack";
        if(p.k==24){if(p.growth)p.anim+=to_string(p.growth+1);p.released=true;}
        if(back)p.anim=front?"attack2":"attack3";
        if(p.k==8&&target(p)<cx(p.c))p.anim="attack2";
    }
    static ShotBounds projectileBounds(const Shot& q){
        ShotBounds b{};
        if((q.k==7||q.k==22)&&q.damage==giantDamage)b=giantBounds;
        else if(q.k==24&&q.boost)b=podBounds;
        else if(q.k==66&&q.boost)b=needleBounds;
        else if(unsigned(q.k)<std::size(shotBounds))b=shotBounds[q.k];
        return {b.left*cw/64,b.right*cw/64,b.top*rh/76,b.bottom*rh/76};
    }
    static bool crossesHeight(const Shot& q,ShotBounds b,const Enemy& e){
        if(!b.top&&!b.bottom)return true;
        auto box=zone(e);
        return q.y+b.bottom>=viewY(box.y)&&q.y-b.top<=viewY(box.y+box.h);
    }
    bool coconutFlight(Shot& q,double prev){
        auto bounds=projectileBounds(q);
        Enemy* first=nullptr;
        Grave* stoneHit=nullptr;
        int pushed=0;
        for(auto& e:enemies)if(e.targetable()&&(gallery?abs(flyY(e)-cy(q.r))<=rh*.5:e.row==q.r)&&
                hitX(e)>=prev-bounds.left-halfHit(e)&&hitX(e)<=q.x+bounds.right+halfHit(e)&&(gallery||crossesHeight(q,bounds,e))){
            if(q.boost){e.x=q.x+20;e.eating=false;++pushed;}
            else if(!first||e.x<first->x)first=&e;
        }
        double x=first?first->x:1e6;
        if(q.boost){
            q.speed=coconut.foodSpeed*cw/64*(1-(1-coconut.minScale)*min(1.,pushed/coconut.pushCount));
            if(q.x>=q.goal)x=q.x;
        }else{
            for(auto& g:graves)if(g.hp>0&&g.r==q.r&&cx(g.c)>=prev-30-bounds.left&&cx(g.c)<=q.x+30+bounds.right&&cx(g.c)<x){
                stoneHit=&g;x=cx(g.c);
            }
        }
        bool direct=boss.inLane(q.r)&&boss.x>=prev-boss.halfWidth()-bounds.left&&boss.x<=q.x+boss.halfWidth()+bounds.right&&boss.x<x;
        if((world==7||world==11)&&!direct&&!stoneHit&&first&&juggleCatch(q,*first))return false;
        if(direct)x=boss.x;
        if(x>1400)return q.x>1370;
        double splash=q.boost?coconut.foodSplash:coconut.splash;
        if(direct)hitBoss(q.boost?splash:q.damage);
        int hits=0;
        for(auto& e:enemies)if(e.targetable()&&abs(e.x-x)<=1.5*cw&&
                (gallery?abs(flyY(e)-cy(q.r))<=1.5*rh:abs(e.row-q.r)<=1)){
            hurt(e,!direct&&!stoneHit&&first==&e?q.damage:splash);
            if(e.dead)++hits;
        }
        if(gallery)awardCannon(hits,x,cy(q.r));
        for(auto& g:graves)if(abs(g.r-q.r)<=1&&abs(cx(g.c)-x)<=1.5*cw)
            g.hp-=!direct&&stoneHit==&g?q.damage:splash;
        projectileHit(q,x);return true;
    }
    // A projectile gets its own scale and spin once per flight. Drawing another
    // frame must never change the next lane, sun delay or zombie selection.
    minstd_rand visualRng{random_device{}()};
    double sampleShot(ShotRange r){
        return r.lo==r.hi?r.lo:r.lo+(r.hi-r.lo)*generate_canonical<double,32>(visualRng);
    }
    void turnShot(Shot& q){
        if(!q.size){
            const auto& a=q.art();
            q.size=float(sampleShot(a.scale));
            q.angle=float(sampleShot(a.rotation));
            q.spin=float(sampleShot(a.spin));
        }
        q.angle+=float(dt)*q.spin;
    }
    void drawShot(const Shot& q){
        float x=float(q.x),y=float(q.y),size=q.size?q.size:1;
        if(q.butter){
            const auto& tile=tiles[images.at("butter")];
            spin("butter",x,y,max(tile.w,tile.h)*lawnScale*size,q.angle*57.29578f,1);
            return;
        }
        auto save=screen;
        bool flip=q.speed<0&&!q.lob&&q.k!=4&&q.k!=6;
        if(flip||q.angle){
            auto anchor=D2D1::Point2F(x,y);
            screen=D2D1::Matrix3x2F::Scale(flip?-1.f:1.f,1.f,anchor)*
                D2D1::Matrix3x2F::Rotation(q.angle*57.29578f,anchor)*save;
        }
        auto& a=q.art();
        auto clip=q.k==20&&q.boost?"POPANIM_EFFECTS_T_COCONUT_PROJECTILE_EXPLOSION/coconut_projectile_plantfood":a.flight;
        lawnPose(a.pivot,clip,q.animAge,x,y,size);
        if(flip||q.angle){screen=save;rt->SetTransform(screen);}
    }
    map<string_view,double> impactUntil;
    bool shotSound(const char* cue,double throttle=0){
        if(!*cue)return false;
        auto [i,first]=impactUntil.try_emplace(cue);
        if(!first&&age<=i->second+1e-8)return false;
        i->second=age+throttle;
        audio.play(cue);
        return true;
    }
    bool impactSound(const ShotArt& a){return shotSound(a.cue,a.throttle);}
    void impactFx(const ShotImpact& hit,string clip,double x,double y){
        effects.push_back({std::move(clip),x+sampleShot(hit.dx)*cw/64,y+sampleShot(hit.dy)*rh/76});
        if(*hit.cue)shotSound(hit.cue,hit.throttle);
    }
    void projectileHit(const Shot& q,double x,const Enemy* struck=nullptr){
        if(q.k==40)return impactFx(hitStingerDefault,"stingHit/animation",x,q.y);
        if(q.k==46)return impactFx(hitPuffSporeDefault,"puffHit/animation",x,q.y);
        if(q.k==49)return impactFx(hitMagnifyingGrassPoweredShot,"magHit/animation",x,q.y);
        // The powered cannonball shoves targets until its scripted detonation.
        auto& a=q.k==20?artCannonballDefault:q.art();
        bool armor=struck&&struck->armor>0&&(struck->b->gear||struck->b->id=="pharaoh");
        // The sarcophagus chooses its hit or break sample after blocking damage.
        if(!armor||struck->b->id!="pharaoh"){
            if(armor&&struck->b->id=="poncho")
                audio.play(struck->gear()==4?"Play_PonchoZombie_ImpactPoncho":"Play_Zomb_WildWest_Poncho_Impact_Metal");
            else if(armor&&string_view(a.cue)=="Play_Splat")fx(struck->b->gear==1?"cone":"bucket",2);
            else impactSound(a);
        }
        double y=q.y;
        if(a.feet&&struck){x=struck->x;y=cy(struck->row)+zombieBase;}
        effects.push_back({a.hit,x+sampleShot(a.dx)*cw/64,y+sampleShot(a.dy)*rh/76});
    }
    bool bloomVolley(Shot& q){
        bool vertical=q.vy!=0;
        double& velocity=vertical?q.vy:q.speed;
        double& pos=vertical?q.y:q.x;
        double start=vertical?q.startY:q.origin;
        pos+=velocity*dt;
        if(q.flight&&((pos-start)*velocity>=0))return true;
        if(vertical)q.r=clamp(int(floor((q.y+10-topY)/rh)),0,4);
        auto contact=[&](double x){return abs(q.x-x)<30&&abs(q.y+10-cy(q.r))<30;};
        auto bounds=projectileBounds(q);
        for(auto& e:enemies)if(e.targetable()&&e.row==q.r&&!q.hits.contains(e.number)&&
                abs(q.x-hitX(e))<=halfHit(e)+bounds.right&&crossesHeight(q,bounds,e)){
            if((world==7||world==11)&&juggleCatch(q,e))return false;
            if(lostBlocked(e,false))return true;
            q.hits.insert(e.number);projectileHit(q,q.x,&e);hurt(e,q.damage);
        }
        for(auto& g:graves)if(g.hp>0&&g.r==q.r&&contact(cx(g.c))&&q.hits.insert(-1-g.r*9-g.c).second){
            g.hp-=q.damage;projectileHit(q,q.x);
        }
        if(boss.inLane(q.r)&&abs(q.x-boss.x)<=boss.halfWidth()&&q.hits.insert(0).second){
            hitBoss(q.damage,true);projectileHit(q,q.x);
        }
        if(!q.flight&&(vertical?(pos<topY-10||pos>topY+5*rh-10):(pos<leftX||pos>1240))){
            velocity=-velocity;q.flight=1;q.wait=bloomPause;q.hits.clear();
        }
        return false;
    }
    bool travel(Shot& q){
        if(q.k==-80)return sonicTravel(q);
        if(q.k>=0&&q.k<28&&q.wait<=0)turnShot(q);
        if(q.jester)return juggleTravel(q);
        if(q.wait>0){q.wait-=dt;return false;}
        q.animAge+=dt;
        if(q.k==66&&!q.damage)return todayNeedle(q);
        if(q.k>=84&&q.k<=90)return todayTravel(q);
        if((q.k>=76&&q.k<=83)||q.k==37)return beachTravel(q);
        if(q.reflected){
            double f=min(1.,(q.flight+=dt)/lostProjectileBounceTime);
            q.x=q.origin-f*lostProjectileBounceDistance*.64;
            q.y=q.startY+130*f-4*f*(1-f)*lostProjectileBounceHeight*.64;
            return f>=1;
        }
        if(q.k==72)return grapeTravel(q);
        if(q.k==5&&q.boost)return bloomVolley(q);
        if(q.k==60)return beetWave(q);
        if(q.k==67)return blueTravel(q);
        if(q.k==66)q.flight+=dt;
        if(q.k==50)return laserTravel(q);
        if(q.k==55)return starTravel(q);
        if(q.k==39&&q.goal<0)return pullMetal(q);
        if(q.k==41)return akeeTravel(q);
        if(q.k==46&&!q.boost&&q.x-q.origin>puffRange*cw/64)return true;
        if(q.k>=28&&q.k<40)return iceTravel(q);
        if(q.lob)return pultFlight(q);
        double prev=q.x;q.x+=q.speed*dt;
        if(q.k==20)return coconutFlight(q,prev);
        if(q.k==19&&q.vy!=0){
            double next=q.boost?q.vy:copysign(max(0.,abs(q.vy)-350*rh/76*dt),q.vy);
            q.y+=(q.vy+next)*.5*dt;q.vy=next;
            q.r=int(floor((q.y+8-topY)/rh));
            if(!row(q.r))return true;
        }
        bool arc=q.k==64;
        if((world==6||world==11)&&!arc&&shieldHit(q,prev))return true;
        if(arc){
            double f=min(1.,(q.flight+=dt)/q.vy),height=sporeFlight[q.boost].height*.64;
            q.y=q.startY+((cy(q.r)-25)-q.startY)*f-4*f*(1-f)*height;
            if(f<1)return false;
            q.x=q.goal;
        }
        bool boom=q.k==5;
        if(boom&&q.speed<0)q.x=max(q.origin,q.x);
        double closest=1e6;Enemy* zombie=nullptr;Grave* grave=nullptr;
        auto bounds=projectileBounds(q);
        auto contact=[&](double x,double width){
            if(arc)return q.goal>=x-width-bounds.right&&q.goal<=x+width+bounds.left?abs(x-q.goal):1e7;
            // Sort by first contact with the leading edge, including return flights.
            if(x+width<min(prev,q.x)-bounds.left||x-width>max(prev,q.x)+bounds.right)return 1e7;
            return max(0.,(q.speed>0?x-prev-bounds.right:prev-x-bounds.left)-width);
        };
        for(auto& e:enemies)if(e.targetable(true)&&beachCanHit(e,q.k,q.boost)&&e.row==q.r&&!q.hits.count(e.number)){
            double d=contact(hitX(e),halfHit(e));
            if(d<closest&&(arc||crossesHeight(q,bounds,e))){closest=d;zombie=&e;}
        }
        for(auto& g:graves)if(g.hp>0&&g.r==q.r&&!q.hits.count(-1-g.c)){
            auto box=graveZone(g);
            double d=contact(viewX(box.midX()),box.w*cw/128);
            if(d<closest){closest=d;grave=&g;}
        }
        if(boss.inLane(q.r)&&!q.hits.contains(0)){
            double d=contact(boss.x,boss.halfWidth());
            if(d<closest){
                if(q.butter)boss.chill=boss.rule().chill;
                hitBoss(q.damage,q.boost);q.hits.insert(0);
                if(q.k==14)return primalImpact(q,boss.x-42,nullptr);
                if(q.k==64||q.k==66)return neonImpact(q,boss.x-42,nullptr);
                projectileHit(q,arc?q.goal:prev+copysign(d,q.speed));
                if(!boom)return true;
                if(q.speed>0){q.speed=-q.speed;q.wait=bloomPause;q.hits.clear();}
                return false;
            }
        }
        if(!grave&&zombie&&(world==7||world==11)&&juggleCatch(q,*zombie))return false;
        if(!grave&&zombie&&q.speed>=0&&lostBlocked(*zombie,arc)){
            if(!arc)return true;
            bounceLob(q);return false;
        }
        if(q.k==14&&(grave||zombie)){
            if(grave)grave->hp-=q.damage;
            return primalImpact(q,prev+closest,grave?nullptr:zombie);
        }
        if(grave||zombie){
            double hitX=arc?q.goal:prev+copysign(closest,q.speed);
            if(q.k!=64&&q.k!=66)projectileHit(q,hitX,grave?nullptr:zombie);
            if(grave){grave->hp-=q.damage;q.hits.insert(-1-grave->c);}
            else{
                auto& e=*zombie;
                hurt(e,q.damage);q.hits.insert(e.number);
                if(q.butter){e.freeze=max(e.freeze,butterSeconds);e.buttered=true;}
            }
            if(q.k==64||q.k==66)return neonImpact(q,hitX,grave?nullptr:zombie);
            if(!boom)return true;
        }
        if(boom&&q.speed>0&&(q.x>=1240||q.hits.size()>=3)){q.speed=-q.speed;q.wait=bloomPause;q.hits.clear();}
        return arc||q.x>1370||(q.speed<0&&q.x<=(boom?q.origin:330));
    }
    void westCues(const Enemy& e,double before){
        string_view clip=e.dead?"die":e.action.empty()?(e.eating?"eat":"walk"):string_view(e.action);
        auto play=[&](auto& cues){
            playFoeCues(cues,clip,before,e.time,!e.dead&&e.action.empty()?duration(e.key()):0);
        };
        if(e.b->id=="west_bull")play(bullCues);
        else if(e.b->id=="egypt_gargantuar")play(egyptGargCues);
        else if(e.b->id=="pirate_gargantuar")play(pirateGargCues);
        else if(e.b->id=="mummy")play(mummyCues);
        else if(e.b->id=="cowboy_gargantuar")play(gargCues);
    }
    bool westAction(Enemy& e){
        auto& id=e.b->id;
        if(id=="chicken_farmer"){
            if(!e.released&&e.hp<=westChickeningHealthPercentage*e.b->hp){
                e.released=true;e.time=0;
                e.skill=westChickeningDuration+roll(-westChickeningDurationVariance,westChickeningDurationVariance);
                audio.play("Play_ChickenAction");
            }
            if(e.released&&e.skill>0&&(e.chickTimer-=dt)<=0){
                e.chickTimer+=westChickeningInterval+roll(-westChickeningIntervalVariance,westChickeningIntervalVariance);
                ++e.impsPending;
            }
        }else if(auto rule=e.earlyGiant()){
            // The PAM labels split the wind-up from its impact or release frame.
            double prev=e.time-dt;
            if(!e.action.empty()){
                bool smash=e.action=="eat"||e.action=="smash_left";
                double total=smash?duration(id+"/eat")+duration(id+"/smash_left"):
                                   duration(id+"/fire")+duration(id+"/cannon_fire");
                e.time=prev+dt*total/(smash?rule->smashTime:rule->throwTime);
            }
            westCues(e,prev);
            if(!e.action.empty()){
                if(e.time>=duration(e.key())){
                    if(e.action=="eat"){
                        e.perform("smash_left");
                        if(auto shield=holoShield(e.x,e.x-cx(e.smashColumn)))damageHolo(*shield,rule->smashDamage);
                        else if(auto p=at(e.smashColumn,e.row);p&&p->burst<=0){
                            p->hp-=rule->smashDamage;
                            if(p->guarded&&p->hp<=0)finish(false);
                        }
                    }else if(e.action=="fire"){
                        e.perform("cannon_fire");e.released=true;++e.impsPending;
                        }else e.perform("");
                }
                return true;
            }
            if(!e.released&&e.hp<=e.b->hp*rule->threshold&&e.x>leftX+(rule->minX-200)*cw/64){
                e.perform("fire");return true;
            }
        }else if(id=="west_bull"){
            westCues(e,e.time-dt);
            if(e.released&&e.action.empty())return false;
            if(e.action.empty()){
                if(e.x>leftX+(westBullPawLocation-200)*cw/64)e.x-=westBullEnterSpeed*cw*dt;
                else{e.perform("stamp");audio.play("Play_Zomb_WildWest_Bull_Snort");}
            }else if(e.action=="run"){
                for(auto& p:plants)if(p.hp>0&&p.r==e.row&&p.k!=11&&p.k!=15&&abs(e.x-cx(p.c))<cw){
                    if(p.k==12){hurt(e,e.hp);return true;}
                    e.perform("jump back");return true;
                }
                e.x-=westBullRunSpeed*cw*dt;
            }else{
                if(e.action=="jump back"){
                    if(e.time>=jump_back_begin&&e.time<jump_back_end)e.x+=cw*dt/(jump_back_end-jump_back_begin);
                    if(!e.released&&e.time>=lookup(e.key())->release()){
                        e.released=true;++e.impsPending;audio.play("Play_Zomb_WildWest_Bull_Yell_Throw");
                    }
                }
                if(e.time>=duration(e.key())){
                    if(e.action=="stamp"){e.perform("run lead in");audio.play("Play_Zomb_WildWest_Bull_FS_Scuff");}
                    else if(e.action=="run lead in")e.perform("run");
                    else e.perform("");
                }
            }
            return true;
        }
        return false;
    }
    Plant* parrotTarget(int lane,double x){
        Plant* nearest=nullptr;
        for(auto& p:plants)if(p.r==lane&&p.hp>0&&p.k!=15&&p.burst<=0&&!p.wizard&&p.parrotHeight==0&&
            cx(p.c)<=x+1&&(!nearest||p.c>nearest->c)&&
            find(std::begin(ParrotTargetExcludeList),std::end(ParrotTargetExcludeList),seeds[p.k].id)==std::end(ParrotTargetExcludeList))
            nearest=&p;
        return nearest;
    }
    void flyParrot(Enemy& e){
        if(e.action=="carry"){
            auto p=at(e.smashColumn,e.row);
            if(p&&p->burst<=0&&p->parrotHeight==e.landing){
                if(e.time<pirate_captain_parrotPlantLiftingWaitTime)return;
                e.landing+=pirate_captain_parrotLiftSpeed*dt*cw/64;
                p->parrotHeight=e.landing;
                if(e.landing<cy(e.row)+110)return;
                p->hp=0;
                e.skill=pirate_captain_parrotReturningToCaptainWaitTime;
            }else{
                if(p)p->parrotHeight=0;
                e.skill=0;
            }
            e.perform("fly back");
        }else if(e.action.empty()){
            if(auto p=parrotTarget(e.row,e.x)){
                e.x=max(cx(p->c),e.x-e.b->speed*dt*cw);
                if(e.x==cx(p->c)){e.smashColumn=p->c;e.perform("carry");}
                return;
            }
            e.skill=0;e.perform("fly back");
        }
        if(e.skill>0)return;
        auto owner=find_if(enemies.begin(),enemies.end(),[&](auto& z){return !z.dead&&z.number==e.captain;});
        e.landing=max(0.,e.landing-pirate_captain_parrotLiftSpeed*dt*cw/64);
        double goal=owner==enemies.end()?1400.:owner->x;
        double step=e.b->speed*dt*cw;
        e.x+=clamp(goal-e.x,-step,step);
        if(abs(e.x-goal)>1||e.landing>0)return;
        if(owner!=enemies.end()){
            owner->skill=pirate_captainParrotCooldown;owner->released=false;
            owner->perform("parrot_land");
        }
        e.dead=true;e.time=duration(e.key());
    }
    void endStorm(Enemy& e){
        double foot=cy(e.row)+42;
        effects.push_back({world==4?"snowBack/outro":"stormBack/outro",e.x,foot});
        effects.push_back({world==4?"snowFront/outro":"stormFront/outro",e.x,foot});
        e.stormGoal=e.time=0;
    }
    Plant* mealTarget(const Enemy& e){
        auto& id=e.b->id;
        Plant* meal=nullptr;
        const auto mouth=zone(e,true);
        // Grave Buster is consumable (300 HP). A bite targets the plant,
        // leaving the stone and its reward intact until the chew completes.
        if(id!="piano")for(auto& p:plants)if(p.r==e.row&&p.hp>0&&p.k!=12&&p.k!=75&&p.k!=37){
            if((world==10||world==11)&&(isOctopus(p.c,p.r)||(p.k==15&&at(p.c,p.r))))continue;
            if(p.wizard)continue;
            // The lit torch reaches beyond Iceberg's trigger rectangle.
            // Step into the trap so it can fire on its own animation marker.
            if(id=="explorer"&&p.k==9&&(!e.doused||p.burst>0||p.anim=="attack"))continue;
            if((p.k==89&&p.anim=="attack")||(p.k==90&&p.anim=="unwrap")||(p.k>=84&&p.burst>0))continue;
            if(p.k==51||p.k==53||p.k==69||p.k==72||(p.k==71&&p.anim=="attack")||p.anim=="projector_idle"||p.anim=="die"||neonHidden(p))continue;
            if(p.k==43||p.k==45||(p.k==47&&p.burst>0))continue;
            if(p.k==36||p.k==28||p.k==31||p.k==33||(p.k==37&&p.anim=="special2"))continue;
            if(p.k==18&&(p.anim=="attack"||p.anim=="idle3"||p.burst>0)&&!e.airborne())continue;
            if(mouth.overlaps(plantZone(p))&&(!meal||(e.reverse?meal->c>p.c:meal->c<p.c)))meal=&p;
        }
        return meal;
    }
    void walk(Enemy& e,vector<pair<int,double>>& parrots){
        if(e.delay>0){e.delay=e.delay<=dt+1e-9?0.:e.delay-dt;return;}
        if(e.dead){
            if(e.silhouette){e.time+=dt;return;}
            if(e.origin==11||e.b->id=="west_bull_veteran")todayCues(e,e.time,e.time+dt);
            if(e.origin==6)futureCues(e,e.time,e.time+dt);
            if(e.origin==7)darkCues(e,e.time,e.time+dt);
            if(e.origin==8)neonCues(e,e.time,e.time+dt);
            if(e.origin==10)beachCues(e,e.time,e.time+dt);
            if(e.origin==9)jurassicSounds(e.key(),e.time,e.time+dt);
            if(e.origin==4)iceCues(e,e.time,e.time+dt);
            if(e.origin==5){
                lostCues(e,e.time,e.time+dt);
                if(e.b->id=="lostcity_bug"&&!e.doused&&e.time<lost_spawn_basic&&e.time+dt>=lost_spawn_basic)
                    ++e.impsPending;
            }
            if(e.time==0&&e.b->id=="cannon")audio.play("Play_Zomb_Pirate_Imp_Mvmt_Cannon_Death");
            e.time+=dt;
            if(e.earlyGiant()||e.b->id=="mummy")westCues(e,e.time-dt);
            if(e.b->id=="seagull")gullSounds(e);
            return;
        }
        if(!e.introduced){
            e.introduced=true;
            if(*e.b->idleCue)audio.play(e.b->idleCue);
            if(e.b->id=="poncho")audio.play("Play_Zomb_WildWest_Pancho_Vox");
            if(e.b->id=="swashbuckler")audio.play("Play_Swashbucklers_Swing");
        }
        if(e.flick.time>0){moveFlick(e);return;}
        if(lesson==Lesson::Banana){e.time+=dt;return;}
        if(gallery){flyGull(e);if(!e.dead&&e.flightD>=0)gullSounds(e);return;}
        if((e.poison>0||e.shrink>0)&&todayStatus(e))return;
        if(e.emerge>0){
            if(!e.fromGround&&e.emerge==.5){splash(clamp(int((e.x-leftX)/cw),0,8),e.row);audio.play("Play_Zombie_Splash");}
            e.emerge=e.emerge<=dt+1e-9?0.:e.emerge-dt;return;
        }
        if((world==9||world==11)&&dinoFlight(e))return;
        if(e.warp){warpTick(e);return;}
        if(e.garlic&&garlicTick(e))return;
        if(e.hypnotized){walkAlly(e);return;}
        if(e.wind>0){blowOff(e);return;}
        if(e.action=="fall"&&!e.time)audio.play("Play_Zomb_Future_SpiderBot_Mvmt_Fall");
        if(e.lift>0){e.lift=max(0.,e.lift-e.fallSpeed*dt);e.time+=dt;return;}
        if(e.action=="tent"){e.time+=dt;if(e.time>=duration(e.key()))e.perform("");return;}
        if(e.cube>0){moveCube(e);return;}
        if(e.slide){
            e.slide-=clamp(e.slide,-dt*rh*3.5,dt*rh*3.5);
            if(!e.slide)audio.play("Play_Amb_IceAge_TileSlider_Stop");
        }
        if(e.bounce>0){
            e.x+=e.bounceDistance*min(dt,e.bounce)/e.bounceSpan;
            e.bounce=max(0.,e.bounce-dt);
            if(e.bounce<1e-8){
                e.bounce=0;e.bounceDistance=beanKnockbackOffset;e.bounceSpan=beanKnockbackTime;e.bounceHeight=beanKnockbackHeight;
                if(world==2&&!plank(e.row)&&e.x>=cx(5)-cw/2&&e.x<cx(8)+cw/2){
                    effects.push_back({"ripple/ripple",e.x,cy(e.row)+28});
                    hurt(e,e.hp+e.armor);e.time=duration(e.key());
                }
            }
            return;
        }
        if(e.stormGoal>0){
            // 13.6.3 state 11 (0x18d48b0) uses curve 4 twice-smoothed travel.
            if(e.time==0){
                if(!stormPlaying)audio.play(world==4?"Play_Zomb_IceAge_IceStorm_Start":"Play_Zomb_Egypt_Sandstorm_Start");
                stormPlaying=true;shotSound("Play_Gravestone_rumble");
            }
            e.flash-=dt;e.time+=dt;
            auto smooth=[](double f){return f*f*(3-2*f);};
            double t=min(1.,e.time/stormDuration);
            e.x=e.stormGoal+stormDistance*(1-smooth(smooth(t)));
            if(e.time+1e-8>=stormDuration){e.x=e.stormGoal;endStorm(e);}
            return;
        }
        e.flash-=dt;
        if(e.shield>0&&(e.gas>0||e.freeze>0))dropShield(e);
        bool stunned=e.gas>0;
        if(stunned){e.gas=max(0.,e.gas-dt);e.stunAge+=dt;}
        else{e.stunAge=0;e.chiliGas=false;}
        if(e.beanSunLeft>0)e.beanAge+=dt;
        if(e.origin==4&&e.freeze>0&&!e.buttered){e.chill=max(e.chill,e.freeze);e.freeze=0;}
        if(e.b->id=="explorer"&&((e.freeze>0&&!e.buttered)||e.chill>0))e.doused=true;
        if(e.freeze>0){
            if(!e.buttered&&e.b->id=="prospector"&&!e.reverse)e.doused=true;
            e.freeze-=dt;
            if(!e.airborne()&&!e.hypnotized)checkMower(e);
            return;
        }
        if(stunned){
            if(!e.airborne()&&!e.hypnotized)checkMower(e);
            return;
        }
        if(e.stalled>0)e.stalled=max(0.,e.stalled-dt);
        if(e.chill>0){
            e.chill=max(0.,e.chill-dt);
            if(int(round(e.chill/dt))%2){
                if(!e.airborne()&&!e.hypnotized)checkMower(e);
                return;
            }
        }
        e.time+=dt;e.bite-=dt;e.skill-=dt;auto& id=e.b->id;
        if(hasAllies&&fightAlly(e))return;
        if((e.origin==11||id=="west_bull_veteran")&&todayAction(e)){if(!e.dead)checkMower(e);return;}
        if(e.origin==4&&iceAction(e)){if(!e.dead)checkMower(e);return;}
        if(e.origin==6&&futureAction(e)){if(!e.dead)checkMower(e);return;}
        if(e.origin==7&&darkAction(e)){if(!e.dead)checkMower(e);return;}
        if(e.origin==8&&neonAction(e)){if(!e.dead)checkMower(e);return;}
        if(e.origin==10&&beachAction(e)){if(!e.dead)checkMower(e);return;}
        if(e.origin==9&&jurassicAction(e)){if(!e.dead)checkMower(e);return;}
        if(e.origin==5&&lostAction(e)){if(!e.dead)checkMower(e);return;}
        if(e.origin==3||id=="egypt_gargantuar"||id=="pirate_gargantuar"){
            if(westAction(e)){if(!e.dead)checkMower(e);return;}
        }
        if(id=="prospector"&&!e.doused){
            if(e.action=="blastoff"){
                if(e.time>=lookup(e.key())->release()){
                    e.impFrom=e.x;e.impTo=cx(0)-cw*.5;e.impY=0;
                    e.landing=minerTimeToTravel;e.impHeight=minerApex*.64;
                    effects.push_back({"blastOff/animation",e.x,cy(e.row)});
                    effects.push_back({"blastOff/animation2",e.x-110,cy(e.row)});
                    e.perform("fly");audio.play("Play_Prospector_TakeOff");
                }
                return;
            }
            if(e.action=="fly"){
                double f=min(1.,e.time/e.landing);
                e.x=e.impFrom+(e.impTo-e.impFrom)*f;
                int puff=int(f*12);
                if(puff>int((e.time-dt)*12/e.landing)&&puff<12){
                    const char* smoke[]={"smokeArc/animation","smokeArc/animation2","smokeArc/animation3"};
                    effects.push_back({smoke[puff%3],e.x+25,cy(e.row)+22-4*f*(1-f)*e.impHeight});
                }
                if(f>=1){e.reverse=true;e.perform("land");audio.play("Play_Prospector_Land");}
                return;
            }
            if(e.action=="land"){
                if(e.time>=duration(e.key())){e.perform("");e.skill=minerStunTime;}
                return;
            }
            if(e.reverse&&e.skill>0)return;
            if(!e.reverse&&e.skill<=0){e.perform("blastoff");return;}
            if(!e.reverse&&e.time<=dt&&!e.eating)audio.play("Play_Prospector_Sizzle");
        }
        if(id=="seagull")gullSounds(e);
        if(id=="pirate_captain_parrot"){
            if(parrotFlap<=0){audio.play("Play_Parrot_WingFlap");parrotFlap=duration(e.key());}
            flyParrot(e);return;
        }
        if(id=="barrelroller"&&e.armor>0){
            for(auto& p:plants)if(p.hp>0&&p.r==e.row&&abs(e.x-38-cx(p.c))<=cw*.53&&p.k!=15){
                if(find(std::begin(PlantsWhichBreakBarrelOnCollision),std::end(PlantsWhichBreakBarrelOnCollision),seeds[p.k].id)!=std::end(PlantsWhichBreakBarrelOnCollision)){
                    hurt(e,e.armor);return;
                }
                if(p.burst<=0)p.hp-=pirate_barrelEatDPS*dt;
            }
            e.x-=e.b->speed*cw*dt*e.rate;
            checkMower(e);return;
        }
        if(id=="piano"){
            if(e.skill<=0&&e.x<1230){
                if(e.skill>=-dt*2||!e.acted)audio.play("Play_Zomb_Piano_Music_Loop_Start");
                e.acted=true;e.skill=4*duration("piano/play");
                for(auto& other:enemies)if(other.targetable()&&other.b->id=="cowboy"&&
                    !other.eating&&other.action.empty()&&other.freeze<=0&&other.x<1230){
                    other.danceRow=other.row==0?1:other.row==4?3:other.row+(pick(2)?1:-1);
                    other.perform("dance start");
                }
            }
            for(auto& p:plants)if(p.r==e.row&&p.hp>0&&abs(e.x-cx(p.c))<=cw*.65){
                if(p.k==12){hurt(e,e.hp);return;}
                if(p.burst<=0)p.hp=0;
            }
        }
        if(e.action.starts_with("dance ")){
            if(e.time>=duration(e.key())){
                if(e.action=="dance start")e.perform("dance loop");
                else if(e.action=="dance loop"){e.row=e.danceRow;e.perform("dance stop");}
                else e.perform("");
            }
            return;
        }
        if(id=="cannon"){
            if(!e.action.empty())e.x=1215;
            double m=mower[e.row];
            if(m>371&&abs(m-e.x)<50){effects.push_back({"mowerHit/animation",e.x,cy(e.row)+35});hurt(e,e.hp);return;}
            if(e.action.empty()){
                if(e.time<=dt)audio.play("Play_Zomb_Pirate_Imp_Mvmt_Cannon_Roll");
                e.x+=(1215.-e.x)*min(1.,dt/(max(0.,e.skill)+dt));
                if(e.skill<=0){e.perform("idle");e.skill=cannonInitialShotCooldown;}
            }else if(e.action=="idle"){
                if(e.skill<=0){
                    if(e.shotsFired>=cannonAmmo){
                        e.perform("final_die");
                        audio.play("Play_Zomb_Pirate_Imp_Mvmt_Cannon_Final");
                    }else e.perform("prep");
                }
            }else if(e.action=="prep"&&e.time>=duration(e.key())){
                // The flash is on frame zero of fire. Only final_die has
                // a separate PAM use_action event.
                e.perform("fire");e.skill=cannonShotCooldown;
                ++e.shotsFired;e.impsPending=1;
                audio.play("cannonFire");
            }else if(e.action=="fire"&&e.time>=duration(e.key())){
                e.perform("idle");
            }else if(e.action=="final_die"&&e.time>=lookup(e.key())->release()){
                effects.push_back({e.key(),e.x,cy(e.row)+zombieBase,e.time,0,0,0,&e.b->art});
                e.impsPending=cannonExplosionImpSpawnCount;
                hurt(e,e.hp);e.time=duration(e.key());
            }
            return;
        }
        if((id=="egypt_imp"||id=="pirate_imp"||id=="west_bullrider"||id=="lostcity_imp")&&e.action=="fly"){
            double f=min(1.,e.time/e.landing);
            e.x=e.impFrom+(e.impTo-e.impFrom)*f;
            if(f>=1){
                if(world==2&&id=="pirate_imp"&&e.x>=cx(5)-cw/2&&!plank(e.row)){
                    effects.push_back({"ripple/ripple",e.x,cy(e.row)+28});
                    e.dead=true;e.time=duration(e.key());
                }else e.perform("land");
            }
            return;
        }
        if(!e.action.empty()){
            auto track=lookup(e.key());
            if(!track)throw runtime_error("Unimported zombie action: "+e.key());
            // Keep movement, mouths and special actions mutually exclusive.
            // The grave is placed on the PAM throw marker, once per cast.
            if(!e.acted&&e.time>=track->release()){
                e.acted=true;
                if(e.action=="power"&&id=="tomb_raiser"){
                    audio.play("Play_TombRaiser_Throw");
                    int start=pick(5);
                    for(int i=0;i<5;++i){
                        int c=3+(start+i)%5;
                        if(at(c,e.row)||stone(c,e.row))continue;
                        graves.push_back({c,e.row});
                        groundBurst(c,e.row);
                        effects.push_back({"tombBone/animation",cx(c),cy(e.row)});
                        audio.play("Play_Zomb_Egypt_TombRaiser_Grave_Rise");++e.shotsFired;break;
                    }
                }else if(e.action=="parrot_release"){
                    e.released=true;parrots.push_back({e.number,e.x});
                }
            }
            if(e.time>=track->duration()){
                if(e.action=="swing failure"){
                    effects.push_back({"ripple/ripple",e.x,cy(e.row)+28});
                    e.dead=true;e.time=duration(e.key());return;
                }
                if(id=="west_bullrider"&&e.action=="land"){
                    e.perform("get up");audio.play("Play_Zomb_WildWest_Imp_VO_Giggle");
                }else if(e.action=="power_up")e.perform("power");
                else if(id=="ra"&&e.action=="power")e.perform(e.claimedSun?"power":"power_down");
                else e.perform("");
            }
            return;
        }
        if(e.skill<=0&&e.x<1170&&!e.eating){
            if(id=="pirate_captain"&&!e.released){
                if(parrotTarget(e.row,e.x-24))e.perform("parrot_release");
                else e.skill=pirate_captainParrotRetryCooldown;
            }
            if(id=="tomb_raiser"&&e.shotsFired<tomb_raiserAmmo){
                e.skill=tomb_raiserTimeBetweenRaisings;e.perform("power");audio.play("Play_TombRaiser_Puke");
            }
            if(!e.action.empty())return;
        }
        if((world==4||world==11)&&!e.airborne()&&id!="iceage_weasel")for(auto& t:tilesOnBoard)
        if(t.r==e.row&&t.c!=e.lastSlider&&t.id.starts_with("slider")){
            // SliderTile tests the integer foot pivot against a half-open
            // rectangle, independently of hitbox width and display scale.
            int x=int(boardX(e.x))-(232+64*t.c);
            int y=int(222+76*e.row+(e.slide-e.lift)*76/rh)-(212+76*t.r);
            if(x<sliderTrigger.x||x>=sliderTrigger.x+sliderTrigger.w||
               y<sliderTrigger.y||y>=sliderTrigger.y+sliderTrigger.h)continue;
            e.lastSlider=t.c;
            t.offset=duration(t.id+"/active_start")+.25+duration(t.id+"/active_end");
            int prev=e.row;e.row=clamp(e.row+(t.id.starts_with("slider_up")?-1:1),0,4);
            e.slide=rh*(prev-e.row);audio.play("Play_Amb_IceAge_TileSlider_Start");break;
        }
        Plant* meal=mealTarget(e);
        if((world==9||world==11)&&meal)e.stampede=false;
        if(world==11&&meal&&todayMeal(e,*meal))return;
        if(e.earlyGiant()){
            if(auto owner=holoShield(e.x,biteReach(e));owner&&(!meal||meal->c<=owner->c)){
                e.smashColumn=owner->c;e.perform("eat");return;
            }
            if(meal){e.smashColumn=meal->c;e.perform("eat");return;}
        }
        if(holoBlock(e,meal))return;
        if(meal&&(id=="tutorial_gargantuar"||id=="dino_gargantuar"||id=="beach_gargantuar")){e.smashColumn=meal->c;e.perform("eat");return;}
        if(e.origin==8&&meal&&neonMeal(e,*meal))return;
        if(e.origin==6&&meal&&futureMeal(e,*meal))return;
        if(id=="lostcity_bug"&&!e.released)meal=nullptr;
        if(meal&&id=="lostcity_excavator"&&e.armor>0){e.smashColumn=meal->c;e.perform("shovel_attack");return;}
        if(meal&&(id=="iceage_gargantuar"||id=="lostcity_gargantuar"||id=="dark_gargantuar")){e.smashColumn=meal->c;e.perform("eat");return;}
        if(!meal&&e.eating){e.eating=false;e.time=0;}
        if(meal){
            bool burning=id=="explorer"&&!e.doused;
            if(!burning)chew(e);
            double damage=zombieBiteDamage(e);
            if(burning){
                audio.play("Play_Zomb_Egypt_Explorer_Mvmt_Burn");
                effects.push_back({"scorch/animation",cx(meal->c),cy(meal->r)+40});
                meal->hp=0;
            }else if(meal->ice>0){
                if(meal->ice<=damage+1e-8)thaw(meal->c,meal->r);
                else meal->ice-=damage;
            }else if(meal->k==86)eatShroom(e,*meal);
            else if(meal->k==58)hypnotize(e,*meal);
            else if(meal->k==47){e.beanSunLeft=int(beanLimit);e.beanAge=0;meal->hp=0;}
            else if(meal->k==23){if(meal->burst<=0)eatChili(*meal,e);}
            else if(meal->k==52)biteHolo(*meal,damage);
            else if(meal->k==63){if(meal->burst<=0){meal->hp-=damage;garlicBite(e);}}
            else if(damage>0)meal->hp-=damage;
            if(meal->hp<=1e-8){
                meal->hp=0;
                if(meal->guarded&&!inLesson()){finish(false);return;}
            }
        }else e.x+=walkSpeed(e)*dt*cw/64;
        if(e.reverse&&e.x>1280){e.dead=true;e.time=duration(e.key());return;}
        checkMower(e);
    }
    void checkMower(Enemy& e){
        if(stage().flowers&&abs(e.x-(leftX+stage().flowers*cw))<6&&!e.airborne()){
            finish(false);return;
        }
        auto& m=mower[e.row];
        if(e.x<=m+35&&m<1400&&e.x>m-65){
            if(m==371)launchMower(e.row);
            effects.push_back({"mowerHit/animation",e.x,cy(e.row)+35});
            hurt(e,50000);
        }
        if(e.x<330&&!e.dead)finish(false);
    }
    void tick(){
        if(page==Page::Chooser){tickPan();return;}
        if(page==Page::Play&&!story)tickCoins();
        if(page==Page::Won&&payout>0&&!story){
            tickReward();
            // Keep the lawn moving during the coin shower without more combat.
            age+=dt;
            for(auto& p:plants)if(!p.ice)p.time+=dt;
            for(auto& e:effects)e.age+=dt;
            erase_if(effects,[&](auto& e){return e.age>=(e.lifetime>0?e.lifetime:duration(e.id));});
            return;
        }
        if(page==Page::Won&&showingPrize&&!story)tickPrize();
        if(page!=Page::Play&&!(page==Page::Won&&story))return;
        if(lesson==Lesson::Next&&!story){
            // Let the first leaf finish flying into the meter before Dave covers it.
            age+=dt;
            for(auto& p:plants)p.time+=dt;
            erase_if(collecting,[&](auto& f){return age-f.start>=1.-1e-8;});
            if(collecting.empty()){
                static constexpr StoryLine question{foodQuestion,"Play_VO_CrazyDave_Emote_Excited_Long",0,1,0};
                story=&question;linesLeft=1;say();
            }
            return;
        }
        if(story){
            if(lineAge<0&&lineAge+dt>=0)audio.play(story->voice);
            lineAge+=dt;advanceDelay-=dt;
            for(auto& t:actorAge)t+=dt;
            for(auto& p:plants)p.time+=dt;
            return;
        }
        if(denied>0)denied-=dt;
        if(inAssist()){tickAssist();return;}
        if(lesson==Lesson::Intro||lesson==Lesson::Feed){
            age+=dt;plants.front().time+=dt;
            for(auto& e:enemies)e.time+=dt;
            if(lesson==Lesson::Intro&&age>=2.-1e-8){
                for(int i=0;i<4;++i)spawn("mummy",2,leftX+((i==3?744:616+pick(64))-200)*cw/64);
                enemies.back().food=true;lesson=Lesson::Feed;
            }
            return;
        }
        if(!pulses.empty()||turnips)tickLinks();
        for(auto& e:effects){
            e.age+=dt;
            if(e.id=="busterDirt/idle"&&e.age+1e-8>=e.lifetime-duration("busterDirt/gravebuster_dirt_fade")){
                e.id="busterDirt/gravebuster_dirt_fade";
                e.age-=max(0.,e.lifetime-duration(e.id));e.lifetime=0;
            }
            // GridItem_FireTile plays its start once, then the authored loop.
            if((e.actor==&snapPivot||e.actor==&snapFoodPivot)&&e.age+1e-8>=duration(e.id)){
                double first=duration(e.id);
                e.id=e.actor==&snapPivot?string("breath/")+snapLoop:string("snapFlare/")+snapFoodLoop;
                e.age-=first;e.lifetime-=first;
            }
            // ZOMBOSS_LOSTCITY_SANDBAG.PAM begins hit on frame 6 and posts impact on 7.
            if(e.id=="sandbag/hit" && e.age-dt+1e-8<1./30 && e.age+1e-8>=1./30)
                audio.play("Play_Zomb_LostCity_Zomboss_Sandbag_Impact");
            // Sun Bean's two samples are on frames 1 and 35 of the overlay.
            if(e.id=="beanSun/animation"){
                int tick=int(e.age*60+.5);
                if(tick==2)audio.play("Play_Plant_DarkAges_SunBean_Disintegrate_Start");
                if(tick==70)audio.play("Play_Plant_DarkAges_SunBean_Disintegrate_Beam");
            }
        }
        erase_if(effects,[&](auto& e){return e.age+1e-8>=(e.lifetime>0?e.lifetime:duration(e.id));});
        for(auto& p:plants){
            if(p.foodAt>=0&&(p.burst<=0||p.hp<=0)){
                auto [x,y]=plantGround(p);
                effects.push_back({"glow/plantfood_off",x,y+55});
                p.foodAt=-1;
            }
            if(p.hp>0)continue;
            if(inLesson()){retryExercise();return;}
            if(match)matchLoss(p);else rememberPlant(p);
            if(p.guarded||(stage().lossLimit>=0&&++plantsLost>stage().lossLimit)){finish(false);return;}
        }
        for(auto& t:tilesOnBoard)if(t.offset!=0)t.offset-=t.id=="cart"?clamp(t.offset,-dt*1100,dt*1100):min(dt,t.offset);
        erase_if(plants,[](auto& p){return p.hp<=0;});
        if(planning){
            for(auto& p:plants)p.time+=dt;
            return;
        }
        age+=dt;
        auto& s=stage();
        if(s.boss){
            tickBoss();
            if(boss.dying){
                if(power.kind>=0)endPower();
                foodOffer=false;
                // Let the lawn settle during the exit sequence without new attacks.
                shots.clear();drops.clear();chains.clear();clouds.clear();
                for(auto& p:plants){
                    if(!p.anim.empty()){p.anim.clear();p.time=p.burst=0;}
                    p.time+=dt;
                }
                erase_if(enemies,[&](auto& e){e.time+=dt;return e.time>=duration(e.key());});
                return;
            }
            if(boss.clip=="intro")return;
        }
        if(age<0){
            if(gallery&&age>=-1.82-1e-9&&age-dt< -1.82-1e-9)audio.play("ready");
            if(age>=-1.32-1e-9&&age-dt< -1.32-1e-9)audio.play("set");
            if(age>=-.82-1e-9&&age-dt<-.82-1e-9)audio.play("go");

            if(age< -1e-9)return;
            age=0;
        }
        if(match){tickMatch();if(page!=Page::Play)return;}
        if(corralWaiting||(s.corral&&wave==0&&plants.empty())){
            if(deck.empty())for(int k:s.deck)deliverPacket(k);
            for(auto& p:plants)if(p.anim.empty())p.time+=dt;
            movePackets();
            return;
        }
        for(auto& c:cooldown)c=tickPacket(c);
        if(s.belt){
            beltTimer-=dt;
            if(!audio.conveyor&&audio.effectsEnabled)audio.play("Play_ConveyorBelt_LP",.285f);
            if(beltTimer<=1e-8&&deck.size()<beltSlots&&!s.delays.empty()){
                vector<double> weights;
                for(size_t i=0;i<s.packets.size();++i){
                    int k=s.deck[i],n=int(count(deck.begin(),deck.end(),k));
                    for(auto& p:plants)if(p.k==k&&p.hp>0)n+=k==24?1+p.growth:1;
                    if(k==56||k==57||k==91)for(auto& tile:tilesOnBoard)n+=tile.id==toolLink(k);
                    auto& rule=s.packets[i];
                    double factor=n<rule.minCount?rule.minFactor:
                        rule.maxCount>=0&&n>=rule.maxCount?rule.maxFactor:1.;
                    bool excluded=wave<rule.fromWave||wave>=rule.untilWave||
                        (rule.maxDelivered>=0&&delivered[i]>=rule.maxDelivered)||age<blockedUntil[i];
                    weights.push_back(excluded?0.:rule.weight*factor);
                }
                if(any_of(weights.begin(),weights.end(),[](double w){return w>0;})){
                    int i=discrete_distribution<int>(weights.begin(),weights.end())(rng);
                    deliverPacket(s.deck[i]);
                    ++delivered[i];auto& rule=s.packets[i];
                    if(rule.countCooldown>0&&count(deck.begin(),deck.end(),s.deck[i])>=rule.maxCount)
                        blockedUntil[i]=age+rule.countCooldown;
                }
                for(auto d:s.delays)if(int(deck.size())>=d.maxPackets)beltTimer=d.delay;
            }
            movePackets();
        }else if(lesson==Lesson::Off&&s.cap>0&&(sunTimer-=dt)<=1e-8){
            drops.push_back({roll(465,1130),70,roll(260,659),0,sunValue,s.bomb.zombieDamage>0});
            sunTimer=skyDelay(s);
        }
        for(auto& item:drops){
            item.life+=dt;
            if(item.claimant)continue;
            item.fall();
            if(item.y>=item.end&&(item.value||!item.vx)){
                if(item.bomb){item.bomb=false;audio.play("Play_Zomb_Future_SunBomb_Defuse");}
                if(lesson!=Lesson::Pickup)item.age+=dt;
            }
        }
        linkSuns();
        erase_if(drops,[](auto& d){return d.age>=(d.value?sunLifetime:leafLifetime);});
        erase_if(bankSuns,[&](auto& f){return age-f.start>=bankFlight;});
        erase_if(collecting,[&](auto& f){return age-f.start>=1;});
        if(lesson==Lesson::Off&&age>0){
            if(!match&&(!s.corral||!wave))waveTimer-=dt;
            waveAge+=dt;noticeAge+=dt;
            if(wave==1&&waveAge+1e-7>=4.&&waveAge-dt+1e-7<4.){
                crowdVoice();groan=uniform_real_distribution<double>(6,13)(audio.soundRng);
            }
        }
        int hp=0;hasAllies=false;
        for(auto& e:enemies){
            if(e.hypnotized&&!e.dead&&e.delay<=0)hasAllies=true;
            hp+=waveHp(e);
        }
        if(wave){
            float left=min(1.f,float(hp)/max(1,waveHealth));
            int target=int(100.f/max(1,int(s.waves.size())-1)*(wave-left));
            wavePercent=min(float(min(100,target)),wavePercent+float(dt*60*1.28));
        }
        if(s.corral&&wave&&wave<s.waves.size()){
            // The intermission begins on the last kill. Wait for the
            // death animation too, even if the two seconds have elapsed.
            if(none_of(enemies.begin(),enemies.end(),[](auto& e){return !e.dead;})){
                waveTimer-=dt;
                if(waveTimer<=1e-7&&enemies.empty()){
                    sendWave();
                    if(corralWaiting)return;
                }
            }
        }else if(lesson==Lesson::Off&&wave<s.waves.size()){
            // Latch the deadline on damage. The four-second floor gates dispatch
            // but does not move the deadline used for the huge-wave countdown.
            if(wave&&!waveWarning&&hp<=threshold)waveTimer=min(waveTimer,0.);
            if(waveTimer<=1e-7&&(!wave||waveAge+1e-7>=4.)){
                if(wave&&!waveWarning&&s.waves[wave].flag){
                    waveWarning=true;waveTimer+=hugeWaveDelay;announce(0);
                }else sendWave();
            }
        }
        zombieSounds();
        if(world==7)nightTick();
        if(world==8||world==11)neonFoesTick();
        if(world==9||!dinos.empty())jurassicTick();
        if(world==11){iceTick();beachFoesTick();tickRifts();}
        if(world==10){tickTide();beachFoesTick();}
        if(ballad>0&&(ballad-=dt)<=0)setJam(scheduledJam);
        if(world==5)lostTick();
        else if(world>5)for(auto& t:tilesOnBoard)if(t.id=="goldtile")goldTick(t);
        if(world==4){iceTick();tickFrost();}
        if(world>=5)cityFields();
        for(auto& p:plants)if(!p.parrotHeight&&((world!=10&&world!=11)||!isOctopus(p.c,p.r)))grow(p);
        if(!newPads.empty())spreadPads();
        if(newBeans)duplicatePlants(23,newBeans);
        if(newMines)duplicatePlants(3,newMines);
        if(newCelery)duplicatePlants(61,newCelery);
        if(newPrimals)duplicatePlants(71,newPrimals);
        if(!chains.empty()||!clouds.empty())lightning();
        if(power.kind>=0||!iceShots.empty()||!fires.empty())tickPower();
        erase_if(shots,[&](Shot& q){return travel(q);});
        if(gallery){flockFront.fill(1e9);comboAge=max(0.,comboAge-dt);}
        vector<pair<int,double>> parrots;
        for(auto& e:enemies){walk(e,parrots);if(page!=Page::Play)return;}
        if(stormPlaying&&none_of(enemies.begin(),enemies.end(),[](auto& e){return e.stormGoal>0&&e.delay<=0;})){
            stormPlaying=false;
            audio.play(world==4?"Play_Zomb_IceAge_IceStorm_End":"Play_Zomb_Egypt_Sandstorm_End");
        }
        if(world==7||world==11)darkTick();
        for(auto [owner,x]:parrots){
            auto captain=find_if(enemies.begin(),enemies.end(),[&](auto& z){return z.number==owner;});
            if(captain==enemies.end())continue;
            spawn("pirate_captain_parrot",captain->row,x-24);enemies.back().captain=owner;
        }
        // A launch may reallocate enemies. Copy the source before adding
        // any imps and only visit enemies present at the start of the pass.
        for(size_t i=enemies.size();i-->0;)if(enemies[i].impsPending){
            int r=enemies[i].row,n=enemies[i].impsPending;
            double from=enemies[i].x-62;
            bool burst=enemies[i].action=="final_die";
            enemies[i].impsPending=0;
            int origin=enemies[i].origin;
            if(auto rule=enemies[i].earlyGiant()){
                from=enemies[i].x+rule->dx*.64;
                spawn(rule->imp,r,from);
                auto& imp=enemies.back();imp.perform("fly");
                imp.impFrom=from;imp.impTo=cx(rule->target);imp.impY=rule->z*.64;
                imp.impHeight=rule->apex*.64;imp.landing=rule->flight;
                if(rule==&cowboyGiant)audio.play("Play_Zomb_WildWest_Imp_VO_Throw");
                continue;
            }
            if(enemies[i].b->id=="barrelroller"){
                double x=enemies[i].x-38;
                for(int lane:{r-1,r+1})if(row(lane))spawn("pirate_imp",lane,x);
                continue;
            }
            if(origin==11&&enemies[i].b->id=="tutorial_gargantuar"){todayRelease(i);continue;}
            if(origin==4){iceRelease(i);continue;}
            if(origin==6){futureRelease(i);continue;}
            if(origin==7){darkRelease(i);continue;}
            if(origin==8){neonRelease(i);continue;}
            if(origin==10){beachRelease(i);continue;}
            if(origin==9){jurassicRelease(i);continue;}
            if(origin==5){lostRelease(i);continue;}
            if(origin==3){
                auto& id=enemies[i].b->id;
                double x=enemies[i].x;
                if(id=="chicken_farmer"){
                    spawn("chicken",clamp(r+pick(3)-1,0,4),x);
                }else{
                    bool bull=id=="west_bull"||id=="west_bull_veteran";
                    from=x+(bull?0:westImpX*.64);
                    spawn("west_bullrider",r,from);
                    auto& imp=enemies.back();imp.perform("fly");
                    imp.impFrom=from;imp.impTo=bull?from-westLaunchDistance*cw/64:cx(westImpTargetColumn);
                    imp.impY=bull?rh*westLaunchHeight:westImpZ*.64;
                    imp.impHeight=bull?imp.impY:westImpApex*.64;
                    imp.landing=bull?westLaunchAirTime:westImpFlightTime;
                    audio.play("Play_Zomb_WildWest_Imp_VO_Throw");
                }
                continue;
            }
            for(int j=0;j<n;++j){
                int c=burst?cannonExplosionImpTargetColumnMin+pick(cannonExplosionImpTargetColumnMax-cannonExplosionImpTargetColumnMin+1):
                    (roll(0,1)<cannonChanceImpFallsInWater?5:4);
                spawn("pirate_imp",r,from);
                auto& imp=enemies.back();imp.perform("fly");
                imp.impFrom=from;imp.impTo=cx(c)+roll(-15,15);
                imp.impHeight=(burst?cannonExplosionImpLaunchHeight:cannonImpShotHeight)*.64;
                imp.landing=burst?cannonExplosionImpLaunchTime+roll(-cannonExplosionImpLaunchTimeVariance,cannonExplosionImpLaunchTimeVariance):cannonImpShotTime;
            }
        }
        for(int r=0;r<5;++r){
            double& m=mower[r];
            if(m<=371||m>=1400)continue;
            m+=dt*540;
            if(m>=1400&&stage().unlimitedMowers){
                m=371;lanes[r].mowerAt=-1;
                effects.push_back({"mowerSpawn/animation",371,cy(r)});
            }
        }
        erase_if(enemies,[&](auto& e){return e.dead&&e.time>=duration(e.key());});
        erase_if(graves,[&](auto& g){
            if(!g.eaten&&g.kind==0&&(world==0||world==1||world==11)&&g.hp<graveHP){
                int wear=g.damageStage();
                if(g.hp<=0)shotSound("Play_Zomb_Egypt_Grave_Crumble");
                if(wear>=g.wear){
                    string key=world==1?"dustTomb/animation":"dustGrave/animation";
                    effects.push_back({wear==1?key:key+to_string(wear),cx(g.c),cy(g.r)});
                    g.wear=wear+1;
                }
            }
            if((world==10||world==11)&&g.hp<=0&&g.kind>=6&&g.kind!=8)beachBreak(g);
            if(world==4&&g.hp<=0)breakIce(cx(g.c),g.r);
            if(world==7&&g.hp<=0)nightBreak(g);
            if((world==8||world==11)&&g.kind==8&&g.hp<=0)breakCabinet(g);
            if(g.kind==5&&g.hp<=0){
                effects.push_back({"speakers/death",cx(g.c),cy(g.r)});
                for(auto& cue:speakerCues)if(string_view(cue.clip)=="death")audio.play(cue.event);
            }
            if(world==5&&g.hp<=0){
                effects.push_back({"lostTent/end",cx(g.c),cy(g.r)+42});
                effects.push_back({"packPop/animation3",cx(g.c),cy(g.r)});
                audio.play("Play_Zomb_LostCity_Pack_Explode");
            }
            return g.hp<=0;});
        if(inLesson()){tickExercise();return;}
        if(!s.boss&&!match&&portals.empty()&&pendingRises.empty()&&wave==s.waves.size()&&all_of(enemies.begin(),enemies.end(),[](auto& e){return e.hypnotized;}))finish(true);
    }
};
