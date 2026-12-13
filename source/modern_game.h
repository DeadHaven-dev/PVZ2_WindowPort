#pragma once
struct Seed {string id;double cost,hp,recharge,initial,lo,hi,arm,damage,speed,rapid,suns,dx,dy;};
struct Breed {string id;double hp,armor,speed,dps,points,gear,width,bite;};
struct Cell {int c,r;};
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
struct Portal {int c,r;string id;};
struct Terrain {int c,r;string id;int lo,hi;double offset=0;};
struct Spawn {string id;int row,lo,hi;double delay;bool storm=false;};
struct Lob {double seconds,height,damage,splash;};
struct Coconut {double maxSpeed,splash,foodSpeed,foodSplash,explodeX,minScale,pushCount;};
struct Wave {bool flag;int food;double budget;vector<Spawn> spawn;vector<Cell> stones;vector<Portal> portals;int packet=-1;};
struct PacketRule {double weight;int minCount,maxCount;double minFactor,maxFactor;int fromWave;};
struct BeltDelay {int maxPackets;double delay;};
struct BossGrid {int col,row,reserved,deathCol,deathRow,minCol,maxCol,rows,stones;};
struct BossJump {double height,time,rate;};
struct BossCue {const char* clip;double time;const char* event;};
struct ImpVolley {
    const char* type;double delay,interrupt;int count;double time,variance,height;int first,last;
};
struct BossPhase {
    double hp,rate,idleMin,idleMax,stun,stunScale,chill;
    int damage,weights[5];double vertical;int minSteps,maxSteps,low,high;
    vector<string> pool;double charge,cooldown,windup,rush,interrupt,backup,overshoot,startRate,endRate;
    const char* rushSound;
    int first,last,range,plantWeight,emptyWeight;double hitTime,speed;const char* whistle;
    ImpVolley imps;int minWaves,maxWaves,railWeight,rocketCount,halfDamage;
};
struct BossScript {
    BossGrid grid;BossPhase phases[3];BossJump jumps[2];vector<BossCue> cues;double fireAt;
};
struct Stage {
    int wi,day;string id,world;int lanes;double sun;string reward;
    double first,low,high,mult,drop,base,range,inc,cap;bool belt,choose,boss;
    vector<int> deck;vector<PacketRule> packets;vector<BeltDelay> delays;
    vector<Start> init;vector<Cell> graves;
    vector<int> planks;vector<string> pool;vector<Terrain> terrain;int tide;
    int standFood,graveCount,graveLo,graveHi;
    int killCount,killSeconds,sunGoal,sunLimit,lossLimit,flowers;bool saveMowers,corral;string musicType;vector<Wave> waves;
};
#include "campaign.h"

WorldStats worldStats(int world,const Clears& wins){
    WorldStats result;
    for(const auto& s:itinerary)if(s.wi==world){
        ++result.total;
        result.won+=int(wins.count(s.id));
    }
    return result;
}

