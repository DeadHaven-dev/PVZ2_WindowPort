#pragma once
#include <bit>
#include <span>
#include "game_data.h"
#include "world_data.h"
#include "egypt_art_data.h"
#include "egypt_data.h"
#include "mummy_art_data.h"
#include "pirate_art_data.h"
#include "pirate_data.h"
#include "voyage_art_data.h"
#include "crew_art_data.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <random>
#include <string>
#include <vector>
#include "pyramid_board.h"
#include "adventure_progress.h"

// Avoid a one-frame slip when accumulated 1/60 s steps land just short
// of a 30 Hz PAM boundary. Collision, animation and jaw sounds share this clock.
inline unsigned animationFrame(double t,unsigned rate){
    return unsigned(std::max(0.,t)*rate+1.e-7);
}

enum class Scene { splash, title, service, intro, loading, outro, tutorialPrompt, days, settings, players, rename, controls, lawn, pickup, reward, lost, story, chooser, album, map, universe, worldPreview, pyramidHall, resetPick, resetConfirm, resetLoss };
enum class Kind { pea, flower, nut, mine, cabbage, iceberg, bonk, repeater, bloomerang, buster, twinSun, three, kernel, melon, snap, spike, coco, bean, shovel, food, none };
enum class Lesson { plantPea, collectSun, secondPea, flowers, dig, defend };
enum class Cue { ready, set, startPlant, shot, splat, coneHit, bucketHit, bite, crunch, finishBite, prize, mower, mineRise, blast, dave, penny, click, plant, dig, select, coin, sun, hugeWarning, secondWarning, lastWarning, flagSiren, finalWave, shovelLift, groan, crowd, egyptGroan, tacoBite, arrival, logo, pan, playDown, playUp, nextDown, nextUp, limb, mummyFall, swingRope, gullCall, gullFlap, gullLoss, snapAttack, snapPower, spikePower, barrelHit, barrelBreak, parrotVoice, parrotWings, impVoices, boatShoot, boatBreak, boatEnd, boatRoll, cocoFire, cocoBoom, cocoPower, beanKick, beanPower, beanPick, fire, ice, punch, toss, coinFall, silver, mowerEnter, loss, tunnel, offerSeeds, startSeeds, siphon, raDeath,
    incoming, fastOn, fastOff, mapMenuDown, mapMenuUp, universeDown, universeUp, zoomDown, zoomUp, revealNode, revealPath,
    dissolve, gate, deny, mapPrize, mapVoice, mapLevel, optionsDown, optionsUp, tabDown, tabUp,
    backTab, rockDown, rockUp, foodDrop, foodPick, foodArm, foodOff, foodFail, foodApply, foodBuy,
    rapidFire, bloom, fortify, cloneMines, cabbageVolley, lob, lobImpact, volleyImpact, sandWarning, sandRumble, crumble, panelHit, panelBreak, powerOn, powerOff, pinch, sweep, zap, freezeOne, freezeBoard, scorch, bagDrop, bagOpen, boneCharge, boneThrow, tombRise, cardFlip, cardSuccess, shellHit, shellBreak, bonk, uppercut, flurry, flurryHit, cannon, cannonHit, specialDrop, noteOpen, beltArrive, pyramid, discAttack, discHit, discPower, discEnd, gateDown, gateUp, gateOpen, starAward, starSpin, jewelSpawn, jewelGround, jewelGet, keyGround, keyGet, busterBite, doubleBloom, kernelStart, kernelFood, kernelLand, melonStart, melonFood, melonLand, goalMiss, goalFlash, goalMet, moldWin, starPurchaseDown, starPurchaseUp, starGateUp, bookDown, bookUp, bookCloseDown, bookCloseUp, bookPlant, bookZombie, bookUpgrade, bookSelect,
    cheerShort, cheerShout, cheerShout2, cheerCrazy,
    doomReveal, doomFlip, doomReverse, doomSlide, doomSlideBack, doomSelect, doomAcceptDown, doomAcceptUp,
    doomStartDown, doomStartUp, doomQuitDown, doomQuitUp, doomNextDown, doomNextUp, doomCashDown, doomCashUp };
enum class TutorialChoice { undecided, play, skip };
struct Profile { int cleared=0; bool music=true,effects=true; int coins=0; TutorialChoice choice=TutorialChoice::undecided; bool mapUnlocked=false; int egyptCleared=0;
    int gateMask=0,prizes=0,sideStars=0,bonusKeys=0;
    int lootTicks=0,keyTicks=0;
    unsigned rollSeed=0,dayStarBits=0;
    bool pirateUnlocked=false;
    PyramidRun run{};
    int pirateCleared=0;
    int pirateKeys=0;
    bool gardenUpgrades=true;
    bool assist=false;
    std::array<int,3> cannonBest{};
    adventure::Progress adventure{};
    unsigned long long resetGeneration=0;
    bool medal(int index) const {
        return index>=0 && index<int(cannonBest.size()) && cannonBest[index]>=gameData::courses[index+1].target;
    }
    bool shovelBonus() const {return gardenUpgrades && medal(2);}
    bool extraSun() const {return gardenUpgrades && prize(4);}
    bool extraFood() const {return gardenUpgrades && prize(3);}
    bool operator==(const Profile&) const = default;
    int progress() const {return std::max(mapUnlocked?1:0,egyptCleared);}
    int storyPlants() const {
        const int n=progress();
        return 4+(n>=2)+(n>=5)+(n>=8)+(n>=9);
    }
    bool gate(int index) const {return index>=0 && (gateMask&(1<<index));}
    bool prize(int index) const {return index>=0 && (prizes&(1<<index));}
    bool sideWon(int day) const {return day>=15 && day<=27 && (sideStars&(1<<(day-15)));}
    // Single-star levels were already playable before challenge saves.
    // A completed one contributes its star even when loading that older format.
    int dayStars(int day) const {
        if(day<1 || day>11 || day>progress())return 0;
        auto data=gameData::starDays[day-1];
        if(data.always)return 1;
        return std::popcount((dayStarBits>>(3*(day-1)))&7u);
    }
    int storyStars() const {
        int total=0;
        for(int day=1;day<=11;++day)total+=dayStars(day);
        return total;
    }
    int starCount() const {return storyStars()+std::popcount(unsigned(sideStars));}
    // The guaranteed stars on Days 5, 8 and 11 pay for the voyage.
    // Recalculate older gardens from earned stars so nobody pays twice.
    static constexpr int passageCost=3;
    int balance() const {return starCount()-(pirateUnlocked?passageCost:0);}
    bool canCross() const {return !pirateUnlocked && progress()>=11 && balance()>=passageCost;}
    // First clears live in the profile already. Derive the awards so an
    // older garden gets full credit, and two open windows can't pay twice.
    static constexpr int gateDay[]={3,6,7,8,9};
    static_assert(std::size(gateDay)==std::size(gameData::gateCosts));
    static constexpr int totalKeyCost(){
        int n=0;for(int cost:gameData::gateCosts)n+=cost;return n;
    }
    int clearKeys() const {
        return std::min(totalKeyCost(),std::clamp(progress()-2,0,9)+std::popcount(unsigned(sideStars)&8191u));
    }
    int keys() const {
        int value=bonusKeys+clearKeys();
        for(int i=0;i<int(std::size(gameData::gateCosts));++i)if(gate(i))value-=gameData::gateCosts[i];
        return value;
    }
};
struct Plant {
    Kind kind = Kind::none;
    double hp = 0, timer = 0, motion = 0, age = 0;
    bool backwards = false;
    double flash = 0;
    double boost=-1, shield=0, fading=0;
    int released=0,target=-1,swing=0;
    double idleStart=0;
    int sunSpent=0;
    bool lobber() const {return kind==Kind::cabbage || kind==Kind::kernel || kind==Kind::melon;}
    // Pult attacks finish at the loaded pose that starts the idle clip.
    // Keep the local clock independent of level time and the tile index.
    double idleTime() const {return age-idleStart;}
    void advancePose(double dt){
        age+=dt;
        if(lobber() && (motion>0 || boost>=0)){
            idleStart=age;
            if(motion<=dt+1.e-8)motion=0.;
        }
        motion=std::max(0.,motion-dt);
    }
};
struct Zombie {
    int row, armor; double x, hp, phase; bool eating=false; int wave=-1; double flash=0;
    bool egypt=false,ra=false;
    int stolen=0;
    double spell=-1;
    bool carrier=false;
    int id=0;
    double wind=-1,land=0;
    int camelPart=-1,formation=0;
    double surprise=0,lift=0;
    bool powerKill=false,explorer=false,torch=false;
    double frozen=0;
    bool raiser=false;
    int bonesLeft=0,castingLeft=0,boneTarget=-1;
    double raiseWait=0;
    bool pharaoh=false,emerging=false;
    int loot=0;
    double butter=0;
    double arcTime=0;
    unsigned arcSeed=0;
    double pace=1;
    bool armLost=false,headless=false,lowering=false;
    int claimed=0;
    struct Toss {
        double fromX=0,fromY=0,toX=0,toY=0,z=0;
    } toss;
    bool pirate=false,swash=false,missDeck=false,gull=false;
    enum Crew { regular, roller, turret, captain, imp, parrot } crew=regular;
    double barrel=0,actionTime=0,cool=0,hang=0,airY=0,startX=0,endX=0,travelTime=0,peak=0,raidWait=0;
    int ammo=0,owner=0,perch=-1,path=-1;
    double pathDistance=0;
    bool away=false;
    double swingAge=-1,wingClock=0,callClock=0;
};
struct Debris { int row; double x; bool head; double age=0; int image=0; double dx=0,dy=0; };
struct Pea {
    int row; double x; bool giant=false; double age=0;
    double speed=0,dy=0,offset=0;
    bool curve=false;
    double elevation=0,scale=1;
    double screenOffset() const {return offset-elevation;}
};
struct Drop {
    double x,y,ground,age=0,settled=0,drift=0,origin=0;
    int claimant=0;
    double claim=0,dx=0,dy=0,dz=0;
    bool flying=false;
};
struct Burst { int tile; double age=0; };
struct Soil { int tile; bool dig; double age=0; };
struct MowerImpact { int row; double x; int clip; double phase,age=0; };
struct Effect {
    int row; double x, age=0; bool death=false, flag=false, egypt=false, ra=false, explorer=false, raiser=false, pharaoh=false, giant=false;
    double impactOffset=0;
    bool pirate=false,swash=false,gull=false;
    int special=0;
    double lifetime=0,yOffset=0;
    int clip() const {
        if(special)return special;
        using namespace gameData;
        if(!death)return giant?giantSplat:peaSplat;
        if(pirate)return gull?gullDie:swash?swashDie:flag?deckFlagDie:deckDie;
        if(pharaoh)return pharaohFall;
        if(raiser)return raiserFall;
        if(explorer)return explorerFall;
        if(egypt)return ra?raDie:flag?egyptFlagDie:mummyDie;
        return flag?flagDie:zombieDie;
    }
    bool finished() const {
        if(special)return age>=lifetime;
        using namespace gameData;
        if(!death)return age>=(giant?giantSplatFrames/30.:peaSplatDuration);
        if(pirate)return age>=(gull?gullDieDuration:swash?swashDieDuration:flag?deckFlagDieDuration:deckDieDuration);
        if(pharaoh)return age>=pharaohFallFrames/30.;
        if(raiser)return age>=raiserFallFrames/30.;
        if(explorer)return age>=explorerFallFrames/30.;
        if(egypt)return age>=(ra?raDieDuration:flag?egyptFlagDieDuration:mummyDieDuration);
        return age>=(flag?flagDieDuration:zombieDieDuration);
    }
};
struct CollectedSun { double x,y,phase,duration,age=0; int amount=0; };
struct Mower {
    double x=210;
    bool running=false,used=false;
    double launched=-1,age=0,slow=0;
    // 0x2d1fe0. Hit resistance peaks at the midpoint of a half-second pulse.
    double speed() const {
        double u=1.-std::abs(1.-4.*std::clamp(slow,0.,.5));
        return 200.-100.*u*(2.-u);
    }
};

struct Game {
    static constexpr double left=256, top=201, cell=82, lane=96;
    // The original tile centers are (232 + 64*c, 222 + 76*r).
    // Convert world distances, leaving PAM-local offsets in screen pixels.
    static constexpr double boardUnit=cell/64.,rowUnit=lane/76.;
    static constexpr double mineRiseTime=15,armingTime=mineRiseTime+gameData::mineRiseDuration;
    // Android onShowReady, onShowSet, onShowPlant and onFinishReadySetPlant callbacks.
    static constexpr double showReady=1.5,showSet=2.,showPlant=2.5,openingEnd=3.32;
    static constexpr double previewDuration=3.95,shovelAdviceDuration=3.35;
    // The walkthrough uses the later 50-sun rules and a centered projectile in the mouth.
    static constexpr int pickupSun=50;
    // SUN has a large transparent border. Its rays span ~64 of 128 pixels.
    // The visible disc and glow in the walkthrough are about 43/52 of a tile.
    static constexpr double sunZoom=cell*(43./52)/64, sunRadius=gameData::sunSize/2;
    static constexpr double skySpeed=84;
    static constexpr double projectileY=gameData::projectileCenterY;
    // 142 pixels in 16 walkthrough frames, on a board with 52 px columns.
    static constexpr double projectileSpeed=(142.*30/16)*cell/52;
    // Day 2 onward uses the PeaDefault action in this expansion. The
    // walkthrough-calibrated speed is retained for the opening sequence.
    void launchPea(int row,double x,int rapidIndex=-1){
        Pea p{row,x};
        if(stage>=5){
            p.speed=gameData::peaSpeed*boardUnit;
            p.scale=jitter(gameData::peaScaleMin,gameData::peaScaleMax);
        }
        if(rapidIndex>=0){
            // PeashooterPlantfood, ARM 0x3ce1bc..0x3ce2ac. The shot uses
            // the plant's normal projectile, then offsets its ground track
            // and height in opposite directions and accelerates it.
            double wave=std::sin(rapidIndex*10.);
            p.offset=5*rowUnit*wave;p.elevation=-10*rowUnit*wave;
            p.speed=gameData::peaSpeed*boardUnit*(1+jitter(0,.7));
        }
        peas.push_back(p);
    }
    Scene scene=Scene::splash;
    Profile profile;
    int stage=0, wave=0, spawned=0, defeated=0, sun=0, skyDrops=0, lines=0;
    bool paused=false, coinWaiting=false, coinCollected=false;
    bool flagWarning=false,secondCountdown=false,fast=false;
    double defenseAge=0,groanTimer=0;
    double displayedSun=0;
    double waveAge=0, waveHealth=0, splatWait=0, shellWait=0;
    int nextWaveHealth=0;
    double coinX=0, coinY=0, time=0, storyTime=0, spawnTimer=3, dropTimer=gameData::initialSkyDelay, banner=0, feedbackTime=0;
    double rewardX=512,rewardY=400,rewardAge=0,revealAge=-1;
    static constexpr double pickupDelay=1.15, revealDuration=3.05;
    static double bonusLaunch(int row){return .18+.19*row;}
    static constexpr double bonusTravel=.87;
    static constexpr double battleStart=7.30,logoAt=9.9,battleEnd=19.4,introDuration=24.4,loadDuration=2.15;
    double movieTime=0, pennyTime=-2.7;
    bool inMovie() const {return scene==Scene::intro || scene==Scene::loading || scene==Scene::outro;}
    // egypt() historically denotes all adventure boards with the extended rules.
    bool egypt() const {return stage>=4;}
    static constexpr int pirateStage=29;
    static constexpr int pirateCount=10, cannonStage=pirateStage+pirateCount;
    static_assert(std::size(gameData::deckDays)==pirateCount+std::size(gameData::courses)-1);
    int pirateIndex() const {return stage-pirateStage;}
    bool pirateDay() const {return pirateIndex()>=0 && pirateIndex()<int(std::size(gameData::deckDays));}
    int cannonIndex() const {return stage-cannonStage;}
    bool cannonChallenge() const {return stage>=cannonStage && pirateDay();}
    int courseIndex() const {return cannonChallenge()?cannonIndex()+1:0;}
    const gameData::Course& course() const {return gameData::courses[courseIndex()];}
    bool newRecord=false;
    void recordScore(){
        if(!cannonChallenge())return;
        auto& best=profile.cannonBest[cannonIndex()];
        newRecord=galleryScore>best;
        best=std::max(best,galleryScore);
    }
    const gameData::DeckDay& voyage() const {return gameData::deckDays[pirateIndex()];}
    int deckReward() const {return voyage().reward;}
    bool shootingGallery() const {return stage==pirateStage+4 || cannonChallenge();}
    bool cannonLesson() const {return stage==pirateStage+4 && !deckReplay;}
    bool seaFinale() const {return stage==pirateStage+9;}
    bool noteDay() const {return stage==13 || stage==pirateStage+8;}
    bool deckReplay=false,deckPractice=false;
    bool plank(int row) const {return pirateDay() && (voyage().mask&(1<<row))!=0;}
    int musicMode() const {
        return pirateDay()?voyage().music:stage>=4 && stage<=sideLimit?gameData::egyptMusicMode[stage-4]:0;
    }
    static constexpr int lastDay=11,dynamicDays=1+int(std::size(gameData::trails));
    double nextPathDuration() const {
        int i=profile.progress()-1;
        return i>=0 && i<dynamicDays-1?.10*gameData::trails[i].count:0.;
    }
    // Freeze reward eligibility at entry. By the time the card is drawn
    // the save already includes this win.
    bool repeatEgypt=false,clearKeyAward=false;
    bool hasFood() const {return (stage>=5 || (repeatEgypt && profile.progress()>=2)) && !noPackets();}
    bool foodShop() const {return !deckPractice && profile.assist && hasFood() && (stage>=6 || (repeatEgypt && profile.progress()>=3));}
    int sunValue() const {return hasFood()?gameData::originalSun:pickupSun;}
    std::wstring levelName() const {if(pirateDay())return voyage().name;if(pyramidDay())return pyramidText(gameData::doomTextEgyptLevelName);if(standDay())return gameData::standNames[stage-25];if(extraMemory())return gameData::matchNames[stage-22];if(presetDay())return gameData::presetNames[stage-19];if(protectDay())return gameData::protectNames[protectIndex()];if(delivery())return gameData::deliveryText[0];return std::wstring(gameData::egyptDayPrefix)+std::to_wstring(stage-3);}
    static const gameData::Seed& seed(int i){return i<4?gameData::seeds[i]:i<int(Kind::snap)?gameData::newSeeds[i-4]:gameData::deckSeeds[i-int(Kind::snap)];}
    bool inWorlds() const {return scene==Scene::map || scene==Scene::universe || scene==Scene::worldPreview;}
    bool starTalk=false,branchTalk=false,gateTalk=false;
    static constexpr int sideLimit=27;
    static int branchOf(int day){return day==15?0:1+(day-16)/3;}
    bool sideGame() const {return stage>=15 && stage<=sideLimit;}
    bool canOpenGate(int i) const {
        return i>=0 && i<=branchOf(sideLimit) && !profile.gate(i) &&
               profile.progress()>=Profile::gateDay[i] && profile.keys()>=gameData::gateCosts[i];
    }
    bool firstMap=false,firstAlmanac=false,almanacTalk=false,newPath=false;
    int mapLine=-1;
    double mapRevealAt=-1,gateActivatedAt=-1;
    bool harbor=false;
    static constexpr double pathDuration=.10*std::size(gameData::firstPath);
    void enterMap(){
        scene=Scene::map;time=0;paused=false;fast=false;selected=Kind::none;
        bool branchEntry=stage==6 && newPath;
        bool firstPowerStar=stage==8 && newPath;
        mapRevealAt=newPath?0:-1;gateActivatedAt=-1;
        if(newPath)cues.push_back(Cue::revealNode);
        newPath=false;
        almanacTalk=firstAlmanac;
        starTalk=(firstPowerStar || (sideGame() && afterTrophy)) && profile.starCount()==1;
        gateTalk=stage==14 && afterTrophy;
        branchTalk=branchEntry;
        mapLine=firstMap || firstAlmanac || starTalk || gateTalk || branchTalk?0:-1;firstAlmanac=false;
        firstMap=false;
        if(mapLine==0)cues.push_back(Cue::mapVoice);
    }
    std::span<const gameData::EgyptSpeech> mapScript() const {
        using namespace gameData;
        if(gateTalk)return starGateLinesSpeech;
        if(starTalk)return starIntroSpeech;
        if(branchTalk)return branchIntroSpeech;
        if(almanacTalk)return almanacDialogSpeech;
        return firstMapIntroSpeech;
    }
    void advanceMap(){
        if(scene!=Scene::map || mapLine<0)return;
        if(++mapLine==int(mapScript().size())){
            mapLine=-1;
            if(gateTalk){gateTalk=false;afterTrophy=false;gateActivatedAt=time;cues.push_back(Cue::starSpin);cues.push_back(Cue::doomReveal);return;}
            if(starTalk){starTalk=false;afterTrophy=false;cues.push_back(Cue::starSpin);return;}
            branchTalk=false;mapRevealAt=time;cues.push_back(Cue::revealNode);
        }else cues.push_back(Cue::mapVoice);
    }
    bool canVisitEgypt() const {return profile.cleared==4 || profile.choice==TutorialChoice::skip || profile.mapUnlocked;}
    bool available(int day) const {
        if(day>=cannonStage && day<cannonStage+int(profile.cannonBest.size()))
            return profile.pirateUnlocked && profile.pirateCleared>=5 && (day==cannonStage || profile.medal(day-cannonStage-1));
        if(day>=pirateStage && day<pirateStage+pirateCount)return profile.pirateUnlocked && day-pirateStage<=profile.pirateCleared;
        if(day==pyramidStage)return profile.progress()>=lastDay;
        if(day>=15 && day<=sideLimit){
            int path=branchOf(day);
            return profile.prize(path) && (day<=16 || (day-16)%3==0 || profile.sideWon(day-1));
        }
        if(day<0 || day>lastDay+3)return false;
        if(day>=4)return canVisitEgypt() && day-4<=profile.progress();
        return day<=profile.cleared || profile.choice==TutorialChoice::skip;
    }
    #include "conveyor.h"
    std::array<int,beltCapacity> packetOrder{0,1,2,3,-1,-1,-1,-1,-1};
    int packetCount=4;
    int regularChoices() const {
        if(beltDay())return 9;
        if((repeatEgypt || pirateDay()) && level().seeds)return profile.storyPlants();
        if(protectDay())return 6+(profile.progress()>=8)+(profile.progress()>=9);
        return stage==12?7:stage==13?8:level().seeds;
    }
    bool extraBloom() const {return egypt() && level().seeds>0 && profile.prize(0);}
    static constexpr int trialFor(int seed){
        return seed==int(Kind::three)?20:seed==int(Kind::kernel) || seed==int(Kind::melon)?21:0;
    }
    bool earnedPlant(int plant) const {
        if(plant<0 || plant>=int(Kind::shovel))return false;
        if(plant<8)return plant<profile.storyPlants();
        if(plant<11)return profile.prize(plant-8);
        if(plant==int(Kind::coco))return profile.pirateCleared>=5;
        if(plant==int(Kind::bean))return profile.pirateCleared>=7;
        if(plant==int(Kind::three) && profile.pirateCleared>=8)return true;
        if(plant==int(Kind::snap))return profile.pirateCleared>=2;
        if(plant==int(Kind::spike))return profile.pirateCleared>=3;
        return (plant==int(Kind::kernel) && profile.pirateCleared) || profile.sideWon(trialFor(plant));
    }
    bool bonusPackets() const {return egypt() && level().seeds>0 && !beltDay() && !noPackets();}
    // Locked and Loaded lends its original plants for this battle. Also
    // allow the player to bring earned plants without duplicate packets.
    int trialPacket(int index) const {
        auto first=gameData::presetBank+(stage-19)*6;
        if(index<6)return first[index];
        for(int k=0;k<int(Kind::shovel);++k)
            if(earnedPlant(k) && std::find(first,first+6,k)==first+6 && index--==6)return k;
        return -1;
    }
    int seedChoices() const {
        if(pyramidDay())return profile.run.packets();
        if(standDay())return standChoices();
        if(presetDay()){int n=6;while(trialPacket(n)>=0)++n;return n;}
        int n=regularChoices();
        if(bonusPackets())for(int plant=int(Kind::bloomerang);plant<int(Kind::shovel);++plant)
            n+=earnedPlant(plant);
        return n;
    }
    int seedAt(int index) const {
        if(pyramidDay())return profile.run.packet(index);
        if(standDay())return standPacket(index);
        if(presetDay())return trialPacket(index);
        if(index<regularChoices())return index;
        int extra=index-regularChoices();
        if(bonusPackets())for(int plant=int(Kind::bloomerang);plant<int(Kind::shovel);++plant)
            if(earnedPlant(plant) && !extra--)return plant;
        return -1;
    }
    int packetSlot(int seed) const {
        for(int i=0;i<packetCount;++i)if(packetOrder[i]==seed)return i;
        return -1;
    }
    void togglePacket(int seed){
        if(scene!=Scene::chooser || seed<0 || seed>=seedChoices())return;
        seed=seedAt(seed);
        auto end=packetOrder.begin()+packetCount,at=std::find(packetOrder.begin(),end,seed);
        if(at==end && packetCount==requiredPackets()){
            // A full bank can be edited by clicking a selected plant first.
            cues.push_back(Cue::deny);return;
        }
        if(at==end)packetOrder[packetCount++]=seed;
        else {std::move(at+1,end,at);packetOrder[--packetCount]=-1;}
        cues.push_back(Cue::select);
    }
    void beginDefense(){
        if(scene!=Scene::chooser || packetCount!=requiredPackets())return;
        if(pyramidDay())profile.run.state=PyramidRun::active;
        scene=Scene::lawn;time=-panBack();cues.push_back(Cue::startSeeds);cues.push_back(Cue::pan);
    }
    int flagInterval() const {return pirateDay()?voyage().interval:stage==4?gameData::arrivalInterval:pyramidDay()?pyramid.interval:stage>=5?gameData::flagIntervals[stage-5]:level().waves;}
    bool hasMidFlag() const {return flagInterval()<level().waves;}
    bool midWarning() const {return flagWarning && hasMidFlag() && wave+2<level().waves;}
    bool beforeFlag() const {return wave+2==level().waves || (hasMidFlag() && (wave+2)%flagInterval()==0);}
    bool waveMusicDue() const {return flagWarning && spawnTimer<=7.25;}
    bool finalBanner() const {return !flagWarning && spawned && wave+1==level().waves && waveAge<2.;}
    bool waitingForPrize() const {return scene==Scene::pickup && revealAge<0 && !pyramidDay();}
    std::wstring feedback;
    Kind selected=Kind::none;
    Lesson lesson=Lesson::plantPea;
    std::array<double,int(Kind::shovel)> cooldown{};
    std::array<Plant,45> plants{};
    std::array<Mower,5> mowers{};
    std::vector<Zombie> zombies;
    std::vector<Pea> peas;
    std::vector<Drop> suns;
    std::vector<Burst> bursts;
    std::vector<Soil> soil;
    std::vector<MowerImpact> mowerImpacts;
    std::vector<Effect> impacts;
    std::vector<Debris> debris;
    std::vector<CollectedSun> collected;
    std::vector<Cue> cues;
    std::mt19937 random{5489u};
    #include "pyramid_game.h"
    const gameData::Stage& level() const {
        if(pirateDay())return voyage().level;
        if(stage==4)return gameData::arrivalStageData;
        if(pyramidDay())return pyramid.level;
        return stage>=5?gameData::moreEgypt[stage-5]:gameData::stages[stage];
    }
    const gameData::Wave& waveAt(int w) const {
        if(pirateDay())return voyage().waves[w];
        if(stage==4)return gameData::arrivalWaves[w];
        if(pyramidDay())return pyramid.waves[w];
        return (stage>=5?gameData::egyptWaves:gameData::waves)[level().first+w];
    }
    const gameData::Wave& roster() const {return waveAt(wave);}
    const gameData::WaveExtras& waveExtras(int w) const {
        if(pirateDay())return voyage().events[w];
        if(stage==4)return gameData::arrivalEvents[w];
        return pyramidDay()?pyramid.extras[w]:gameData::egyptEvents[level().first+w];
    }
    const gameData::EgyptSpawn& waveEntry(int i) const {
        if(pirateDay())return voyage().spawns[i];
        if(stage==4)return gameData::arrivalSpawns[i];
        return pyramidDay()?pyramid.entries[i]:gameData::egyptSpawns[i];
    }
    const gameData::Enemy& waveEnemy(int i) const {
        if(pirateDay())return voyage().enemies[i];
        if(stage==4)return gameData::arrivalEnemies[i];
        if(pyramidDay())return pyramid.enemies[i];
        return (stage>=5?gameData::egyptEnemies:gameData::enemies)[i];
    }
    #include "street.h"
    double panBack() const {return street.empty()?1.24:gameData::introPanLeftDuration;}
    double panOut() const {return street.empty()?1.28:gameData::introPanRightDuration;}
    double panTotal() const {return street.empty()?previewDuration:panOut()+1.5+panBack();}
    static double cx(int tile) {return left+(tile%9+0.5)*cell;}
    static double cy(int tile) {return top+(tile/9+0.5)*lane;}
    using Box=gameData::Box;
    static Box translated(Box r,double x,double y){r.x+=x;r.y+=y;return r;}
    static bool overlaps(Box a,Box b){
        return a.x<=b.x+b.w && b.x<=a.x+a.w && a.y<=b.y+b.h && b.y<=a.y+a.h;
    }
    // The walk rig and the front of the closing jaw have different local origins.
    static constexpr double zombieOriginX=-45;
    static Box zombieBox(const Zombie& z,const Box& local){
        return translated(local,z.x+zombieOriginX,cy(z.row*9)-70);
    }
    static const gameData::WalkTrack& gait(const Zombie& z){
        using namespace gameData;
        if(z.crew==Zombie::roller)return rollerTrack;
        if(z.crew==Zombie::imp)return impTrack;
        if(z.crew==Zombie::turret)return boatTrack;
        if(z.crew==Zombie::captain)return skipperTrack;
        if(z.pirate)return z.gull?gullTrack:z.swash?swashTrack:z.armor==3?deckFlagTrack:deckTrack;
        if(z.pharaoh)return sealed(z)?pharaohTrack:unsealedTrack;
        if(z.raiser)return raiserTrack;
        if(z.explorer)return explorerTrack;
        if(z.camelPart>=0)return camelTrack;
        if(z.ra)return raTrack;
        return z.armor==3?mummyFlagTrack:mummyTrack;
    }
    void beginWalk(Zombie& z){
        // 0x5df830 samples only once. Armor hits, meals and thawing
        // preserve the same speed and a camel chain has no variance.
        const auto& track=gait(z);
        if(track.variance>0)z.pace=jitter(1.-track.variance,1.+track.variance);
        z.phase=jitter(0,track.frames/30.);
    }
    static double walkSpeed(const Zombie& z){
        if(!z.egypt)return gameData::zombieSpeed;
        const auto& track=gait(z);
        return track.speed*(track.variance>0?z.pace:1.);
    }
    static double walkRate(const Zombie& z){
        // 0x5ee820: cells per second times 64 divided by the speed
        // of the authored ground marker. Non-walk actions use their own clock.
        return z.egypt && !z.gull?walkSpeed(z)*64/gait(z).groundSpeed:1.;
    }
    #include "mummy_damage.h"
    static int intactClip(const Zombie& z){
        using namespace gameData;
        if(z.pirate){
            if(z.crew==Zombie::roller)return z.barrel>0?rollerPush:z.eating?rollerEat2:rollerWalk2;
            if(z.crew==Zombie::imp)return z.hang>0?impFly:z.actionTime>0?impLand:z.eating?impEat:impWalk;
            if(z.crew==Zombie::turret)return z.actionTime>0?(z.ammo<0?boatFinalDie:boatFire):z.cool<0?boatWalk:boatIdle;
            if(z.crew==Zombie::captain)return z.actionTime>0?(z.away?skipperParrotRelease:skipperParrotLand):
                z.away?(z.eating?skipperEatSolo:skipperWalkSolo):(z.eating?skipperEat:skipperWalk);
            if(z.crew==Zombie::parrot)return z.actionTime>0?birdCarry:birdFly;
            if(z.gull)return z.armLost?(z.eating?gullHurtEat:gullHurtWalk):(z.eating?gullEat:gullWalk);
            if(z.armor==2 && z.hp>zombieHealth){
                static constexpr int tin[][2]={{deckBucketWalk,deckBucketEat},{deckTinDentWalk,deckTinDentEat},{deckTinCrushWalk,deckTinCrushEat}};
                return tin[std::clamp(2-int(3*(z.hp-zombieHealth)/bucketHealth),0,2)][z.eating];
            }
            static constexpr int states[][5]={
                {deckWalk,deckEat,deckHurtWalk,deckHurtEat,deckHeadless},
                {deckFlagWalk,deckFlagEat,deckFlagHurtWalk,deckFlagHurtEat,deckFlagHeadless},
                {swashWalk,swashEat,swashHurtWalk,swashHurtEat,swashHeadless}};
            if(z.armor==1 && z.hp>zombieHealth){
                static constexpr int hat[][2]={{deckConeWalk,deckConeEat},{deckDentWalk,deckDentEat},{deckCrushWalk,deckCrushEat}};
                return hat[std::clamp(2-int(3*(z.hp-zombieHealth)/coneHealth),0,2)][z.eating];
            }
            return states[z.swash?2:z.armor==3][z.headless?4:2*z.armLost+z.eating];
        }
        if(z.egypt){
            if(z.pharaoh)return z.emerging?pharaohEmerge:pharaohPose(z).clip;
            if(z.raiser)return z.castingLeft?raiserPower:z.eating?raiserEat:raiserWalk;
            if(z.explorer)return z.torch?explorerTorchWalk:z.eating?explorerColdEat:explorerColdWalk;
            if(z.camelPart>=0){
                double hp=z.camelPart?camelSignHp:camelFrontHp;
                int state=std::clamp(int(3*(1-(z.hp-camelHp)/hp)),0,2);
                return camelClips[z.camelPart][state][z.eating];
            }
            if(z.ra){
                if(z.spell>=0)return z.lowering?raDown:z.spell<raUpDuration?raUp:raPower;
                return z.eating?raEat:raWalk;
            }
            if(z.armor==3)return z.eating?egyptFlagEat:egyptFlagWalk;
            if(z.armor==2 && z.hp>zombieHealth)return z.eating?bucketMummyEat:mummyBucket;
            if(z.armor==1 && z.hp>zombieHealth)return z.eating?mummyConeEat:mummyCone;
            return z.eating?mummyEat:mummyWalk;
        }
        int armor=z.armor==3?3:z.hp>zombieHealth?z.armor:0;
        static constexpr int ids[][2]={{zombieWalk,zombieEat},{coneWalk,coneEat},{bucketWalk,bucketEat},{flagWalk,flagEat}};
        if(armor==0 && z.hp<=zombieHealth*.5)return z.eating?hurtEat:hurtWalk;
        if(armor==1 || armor==2){
            double fraction=(z.hp-zombieHealth)/(armor==1?coneHealth:bucketHealth);
            static constexpr int damage[][2][2]={
                {{coneDentWalk,coneDentEat},{coneCrushWalk,coneCrushEat}},
                {{bucketDentWalk,bucketDentEat},{bucketCrushWalk,bucketCrushEat}}};
            if(fraction<=2./3)return damage[armor-1][fraction<=1./3][z.eating];
        }
        return ids[armor][z.eating];
    }
    static Box hitRect(const Zombie& z){
        using namespace gameData;
        if(z.crew==Zombie::roller && z.barrel>0)return barrelHitRect;
        if(z.crew==Zombie::imp)return impHitRect;
        if(z.crew==Zombie::turret)return boatHitRect;
        if(z.crew==Zombie::captain)return skipperHitRect;
        if(z.crew==Zombie::parrot)return birdHitRect;
        if(z.gull)return {gullHit[0],gullHit[1],gullHit[2],gullHit[3]};
        return z.pharaoh?pharaohBody:z.raiser?raiserBody:z.explorer?explorerBody:
               z.camelPart>=0?camelBody:bodyBoxes[z.armor];
    }
    static Box bodyBox(const Zombie& z){
        Box b=z.pharaoh?translated(gameData::pharaohBody,z.x,cy(z.row*9)-70):zombieBox(z,hitRect(z));
        if(z.barrel>0)b.x-=cell*.86;
        if(z.lift>0)b.y-=liftHeight(z);
        b.y-=z.airY;
        return b;
    }
    // 5e31c0. Ground triggers use the authored, integer hit rectangle, in
    // 64x76 board units relative to the plant. Projectile contact follows
    // the animated outline separately. Keep tutorial registration intact.
    Box triggerBody(int tile,const Zombie& z) const {
        if(stage<4)return translated(bodyBox(z),-cx(tile),-cy(tile));
        Box b=hitRect(z);
        if(z.barrel>0)b.x-=55;
        b.x=int(200+(z.x-left)/boardUnit-int(b.w)/2+b.x)-(200+32+64*(tile%9));
        b.y+=76*(z.row-tile/9)-b.h;
        return b;
    }
    static bool groundedAt(int tile,const Zombie& z){
        return !z.gull && z.crew!=Zombie::parrot && z.hang<=0 && z.hp>0 && z.row==tile/9 && z.lift<=0;
    }
    bool mineReaches(int tile,const Zombie& z) const {
        // 3f77cc first checks the occupied rows, then 3f780c tests the
        // closest point on the rectangle against the 60-unit blast.
        if(!groundedAt(tile,z))return false;
        Box b=triggerBody(tile,z);
        double dx=std::clamp(0.,b.x,b.x+b.w),dy=std::clamp(0.,b.y,b.y+b.h);
        return dx*dx+dy*dy<=60*60;
    }
    static Box peaTarget(const Zombie& z){
        auto body=bodyBox(z);
        if(z.camelPart>=0 || z.crew!=Zombie::regular)return body;
        if(auto pose=damagedPose(z)){
            double front=z.x+pose->edge[animationFrame(z.phase,30)%pose->frames];
            // A hand can swing behind the default back plane. Keep the
            // silhouette contact and the authored width together on deck.
            if(!z.pirate)body.w+=body.x-front;
            body.x=front;
            return body;
        }
        if(z.pharaoh){
            const auto& pose=pharaohPose(z);
            double front=z.x+pose.contacts[animationFrame(z.phase,30)%pose.frames];
            body.w+=body.x-front;body.x=front;
            return body;
        }
        auto clip=walkerClip(z);auto frame=animationFrame(z.phase,30);
        double front=z.x+(clip==gameData::raiserPower?gameData::raiserPowerContacts[frame%gameData::raiserPowerFrames]:
            clip==gameData::raiserEat?gameData::raiserEatContacts[frame%gameData::raiserEatFrames]:
            clip==gameData::raiserWalk?gameData::raiserWalkContacts[frame%gameData::raiserWalkFrames]:
            clip==gameData::explorerTorchWalk?gameData::explorerTorchWalkContacts[frame%gameData::explorerTorchWalkFrames]:
            clip==gameData::explorerColdWalk?gameData::explorerColdWalkContacts[frame%gameData::explorerColdWalkFrames]:
            clip==gameData::explorerColdEat?gameData::explorerColdEatContacts[frame%gameData::explorerColdEatFrames]:
            clip==gameData::bucketMummyEat?
            gameData::bucketMummyEatContacts[frame%gameData::bucketMummyEatFrames]:gameData::contactOffset(clip,frame));
        body.w+=body.x-front;
        body.x=front;
        return body;
    }
    static Box plantBox(int tile,Kind kind){
        // In the closed pose the teeth land inside the leaves.
        double half=kind==Kind::mine?29.:17.;
        Box r{cx(tile)-half,cy(tile)-48,2*half,80};
        if(kind==Kind::mine){
            auto d=gameData::mineHitAdjust;r.x+=d.x;r.y+=d.y;r.w+=d.w;r.h+=d.h;
        }
        return r;
    }
    double currentWaveHealth() const {
        double hp=0;
        for(const auto& z:zombies)if(z.wave==wave)hp+=std::max(0.,z.hp)+std::max(0.,z.barrel);
        return hp;
    }
    int waveProgressPixels() const {
        if(memoryDay())return dealSize?int(std::round(184.*pairsFound*2/dealSize)):0;
        if(!spawned || waveHealth<=0)return 0;
        if(wave+1==level().waves)return 184;
        double fraction=1.-std::clamp(currentWaveHealth()/waveHealth,0.,1.);
        return int(std::round(184*(wave+fraction)/level().waves));
    }
    int openingPhase() const {
        if(planning && time>=0)return 3;
        // CamelMinigameModule advances Ready, Set, Match at .5, 1
        // and 1.5 seconds instead of the normal countdown.
        double offset=memoryDay()?1.:0.;
        if(time<showReady-offset)return -1;
        if(time<showSet-offset)return 0;
        if(time<showPlant-offset)return 1;
        return time<openingEnd?2:3;
    }
    int firstRow() const {return (5-level().lanes)/2;}
    bool preview() const {return scene==Scene::lawn && time<0 && !secondCountdown;}
    bool speedAvailable() const {return !buyDrill() && !planning && (scene==Scene::lawn || waitingForPrize()) && openingPhase()==3 && !powerLesson() && lesson!=Lesson::dig && (stage>0 || spawned);}
    double jitter(double low,double high){return std::uniform_real_distribution<double>(low,high)(random);}
    bool active(int row) const {return row>=firstRow() && row<firstRow()+level().lanes;}
    int tileAt(double x,double y) const {
        if(x<left || x>=left+9*cell || y<top || y>=top+5*lane) return -1;
        int row=int((y-top)/lane);
        return active(row) ? row*9+int((x-left)/cell) : -1;
    }
    int count(Kind k) const {
        return int(std::count_if(plants.begin(),plants.end(),[k](const Plant& p){return p.kind==k;}));
    }
    void message(const wchar_t* text,double duration=2.2) {feedback=text; feedbackTime=duration;}
    void goHome() {
        scene=Scene::title;paused=false;selected=Kind::none;cues.clear();
        firstMap=false;mapLine=-1;mapRevealAt=-1;
    }
    void start(int day) {
        if(!available(day)) return;
        auto keep=profile;
        auto nextSeed=random();
        *this=Game{};
        random.seed(nextSeed);
        profile=keep; stage=day; scene=Scene::lawn;
        deckReplay=cannonChallenge()?profile.medal(cannonIndex()):pirateDay() && profile.pirateCleared>pirateIndex();
        repeatEgypt=day>=4 && day<=lastDay+3 && profile.progress()>=day-3;
        if(pyramidDay())preparePyramid();
        startGoals();
        fillStreet();
        time=-panTotal();
        sun=day==0?gameData::seeds[0].cost:level().sun;
        if(standDay()){
            sun=standRules().sun;food=standRules().food;
            planning=true;
        }else if(egypt() && level().seeds>0 && profile.extraSun())sun+=gameData::originalSun;
        if(pyramidDay())sun+=profile.run.bonus;
        displayedSun=sun;
        lesson=day>=3?Lesson::defend:std::array{Lesson::plantPea,Lesson::flowers,Lesson::dig}[day];
        packetCount=requiredPackets();
        for(int i=0;i<packetCount;++i)packetOrder[i]=seedAt(i);
        if(beltDay())packetOrder.fill(-1);
        if(day==12 || day==13)packetOrder[3]=int(Kind::bonk);
        if(day==13)packetOrder[0]=int(Kind::repeater);
        for(int j=0;j<seedChoices();++j){
            int i=seedAt(j);
            // Day 2 onward uses StartingCooldown from the property sheet.
            // Last Stand planning and the conveyor do not lock packets.
            cooldown[i]=planning || beltDay()?0.:day>=5?seed(i).initial:std::min(12.,seed(i).initial);
        }
        if(day==2) {
            for(int tile:{11,21,14}) plants[tile]={Kind::pea,gameData::seeds[0].hp,0,0,0,true};
        }
        if(day==3) spawnTimer=jitter(12.5,14.5);
        // WaveManagerModule at 0x553a34 checks SeedBankType (0x11c).
        // The start clock runs from the end of Ready, Set, Plant.
        if(egypt())spawnTimer=beltDay()?5.:18.;
        if(shootingGallery()){
            time=0;spawnTimer=.1;
            for(int row=0;row<5;++row){plants[row*9+3]={Kind::coco,300};mowers[row].used=true;}
        }
        if(memoryDay())startMemory();
        if(mowerGoal())startProtect();
        if(powerDay()){
            for(auto& mower:mowers)mower.used=true;
            time=openingEnd;spawnTimer=2.8;
        }
        for(auto stone:gameData::placedGraves)if(stone.stage==stage)graves[stone.tile]=gameData::graveHealth;
    }
    void loadDay(int day) {
        if(!available(day))return;
        start(day);scene=Scene::loading;
    }
    // StandardIntro pans right before the chooser. The level clock stays
    // stopped until Let's Rock starts the return trip.
    static constexpr double choiceSlide=.30;
    double choiceAge=0,streetTime=0;
    double choiceWait() const {return street.empty()?0.:panOut();}
    bool presentingChoices() const {return scene==Scene::chooser && !street.empty() && choiceAge<choiceWait()+choiceSlide;}
    void advanceChoices(double dt){
        if(choiceAge<choiceWait() && choiceAge+dt>=choiceWait())cues.push_back(Cue::offerSeeds);
        choiceAge+=dt;streetTime+=dt;
    }
    void skipChoicePan(){if(presentingChoices())advanceChoices(choiceWait()+choiceSlide-choiceAge+.00001);}
    void offerSeeds(){
        selected=Kind::none;packetCount=0;packetOrder.fill(-1);
        scene=Scene::chooser;time=-panBack();choiceAge=streetTime=0;
        cues.push_back(street.empty()?Cue::offerSeeds:Cue::pan);
    }
    void finishMovie() {
        if(scene==Scene::intro)scene=Scene::tutorialPrompt;
        else if(scene==Scene::outro || (scene==Scene::loading && egypt())){
            if(scene==Scene::outro)start(4);
            if(!egypt())goHome();
            else if(stage==5 && profile.progress()<2)startFoodLesson();
            else if(stage==6 && profile.progress()<3){
                if(profile.assist)startBuyLesson();
                else {food=1;offerSeeds();}
            }
            else if((mowerGoal() || extraMemory()) && stage!=27 && !profile.sideWon(stage))beginWrap(false);
            else if(presetDay())offerSeeds();
            else if(beltDay()){
                if(delivery()?!profile.sideWon(stage):profile.progress()<11)beginWrap(false);
                else {scene=Scene::lawn;cues.push_back(Cue::pan);}
            }
            else if(powerDay())beginJarTalk();
            else if(cannonChallenge() && cannonIndex()<2 && !deckReplay)beginWrap(false);
            else if(memoryDay() || shootingGallery())scene=Scene::lawn;
            else if(profile.assist && stage==9 && profile.progress()<6){
                powerSalesTalk=true;scene=Scene::story;lines=0;pennyTime=storyTime=0;
            }
            else if(stage==pirateStage && !deckReplay){scene=Scene::story;lines=0;storyTime=pennyTime=0;}
            else if(profile.mapUnlocked)offerSeeds();
            else {scene=Scene::story;lines=0;storyTime=0;pennyTime=0;cues.push_back(Cue::arrival);}
        }
        else if(scene==Scene::loading){scene=Scene::lawn;cues.push_back(Cue::pan);}
        movieTime=0;
    }
    void advanceMovie(double dt) {
        if(scene==Scene::intro) {
            auto at=[&](double when,Cue cue){if(movieTime<when && movieTime+dt>=when)cues.push_back(cue);};
            at(logoAt+.64,Cue::logo);
            for(double offset:{.36,1.91,3.46,5.01,6.56,8.11,9.66,11.21}){
                at(battleStart+offset,Cue::shot);
                at(battleStart+offset+.54,Cue::splat);
            }
            for(int i=0;i<13;++i)at(battleStart+4.74+.21*i,Cue::shot);
            at(battleStart+1.2,Cue::egyptGroan);
            at(battleStart+3.85,Cue::bucketHit);
            at(battleStart+7,Cue::blast);
            at(battleStart+8.5,Cue::egyptGroan);
            at(battleStart+8.55,Cue::ice);
            for(int i=0;i<6;++i)at(battleStart+.47+2.14*i,Cue::toss);
            for(int i=0;i<9;++i)at(battleStart+.21+.66667*i,Cue::punch);
            for(int i=0;i<7;++i)at(battleStart+5.14+.42*i,Cue::fire);
        }
        movieTime+=dt;
        if(movieTime>=(scene==Scene::intro?introDuration:scene==Scene::outro?gameData::timeTunnelDuration:loadDuration))finishMovie();
    }
    // Queue entries can outlive the click that closed a dialogue.
    const gameData::EgyptSpeech* portraitLine() const {
        if(scene==Scene::map && mapLine>=0)return &mapScript()[mapLine];
        if(scene==Scene::pyramidHall && hall.dialogue)return &pyramidLines()[hall.line];
        if(readingNote())return pirateDay()?&gameData::seaNoteSpeech[lines]:&gameData::noteLinesSpeech[lines];
        return nullptr;
    }
    bool readingNote() const {return !repeatEgypt && !deckReplay && noteDay() && scene==Scene::reward;}
    void rewardNext() {
        if(readingNote() && lines+1<int(pirateDay()?std::size(gameData::seaNote):std::size(gameData::noteLines))){
            ++lines;cues.push_back(Cue::mapVoice);return;
        }
        if(scene==Scene::reward && (beltDay() || stage==27 || cannonChallenge()) && afterTrophy){beginWrap(true);return;}
        if(scene==Scene::reward && stage<3)loadDay(stage+1);
        else if(scene==Scene::reward && egypt())enterMap();
    }
    void takePrize() {
        if(scene==Scene::pickup && rewardAge>=pickupDelay && revealAge<0) {
            revealAge=0;cues.push_back(failedStar()?Cue::deny:starReward() || cannonChallenge()?Cue::starAward:bagPrize()?Cue::bagOpen:beltDay()?Cue::pyramid:noteDay()?Cue::noteOpen:Cue::prize);
        }
    }
    const gameData::EgyptSpeech& egyptLine() const {
        using namespace gameData;
        if(cannonChallenge())return cannonTalkSpeech[cannonIndex()*2+lines];
        if(pirateDay())return seaFinale()?seaOutroSpeech[lines]:deckIntroSpeech[lines];
        if(finalTalk){
            if(standDay())return standLinesSpeech[standLine()];
            if(extraMemory())return matchLinesSpeech[matchLine()];
            if(presetDay())return presetLinesSpeech[presetLine()];
            if(protectDay())return protectLinesSpeech[2*protectIndex()+lines];
            if(delivery())return afterTrophy?deliveryOutroSpeech[lines]:deliveryIntroSpeech[0];
            return afterTrophy?lastDayOutroSpeech[lines]:lastDayIntroSpeech[0];
        }
        if(powerSalesTalk)return powerSalesSpeech[lines];
        if(powerDay())return jarDialogSpeech[lines];
        if(buyTalk)return buyDialogSpeech[lines];
        if(practicing())return foodDialogSpeech[lines];
        return arrivalScriptSpeech[lines];
    }
    double lineDelay() const {return egyptLine().entering?1.45:0.;}
    void playLine(){cues.push_back(egyptLine().speaker==2?Cue::penny:Cue::dave);}
    void startLine(){
        storyTime=0;
        if(!lineDelay())playLine();
    }
    void nextLine() {
        if(egypt() && storyTime<lineDelay())return;
        if(finalTalk){advanceWrap();return;}
        if(powerSalesTalk){
            if(++lines==std::size(gameData::powerSales)){powerSalesTalk=false;offerSeeds();}
            else startLine();
            return;
        }
        if(powerDay()){nextJarLine();return;}
        if(buyTalk){advanceBuyDialog();return;}
        if(practicing()){advanceFoodDialog();return;}
        if(egypt()){
            if(++lines==(pirateDay()?std::size(gameData::deckIntroSpeech):std::size(gameData::arrivalLines)))offerSeeds();
            else startLine();
            return;
        }
        if((lines==0 && storyTime<1.45) || (lines==3 && storyTime<gameData::tacoBiteTime+.92))return;
        storyTime=0;
        if(++lines==std::size(gameData::finale)) {scene=Scene::outro;movieTime=0;cues.push_back(Cue::tunnel);return;}
        if(lines==6)pennyTime=std::max(0.,pennyTime);
        if(lines!=3)cues.push_back(lines==6 || lines==7 ? Cue::penny : Cue::dave);
    }
    Kind required() const {
        switch(lesson) {
        case Lesson::plantPea: case Lesson::secondPea:return Kind::pea;
        case Lesson::flowers:return Kind::flower;
        case Lesson::dig:return Kind::shovel;
        default:return Kind::none;
        }
    }
    bool selectable(Kind k) const {
        int n=int(k);
        if(inspecting() || buyDrill())return false;
        if(k==Kind::food)return !planning && hasFood() && food>0;
        if(practicing() || noPackets())return false;
        return k==Kind::shovel ? stage>=2 :
               n>=0 && n<int(Kind::shovel) && packetSlot(n)>=0 && (beltDay() || sun>=seed(n).cost);
    }
    bool ready(Kind k) const {
        return selectable(k) && (k>=Kind::shovel || beltDay() || cooldown[int(k)]<=0);
    }
    bool select(Kind k,int slot=-1) {
        if(scene!=Scene::lawn || paused || openingPhase()<3) return false;
        if(k==Kind::food){
            if(!ready(k))return false;
            selected=k;feedbackTime=0;cues.push_back(Cue::foodArm);return true;
        }
        if(practicing())return false;
        if(required()!=Kind::none && required()!=k) {message(L"Follow the highlighted lesson first.");return false;}
        if(k!=Kind::shovel && (int(k)>=int(Kind::shovel) || k==Kind::none || packetSlot(int(k))<0)) return false;
        if(!selectable(k)) {
            message(k==Kind::shovel ? L"The shovel unlocks on Day 3." : L"Collect more sun for this plant.");
            return false;
        }
        if(beltDay())beltIndex=slot>=0 && slot<packetCount && packetOrder[slot]==int(k)?slot:packetSlot(int(k));
        selected=k;feedbackTime=0;cues.push_back(k==Kind::shovel?Cue::shovelLift:Cue::select);return true;
    }
    // Plant::UpdateDamage (3a0380) divides current HP by the integer
    // segment size. All three damage labels in WALLNUT.PAM are reachable.
    static int nutPose(double hp){
        constexpr int clips[]={gameData::nutIdle,gameData::nutCrack,gameData::nutSplit,gameData::nutBroken};
        int step=int(seed(int(Kind::nut)).hp)/std::size(clips);
        return clips[std::clamp(3-int(hp)/step,0,3)];
    }
    static int nutArmorPose(double shield){
        constexpr int clips[]={gameData::nutArmor1,gameData::nutArmor2,gameData::nutArmor3};
        return clips[std::clamp(int((gameData::armorHp-shield)*3./gameData::armorHp),0,2)];
    }
    static void bitePlant(Plant& p,double damage){
        if(p.boost>=0)return;
        // 416510 forwards only the excess to the plant on the breaking bite.
        if(p.shield>0){
            double absorbed=std::min(damage,p.shield);
            p.shield-=absorbed;damage-=absorbed;
            if(!p.shield)p.fading=gameData::nutOffFrames/30.;
        }
        p.hp-=damage;
    }
    bool validTile(int t,Kind k) const {
        if(t<0 || t>=45 || !active(t/9) || k==Kind::none) return false;
        if(pirateDay() && t%9>gameData::landingColumn && !plank(t/9))return false;
        if(k==Kind::food){
            const auto& p=plants[t];
            // Wall-nut's Plant Food guard (416764) permits a repair only
            // when the shield is below the amount in WallnutDefault.
            return p.kind!=Kind::none && p.kind!=Kind::buster && p.boost<0 &&
                (p.kind!=Kind::nut || p.shield<gameData::armorHp);
        }
        if(k==Kind::shovel) return !endangered[t] && plants[t].kind!=Kind::none;
        if(mold(t))return false;
        if(k==Kind::buster)return graves[t]>0 && plants[t].kind==Kind::none;
        if(reserved[t] || graves[t]>0)return false;
        if(plants[t].kind!=Kind::none) return false;
        return true;
    }
    void defend(double firstWaveDelay) {lesson=Lesson::defend;spawnTimer=firstWaveDelay;feedbackTime=0;}
    // Board::pick row (0x181174) calls the two-interval weighted draw at
    // 0x6a8510. Only free row choices advance the history, even when several
    // different instructions in this wave happen to select the same lane.
    struct LaneHistory { float last=0, prior=0; };
    std::array<LaneHistory,5> laneHistory{};
    float laneWeight(int r) const {
        if(!active(r))return 0;
        // 0x2d1054 records the mower launch. A disabled mower has no timestamp.
        double age=time-mowers[r].launched;
        if(mowers[r].launched<0 || age<=0 || age>=45)return 1;
        return age<5?.01f:float(age/45.);
    }
    static float adjustedWeight(float probability,LaneHistory history){
        if(probability<1e-6f)return 0;
        const float period=1.f/probability;
        float recent=(history.last+1-period)/period;
        float older=(history.prior+1-2*period)/(2*period);
        float adjustment=.75f*(2*recent+1)+.25f*(2*older+1);
        return probability*std::clamp(adjustment,.01f,100.f);
    }
    int pickLane(bool needsPlank=false){
        std::array<float,5> weights{};
        float total=0;
        for(int i=0;i<5;++i)total+=(weights[i]=(needsPlank && !plank(i))?0.f:laneWeight(i));
        float adjusted=0;
        for(int i=0;i<5;++i){
            weights[i]=adjustedWeight(weights[i]/total,laneHistory[i]);
            adjusted+=weights[i];
        }
        float draw=std::uniform_real_distribution<float>(0,adjusted)(random);
        int row=firstRow();
        float cumulative=weights[row];
        while((cumulative<draw || weights[row]<=0) && active(row+1))cumulative+=weights[++row];
        for(int i=firstRow();active(i);++i){
            ++laneHistory[i].last;
            ++laneHistory[i].prior;
        }
        auto& selectedLane=laneHistory[row];
        selectedLane.prior=selectedLane.last;
        selectedLane.last=0;
        return row;
    }
    // EgyptStage 0x19cfb0. The board starts at x=200 with 64-unit columns.
    // The flag uses the direct entrance (0x181424). The wave action adds the
    // actor width (0x557f28) and an independent per-row offset (0x557be4).
    static constexpr double egyptEntry(double width,int index,int offset){
        return left+(820+width+20*index+offset-200)*boardUnit;
    }
    // WaveManager 0x571304 posts Play_Awooga when the first wave enters.
    // The scripted Plant Food and power demonstrations bypass this manager.
    void announceFirstWave(){
        if(wave==0 && !spawned)cues.push_back(Cue::incoming);
    }
    void launchWave(){
        if(!shootingGallery())announceFirstWave();
        int raidNumber=0;
        std::array<double,5> previousX{};
        std::array<int,5> inRow{};
        waveAge=0;waveHealth=0;flagWarning=false;
        const int startIndex=int(zombies.size());
        for(int i=0;i<roster().count;++i){
            const auto& enemy=waveEnemy(roster().first+i);
            const bool sailor=pirateDay() && (enemy.armor==2 || enemy.armor==15);
            const bool flying=pirateDay() && enemy.armor==11;
            int row=enemy.row==-2 && i?zombies.back().row:enemy.row<0?pickLane(pirateDay() && !sailor && !flying):enemy.row;
            double hp=gameData::zombieHealth;
            if(enemy.armor==1)hp+=gameData::coneHealth;
            if((enemy.armor==2 && !sailor) || enemy.armor==10)hp+=gameData::bucketHealth;
            // Align the first visible hand with the 4.45 s entry after the second pea.
            bool firstLesson=stage==0 && wave==0;
            const bool caravan=enemy.armor==4 || enemy.armor==6 || enemy.armor==9;
            const auto entry=egypt()?waveEntry(roster().first+i):gameData::EgyptSpawn{gameData::mummyWidth,false};
            double x;
            if(egypt()){
                x=egyptEntry(entry.width,enemy.armor==3?0:inRow[row]++,std::uniform_int_distribution<int>(0,39)(random));
            }else x=firstLesson?1087.2:previousX[row]?previousX[row]+jitter(21,52):jitter(1067,1098);
            if(caravan){
                auto head=zombies.size();
                previousX[row]=addCamel(row,x,enemy.armor==9?6:enemy.armor==6?4:3);
                zombies[head].carrier=entry.carriesFood;
                zombies[head].loot=lootFor(wave,i);
                continue;
            }
            previousX[row]=x;
            // The recorded Day 1 finale shows a flag at the head of the
            // four-walker group. Keep the supplied wave count and health.
            int rig=stage==0 && wave+1==level().waves && i==0 && !enemy.armor?3:enemy.armor;
            if(sailor || flying || enemy.armor>=12)rig=0;
            if(rig==10)rig=2;
            bool scout=rig==5,raiser=rig==7,pharaoh=rig==8;
            if(pharaoh){rig=0;hp=gameData::pharaohHp+gameData::pharaohHelm;}
            if(raiser){rig=0;hp=gameData::raiserHp;}
            if(scout){rig=0;hp=gameData::explorerHp;}
            zombies.push_back({row,rig,x,hp,firstLesson || egypt()?0.:jitter(0,2.95),false,wave,0,egypt(),enemy.ra});
            zombies.back().id=++nextId;
            zombies.back().pirate=pirateDay();
            if(pirateDay()){
                setupCrew(zombies.back(),enemy.armor,raidNumber,inRow[row]-1);
                hp=zombies.back().hp+zombies.back().barrel;
            }
            if(flying){
                auto& z=zombies.back();z.gull=true;
                // Keep the Wwise random delay independent from the wave RNG.
                auto audio=random;
                z.callClock=std::uniform_real_distribution<double>(gameData::callEarly,gameData::callLate)(audio);
            }
            if(sailor){
                auto& z=zombies.back();
                z.swash=true;z.swingAge=0;z.x=2048;
                z.missDeck=jitter(0,1)<gameData::drinkChance;
                if(!z.raidWait)cues.push_back(Cue::swingRope);
            }
            zombies.back().explorer=zombies.back().torch=scout;
            zombies.back().pharaoh=pharaoh;
            zombies.back().carrier=entry.carriesFood;
            zombies.back().loot=lootFor(wave,i);
            if(raiser){zombies.back().raiser=true;zombies.back().bonesLeft=gameData::raiserAmmo;}
            if(egypt())beginWalk(zombies.back());
            waveHealth+=hp;
        }
        spawned=int(zombies.size())-startIndex;
        if(stage>=5){
            startStorm(waveExtras(wave));
        }
        // WaveManagerProperties defaults and WaveManager launch/deadline paths in the supplied ARM build.
        nextWaveHealth=int(waveHealth*jitter(.5,.65));
        spawnTimer=beforeFlag()?45.:jitter(25,31);
        if(!egypt() && wave==0)groanTimer=stage==0?1.12:jitter(.4,1.4);
    }
    void updateWaves(double dt){
        if(shootingGallery()){
            if(!spawned){if((spawnTimer-=dt)<=0)launchWave();}
            else if((waveAge+=dt)>1 && zombies.empty() && wave+1<level().waves){++wave;launchWave();}
            return;
        }
        double previous=spawnTimer;
        spawnTimer-=dt;
        if(!spawned){if(spawnTimer<=1.e-8)launchWave();return;}
        double ageBefore=waveAge;waveAge+=dt;
        // ARM 56c20c/56c250, 5711e8 and 56bfb4. Advice is raised
        // 7.5 seconds before entry. The music event is 250 ms later.
        // The siren and FINAL WAVE belong to the entry itself. Only then
        // does the final wave schedule Play_FinalWave, 600 ms after entry.
        if(flagWarning){
            if(previous>7.25 && waveMusicDue())
                cues.push_back(!midWarning()?Cue::lastWarning:
                    ((wave+2)/flagInterval())%2?Cue::hugeWarning:Cue::secondWarning);
        }else{
            if(wave+1==level().waves && waveAge>=.6 && ageBefore<.6)
                cues.push_back(Cue::finalWave);
            if(!egypt() && (groanTimer-=dt)<=0 && !zombies.empty()){
                cues.push_back(Cue::groan);
                groanTimer=zombies.size()>=4?jitter(4.,7.):jitter(10.,15.);
            }
        }
        if(wave+1>=level().waves || waveAge<4. || stormsLeft)return;
        if(flagWarning){
            if(spawnTimer>1.e-8)return;
            cues.push_back(Cue::flagSiren);banner=0;
        } else {
            if(spawnTimer>0 && currentWaveHealth()>nextWaveHealth)return;
            if(beforeFlag()){
                flagWarning=true;spawnTimer=7.5;banner=7.5;groanTimer=2.5;return;
            }
        }
        ++wave;launchWave();
    }
    void place(int t) {
        if(scene==Scene::lawn && !paused && openingPhase()==3 && selected==Kind::none && fireCoconut(t))return;
        if(scene!=Scene::lawn || paused || openingPhase()<3 || !ready(selected))return;
        if(!validTile(t,selected)){
            // ARM 4175dc, 41769c. An empty drop disarms the cursor.
            // An occupied but ineligible plant has its own rejection cue.
            if(selected==Kind::food){
                cues.push_back(t>=0 && t<45 && plants[t].kind!=Kind::none?Cue::foodFail:Cue::foodOff);
                selected=Kind::none;
            }
            return;
        }
        Kind k=selected;
        selected=Kind::none;feedbackTime=0;
        if(k==Kind::food){feed(t);return;}
        if(k==Kind::shovel) {
            rescuePlant(t);
            cues.push_back(Cue::dig);
            if(planning){sun+=seed(int(plants[t].kind)).cost;displayedSun=sun;}
            else if(profile.shovelBonus() && egypt() && !practicing())
                sun=std::min(gameData::maxSun,sun+plants[t].sunSpent/4);
            soil.push_back({t,true});
            plants[t]={};
            if(lesson==Lesson::dig) {
                if(count(Kind::pea)>0)message(gameData::keepDiggingAdvice);
                else {
                    defend(jitter(13,15));
                    secondCountdown=true;time=-shovelAdviceDuration;fast=false;
                    message(gameData::doneDiggingAdvice,shovelAdviceDuration);
                }
            }
            return;
        }
        const auto& spec=seed(int(k));
        cues.push_back(Cue::plant);
        soil.push_back({t,false});
        rescuePlant(t);
        plants[t]={k,double(spec.hp)};
        if(k==Kind::flower || k==Kind::twinSun)plants[t].timer=initialBloom(k);
        if(k==Kind::snap)plants[t].timer=gameData::snapFirst;
        if(k==Kind::melon)plants[t].timer=gameData::melonFirst;
        if(k==Kind::cabbage)plants[t].timer=gameData::lobFirst;
        if(k==Kind::buster)cues.push_back(Cue::busterBite);
        if(k==Kind::bloomerang)plants[t].timer=gameData::boomerInitial;
        if(beltDay())removePacket(beltIndex);
        else {plants[t].sunSpent=spec.cost;sun-=spec.cost;if(planning)displayedSun=sun;else cooldown[int(k)]=spec.recharge;}
        countPlant(spec.cost);
        switch(lesson) {
        case Lesson::plantPea:lesson=Lesson::collectSun;message(gameData::plantedPeaAdvice,4);dropTimer=5.1;break;
        case Lesson::secondPea:
            defend(3.33);
            // Stagger the two windups. Their PAM use_action markers release the actual peas.
            for(auto& plant:plants)if(plant.kind==Kind::pea)plant.timer=(&plant==&plants[t])?4.86:4.995;
            break;
        case Lesson::flowers:if(count(Kind::flower)>=3) defend(jitter(8,10));break;
        default:break;
        }
    }
    bool collect(double x,double y,double bankX=38,double bankY=34) {
        if(hasFood() && pickLeaf(x,y))return true;
        if(coinWaiting && std::hypot(x-coinX,y-coinY)<=40) {
            cues.push_back(Cue::coin);
            profile.coins=std::min(profile.coins,99999900)+gameData::goldValue;
            coinCollected=true;coinWaiting=false;message(gameData::collectedCoinAdvice);return true;
        }
        auto nearest=suns.end();
        double best=sunRadius*sunRadius;
        for(auto it=suns.begin();it!=suns.end();++it) {
            double dx=x-it->x,dy=y-it->y,d=dx*dx+dy*dy;
            if(d<=best){best=d;nearest=it;}
        }
        if(nearest!=suns.end()){
            auto& s=*nearest;
            const double flight=std::clamp(std::hypot(s.x-bankX,s.y-bankY)/890.,.21,.96);
            int amount=std::clamp(gameData::maxSun-sun,0,sunValue());
            collected.push_back({s.x,s.y,s.age,flight,0,amount});
            suns.erase(nearest);sun+=amount;feedbackTime=0;
            cues.push_back(Cue::sun);
            if(lesson==Lesson::collectSun) lesson=Lesson::secondPea;
            if(lesson==Lesson::secondPea && sun>=gameData::seeds[0].cost && sun-sunValue()<gameData::seeds[0].cost)
                message(gameData::enoughSunAdvice,5);
            return true;
        }
        return pickLoot(x,y);
    }
    #include "sunlight.h"
    #include "ra.h"
    #include "desert.h"
    #include "frost.h"
    #include "tombs.h"
    #include "boomerang.h"
    #include "threepeater.h"
    #include "orchard.h"
    #include "crew.h"
    #include "deck_plants.h"
    #include "food.h"
    #include "powers.h"
    #include "protect.h"
    #include "star_game.h"
    #include "loot.h"
    #include "memory_game.h"
    #include "punches.h"
    void updatePlants(double dt) {
        for(auto& f:flames)f.age+=dt;
        std::erase_if(flames,[](const Breath& f){return f.age>=f.life;});
        for(int t=0;t<45;++t) {
            if(busterDust[t]>0)busterDust[t]=std::max(0.,busterDust[t]-dt);
            auto& p=plants[t];
            if(p.kind==Kind::none || carried(t)) continue;
            double previous=p.motion;
            double previousAge=p.age;
            p.advancePose(dt);p.timer-=dt;
            p.flash=std::max(0.,p.flash-dt);
            p.fading=std::max(0.,p.fading-dt);
            if(p.boost>=0){updateBoost(t,dt);continue;}
            const double x=cx(t);
            int row=t/9;
            if(p.kind==Kind::coco){coconutStep(t,false);continue;}
            if(p.kind==Kind::bean){springStep(t,false);continue;}
            if(p.kind==Kind::snap){dragonStep(t,previous);continue;}
            if(p.kind==Kind::spike){spikeStep(t);continue;}
            if(p.kind==Kind::three){threeAttackStep(t,previous);continue;}
            if(p.kind==Kind::twinSun){doubleSunStep(t,previous);continue;}
            if(p.kind==Kind::kernel || p.kind==Kind::melon){catapultStep(t,previous);continue;}
            if(p.kind==Kind::buster){eatGrave(t);continue;}
            if(p.kind==Kind::bloomerang){bloomAttack(t,previous);continue;}
            if(p.kind==Kind::bonk){updateChoy(t,previous);continue;}
            if(p.kind==Kind::iceberg){iceContact(t,previous);continue;}
            if(p.kind==Kind::cabbage)updateCabbage(t,previous);
            if(p.kind==Kind::flower) {
                constexpr double release=gameData::flowerSunDuration-gameData::flowerSunRelease;
                if(previous>release && p.motion<=release)
                    flowerDrop(t,gameData::flowerSunX,gameData::flowerSunY);
                if(p.timer<=0) {
                    p.timer=std::uniform_real_distribution<double>(gameData::sunPeriodMin,gameData::sunPeriod)(random);
                    p.motion=gameData::flowerSunDuration;
                }
            }
            if(p.kind==Kind::repeater){
                using namespace gameData;
                constexpr double release=(twinAttackFrames-twinFire)/30.;
                if(previous>release+1e-8 && p.motion<=release+1e-8){
                    // 1.6.2 ARM 0x3fca14..0x3fcabc creates both projectiles on
                    // use_action and moves only the trailing pea 40 units back.
                    launchPea(row,x+twinX);launchPea(row,x+twinX-40*boardUnit);
                    cues.push_back(Cue::shot);
                }
                if(p.timer<=0 && (nearestWalker(t) || graveAhead(t))){
                    p.motion=twinAttackFrames/30.;p.timer=jitter(twinMin,twinMax);
                }
            }
            if(p.kind==Kind::pea && !p.backwards) {
                constexpr double release=gameData::plantAttackDuration-gameData::plantAttackRelease;
                if(previous>release && p.motion<=release){
                    launchPea(row,x+gameData::shotX);cues.push_back(Cue::shot);
                }
                if(p.timer<=0 && (nearestWalker(t) || (stage>=6 && graveAhead(t)))) {
                    p.motion=gameData::plantAttackDuration;
                    p.timer=std::uniform_real_distribution<double>(gameData::shotMin,gameData::shotMax)(random);
                }
            }
            if(p.kind==Kind::mine && previousAge<mineRiseTime && p.age>=mineRiseTime)cues.push_back(Cue::mineRise);
            if(p.kind==Kind::mine && p.age>=armingTime && p.motion<=1.e-8) {
                bool trip=std::any_of(zombies.begin(),zombies.end(),
                    [&](const Zombie& z){return groundedAt(t,z) && overlaps(gameData::mineTrigger,triggerBody(t,z));});
                if(trip) {
                    for(auto& z:zombies)if(mineReaches(t,z)){
                        strike(z,gameData::mineDamage);
                        // 3f78ec removes lethal blast victims immediately.
                        // Loot, carried Plant Food and stolen sun still drop.
                        if(stage>=5 && z.hp<=0 && !inStorm(z))z.powerKill=true;
                    }
                    bursts.push_back({t});cues.push_back(Cue::blast);p={};
                }
            }
        }
    }
    static bool jawClosed(const Zombie& z,double dt){
        using namespace gameData;
        int from=int(animationFrame(z.phase,30)),to=int(animationFrame(z.phase+dt,30));
        if(from==to)return false;
        auto hits=[&](int cycle,const auto& track){
            return std::any_of(std::begin(track),std::end(track),[&](int frame){
                return (to+cycle-frame)/cycle>(from+cycle-frame)/cycle;
            });
        };
        if(z.egypt){
            if(z.crew==Zombie::imp)return hits(jawimpFrames,jawimp);
            if(z.crew==Zombie::captain)return hits(jawskipperFrames,jawskipper);
            if(z.crew==Zombie::roller)return hits(jawrollerFrames,jawroller);
            if(z.pirate)return z.gull?hits(jawgullFrames,jawgull):z.swash?hits(jawswashFrames,jawswash):z.armor==3?hits(jawdeckFlagFrames,jawdeckFlag):hits(jawdeckFrames,jawdeck);
            // These two rigs conceal the mouth. Use the forward/downward
            // strokes of the sarcophagus and the painted panel instead.
            static constexpr int wrap[]={54,96},panel[]={13,43};
            if(z.pharaoh)return sealed(z)?hits(pharaohPose(z).frames,wrap):hits(jawPharaohFrames,jawPharaoh);
            if(z.camelPart>=0)return hits(camelEatFrames,panel);
            if(z.raiser)return hits(jawRaiserFrames,jawRaiser);
            if(z.explorer)return hits(jawExplorerFrames,jawExplorer);
            if(z.ra)return hits(jawRaFrames,jawRa);
            if(z.armor==3)return hits(jawFlagFrames,jawFlag);
            return hits(jawBasicFrames,jawBasic);
        }
        static constexpr int normal[]={42,59,69,82,96,113,123,135,150,167,177,194,204,221,231,244};
        static constexpr int flag[]={48,62,78,94,111};
        return z.armor==3?hits(flagEatFrames,flag):hits(zombieEatFrames,normal);
    }
    void updateCombat(double dt) {
        for(auto& z:zombies){
            z.flash=std::max(0.,z.flash-dt);
            z.claimed=0;
            if(z.carrier)updateCarrier(z,dt);
            // ZS_BleedingOut: condition 5 selects 0.07/s at 0x62c478,
            // which 0x5dfe28 multiplies by frame time and original HP.
            if(z.headless && !inStorm(z))z.hp-=dt*.07*bodyHealth(z);
        }
        shellWait=std::max(0.,shellWait-dt);
        splatWait=std::max(0.,splatWait-dt);
        for(auto& p:peas) {
            p.age+=dt;
            if(p.dy!=0){steer(p,dt);if(p.x>1080)continue;}
            double travel=(p.speed?p.speed:p.giant?gameData::giantSpeed*boardUnit:projectileSpeed)*dt;
            Box start=translated(p.giant?gameData::giantBox:gameData::peaBox,p.x,cy(p.row*9)+projectileY+p.screenOffset());
            Box sweep=start;sweep.w+=travel;
            Zombie* hit=nullptr;double first=travel;
            for(auto& z:zombies){
                if(z.row!=p.row || z.hp<=0)continue;
                Box body=peaTarget(z);
                if(!overlaps(sweep,body))continue;
                double distance=std::max(0.,body.x-start.x-start.w);
                if(!hit || distance<first){hit=&z;first=distance;}
            }
            if(stage>=6 && intercept(p.row,sweep,start.x+start.w,first,p.giant,p.screenOffset())){p.x=2000;continue;}
            if(hit){
                auto body=peaTarget(*hit);
                impacts.push_back({p.row,std::clamp(start.x+start.w+first,body.x,body.x+body.w)});
                impacts.back().impactOffset=p.screenOffset();
                if(p.giant){impacts.back().giant=true;cues.push_back(Cue::cannonHit);}
                else if(!sealed(*hit) && splatWait<=0){
                    Cue sound=hit->camelPart>=0?Cue::panelHit:hit->hp>gameData::zombieHealth && hit->armor==1?Cue::coneHit:
                              hit->hp>gameData::zombieHealth && hit->armor==2?Cue::bucketHit:Cue::splat;
                    cues.push_back(sound);splatWait=gameData::splatInterval;
                }
                hit->flash=.10;
                const double before=hit->hp;
                strike(*hit,p.giant?gameData::giantDamage:gameData::peaDamage);p.x=2000;
                if(!hit->egypt && hit->armor!=3 && before>gameData::zombieHealth*.5 && hit->hp<=gameData::zombieHealth*.5){
                    debris.push_back({hit->row,hit->x,false});
                    cues.push_back(Cue::limb);
                }
                if(!hit->egypt && hit->hp<=0){
                    debris.push_back({hit->row,hit->x,true});
                    cues.push_back(Cue::limb);
                }
            }else p.x+=travel;
        }
        std::erase_if(peas,[](const Pea& p){return p.x>1080;});
        linkSuns(dt);
        for(auto& z:zombies) {
            if(z.swingAge>=0){
                if(z.raidWait>0){
                    z.raidWait-=dt;
                    if(z.raidWait<=0)cues.push_back(Cue::swingRope);
                    continue;
                }
                z.swingAge+=dt;
                if(z.missDeck){
                    if(z.swingAge>=gameData::swashFallDuration+gameData::swashSplashDuration){
                        z.hp=0;z.x=cx(6);z.powerKill=true;
                    }
                }else if(z.swingAge>=gameData::swashSwingDuration){
                    z.swingAge=-1;z.x=cx(gameData::landingColumn);z.phase=0;
                }
                continue;
            }
            if(z.camelPart>=0 && z.hp<=gameData::camelHp)losePanel(z);
            if(z.hp<=0 && !inStorm(z))continue;
            if(z.frozen>0 || z.butter>0){
                z.frozen=std::max(0.,z.frozen-dt);z.butter=std::max(0.,z.butter-dt);continue;
            }
            if(z.gull){
                if((z.wingClock-=dt)<=0){z.wingClock+=gameData::flapGap;cues.push_back(Cue::gullFlap);}
                if((z.callClock-=dt)<=0){z.callClock+=gameData::callGap;cues.push_back(Cue::gullCall);}
            }
            if(inStorm(z) || z.lift>0 || powerLesson()){z.phase+=dt;continue;}
            if((z.crew!=Zombie::regular || z.hang>0 || z.path>=0) && crewStep(z,dt))continue;
            if(z.emerging){
                z.phase+=dt;
                if(animationFrame(z.phase,30)>=gameData::pharaohEmergeFrames){z.emerging=false;z.phase=0;}
                continue;
            }
            if(!z.headless && (casting(z,dt) || (z.raiser && raising(z,dt))))continue;
            bool panel=z.camelPart>=0;
            const double speed=walkSpeed(z)*cell;
            double travel=speed*dt;
            if(panel)travel=formationTravel(z,travel);
            bool startled=z.surprise>0;
            if(startled){z.surprise=std::max(0.,z.surprise-dt);travel=0;}
            if(stage==0 && wave==0 && z.wave==0){
                // First approach from the edge to the first impact. Ease back
                // to the ordinary walk by the end of that first stride.
                auto entry=[](double t){
                    double u=std::clamp((t-1.12)/2.28,0.,1.);
                    return 35.*u*u*(3.-2.*u);
                };
                travel+=entry(waveAge)-entry(waveAge-dt);
            }
            if(z.torch && !z.headless)burnAhead(z,travel);
            Box mouth=z.pharaoh?translated(gameData::pharaohBite,z.x+(sealed(z)?-18:-12),cy(z.row*9)-70):zombieBox(z,z.gull?Box{gameData::gullAttack[0],gameData::gullAttack[1],gameData::gullAttack[2],gameData::gullAttack[3]}:z.raiser?gameData::raiserBite:z.explorer?gameData::explorerBite:panel?gameData::camelBite:gameData::biteBoxes[z.armor]);
            if(!panel && !z.explorer && !z.pharaoh)mouth.x+=11; // jaw tip relative to the reaching hands in the walk pose
            Box sweep=mouth;sweep.x-=travel;sweep.w+=travel;
            bool wasEating=z.eating;z.eating=false;
            for(int col=8;!z.headless && !startled && col>=0;--col) {
                int t=z.row*9+col;auto& p=plants[t];
                if(!z.torch && p.kind!=Kind::none && p.kind!=Kind::iceberg && p.kind!=Kind::spike && overlaps(sweep,plantBox(t,p.kind))) {
                    auto target=plantBox(t,p.kind);
                    travel=std::max(0.,mouth.x-target.x-target.w);
                    double chewing=std::max(0.,dt-travel/speed);
                    z.eating=true;
                    if(!wasEating)z.phase=0;
                    if(jawClosed(z,chewing)){
                        // PlantFramework +0x3c (3ba0d8), overridden by Wall-nut
                        // at 4168b0. Zombie damage calls Play_Gulp at 5e5484.
                        cues.push_back(p.kind==Kind::nut?Cue::bite:Cue::crunch);p.flash=.13;
                    }
                    z.phase+=chewing;
                    bitePlant(p,gameData::eatDamage*chewing);
                    if(p.hp<=0){
                        cues.push_back(Cue::finishBite);
                        if(p.kind==Kind::pea)message(gameData::peaDiedAdvice);
                        p={};
                    }
                    break;
                }
            }
            if(!z.eating && !startled)z.phase=(wasEating?0.:z.phase)+dt*walkRate(z);
            z.x-=travel;
        }
        for(int row=0;row<5;++row) {
            auto& m=mowers[row];
            if(m.used && !m.running)continue;
            // 0x2d1ba0 tests the 45x60 mower against each zombie's own
            // hit rectangle. Sweep through the tick for accelerated play.
            double from=m.x;
            if(m.running){
                m.x+=boardUnit*m.speed()*dt;
                m.slow=std::max(0.,m.slow-dt);
                m.age+=dt;
            }
            for(auto& z:zombies){
                if(z.row!=row || z.hp<=0 || inStorm(z) || z.lift>0 || z.hang>0 || (z.headless && !m.running))continue;
                auto body=bodyBox(z);
                if(body.x>=m.x+25*boardUnit || body.x+body.w<=from-20*boardUnit)continue;
                if(!m.running){
                    m.used=m.running=true;m.launched=time;
                    m.slow=.25;
                    cues.push_back(Cue::mower);
                }else m.slow=.5;
                cues.push_back(Cue::splat);
                // Seagull's property sheet sets NormalDeathWhenMowed.
                if(z.gull || z.crew==Zombie::turret){z.hp=0;continue;}
                mowerImpacts.push_back({row,z.x,z.surprise>0?gameData::mummyIdle:walkerClip(z),z.phase});
                z.hp=0;z.powerKill=true;
            }
            constexpr double exit=left+(800-200)*boardUnit;
            if(m.x>=exit){m.x=exit;m.running=false;}
        }
        for(const auto& z:zombies)if(!z.headless && z.hp>0 && z.x<left-82){scene=Scene::lost;cues.push_back(Cue::loss);return;}
        for(const auto& z:zombies)if(z.hp<=0 && !inStorm(z)){
            if(z.crew!=Zombie::regular)crewDeath(z);
            else if(!z.powerKill)impacts.push_back({z.row,z.x,0,true,z.armor==3,z.egypt,z.ra,z.explorer,z.raiser,z.pharaoh,false,0,z.pirate,z.swash,z.gull});
            if(z.gull && !z.powerKill){cues.push_back(Cue::gullLoss);if(z.path>=0)impacts.back().yOffset=-z.airY;}
            if(z.ra)releaseRa(z);
            rewardX=std::clamp(z.x,left,966.);rewardY=cy(z.row*9);
            if(z.carrier)dropFood(z);
            if(z.loot)dropPrize(z.loot,z.x,rewardY);
            if(stage==3 && z.armor==2 && !coinCollected && !coinWaiting) {
                coinWaiting=true;coinX=std::clamp(z.x,left,967.);coinY=cy(z.row*9);
                cues.push_back(Cue::coinFall);
            }
        }
        defeated+=int(std::erase_if(zombies,[](const Zombie& z){return z.hp<=0 && !inStorm(z);}));
        if(!boarding.empty()){zombies.insert(zombies.end(),boarding.begin(),boarding.end());boarding.clear();}
    }
    void tick(double dt) {
        if(paused) return;
        if(inMovie()){advanceMovie(dt);return;}
        if(scene==Scene::pyramidHall){advancePyramid(dt);return;}
        if(inWorlds()){
            if(mapRevealAt>=0){
                double start=mapRevealAt+gameData::nodeWinDuration;
                if(scene==Scene::map && time<start && time+dt>=start)cues.push_back(Cue::revealPath);
                if(time+dt>=start+nextPathDuration()+gameData::nodeOpeningDuration)mapRevealAt=-1;
            }
            time+=dt;return;
        }
        if(scene==Scene::chooser){storyTime+=dt;advanceChoices(dt);return;}
        if(preview())streetTime+=dt;
        if(!cannonAwards.empty()){
            for(auto& award:cannonAwards)award.age+=dt;
            std::erase_if(cannonAwards,[](const auto& a){return a.age>=1.6;});
        }
        if((scene==Scene::reward || scene==Scene::story) && revealAge>=0)revealAge+=dt;
        for(auto& s:soil)s.age+=dt;
        std::erase_if(soil,[](const Soil& s){return s.age>=(s.dig?gameData::digSoilDuration:gameData::plantSoilDuration);});
        for(auto& m:mowerImpacts)m.age+=dt;
        std::erase_if(mowerImpacts,[](const MowerImpact& m){return m.age>=gameData::mowerHitDuration;});
        for(auto& piece:debris)piece.age+=dt;
        std::erase_if(debris,[](const Debris& d){return d.age>=1.1;});
        if(scene==Scene::story){
            auto crossed=[&](double at){return storyTime<at && storyTime+dt>=at;};
            if(egypt()){
                if(crossed(lineDelay()))playLine();
                pennyTime+=dt;storyTime+=dt;return;
            }
            if(lines==0 && crossed(1.45))cues.push_back(Cue::dave);
            if(lines==3){
                if(crossed(gameData::tacoBiteTime))cues.push_back(Cue::tacoBite);
                if(crossed(gameData::tacoBiteTime+.92))cues.push_back(Cue::dave);
            }
            if(lines>=5)pennyTime+=dt;
            storyTime+=dt;return;
        }
        if(scene==Scene::reward){rewardAge+=dt;return;}
        if(scene==Scene::pickup){
            time+=dt;rewardAge+=dt;
            if(!treasure.empty())updateLoot(dt);
            for(auto& p:plants){
                if(p.lobber())p.advancePose(dt);
                else p.motion=std::max(0.,p.motion-dt);
                p.flash=std::max(0.,p.flash-dt);
            }
            for(auto& b:bursts)b.age+=dt;
            std::erase_if(bursts,[](const Burst& b){return b.age>=gameData::mineBlastDuration;});
            ageImpacts(dt);
            if(pyramidDay()){
                if(rewardAge>=2.3)showPyramid();
                return;
            }
            if(stage>=3 && revealAge>=0)for(int row=0;row<5;++row){
                double arrival=bonusLaunch(row)+bonusTravel;
                if(!mowers[row].used && revealAge<arrival && revealAge+dt>=arrival){
                    profile.coins=std::min(100000000,profile.coins+gameData::silverValue);
                    cues.push_back(Cue::silver);
                }
            }
            if(!starReward() && !bagPrize() && (noteDay() || beltDay()) && rewardAge>=pickupDelay && rewardAge-dt<pickupDelay)cues.push_back(Cue::specialDrop);
            if(bagPrize() && rewardAge>=pickupDelay && rewardAge-dt<pickupDelay)cues.push_back(Cue::bagDrop);
            if(revealAge>=0 && (revealAge+=dt)>=revealDuration){
                if(bagPrize())profile.coins=std::min(100000000,profile.coins+gameData::bagCoins*gameData::silverValue);
                scene=stage==3?Scene::story:Scene::reward;
                int previousKeys=profile.clearKeys();
                if(replayStar())saveChallenge();
                else if(sideGame()){
                    afterTrophy=starEarned() && !profile.sideWon(stage);
                    if(starEarned())profile.sideStars|=1<<(stage-15);
                }else if(cannonChallenge()){
                    afterTrophy=cannonIndex()==2 && !deckReplay;
                    recordScore();
                }else if(pirateDay()){
                    afterTrophy=seaFinale() && !deckReplay;
                    profile.pirateCleared=std::max(profile.pirateCleared,pirateIndex()+1);
                }else if(egypt()){
                    afterTrophy=beltDay() && profile.progress()<11;
                    newPath=stage>=6 && stage-3<dynamicDays && profile.progress()<stage-3;
                    firstMap=!profile.mapUnlocked;firstAlmanac=stage==5 && profile.progress()<2;
                    profile.mapUnlocked=true;
                    profile.egyptCleared=std::max(profile.progress(),stage-3);
                }
                clearKeyAward=profile.clearKeys()>previousKeys;
                if(readingNote()){lines=0;cues.push_back(Cue::mapVoice);}
                if(stage==3)cues.push_back(Cue::arrival);
            }
            return;
        }
        if(scene!=Scene::lawn && scene!=Scene::splash && scene!=Scene::rename)return;
        int opening=openingPhase();
        double previousTime=time;time+=dt;
        if(scene==Scene::splash && time>=1.4) scene=Scene::title;
        if(scene!=Scene::lawn) return;
        if(buyDrill()){updateBuy(dt);return;}
        if(opening<3) {
            if(!noPackets() && previousTime<0 && time>=0 && stage!=2 && !secondCountdown &&
               std::any_of(mowers.begin(),mowers.end(),[](const Mower& m){return !m.used;}))cues.push_back(Cue::mowerEnter);
            if(secondCountdown && time>=0)feedbackTime=0;
            if(planning)return;
            int phase=openingPhase();
            if(opening<0 && phase>=0)cues.push_back(Cue::ready);
            if(opening<1 && phase>=1)cues.push_back(Cue::set);
            if(opening<2 && phase>=2)cues.push_back(Cue::startPlant);
            if(phase<3){
                if(standDay())for(auto& p:plants)if(p.lobber())p.advancePose(dt);
                return;
            }
            dt=time-std::max(previousTime,openingEnd);
        }
        if(!planning && !rolledLoot && egypt() && !practicing() && !powerDay())rollLoot();
        if(!treasure.empty())updateLoot(dt);
        if(memoryDay()){updateMemory(dt);return;}
        feedbackTime=std::max(0.,feedbackTime-dt);banner=std::max(0.,banner-dt);
        for(auto& b:bursts)b.age+=dt;
        std::erase_if(bursts,[](const Burst& b){return b.age>=gameData::mineBlastDuration;});
        ageImpacts(dt);
        for(auto& s:collected)s.age+=dt;
        std::erase_if(collected,[](const CollectedSun& s){return s.age>=s.duration;});
        // A pickup is spendable immediately. Its digits roll in as the sprite reaches the bank.
        int pending=0;
        for(const auto& s:collected)if(s.age<s.duration-.06)pending+=s.amount;
        double goal=std::max(0,sun-pending);
        displayedSun+=std::clamp(goal-displayedSun,-700*dt,700*dt);
        if(planning){planDefense(dt);return;}
        if(hasFood())updateFood(dt);
        if(practicing()){practiceTick(dt);return;}
        if(lesson==Lesson::dig)return;
        for(double& c:cooldown)c=c>dt+1.e-8?c-dt:0.;
        if(powersEnabled()){
            updatePowers(dt);
            if(powerLesson()){updateDesert(dt);updateCombat(dt);return;}
        }
        if(beltDay())updateBelt(dt);
        else if(!shootingGallery() && !powerDay() && !standDay() && lesson!=Lesson::plantPea)produceSun(dt);
        if(lesson==Lesson::defend && !coinWaiting){defenseAge+=dt;updateWaves(dt);}
        if(stage>=6 || repeatEgypt){updateDesert(dt);advanceProduce(dt);}
        updatePlants(dt);
        if(!coconuts.empty())advanceCoconuts(dt);
        if(!discs.empty() || !discSparks.empty() || discQuiet>0)updateDiscs(dt);
        updateCombat(dt);
        if(pyramidDay() && scene==Scene::lost){profile.run.lose();showPyramid();return;}
        if(mowerGoal())verifyPlants();
        if(scene!=Scene::lawn || lesson!=Lesson::defend || coinWaiting) return;
        bool won=wave+1==level().waves && spawned && zombies.empty() && !stormsLeft;
        if(replayStar())updateGoals(won);
        if(won){
            if(shootingGallery() && galleryScore<course().target){recordScore();scene=Scene::lost;cues.push_back(Cue::loss);return;}
            clearPower();
            if(bagPrize())bagLine=std::uniform_int_distribution<int>(1,int(std::size(gameData::bagText))-1)(random);
            scene=Scene::pickup;selected=Kind::none;peas.clear();missiles.clear();cabbages.clear();discs.clear();discSparks.clear();suns.clear();collected.clear();fast=false;
            if(pyramidDay())winPyramid();
            if(!egypt() && profile.cleared==stage)++profile.cleared;
        }
    }
};