constexpr double leftX=427,topY=201,cw=82,rh=96,dt=1./60.;
double cx(int c){return leftX+(c+.5)*cw;}
double cy(int r){return topY+(r+.5)*rh;}
struct Plant {
    int c,r,k;double hp,age=0,cool=0,time=0,burst=0,interval=0,ice=0;
    string anim;bool released=false;int growth=0;
    bool guarded=false;
    int paid=0;
    string key() const{
        string id=seeds[k].id+"/";
        if(k==13&&anim=="plantfood")return id+"plantfood_stage"+to_string(1+int(age>=30)+int(age>=60));
        if((k==23||k==24)&&growth&&anim.empty())return id+"idle"+to_string(growth+1);
        if(!anim.empty())return id+anim;
        if(k==20&&cool>0)return id+"recover";
        if((k==2||k==27)&&hp<seeds[k].hp*2/3)return id+(hp<seeds[k].hp/3?"damage2":"damage");
        if(k==3&&age<seeds[k].arm)return id+"plant_idle";
        if(k==13)return id+"idle_stage"+to_string(1+int(age>=30)+int(age>=60));
        return id+"idle";
    }
};
struct Enemy {
    int number,row;const Breed* b;double x,hp,armor,delay,rate;
    double time=0,freeze=0,bite=0,skill=7,flash=0;
    bool food=false,eating=false,dead=false,shift=false,buttered=false;
    string action;bool acted=false;
    double stormGoal=0,landing=0;
    int shotsFired=0,impsPending=0;
    double impFrom=0,impTo=0,impHeight=0,impY=75;
    double bounce=0;
    bool reverse=false,doused=false,plate=false;
    bool released=false;
    double chickTimer=0;
    int danceRow=0,smashColumn=0;
    double gas=0,chill=0;
    bool arriving()const{return bounce>0||stormGoal>0||action=="swing success"||action=="enter"||action=="fly";}
    bool targetable()const{return !dead&&delay<=0&&!arriving();}
    bool airborne()const{return b->id=="seagull"||b->id=="future_jetpack"||b->id=="pirate_captain_parrot";}
    void perform(string next){
        action=std::move(next);time=0;acted=false;eating=false;
    }
    string key() const{
        string id=b->id;
        if(id=="chicken")return dead?"chicken/feather_burst":plate?"chicken/chicken_bucket":eating?"chicken/idle2":"chicken/idle";
        if(dead)return id+"/die";
        if(!action.empty())return id+"/"+action;
        if(id=="chicken_farmer"&&!released&&!eating)return "chicken_farmer/walk with chickens";
        if(id=="piano")return "piano/play";
        if(id=="pirate_captain_parrot")return id+"/fly";
        if(id=="pharaoh"&&armor<=0)return id+(eating?"/eat_norm":"/walk_norm");
        return id+(eating?"/eat":"/walk");
    }
    int gear()const{
        if(b->id=="cowboy_gargantuar")return released?0:1;
        if(b->id=="west_bull")return -((released?0:8)|(hp>b->hp*2/3?1:hp>b->hp/3?2:4));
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
    double vy=0;bool boost=false;
};
struct Pickup {double x,y,end,age;int value;};
struct Effect {string id;double x,y,age=0,dx=0,dy=0;};
struct Grave {int c,r;double hp=500;};
enum class Page {Title,News,Worlds,Days,Chooser,Play,Paused,Won,Lost};
struct Game:Paint {
    Sound audio;
    mt19937 rng{random_device{}()};
    double roll(double a,double b){return uniform_real_distribution<double>(a,b)(rng);}
    int pick(int n){return uniform_int_distribution<int>(0,n-1)(rng);}
    void fx(const string& key,int count){audio.play(key+to_string(pick(count)));}
    Page page=Page::Title;
    int world=0,level=0,news=0;
    Clears done;
    Host host;
    void mapAudio(bool enabled){if(host.playMap)host.playMap(enabled && !audio.mute);}
    bool skippedTutorial=false;
    fs::path save;
    const Stage& stage()const{return stages[level];}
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
    bool unlocked(int stop)const{return unlocked(stop,nextStop(itinerary[stop].wi));}
    int next()const{
        for(int n=0;n<int(std::size(stages));++n)if(!done.count(stages[n].id))return n;
        return 0;
    }
    void profile(int slot=0){
        if(audio.testing)return;
        wchar_t dir[MAX_PATH]{};
        if(SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,dir))){
            save=oldProgressFile(dir,slot);
            skippedTutorial=importClears(save,done);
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
    bool objectivesMet()const{return killProgress()>=stage().killCount&&sunProduced>=stage().sunGoal;}
    string battleMusic()const{
        auto& s=stage();
        return world==3&&audio.clips.contains(s.world+s.musicType)?s.world+s.musicType:s.world;
    }
    void finish(bool win){
        if(win&&!objectivesMet())win=false;
        firstClear=false;
        page=win?Page::Won:Page::Lost;audio.track("");
        audio.play(!win?"loss":stage().boss?"bossWin":world>=1&&world<=3?battleMusic()+"Win":"win");
        if(!win)return;
        firstClear=done.insert(stage().id).second;
        if(firstClear && host.record)host.record(stage().id);
        saveProgress();
    }
    int nextLesson()const{
        if(skippedTutorial)return -1;
        for(auto& s:stages)if(s.wi!=0&&done.count(s.id))return -1;
        int i=next();
        return stages[i].wi==0&&!done.count(stages[i].id)?i:-1;
    }
    void saveProgress(){
        if(save.empty())return;
        error_code ec;fs::create_directories(save.parent_path(),ec);
        auto tmp=save;tmp+=L".tmp";
        ofstream f(tmp);if(skippedTutorial)f<<"skip-tutorial\n";
        for(auto& id:done)f<<id<<"\n";f.close();
        if(f)MoveFileExW(tmp.c_str(),save.c_str(),MOVEFILE_REPLACE_EXISTING);
    }
    vector<Plant> plants;
    vector<Enemy> enemies;
    vector<Shot> shots;
    vector<Pickup> drops;
    vector<Effect> effects;
    vector<Grave> graves;
    vector<Terrain> tilesOnBoard;
    vector<Portal> portals;
    array<double,5> mower;
    vector<double> cooldown;
    vector<int> deck;
    double elapsed=0,age=0,sunTimer=0,waveTimer=0,waveAge=0,threshold=0,beltTimer=0,groan=0;
    int serial=0,wave=0,food=0,sun=0,selected=-1,skyCount=0;
    int foodSlots=3;
    vector<const Breed*> previewEnemies;
    bool fast=false,planning=false;
    bool row(int r)const{return r>=0&&r<5&&abs(r-2)<=stage().lanes/2;}
    bool plank(int r)const{return count(stage().planks.begin(),stage().planks.end(),r)>0;}
    void plant(int c,int r,int k){
        Plant p{c,r,k,seeds[k].hp};
        p.cool=k==1||k==13||k==16?roll(4,8):(k==17||k==26)?1:k==20?0:.2;
        if(k==11||k==21)p.anim="attack";
        if(k==3){p.anim="plant";p.released=true;}
        for(auto& t:tilesOnBoard)if(t.c==c&&t.r==r&&t.id=="ice")p.ice=500;
        plants.push_back(p);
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
        int slots=6;
        for(auto& s:stages)if((s.reward=="7_slots"||s.reward=="upgrade_7_slots")&&done.count(s.id))slots=7;
        return min(slots,int(stage().deck.size()));
    }
    void pickSeed(int k){
        if(page!=Page::Chooser)return;
        auto& pool=stage().deck;
        if(find(pool.begin(),pool.end(),k)==pool.end())return;
        auto it=find(deck.begin(),deck.end(),k);
        if(it!=deck.end())deck.erase(it);
        else if(deck.size()<traySize())deck.push_back(k);
        else return;
        audio.play("seed");
    }
    void start(int n){
        if(n>=0&&n<int(std::size(stages))&&unlocked(stageDay[n]))loadStage(n);
    }
    void loadStage(int n){
        if(n<0||n>=int(std::size(stages)))return;
        if(page==Page::Days)mapAudio(false);
        level=n;auto& s=stage();world=s.wi;audio.pause(false);
        plants.clear();enemies.clear();shots.clear();drops.clear();effects.clear();graves.clear();portals.clear();
        chains.clear();clouds.clear();newBeans=0;
        tilesOnBoard=s.terrain;deck.clear();cooldown.clear();
        fast=false;serial=skyCount=wave=food=0;sun=int(s.sun);selected=-1;
        planning=false;age=0;
        sunProduced=sunSpent=plantsLost=0;killTimes.clear();
        if(world&&!s.belt&&s.standFood<0)
            for(auto& prize:stages)if(prize.reward=="upgrade_starting_sun_lvl1"&&done.contains(prize.id)){sun+=25;break;}
        if(s.choose){
            page=Page::Chooser;
            previewEnemies.clear();
            auto preview=[&](const string& type){
                if(previewEnemies.size()==3)return;
                auto& breed=breeds.at(type);
                if(find(previewEnemies.begin(),previewEnemies.end(),&breed)==previewEnemies.end())
                    previewEnemies.push_back(&breed);
            };
            for(auto& type:s.pool)preview(type);
            for(auto& w:s.waves)for(auto& z:w.spawn)preview(z.id);
            audio.track("space");audio.play("click");
            return;
        }
        if(!s.belt||s.corral)deck=s.deck;
        beginBattle();
    }
    void beginBattle(){
        auto& s=stage();
        if(s.choose&&(page!=Page::Chooser||deck.size()!=traySize()))return;
        foodSlots=3;
        if(world)for(auto& reward:stages)
            if(reward.reward=="upgrade_pf_slots_lvl1"&&done.contains(reward.id)){++foodSlots;break;}
        page=Page::Play;
        planning=s.standFood>=0;
        if(planning)food=s.standFood;
        cooldown.clear();for(int k:deck)cooldown.push_back(planning?0:seeds[k].initial*s.mult);
        for(auto p:s.init){plant(p.c,p.r,p.k);plants.back().guarded=p.guarded;}
        for(auto g:s.graves)graves.push_back({g.c,g.r});
        if(s.graveCount>0){
            vector<Cell> freeCells;
            for(int r=0;r<5;++r)for(int c=s.graveLo;c<=s.graveHi;++c)
                if(!at(c,r)&&!stone(c,r))freeCells.push_back({c,r});
            shuffle(freeCells.begin(),freeCells.end(),rng);
            for(auto cell:freeCells){
                if(int(graves.size())>=s.graveCount)break;
                graves.push_back({cell.c,cell.r});
            }
        }
        waveTimer=s.first;waveAge=0;threshold=0;sunTimer=s.drop;beltTimer=0;groan=5;
        mower.fill(s.saveMowers?1400:371);boss={};
        if(s.boss){boss.init(world);audio.track(boss.music());return;}
        audio.track(battleMusic());
        if(!planning)startHorde();
    }
    void startHorde(){
        planning=false;selected=-1;age=-1.8;audio.play("ready");
    }
    void spawn(string name,int r,double x,double delay=0){
        auto& b=breeds.at(name);
        if(r<0||r>=5){
            r=pick(stage().lanes)+(5-stage().lanes)/2;
            if(b.id=="cannon"){
                // Scripted cannons face the gaps. Choose a free gap for
                // cannons bought by the dynamic wave budget as well.
                size_t best=enemies.size()+1;
                for(int i=0,start=r;i<5;++i){
                    int lane=(start+i)%5;
                    if(plank(lane))continue;
                    size_t n=0;
                    for(auto& e:enemies)if(!e.dead&&e.row==lane&&e.b==&b)++n;
                    if(n<best){best=n;r=lane;}
                }
            }else if(world==2&&!stage().planks.empty()&&b.id!="seagull"&&b.id!="swashbuckler")
                r=stage().planks[pick(int(stage().planks.size()))];
        }
        if(b.id=="swashbuckler")x=min(x,890.+roll(-40,40));
        enemies.push_back({++serial,r,&b,x,b.hp,b.armor,delay,roll(.92,1.08)});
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
        if(b.id=="swashbuckler")enemies.back().perform("swing success");
        if(b.id=="future_jetpack")enemies.back().perform("enter");
    }
#include "modern_boss.h"
    void sendWave(){
        auto& s=stage();auto& w=s.waves.at(wave++);
        if(s.corral&&w.packet>=0){deck.push_back(w.packet);cooldown.push_back(0);}
        if(wave==1)audio.play("warn",.85f);
        if(w.flag)audio.play("wave");
        if(world==2||(world==3&&s.musicType.empty()))
            audio.track(!w.flag?s.world:s.world+(wave==s.waves.size()?"Final":"Flag"));
        size_t first=enemies.size();
        for(auto p:w.portals){portals.push_back(p);spawn(p.id,p.r,cx(p.c),.65);}
        for(auto g:w.stones)if(!at(g.c,g.r)&&!stone(g.c,g.r))graves.push_back({g.c,g.r});
        array<double,5> spacing{};
        auto add=[&](const Spawn& z){
            double x=z.lo>=9?1215.:cx(clamp(z.lo+pick(max(1,z.hi-z.lo+1)),0,8));
            spawn(z.id,z.row,x,z.delay);
            auto& e=enemies.back();
            if(z.storm){e.stormGoal=x;e.x=1270;e.landing=duration("stormFront/intro")+(e.x-x)/295;}
            if(z.lo>=9&&e.b->id!="swashbuckler"){e.x+=spacing[e.row];spacing[e.row]+=roll(38,79);}
            if(z.id.starts_with("camel_"))for(int j=1;j<=2;j++)spawn("camel_segment",enemies.back().row,x+j*65,z.delay);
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
        for(int i=0;i<w.food&&i<int(enemies.size()-first);i++)enemies[first+i].food=true;
        threshold=0;
        for(auto& z:enemies)if(!z.dead)threshold+=z.hp+z.armor;
        threshold*=roll(s.low,s.high);waveTimer=roll(24,31);waveAge=0;
    }
    void hurt(Enemy& e,double amount){
        if(e.dead||e.delay>0)return;
        double block=min(e.armor,amount);e.armor-=block;e.hp-=amount-block;e.flash=.09;
        if(e.hp>0){
            if(block>0&&e.armor==0&&e.b->id=="pharaoh")
                effects.push_back({"pharaoh/break_power",e.x,cy(e.row)+42});
            return;
        }
        e.dead=true;e.time=0;
        if(e.b->id=="west_bull")audio.play("Play_Zomb_WildWest_Bull_Death");
        if(e.b->id=="piano")audio.play("Play_Zomb_Piano_Music_Destroy");
        if(int(killTimes.size())<stage().killCount){
            killTimes.erase(killTimes.begin(),killTimes.end()-killProgress());
            killTimes.push_back(age);
        }
        if(e.food){
            drops.push_back({e.x,cy(e.row)-30,cy(e.row),0,0});
            audio.play("foodDrop");
        }
    }
    void drop(double x,double y,int amount=sunValue){
        if(stage().sunGoal)sunProduced+=amount;
        drops.push_back({x+roll(-25,25),y-60,y+roll(0,24),0,amount});
    }
    void launchMelon(const Plant& p,int row,double goal,const Lob& lob){
        bool mega=&lob==&megaMelon||&lob==&megaWinter;
        double x=cx(p.c)+(mega?-10:seeds[p.k].dx),y=cy(p.r)+(mega?-60:seeds[p.k].dy)+22;
        Shot q{p.k,row,x,y,x,y,goal,(goal-x)/lob.seconds,lob.damage,0};
        q.lob=&lob;shots.push_back(q);
    }
#include "modern_west_plants.h"
    void feed(Plant& p){
        if(p.k==11||p.ice>0||p.burst>0)return;
        p.anim="plantfood";p.time=0;p.burst=2.5;p.interval=0;p.released=true;
        if(!lookup(p.key()))p.anim.clear();
        effects.push_back({"glow/plantfood",cx(p.c),cy(p.r)+55});
        if(boss.vulnerable()){
            if(p.k==4)hitBoss(200);
            if(p.k==9)boss.chill=boss.rule().chill;
            if(p.k==6){boss.chill=boss.rule().chill;hitBoss(40);}
            if(p.k==10&&abs(boss.row-p.r)<=2&&abs(boss.x-cx(p.c))<2.5*cw)hitBoss(1800);
            if(p.k==8&&abs(boss.row-p.r)<=1&&abs(boss.x-cx(p.c))<155)hitBoss(1800);
        }
        switch(p.k){
            case 23:case 25:
                audio.play(p.k==23?"Play_ChiliBean_PF":"Play_LightningReed_Fire_PF");
                p.burst=duration(p.key());p.released=false;break;
            case 24:
                audio.play("Play_PeaPod_Emerge_PF");
                p.burst=duration("peapod/plantfood_on")+duration(p.key())+duration("peapod/plantfood_off");break;
            case 19:audio.play("Play_Peashooter_Food");p.burst=threeDuration;p.growth=0;break;
            case 22:audio.play("Play_Peashooter_Food");p.burst=splitDuration;break;
            case 20:p.burst=duration(p.key());p.released=false;break;
            case 16:audio.play("twinFood");p.released=false;break;
            case 17:audio.play("melonFood");p.burst=duration(p.key());p.growth=0;break;
            case 26:audio.play("Play_Plant_WinterMelon_Nitro");p.burst=duration(p.key());p.growth=0;break;
            case 18:audio.play("Play_SpringBean_PF");p.burst=duration(p.key());p.released=false;break;
            case 1:case 13:for(int j=-1;j<=1;j++)drop(cx(p.c)+j*45,cy(p.r),75);break;
            case 2:case 27:
                audio.play("Play_Plant_WallNut_Nitro");
                p.hp=seeds[p.k].hp+(p.k==27?12000:4000);break;
            case 3:p.age=seeds[3].arm;break;
            case 4:case 6:case 9:case 10:case 8:case 12:
                for(auto& e:enemies)if(e.targetable()&&e.x<=1290){
                    if(p.k==9||p.k==6){e.freeze=10;e.buttered=p.k==6;}
                    if(p.k==4||p.k==6)hurt(e,p.k==4?200:40);
                    if((p.k==10&&abs(e.row-p.r)<=1)||(p.k==12&&e.row==p.r)||(p.k==8&&abs(e.row-p.r)<=1&&abs(e.x-cx(p.c))<155))hurt(e,1800);
                }
                if(p.k==9)p.hp=0;
        }
    }
    // Plant Food duplicates use the same board restrictions as a seed packet.
    bool openTile(int c,int r,int k){
        if(!row(r)||c<0||c>=9)return false;
        auto& s=stage();
        if(s.boss&&(boss.dying||c>=9-boss.script->grid.reserved||(boss.inLane(r)&&abs(cx(c)-boss.x)<cw*.6)))return false;
        if(bool(stone(c,r))!=(k==11)||(world==2&&c>=5))return false;
        if(auto p=at(c,r)){
            if(k!=p->k||p->ice>0||p->burst>0)return false;
            if(k==24)return p->growth<4;
            return (k==2||k==27)&&p->hp<seeds[k].hp&&done.contains("cowboy15");
        }
        if(world==3){
            for(auto& t:tilesOnBoard)if(t.id=="cart"&&t.c==c&&r>=t.lo&&r<=t.hi)return r==t.r;
            if(s.corral)return false;
        }
        bool water=s.tide>0&&c>=s.tide-1;
        return k==15?water&&!at(c,r,true):!water||at(c,r,true);
    }
    bool canPlant(int c,int r){
        if(selected<0||selected>=int(deck.size())||age<0||cooldown[selected]>0)return false;
        int k=deck[selected];
        return (stage().belt||seeds[k].cost<=sun)&&openTile(c,r,k);
    }
    void use(int c,int r){
        if(c<0||c>=9||!row(r)||age<0)return;
        auto p=at(c,r);
        if(selected==-1&&p&&p->k==20&&!planning&&p->ice<=0&&p->cool<=1e-7&&p->burst<=0){
            p->anim="attack";p->time=0;p->released=false;p->cool=seeds[p->k].lo;
            return;
        }
        if(selected==-2){
            if(!p)p=at(c,r,true);
            if(p&&p->guarded){selected=-1;return;}
            if(p){
                int quarters=planning?4:int(done.contains("pirate12"))+int(done.contains("cowboy11"));
                sun+=p->paid*quarters/4;
                p->hp=0;audio.play("dig");selected=-1;
            }
            return;
        }
        if(selected==-3){
            if(planning||!p||food<=0||p->ice>0||p->k==11||p->k==21||p->burst>0)return;
            --food;selected=-1;audio.play("food");feed(*p);
            for(auto& t:tilesOnBoard)if(t.c==c&&t.r==r&&t.id.starts_with("link"))
                for(auto& u:tilesOnBoard)if(t.id==u.id&&(&t!=&u))if(auto linked=at(u.c,u.r))feed(*linked);
            return;
        }
        for(auto& t:tilesOnBoard)if(t.id=="cart"&&t.c==c&&r>=t.lo&&r<=t.hi&&r!=t.r){
            if(selected==-1&&!p){
                if(auto old=at(c,t.r))old->r=r;
                t.offset+=(t.r-r)*rh;t.r=r;audio.play("Play_UI_Game_RailRoadTrack_Move");
            }
            return;
        }
        if(!canPlant(c,r))return;
        int k=deck[selected];auto& s=stage();int price=s.belt?0:int(seeds[k].cost);
        if(p&&k==24){++p->growth;p->paid+=price;p->hp=seeds[k].hp;p->anim.clear();p->time=0;}
        else if(p&&(k==2||k==27))p->hp=seeds[k].hp;
        else{plant(c,r,k);plants.back().paid=price;}
        sun-=price;fx("plant",2);effects.push_back({"soil/animation",cx(c),cy(r)+38});
        if(s.sunLimit>=0&&(sunSpent+=price)>s.sunLimit){finish(false);return;}
        for(auto& t:tilesOnBoard)if(t.c==c&&t.r==r&&t.id=="goldtile")drop(cx(c),cy(r));
        if(s.belt){deck.erase(deck.begin()+selected);cooldown.erase(cooldown.begin()+selected);}
        else if(!planning)cooldown[selected]=seeds[k].recharge*s.mult;
        selected=-1;
    }
    double target(const Plant& p){
        double x=cx(p.c),goal=1500;
        if(boss.inLane(p.r)||(p.k==25&&(boss.inLane(p.r-1)||boss.inLane(p.r+1)))){
            double d=boss.x-x;
            if(p.k==8?abs(d)<115:p.k==9||p.k==12?abs(d)<51:p.k==10?d>=-46&&d<180:d>=-42)goal=boss.x;
        }
        for(auto& e:enemies)if(e.targetable()&&e.x<1240){
            if(abs(e.row-p.r)>((p.k==10||p.k==19||p.k==25)?1:0))continue;
            double dist=e.x-x;
            if(p.k==8?abs(dist)>110:dist< -42)continue;
            if((p.k==3||p.k==9||p.k==12)&&(dist>45||e.airborne()))continue;
            if(p.k==10&&dist>175)continue;
            goal=min(goal,e.x);
        }
        if(goal==1500&&p.k!=3&&p.k!=8&&p.k!=9&&p.k!=10&&p.k!=12&&p.k!=25)
            for(auto g:graves)if(abs(g.r-p.r)<=(p.k==19?1:0)&&g.c>p.c)goal=min(goal,cx(g.c));
        return goal;
    }
    void springBean(Plant& p){
        auto play=[&](string clip){p.anim=std::move(clip);p.time=0;};
        auto eligible=[](const Enemy& e){
            return e.targetable()&&!e.airborne()&&e.b->id!="cannon"&&e.x<=1290;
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
        for(auto& e:enemies)if(e.row==p.r&&eligible(e)){
            double dx=e.x-cx(p.c);
            if(dx<beanArmLeft||dx>beanArmRight)continue;
            nearby=true;
            if(p.anim=="idle3"&&dx>=beanTriggerLeft&&dx<=beanTriggerRight+e.b->width*.5){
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
            double start=x+s.dx*cw/64,py=y+s.dy+22;
            double speed=boost?coconut.foodSpeed:roll(s.speed,coconut.maxSpeed);
            Shot q{k,p.r,start,py,start,py,leftX+(coconut.explodeX-200)*cw/64,speed*cw/64,s.damage,0};
            q.boost=boost;shots.push_back(q);
            audio.play(boost?"Play_CoconutCannon_PF_Fire":"Play_Coconut_Cannon_Fire");
            return;
        }
        if(k==16){drop(x-19,y);drop(x+19,y-7);return;}
        if(k==17){launchMelon(p,p.r,target(p)-8,melon);fx("melon",3);return;}
        if(k==26){launchMelon(p,p.r,target(p)-8,winter);audio.play("Play_Plant_WinterMelon_Attack");return;}
        if(k==1||k==13){drop(x,y,k==1?50:25+25*(p.age>=30)+25*(p.age>=60));return;}
        if(k==11){if(auto g=stone(p.c,p.r))g->hp=0;p.hp=0;return;}
        if(k==3||k==8||k==9||k==10||k==12){
            if(boss.inLane(p.r)){
                if(k==8&&abs(boss.x-x)<115)hitBoss(30);
                if(k==9&&abs(boss.x-x)<51)boss.chill=boss.rule().chill;
                if(k==10&&boss.x-x>=-46&&boss.x-x<180)hitBoss(30);
                if(k==12&&abs(boss.x-x)<51)hitBoss(s.damage);
            }
            for(auto& e:enemies){
                if(!e.targetable()||abs(e.row-p.r)>(k==10?1:0))continue;
                double dx=e.x-x;
                if(k==8&&abs(dx)<115)hurt(e,30);
                if(k==10&&dx> -46&&dx<180){e.freeze=0;hurt(e,30);}
                if(!e.airborne()&&abs(dx)<(k==3?75:51)){
                    if(k==9){e.freeze=10;e.buttered=false;}
                    if(k==3||k==12)hurt(e,k==3?1800:s.damage);
                }
            }
            if(k==3){effects.push_back({"boom/animation",x,y+38});audio.play("mine");}
            if(k==9)audio.play("ice");
            if(k==8)audio.play("bonk");
            if(k==10){audio.play("fire");effects.push_back({"breath/animation",x+102,y+72});}
            if(k==3||k==9)p.hp=0;
            return;
        }
        double aim=target(p);bool butter=k==6&&p.anim=="attack2";
        double from=x+s.dx;
        Shot q{k,p.r,from,y+s.dy+22,from,y+s.dy+22,clamp(aim-8,from+1,1240.),s.speed*cw/64,butter?40:s.damage,0,butter};
        if(k==22&&p.anim!="attack"){
            if(p.anim=="attack2")shots.push_back(q);
            q.speed=-q.speed;q.origin=q.x=x-s.dx;
            shots.push_back(q);q.wait=.2;
        }
        shots.push_back(q);
        if(k==7&&!boost){q.wait=.13;shots.push_back(q);}
        if(k==4)fx("cabbage",3);else if(k==6)audio.play("kernel");else if(k==5)audio.play("bloom");
        else if(!boost||pick(4)==0)fx("shoot",2);
    }
    void grow(Plant& p){
        if(p.hp<=0||p.ice>0)return;
        p.age+=dt;p.time+=dt;p.cool-=dt;
        if(p.k==21){
            if(p.time<duration(p.key()))return;
            double x=cx(p.c),y=cy(p.r),damage=seeds[p.k].damage;
            for(auto& e:enemies)if(e.targetable()&&abs(e.row-p.r)<=1&&abs(e.x-x)<=1.5*cw)hurt(e,damage);
            if(boss.vulnerable()&&abs(boss.x-x)<=1.5*cw&&
               (boss.covers(p.r)||boss.covers(p.r-1)||boss.covers(p.r+1)))hitBoss(damage);
            for(auto& g:graves)if(abs(g.c-p.c)<=1&&abs(g.r-p.r)<=1)g.hp-=damage;
            effects.push_back({"cherryRear/explosion",x,y});
            effects.push_back({"cherryTop/explosion",x,y});
            audio.play("Play_CherryBomb");p.hp=0;return;
        }
        if(p.k==18){springBean(p);return;}
        if(p.k==23){chiliBean(p);return;}
        if(p.k==24&&!p.anim.empty())podVolley(p);
        if(p.burst>0){
            p.burst-=dt;p.interval-=dt;
            if(p.k==25&&!p.released&&p.time>=lookup(p.key())->release()){
                clouds.push_back({cx(p.c),cy(p.r)-95});
                audio.play("Play_Plant_LightningReed_Nitro_Storm");p.released=true;
            }
            if(p.k==22){
                auto& s=seeds[p.k];
                for(int dir:{1,-1}){
                    int n=dir>0?splitFront:splitBack;
                    double x=cx(p.c)+dir*s.dx,y=cy(p.r)+s.dy+22;
                    for(int i=int((p.time-dt+1e-8)*n/splitDuration);i<int((p.time+1e-8)*n/splitDuration);++i)
                        shots.push_back({22,p.r,x,y,x,y,0,dir*s.speed*cw/64,s.damage,0});
                    if(dir<0&&p.burst<=0)shots.push_back({22,p.r,x,y,x,y,0,-s.speed*cw/64,giantDamage,0});
                }
            }
            if(p.k==19&&p.time+1e-7>=(p.growth+1)*.06){++p.growth;fire(p,true);}
            if(p.k==20&&!p.released){
                auto track=lookup(p.key());
                if(!track||p.time>=track->release()){fire(p,true);p.released=true;}
            }
            if(p.k==16&&!p.released&&p.time>=duration("twinsunflower/plantfood_on")+.1){
                for(int i=0;i<seeds[p.k].suns;++i)drop(cx(p.c)+(i-2)*38,cy(p.r));
                p.released=true;
            }
            if(p.k==17||p.k==26){
                auto releases=p.k==17?melonReleases:winterReleases;
                int count=int(p.k==17?std::size(melonReleases):std::size(winterReleases));
                if(p.growth<count&&p.time>=releases[p.growth]){
                    int i=0;
                    if(boss.vulnerable()&&i++==p.growth)
                        launchMelon(p,int(round(boss.row)),boss.x,p.k==17?megaMelon:megaWinter);
                    for(auto& e:enemies)if(e.targetable()&&e.x<=1290&&i++%count==p.growth)
                        launchMelon(p,e.row,e.x,p.k==17?megaMelon:megaWinter);
                    ++p.growth;
                }
            }
            if(p.interval<=0&&seeds[p.k].rapid>0){fire(p,true);p.interval+=2.5/seeds[p.k].rapid;}
            if(p.burst>0)return;
            p.anim.clear();p.time=0;
        }
        if(!p.anim.empty()){
            auto track=lookup(p.key());
            if(!p.released&&(!track||p.time>=track->release())){fire(p);p.released=true;}
            if(track&&p.time<track->duration())return;
            p.anim.clear();p.time=0;
        }
        if(p.k==20){
            if(p.cool>0&&p.cool<=duration("coconutcannon/recover2")){
                p.anim="recover2";p.time=duration(p.key())-p.cool;p.released=true;
            }
            return;
        }
        // Use the in-between growth clips before switching idle poses.
        if(p.k==13&&p.growth<2&&p.age>=30*(p.growth+1)){
            p.anim="growth_stage"+to_string(++p.growth);p.time=0;p.released=true;return;
        }
        if(p.k==3&&p.growth==0&&p.age+duration("potatomine/recover")>=seeds[3].arm){
            p.growth=1;p.anim="recover";p.time=0;p.released=true;return;
        }
        if(p.k==2||p.k==27||p.k==15||p.cool>0||p.age<seeds[p.k].arm||p.hp<=0)return;
        bool producer=p.k==1||p.k==13||p.k==16;
        bool back=p.k==22&&any_of(enemies.begin(),enemies.end(),[&](auto& e){
            return e.row==p.r&&e.targetable()&&e.x<cx(p.c);
        });
        bool front=!producer&&target(p)!=1500;
        if(!producer&&!front&&!back)return;
        auto& s=seeds[p.k];p.time=0;p.released=false;p.cool=p.k==8?.42:roll(s.lo,s.hi);
        p.anim=producer?"special":p.k==6&&pick(4)==0?"attack2":"attack";
        if(p.k==24){if(p.growth)p.anim+=to_string(p.growth+1);p.released=true;}
        if(back)p.anim=front?"attack2":"attack3";
        if(p.k==8&&target(p)<cx(p.c))p.anim="attack2";
        if(p.k==13)p.anim+="_stage"+to_string(1+int(p.age>=30)+int(p.age>=60));
    }
    bool coconutFlight(Shot& q,double prev){
        Enemy* first=nullptr;
        Grave* stoneHit=nullptr;
        int pushed=0;
        for(auto& e:enemies)if(e.targetable()&&e.row==q.r&&e.x>=prev-34&&e.x<=q.x+32){
            if(q.boost){e.x=q.x+20;e.eating=false;++pushed;}
            else if(!first||e.x<first->x)first=&e;
        }
        double x=first?first->x:1e6;
        if(q.boost){
            q.speed=coconut.foodSpeed*cw/64*(1-(1-coconut.minScale)*min(1.,pushed/coconut.pushCount));
            if(q.x>=q.goal)x=q.x;
        }else{
            for(auto& g:graves)if(g.hp>0&&g.r==q.r&&cx(g.c)>=prev-30&&cx(g.c)<=q.x+30&&cx(g.c)<x){
                stoneHit=&g;x=cx(g.c);
            }
        }
        bool direct=boss.inLane(q.r)&&boss.x>=prev-50&&boss.x<=q.x+50&&boss.x<x;
        if(direct)x=boss.x;
        if(x>1400)return q.x>1370;
        double splash=q.boost?coconut.foodSplash:coconut.splash;
        if(direct)hitBoss(q.boost?splash:q.damage);
        for(auto& e:enemies)if(e.targetable()&&abs(e.row-q.r)<=1&&abs(e.x-x)<=1.5*cw)
            hurt(e,!direct&&!stoneHit&&first==&e?q.damage:splash);
        for(auto& g:graves)if(abs(g.r-q.r)<=1&&abs(cx(g.c)-x)<=1.5*cw)
            g.hp-=!direct&&stoneHit==&g?q.damage:splash;
        effects.push_back({"coconut/coconut_explosion",x,cy(q.r)+55});
        audio.play("coconutImpact");return true;
    }
    bool travel(Shot& q){
        if(q.wait>0){q.wait-=dt;return false;}
        double prev=q.x;q.x+=q.speed*dt;
        if(q.k==20)return coconutFlight(q,prev);
        if(q.k==19&&q.vy!=0){
            double next=q.boost?q.vy:copysign(max(0.,abs(q.vy)-350*rh/76*dt),q.vy);
            q.y+=(q.vy+next)*.5*dt;q.vy=next;
            q.r=int(floor((q.y+8-topY)/rh));
            if(!row(q.r))return true;
        }
        bool arc=q.k==4||q.k==6||q.lob;
        if(arc){
            double f=q.lob?min(1.,(q.flight+=dt)/q.lob->seconds):clamp((q.x-q.origin)/(q.goal-q.origin),0.,1.);
            double height=q.lob?q.lob->height*.64:min(230.,80.+(q.goal-q.origin)*.28);
            q.y=q.startY+((cy(q.r)-25)-q.startY)*f-4*f*(1-f)*height;
            if(f<1)return false;
            q.x=q.goal;
        }
        bool boom=q.k==5;
        if(boom&&q.speed<0)q.x=max(q.origin,q.x);
        double closest=1e6;Enemy* zombie=nullptr;Grave* grave=nullptr;
        auto contact=[&](double x,double width){
            if(arc)return abs(x-q.goal)<width+19?abs(x-q.goal):1e7;
            // Sort by first contact with the leading edge, including return flights.
            if(x+width<min(prev,q.x)||x-width>max(prev,q.x))return 1e7;
            return max(0.,(q.speed>0?x-prev:prev-x)-width);
        };
        for(auto& e:enemies)if(e.targetable()&&e.row==q.r&&!q.hits.count(e.number)){
            double d=contact(e.x,e.b->width*.65+(q.k==24&&q.boost?20*cw/64:0));
            if(d<closest){closest=d;zombie=&e;}
        }
        for(auto& g:graves)if(g.hp>0&&g.r==q.r&&!q.hits.count(-1-g.c)){
            double d=contact(cx(g.c),30);
            if(d<closest){closest=d;grave=&g;}
        }
        if(!q.lob&&boss.inLane(q.r)&&!q.hits.contains(0)){
            double d=contact(boss.x,50);
            if(d<closest){
                if(q.butter)boss.chill=boss.rule().chill;
                hitBoss(q.damage);q.hits.insert(0);
                effects.push_back({q.k==4?"splatCabbage/animation":"splat/animation",boss.x-42,q.y+20});
                fx("splat",3);
                if(!boom)return true;
                if(q.speed>0){q.speed=-q.speed;q.hits.clear();}
                return false;
            }
        }
        if(q.lob){
            bool direct=boss.inLane(q.r)&&contact(boss.x,50)<closest;
            if(boss.vulnerable()&&abs(boss.x-q.goal)<=cw*1.5&&
               (boss.covers(q.r)||boss.covers(q.r-1)||boss.covers(q.r+1))){
                if(q.k==26)boss.chill=winterChill;
                hitBoss(direct?q.damage:q.lob->splash);
            }
            for(auto& e:enemies)if(e.targetable()&&abs(e.row-q.r)<=1&&abs(e.x-q.goal)<=cw*1.5){
                if(q.k==26)e.chill=winterChill;
                hurt(e,!direct && &e==zombie && !grave?q.damage:q.lob->splash);
            }
            for(auto& g:graves)if(g.hp>0&&abs(g.r-q.r)<=1&&abs(cx(g.c)-q.goal)<=cw*1.5)
                g.hp-=(!direct && &g==grave?q.damage:q.lob->splash);
            if(q.k==26){
                effects.push_back({q.lob==&megaWinter?"megaWinter/plantfood_WintermelonExplode":"splatWinter/animation",q.goal,cy(q.r)+39});
                audio.play("Play_Plant_WinterMelon_Impact");return true;
            }
            effects.push_back({q.lob==&megaMelon?"megaMelon/plantfood_MelonExplode":"splatMelon/animation",q.goal,cy(q.r)+39});
            fx("melonHit",2);return true;
        }
        if(grave||zombie){
            if(grave){grave->hp-=q.damage;q.hits.insert(-1-grave->c);}
            else{
                auto& e=*zombie;
                if(q.k==24&&q.boost)audio.play("Play_Plant_Peapod_Impact_Nitro");
                else if(e.armor>0&&e.b->id=="poncho")audio.play(e.gear()==4?"Play_PonchoZombie_ImpactPoncho":"Play_Zomb_WildWest_Poncho_Impact_Metal");
                else if(e.armor>0&&e.b->gear)fx(e.b->gear==1?"cone":"bucket",2);else fx("splat",3);
                hurt(e,q.damage);q.hits.insert(e.number);
                if(q.butter){e.freeze=4;e.buttered=true;}
                if(q.k==14&&pick(2)==0)e.x+=36;
            }
            string impact=q.butter?"splatButter":q.k==4?"splatCabbage":q.k==6?"splatKernel":q.k==14?"splatRock":"splat";
            double hitX=arc?q.goal:prev+copysign(closest,q.speed);
            if(q.k==24&&q.boost)effects.push_back({"podSplat/animation",hitX,q.y});
            else effects.push_back({impact+"/animation",hitX,q.y+(impact=="splat"?16:24)});
            if(!boom)return true;
        }
        if(boom&&q.speed>0&&(q.x>=1240||q.hits.size()>=3)){q.speed=-q.speed;q.hits.clear();}
        return arc||q.x>1370||(q.speed<0&&q.x<=(boom?q.origin:330));
    }
    void westCues(const Enemy& e,double before){
        string clip=e.dead?"die":e.action.empty()?(e.eating?"eat":"walk"):e.action;
        auto play=[&](auto& cues){
            double len=duration(e.key()),t=fmod(before,len);
            for(auto& cue:cues)if(clip==cue.clip&&t<=cue.time&&cue.time<t+(e.time-before))audio.play(cue.event);
        };
        if(e.b->id=="west_bull")play(bullCues);else play(gargCues);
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
        }else if(id=="cowboy_gargantuar"){
            // The PAM labels split the wind-up from its impact or release frame.
            double prev=e.time-dt;
            if(!e.action.empty()){
                bool smash=e.action=="eat"||e.action=="smash_left";
                double total=smash?duration("cowboy_gargantuar/eat")+duration("cowboy_gargantuar/smash_left"):
                                   duration("cowboy_gargantuar/fire")+duration("cowboy_gargantuar/cannon_fire");
                e.time=prev+dt*total/(smash?westSmashDuration:westThrowImpDuration);
            }
            westCues(e,prev);
            if(!e.action.empty()){
                if(e.time>=duration(e.key())){
                    if(e.action=="eat"){
                        e.perform("smash_left");
                        if(auto p=at(e.smashColumn,e.row);p&&p->burst<=0){
                            p->hp-=westSmashDamage;
                            if(p->guarded&&p->hp<=0)finish(false);
                        }
                    }else if(e.action=="fire"){
                        e.perform("cannon_fire");e.released=true;++e.impsPending;
                        audio.play("Play_Zomb_WildWest_Gargantuar_Mvmt_Attack_Swing");
                    }else e.perform("");
                }
                return true;
            }
            if(!e.released&&e.hp<=e.b->hp*westThrowHP&&e.x>leftX+(westMinPosXThrowImp-200)*cw/64){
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
    void walk(Enemy& e,vector<pair<int,double>>& parrots){
        if(e.delay>0){e.delay-=dt;return;}
        if(e.dead){
            if(e.time==0&&e.b->id=="cannon")audio.play("Play_Zomb_Pirate_Imp_Mvmt_Cannon_Death");
            e.time+=dt;
            if(e.b->id=="cowboy_gargantuar")westCues(e,e.time-dt);
            return;
        }
        if(e.bounce>0){
            e.x+=beanKnockbackOffset*min(dt,e.bounce)/beanKnockbackTime;
            e.bounce=max(0.,e.bounce-dt);
            if(e.bounce<1e-8){
                e.bounce=0;
                if(world==2&&!plank(e.row)&&e.x>=cx(5)-cw/2&&e.x<cx(8)+cw/2){
                    effects.push_back({"ripple/ripple",e.x,cy(e.row)+28});
                    hurt(e,e.hp+e.armor);e.time=duration(e.key());
                }
            }
            return;
        }
        if(e.stormGoal>0){
            e.time+=dt;
            double intro=duration("stormFront/intro"),outro=duration("stormFront/outro");
            if(e.time>intro)e.x=max(e.stormGoal,e.x-295*dt);
            if(e.time>=e.landing+outro){e.stormGoal=0;e.time=0;}
            return;
        }
        e.flash-=dt;
        bool stunned=e.gas>0;
        if(stunned)e.gas=max(0.,e.gas-dt);
        if(e.freeze>0){
            if(!e.buttered&&e.b->id=="prospector"&&!e.reverse)e.doused=true;
            e.freeze-=dt;return;
        }
        if(stunned)return;
        if(e.chill>0){
            e.chill=max(0.,e.chill-dt);
            if(int(round(e.chill/dt))%2)return;
        }
        e.time+=dt;e.bite-=dt;e.skill-=dt;auto& id=e.b->id;
        if(world==3){
            if(e.time<=dt&&e.skill>=7-dt&&e.action.empty()){
                if(id=="poncho")audio.play("Play_Zomb_WildWest_Pancho_Vox");
                if(id=="cowboy_gargantuar")audio.play("Play_Zomb_WildWest_Gargantuar_Mvmt_Idle");
            }
            if(westAction(e)){if(!e.dead)checkMower(e);return;}
        }
        if(id=="prospector"&&!e.doused){
            if(e.action=="blastoff"){
                if(e.time>=lookup(e.key())->release()){
                    e.impFrom=e.x;e.impTo=cx(0)-cw*.5;e.impY=0;
                    e.landing=minerTimeToTravel;e.impHeight=minerApex*.64;
                    e.perform("fly");audio.play("Play_Prospector_TakeOff");
                }
                return;
            }
            if(e.action=="fly"){
                double f=min(1.,e.time/e.landing);
                e.x=e.impFrom+(e.impTo-e.impFrom)*f;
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
            if(m>371&&abs(m-e.x)<50){hurt(e,e.hp);return;}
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
                effects.push_back({e.key(),e.x,cy(e.row)+42,e.time});
                e.impsPending=cannonExplosionImpSpawnCount;
                hurt(e,e.hp);e.time=duration(e.key());
            }
            return;
        }
        if((id=="pirate_imp"||id=="west_bullrider")&&e.action=="fly"){
            double f=min(1.,e.time/e.landing);
            e.x=e.impFrom+(e.impTo-e.impFrom)*f;
            if(f>=1){
                if(id=="pirate_imp"&&e.x>=cx(5)-cw/2&&!plank(e.row)){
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
                if(e.action=="power"&&id=="ra"){
                    auto sunDrop=find_if(drops.begin(),drops.end(),[](auto& d){return d.value>0;});
                    if(sunDrop!=drops.end()){audio.play("ra");drops.erase(sunDrop);}
                }else if(e.action=="power"&&id=="tomb_raiser"){
                    int c=pick(5)+3;
                    if(!at(c,e.row)&&!stone(c,e.row)){graves.push_back({c,e.row});audio.play("rise");}
                }else if(e.action=="parrot_release")parrots.push_back({e.row,e.x});
            }
            if(e.time>=track->duration()){
                if(id=="west_bullrider"&&e.action=="land"){
                    e.perform("get up");audio.play("Play_Zomb_WildWest_Imp_VO_Giggle");
                }else if(e.action=="power_up")e.perform("power");
                else if(id=="ra"&&e.action=="power")e.perform("power_down");
                else e.perform("");
            }
            return;
        }
        if(e.skill<=0&&e.x<1170&&!e.eating&&id!="chicken_farmer"){
            e.skill=12;
            if(id=="ra"&&any_of(drops.begin(),drops.end(),[](auto& d){return d.value>0;}))e.perform("power_up");
            if(id=="pirate_captain")e.perform("parrot_release");
            if(id=="tomb_raiser")e.perform("power");
            if(!e.action.empty())return;
        }
        if(!e.shift)for(auto& t:tilesOnBoard)if(t.id.starts_with("slider")&&t.r==e.row&&abs(cx(t.c)-e.x)<10){
            e.shift=true;e.row=clamp(e.row+(t.id=="slider_up"?-1:1),0,4);break;
        }
        Plant* meal=nullptr;
        if(id!="piano")for(auto& p:plants)if(p.r==e.row&&p.hp>0&&p.k!=12&&p.k!=11&&p.k!=15){
            if(p.k==18&&(p.anim=="attack"||p.anim=="idle3"||p.burst>0)&&!e.airborne())continue;
            double d=(e.x-cx(p.c))*(e.reverse?-1:1);
            if(d>=-25&&d<=29+e.b->bite&&(!meal||meal->c<p.c))meal=&p;
        }
        if(meal&&id=="cowboy_gargantuar"){e.smashColumn=meal->c;e.perform("eat");return;}
        if(bool(meal)!=e.eating){e.eating=bool(meal);e.time=0;e.bite=.26;}
        if(meal){
            if(e.bite<=1e-9){
                if(meal->k==23){
                    if(meal->burst<=0)eatChili(*meal,e);
                    return;
                }
                e.bite+=.5;fx("bite",3);
                if(id=="explorer"||id=="barrelroller"||id=="pirate_captain_parrot"||!e.b->dps)meal->hp=0;
                else if(meal->ice>0)meal->ice-=e.b->dps*.5;
                else meal->hp-=e.b->dps*.5;
                if(meal->guarded&&meal->hp<=0){finish(false);return;}
                if(id=="pirate_captain_parrot")hurt(e,500);
            }
        }else e.x+=(e.reverse?1:-1)*dt*cw*e.b->speed*e.rate;
        if(e.reverse&&e.x>1280){e.dead=true;e.time=duration(e.key());return;}
        checkMower(e);
    }
    void checkMower(Enemy& e){
        if(stage().flowers&&abs(e.x-(leftX+stage().flowers*cw))<6&&!e.airborne()){
            finish(false);return;
        }
        auto& m=mower[e.row];
        if(e.x<=m+35&&m<1400&&e.x>m-65){
            if(m==371){m+=1;audio.play("mower");}
            hurt(e,50000);
        }
        if(e.x<330&&!e.dead)finish(false);
    }
    void tick(){
        if(page!=Page::Play)return;
        for(auto& e:effects)e.age+=dt;
        erase_if(effects,[&](auto& e){return e.age>((e.dx||e.dy)?reedDecay:duration(e.id));});
        for(auto& p:plants)if(p.hp<=0){
            if(p.guarded||(stage().lossLimit>=0&&++plantsLost>stage().lossLimit)){finish(false);return;}
        }
        for(auto& t:tilesOnBoard)if(t.offset!=0)t.offset-=clamp(t.offset,-dt*1100,dt*1100);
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
        if(age<0){if(age>=-1.2&&age-dt< -1.2)audio.play("set");if(age>=-.6&&age-dt<-.6)audio.play("go");return;}
        if(s.corral&&wave==0&&plants.empty()){
            if(deck.empty()){deck=s.deck;cooldown.assign(deck.size(),0);}
            return;
        }
        for(auto& c:cooldown)c=max(0.,c-dt);
        if(s.belt){
            beltTimer-=dt;
            if(beltTimer<=1e-8&&deck.size()<9&&!s.delays.empty()){
                vector<double> weights;
                for(size_t i=0;i<s.packets.size();++i){
                    int k=s.deck[i],n=int(count(deck.begin(),deck.end(),k));
                    for(auto& p:plants)if(p.k==k&&p.hp>0)n+=k==24?1+p.growth:1;
                    auto& rule=s.packets[i];
                    double factor=n<rule.minCount?rule.minFactor:
                        rule.maxCount>=0&&n>=rule.maxCount?rule.maxFactor:1.;
                    weights.push_back(wave<rule.fromWave?0.:rule.weight*factor);
                }
                if(any_of(weights.begin(),weights.end(),[](double w){return w>0;})){
                    int i=discrete_distribution<int>(weights.begin(),weights.end())(rng);
                    deck.push_back(s.deck[i]);cooldown.push_back(0);
                }
                for(auto d:s.delays)if(int(deck.size())>=d.maxPackets)beltTimer=d.delay;
            }
        }else if(s.standFood<0&&world!=7&&(sunTimer-=dt)<=0){
            drops.push_back({roll(465,1130),70,roll(260,659),0,sunValue});
            sunTimer=min(s.cap,s.base+skyCount++*s.inc+roll(0,s.range));
        }
        for(auto& item:drops){item.y=min(item.end,item.y+dt*98);if(item.y>=item.end)item.age+=dt;}
        erase_if(drops,[](auto& d){return d.age>sunLifetime;});
        waveTimer-=dt;waveAge+=dt;
        double hp=0;for(auto& e:enemies)if(!e.dead)hp+=e.hp+e.armor;
        if(wave<s.waves.size()&&(waveTimer<=0||(wave&&waveAge>5&&hp<=threshold)))sendWave();
        if(!enemies.empty()&&(groan-=dt)<=0){
            if(world==1)fx("egyptGroan",10);else if(world==2)fx("pirateGroan",5);else if(world==3)fx("cowboyGroan",8);else fx("groan",5);
            groan=roll(6,13);
        }
        for(auto& p:plants)grow(p);
        if(newBeans)duplicateBeans();
        if(!chains.empty()||!clouds.empty())lightning();
        erase_if(shots,[&](Shot& q){return travel(q);});
        vector<pair<int,double>> parrots;
        for(auto& e:enemies){walk(e,parrots);if(page!=Page::Play)return;}
        for(auto [r,x]:parrots)spawn("pirate_captain_parrot",r,x-24);
        // A launch may reallocate enemies. Copy the source before adding
        // any imps and only visit enemies present at the start of the pass.
        for(size_t i=enemies.size();i-->0;)if(enemies[i].impsPending){
            int r=enemies[i].row,n=enemies[i].impsPending;
            double from=enemies[i].x-62;
            bool burst=enemies[i].action=="final_die";
            enemies[i].impsPending=0;
            if(world==3){
                auto& id=enemies[i].b->id;
                double x=enemies[i].x;
                if(id=="chicken_farmer"){
                    spawn("chicken",clamp(r+pick(3)-1,0,4),x);
                }else{
                    bool bull=id=="west_bull";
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
        for(auto& m:mower)if(m>371&&m<1400)m+=dt*540;
        erase_if(enemies,[&](auto& e){return e.dead&&e.time>=duration(e.key());});
        erase_if(graves,[](auto& g){return g.hp<=0;});
        if(!s.boss&&wave==s.waves.size()&&enemies.empty())finish(true);
    }
};
