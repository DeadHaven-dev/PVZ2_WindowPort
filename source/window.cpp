#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <objidl.h>
#include <gdiplus.h>
#include <shlwapi.h>
#include <wrl/client.h>
#include <chrono>
#include <future>
#include <utility>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include "game.h"
#ifdef PVZ_JOINED
namespace adventure {
    int checks(HINSTANCE);
    bool canEnterWorld(int,const Clears&);
    void drawSelector(WorldSelect&,HWND,HDC,int,int,float,const Clears&,double,int,int,int,const std::wstring&,int,int);
    bool visit(HWND,const Progress&,Host,bool,bool,int,bool);
}
#endif

using namespace Gdiplus;
using namespace gameData;
using Microsoft::WRL::ComPtr;
using Clock = std::chrono::steady_clock;

struct Picture {
    std::unique_ptr<Bitmap> image;
    explicit Picture(int id) {
        auto module = GetModuleHandleW(nullptr);
        auto resource = FindResourceW(module, MAKEINTRESOURCEW(id), RT_RCDATA);
        if (!resource) throw std::runtime_error("Missing image resource");
        auto bytes = static_cast<const BYTE*>(LockResource(LoadResource(module, resource)));
        ComPtr<IStream> stream;stream.Attach(SHCreateMemStream(bytes, SizeofResource(module, resource)));
        if (!stream) throw std::runtime_error("Could not read image resource");
        std::unique_ptr<Bitmap> source(Bitmap::FromStream(stream.Get()));
        if(!source || source->GetLastStatus()!=Ok)throw std::runtime_error("Could not decode image");
        image.reset(source->Clone(0,0,int(source->GetWidth()),int(source->GetHeight()),PixelFormat32bppPARGB));
        if(!image || image->GetLastStatus()!=Ok)throw std::runtime_error("Could not prepare image");
    }
};

struct Layout {
    float scale, x, y;
    Layout(int w, int h) {
        scale = std::min(w/1024.f, h/768.f);
        x = (w-1024*scale)/2; y = (h-768*scale)/2;
    }
    PointF point(int px, int py) const { return {(px-x)/scale,(py-y)/scale}; }
};

#include "desktop.h"
#include "album.h"
#include "render.h"
#include "sprites.h"

struct EmbeddedFont {
    PrivateFontCollection collection;
    FontFamily family;
    int style;
    explicit EmbeddedFont(int id) {
        auto module=GetModuleHandleW(nullptr);
        auto resource=FindResourceW(module,MAKEINTRESOURCEW(id),RT_RCDATA);
        int count=0;
        if(!resource || collection.AddMemoryFont(LockResource(LoadResource(module,resource)),SizeofResource(module,resource))!=Ok ||
           collection.GetFamilies(1,&family,&count)!=Ok || count!=1)
            throw std::runtime_error("Could not load the game's typeface");
        style=family.IsStyleAvailable(FontStyleBold)?FontStyleBold:FontStyleRegular;
    }
};

enum class Action { play, discord, github, changes, through, skip, takePrize, days, settings, back, music, effects, upgrades, assist, day1,day2,day3,day4,
                    pause,resume,retry,home,next,advance,players,slot1,slot2,slot3,rename,confirm,controls,speed,replayIntro,
                    egyptDay,seed0,seed1,seed2,seed3,seed4,seed5,seed6,seed7,seed8,seed9,seed10,seed11,seed12,seed13,seed14,seed15,seed16,seed17,plantNow,worldsMenu,lawnPractice,startStand,viewLineup,tryCounter,playCounter,butterCounter,leavePractice,
                    album,playSong,previousSong,nextSong,previousPage,nextPage,song0,song1,song2,song3,song4,
                    resetProgress,resetYes,resetNo,
                    doomGo,doomReturn,doomRetire,doomCard0,doomCard1,doomCard2,doomCard3,doomTalk,doomQuit,doomConfirm,doomCancel };
struct Button {
    Action action; RectF box; std::wstring text; bool enabled=true;
};
static constexpr const wchar_t* names[]={L"Peashooter",L"Sunflower",L"Wall-nut",L"Potato Mine",L"Cabbage-pult",iceInfo[0],bonkInfo[0],twinInfo[0],bloomInfo[0],busterInfo[0],infoDoubleSun[0],infoThree[0],infoKernel[0],infoMelon[0],infoSnap[0],infoSpike[0],infoCoco[0],infoBean[0]};
static constexpr int portraits[]={packetPea,packetFlower,packetNut,packetMine,packetCabbage,packetIce,packetBonk,packetRepeater,packetBloom,packetBuster,packetDoubleSun,packetThree,packetKernel,packetMelon,packetSnap,packetSpike,packetCoco,packetBean};
static constexpr const wchar_t* subtitle[]={L"Plant your first defense",L"Grow your sun supply",
                                             L"Hold off the horde",L"Set a trap for zombies"};

struct View {
#ifdef PVZ_JOINED
    static constexpr int homeCampaign=-1;
    int destination=homeCampaign;
#endif
    Game game;
    PlayerSlots players;
    SaveFile save;
    Sound sound;
    Album album;
    Profile saved;
    int resetSlot=-1;
    Profile resetSnapshot;
    bool resetFailed=false;
    double resetAge=0;
    static constexpr double resetFade=2.8, resetEnd=3.35;
    Scene dayPickerParent=Scene::title;
    Action service=Action::changes;
    bool failedSave=false,keyboard=false,down=false,drag=false,replaceName=false,welcome=false;
    std::wstring editName;
    wchar_t nameLead=0;
    int focus=0,cursorTile=18;
    float mouseX=-100,mouseY=-100;
    std::optional<Action> pressed;
    Clock::time_point last=Clock::now();
    Clock::time_point retrySaveAt{};
    double accumulator=0;
    std::map<int,Picture> pictures;
    std::map<int,Clip> clips;
    EmbeddedFont lettering{gameFont},countdown{countdownFont};
    EmbeddedFont daveLettering{daveFont},pennyLettering{pennyFont};
    Font daveDialogue{&daveLettering.family,30,daveLettering.style,UnitPixel};
    Font pennyDialogue{&pennyLettering.family,24,pennyLettering.style,UnitPixel};
    std::map<std::pair<bool,float>,std::unique_ptr<Font>> fonts;
    struct Background : Surface {int id=-1,awardStage=-1;};
    Surface framebuffer;
    std::unique_ptr<Surface> outgoingMenu;
    Background backdrop;
    std::map<int,Surface> fields;
    Surface storyLawn;
    bool storyCached=false;
    std::map<std::tuple<int,int,int>,Surface> decals;
    struct ScaledPicture {
        int width=0,height=0;
        std::vector<uint32_t> data;
        static void renderScaled(Bitmap& image,int w,int h,uint32_t* target){
            Rect r(0,0,int(image.GetWidth()),int(image.GetHeight()));
            BitmapData pixels{};
            if(image.LockBits(&r,ImageLockModeRead,PixelFormat32bppPARGB,&pixels)!=Ok)
                throw std::runtime_error("Could not read image pixels");
            try{
                SpritePixels::scale(static_cast<uint32_t*>(pixels.Scan0),r.Width,r.Height,
                                    pixels.Stride/4,target,w,h);
            }catch(...){image.UnlockBits(&pixels);throw;}
            image.UnlockBits(&pixels);
        }
        void scale(Bitmap& image,int w,int h){
            if(w==width && h==height)return;
            data.resize(size_t(w)*h);
            renderScaled(image,w,h,data.data());
            width=w;height=h;
        }
    };
    std::map<int,ScaledPicture> art;
    Surface hudLayer;
    struct PacketArt : Surface {float scale=0;};
    PacketArt seedArt[int(Kind::shovel)][6];
    PacketArt compactArt[int(Kind::shovel)][4];
    struct HudState {
        int day,coins,opening;
        bool shovel;
        Lesson lesson;
        bool playing,banner,flagWarning,hasWaves,powerLesson,assist;
        std::wstring hint;
        bool operator==(const HudState&) const = default;
    };
    std::optional<HudState> lastHud;
    std::vector<RECT> hudRects;
    Surface meterLayer;
    int lastMeter=-1;
    SpriteCache spriteCache;
    // Declared after clips so the workers finish before the clip decoders close.
    std::map<int,DialogueFrames> dialogueFrames;
    // NPC frames are baked from the 1536 atlases. Warm and draw at the same size.
    static constexpr double daveZoom=1.03, pennyZoom=.7575;
    Surface speechLayer;
    // All spoken text comes from immutable game-data tables.
    std::pair<const wchar_t*,bool> cachedLine{};
    Layout viewport{1024,768};
    RECT actorClip{};
    bool renderingField=false;
    float fieldShift() const {return std::min(278.f,viewport.x/viewport.scale);}
    float fieldZoom() const {return std::clamp((1024+2*fieldShift())/1136,1.f,1.2f);}
    float panOffset=0;
    float fieldLeft() const {return 1024+fieldShift()-1024*fieldZoom()-panOffset;}
    float fieldTop() const {return (1-fieldZoom())*672;}
    PointF onScreen(double x,double y) const {return {fieldLeft()+float(x)*fieldZoom(),fieldTop()+float(y)*fieldZoom()};}
    PointF onField(float x,float y) const {return {(x-fieldLeft())/fieldZoom(),(y-fieldTop())/fieldZoom()};}
    explicit View(std::filesystem::path path=SaveFile::defaultPath()) : players(path),save(players.slot(players.active)) {
        // A fresh sequence per process. Game::start advances this stream on every replay.
        game.random.seed(std::random_device{}());
        loadProfile();
    }
#ifdef PVZ_JOINED
    // Older 13.6.3 installs stored independent stage IDs in a file per player.
    // Keep them distinct from the story days, which have different objectives.
    void importAdventure(const std::filesystem::path& local){
        auto& p=game.profile;
        if(p.resetGeneration)return; // A reset retires the old standalone save for this slot.
        bool skipped=save.importStandalone(adventure::oldProgressFile(local,players.active),p.adventure);
        if(!game.canVisitEgypt()){
            int lessons=0;
            while(lessons<4 && p.adventure.wins.contains("tutorial"+std::to_string(lessons+1)))++lessons;
            p.cleared=std::max(p.cleared,lessons);
            if(p.cleared<4){
                for(int n=1;n<=adventure::worldCount && !skipped;++n)
                    skipped=adventure::worldStats(n,p.adventure.wins).won>0;
                if(skipped)p.choice=TutorialChoice::skip;
            }
        }
        if(save.pendingImport())saveProfile();
    }
    adventure::Wallet wallet()const{
        auto& p=game.profile;
        return {p.coins,p.lootTicks,p.rollSeed,p.adventure.introPaid};
    }
    bool assistTransaction(int delta,adventure::Wallet& balance){
        if(!delta||beforePractice||!game.profile.assist||!save.enabled())return false;
        auto trial=game.profile;
        if(!save.write(trial,saved,delta))return false;
        saved=game.profile=std::move(trial);
        failedSave=false;retrySaveAt={};
        balance=wallet();return true;
    }
    bool saveZones(const adventure::ZoneBook& zones,int delta,adventure::Wallet& bank){
        if(beforePractice||!save.enabled())return false;
        auto trial=game.profile;
        trial.adventure.zones=zones;
        if(!save.write(trial,saved,0,nullptr,delta))return false;
        saved=game.profile=std::move(trial);
        failedSave=false;retrySaveAt={};
        bank=wallet();return true;
    }
    adventure::Wallet updateWallet(int award,int thirds,unsigned seed){
        auto& p=game.profile;
        p.coins=std::min(100000000,p.coins+award);
        p.lootTicks=std::min(100000000,p.lootTicks+thirds);
        if(!p.rollSeed)p.rollSeed=seed;
        // Reserve each interval under the existing profile lock. Batch credits
        // until pause, result or map exit to keep disk writes off pickup frames.
        if(!award)saveProfile();
        return wallet();
    }
    bool grantPrize(const std::string& id,const adventure::PinataPrize& prize,adventure::Wallet& bank){
        if(beforePractice||!save.enabled())return false;
        auto trial=game.profile;
        trial.adventure.wins.insert(id);
        trial.adventure.pinatas.emplace(id,prize);
        bool awarded=false;
        if(!save.write(trial,saved,0,&awarded))return false;
        saved=game.profile=std::move(trial);
        failedSave=false;retrySaveAt={};
        bank=wallet();
        return awarded;
    }
    void recordBattle(const std::string& id){
        int next=atlas.tab+2;
        bool gated=next<=adventure::worldCount&&!adventure::canEnterWorld(next,game.profile.adventure.wins);
        game.profile.adventure.wins.insert(id);
        if(gated&&adventure::canEnterWorld(next,game.profile.adventure.wins))pendingReveal=next;
        saveProfile();
    }
#endif
    void loadProfile(){
        saved=game.profile=save.read();
        failedSave=false;retrySaveAt={};
#ifdef PVZ_JOINED
        selector.reset();pendingReveal=-1;
        auto file=SaveFile::defaultPath();
        if(!file.empty() && players.slot(0)==file)importAdventure(file.parent_path().parent_path());
#endif
    }
    const std::wstring& name() const {return players.names[players.active];}
    Image* get(int id) {return pictures.try_emplace(id,id).first->second.image.get();}
#include "world_view.h"
#include "pyramid_view.h"
#include "title_buttons.h"
    void saveProfile() {
        if(!save.enabled())return;
        auto& p=game.profile;
        if(!beforePractice && (p!=saved||save.pendingImport())
            && Clock::now()>=retrySaveAt) {
            failedSave=!save.write(p,saved);
            if(!failedSave)saved=p;else retrySaveAt=Clock::now()+std::chrono::seconds(3);
        }
    }
    void sync(){
        saveProfile();
        sound.sync(game);
        if(game.scene==Scene::album)album.update(sound);
    }
    void finishSplash() {
        game.goHome();
        if(players.firstVisit){
            welcome=true;editName=name();replaceName=true;
            game.scene=Scene::rename;game.time=0;focus=0;
        }
    }
    bool animating() const {
        return game.scene==Scene::resetLoss || ((game.scene==Scene::lawn || game.scene==Scene::pickup) && !game.paused) ||
               game.inMovie() || game.scene==Scene::reward || game.scene==Scene::story || game.scene==Scene::chooser ||
               game.inWorlds() || (game.scene==Scene::pyramidHall && (game.profile.run.state!=PyramidRun::draft ||
                   game.hall.age-game.hall.slide<.85 || game.hall.age-game.hall.flip<.2)) || (game.scene==Scene::album && album.playing);
    }
    void step(Clock::time_point now=Clock::now()) {
        double elapsed=std::chrono::duration<double>(now-last).count();last=now;
        Scene previous=game.scene;
        if(game.scene==Scene::resetLoss){
            resetAge+=elapsed;
            if(resetAge>=resetEnd)game.scene=Scene::settings;
        }else if(game.scene==Scene::lawn || game.scene==Scene::pickup || game.scene==Scene::story || game.inMovie()) {
            accumulator+=std::min(.25,elapsed);
            while(accumulator>=1./60){
                // Each displayed fast frame advances 25 ms. Split it evenly so
                // collision and animation callbacks stay finer than 60 Hz.
                if(beforePractice)stepPractice(1./60);
                else if(game.fast && !game.paused && game.speedAvailable()){
                    constexpr double halfFrame=1.5/120.;
                    game.tick(halfFrame);
                    if(game.fast && game.speedAvailable())game.tick(halfFrame);
                }else game.tick(1./60);
                accumulator-=1./60;
            }
        } else game.tick(elapsed);
        if(previous==Scene::splash && game.scene==Scene::title)finishSplash();
        if(previous!=game.scene) focus=0;
        sync();
    }
    static bool within(RectF b,float x,float y){return b.Contains(x,y);}
    bool buttonAt(const Button& b,float x,float y) const {
        return within(b.box,x,y) || (game.scene==Scene::chooser && choiceHit(b,x,y));
    }
    std::vector<Button> buttons() const {
        using A=Action;
        if(beforePractice)return practiceButtons();
        switch(game.scene) {
        case Scene::pyramidHall:return pyramidButtons();
        case Scene::title:
            return {
                {A::play,{421,670,182,62},L"PLAY"},
                {A::players,{339,593,346,58},name()},
                {A::settings,{748+fieldShift(),663,88,73},L"Options"},
                {A::discord,{59-fieldShift(),663,88,73},L"Discord"},
                {A::github,{189-fieldShift(),663,88,73},L"GitHub"},
                {A::changes,{877+fieldShift(),663,88,73},L"Changelog"}};
        case Scene::service:
            if(service==A::changes)return {{A::back,{176,85,58,58},L"Back"},
                {A::previousPage,{207,600,165,58},L"Newer",updatePage>0},
                {A::nextPage,{652,600,165,58},L"Older",updatePage+1<int(std::size(updates))}};
            return {{A::back,{278,227,58,58},L"Back"}};
        case Scene::tutorialPrompt:
            return {{A::through,{552,534,213,66},playTutorial},{A::skip,{258,534,158,66},skipTutorial}};
        case Scene::days:{
            std::vector<Button> list;
            for(int i=0;i<4;++i) list.push_back({Action(int(A::day1)+i),{249.f+272*(i%2),
                283.f+102*(i/2),254,85},L"Day "+std::to_wstring(i+1),i<=game.profile.cleared || game.profile.choice==TutorialChoice::skip});
            if(game.canVisitEgypt()){
                list.insert(list.begin(),{A::egyptDay,{249,487,526,70},game.profile.mapUnlocked?L"Replay Ancient Egypt - Day 1":egyptTitle});
            }
            float row=game.canVisitEgypt()?571.f:499.f;
#ifdef PVZ_JOINED
            list.push_back({A::replayIntro,{249,row,170,55},L"Replay opening"});
            list.push_back({A::lawnPractice,{430,row,183,55},L"Lawn practice",game.canVisitEgypt()});
            list.push_back({A::worldsMenu,{624,row,151,55},L"Worlds",game.canVisitEgypt()});
#else
            list.push_back({A::replayIntro,{249,row,254,55},L"Replay opening"});
            list.push_back({A::worldsMenu,{521,row,254,55},L"Worlds"});
#endif
            list.push_back({A::back,{230,179,58,58},L"Back"});return list;
        }
        case Scene::chooser:{
            std::vector<Button> list{{A::plantNow,rockBox(),standText[2],game.packetCount==game.requiredPackets()}};
            for(int i=0;i<game.seedChoices();++i)list.push_back({Action(int(A::seed0)+i),chooserBox(i),names[game.seedAt(i)]});
            list.push_back({A::back,{chooserLeft()+22,86,60,60},L"Back"});
            if(canPractice())list.push_back({A::tryCounter,{chooserLeft()+12,665,236,58},L"Practice  (T)"});
            return list;
        }
        case Scene::resetPick:{
            std::vector<Button> list;
            for(int i=0;i<3;++i)list.push_back({Action(int(A::slot1)+i),{316,235.f+70*i,392,60},
                std::to_wstring(i+1)+L".  "+players.names[i]});
            list.push_back({A::resetNo,{401,499,222,60},L"Cancel"});
            return list;}
        case Scene::resetConfirm:
            // A second Enter should cancel. Keep the erase button below all three name rows.
            return {{A::resetNo,{525,460,222,72},L"NOOOO!!!"},{A::resetYes,{277,460,222,72},L"BRAINZZZZ!"}};
        case Scene::resetLoss:if(resetAge<resetFade)return {};[[fallthrough]];
        case Scene::settings:{
            std::vector<Button> list{{A::music,{333,170,358,60},game.profile.music?L"Music on":L"Music off"},
                    {A::effects,{333,239,358,60},game.profile.effects?L"Sound effects on":L"Sound effects off"},
                    {A::upgrades,{333,308,358,68},game.profile.gardenUpgrades?L"Garden upgrades on":L"Garden upgrades off"},
                    {A::assist,{333,385,358,68},game.profile.assist?L"Assist on":L"Assist off"},
                    {A::controls,{333,464,174,54},L"Controls"},{A::days,{517,464,174,54},L"Tutorial replays"},
                    {A::resetProgress,{333,528,358,54},L"Reset Progress",save.enabled()},
                    {A::back,{292,92,58,58},L"Back"}};
            if(!album.songs.empty()){
                list[list.size()-2].box.Y=592;
                list.insert(list.end()-2,{A::album,{333,528,358,54},game.profile.music?L"Soundtrack":L"Soundtrack (music off)",game.profile.music});
            }
            return list;}
        case Scene::album:{
            std::vector<Button> list{{A::playSong,{425,610,174,61},album.playing?L"Pause":L"Play"},
                {A::previousSong,{247,614,158,54},L"Previous"},{A::nextSong,{619,614,158,54},L"Next"},
                {A::previousPage,{216,535,155,50},L"Page back"},{A::nextPage,{653,535,155,50},L"Page ahead"},
                {A::back,{192,83,58,58},L"Back"}};
            for(int i=0;i<Album::rows && album.page*Album::rows+i<int(album.songs.size());++i)
                list.push_back({A(int(A::song0)+i),{213,279.f+i*49,598,45},L""});
            return list;}
        case Scene::controls:return {{A::back,{239,177,58,58},L"Back"}};
        case Scene::players:{
            std::vector<Button> list;
            for(int i=0;i<3;++i) list.push_back({Action(int(A::slot1)+i),{351,249.f+70*i,322,60},players.names[i]});
            list.push_back({A::rename,{410,491,204,54},L"Rename player"});
            list.push_back({A::back,{277,170,58,58},L"Back"});return list;
        }
        case Scene::rename:
            if(welcome)return {{A::confirm,{421,438,182,62},L"Save",editName.find_first_not_of(L' ')!=std::wstring::npos}};
            return {{A::confirm,{323,446,180,58},L"Save",editName.find_first_not_of(L' ')!=std::wstring::npos},
                                   {A::back,{523,446,180,58},L"Cancel"}};
        case Scene::pickup:
        case Scene::lawn:
            if(game.pyramidDay() && game.paused){
                if(game.leavePyramid)return {{A::doomCancel,{276,447,224,63},L"Cancel"},{A::doomConfirm,{524,447,224,63},L"Leave"}};
                return {{A::resume,{366,296,292,67},L"Resume"},{A::doomQuit,{366,392,292,67},L"Leave challenge"}};
            }
            if(game.paused){
                std::vector<Button> list{{A::resume,{366,281,292,61},L"Resume"},{A::retry,{366,358,292,61},L"Restart day"},
                                         {A::home,{366,435,292,61},L"Main menu"}};
                if(game.stage<4 && !game.canVisitEgypt())list.push_back({A::skip,{366,512,292,61},L"Skip tutorial"});
                return list;
            }
            {std::vector<Button> list;
             if(game.scene==Scene::pickup) {
                 if(!game.waitingForPrize())return {};
                 if(game.rewardAge>=Game::pickupDelay){
                     auto drop=prizeOrigin();list.push_back({A::takePrize,{drop.X-78,drop.Y-56,156,112},L""});
                 }
             }
             list.push_back({A::pause,{942+fieldShift(),9,72,72},L"Pause"});
             if(game.planning && game.time>=0){
                 list.push_back({A::viewLineup,{943+fieldShift(),89,70,70},L""});
                 if(!game.inspecting())list.push_back({A::startStand,{530+fieldShift(),8,140,64},standText[2]});
             }
             if(game.speedAvailable())list.push_back({A::speed,{864+fieldShift(),9,72,72},L"Fast forward"});
             return list;}
        case Scene::reward:
            if(game.readingNote())return {{A::advance,{-fieldShift(),0,1024+2*fieldShift(),768},L""}};
            return {{A::next,{434,587,156,64},L"CONTINUE"}};
        case Scene::lost:
            return {{A::retry,{365,375,294,68},L"Try again"},{A::home,{413,465,198,51},L"Main menu"}};
        case Scene::story:
            return {{A::advance,{-fieldShift(),0,1024+2*fieldShift(),768},L""}};
        default:return {};
        }
    }
    void act(Action a) {
        using A=Action;auto& g=game;
        if(a>=A::doomGo){pyramidAct(a);return;}
        switch(a) {
        case A::play:dayPickerParent=Scene::title;
            if(g.canVisitEgypt())openAtlas(Scene::title,true);
            else if(!g.profile.cleared && g.profile.choice==TutorialChoice::undecided){
                if(g.scene==Scene::title && framebuffer.bits){
                    outgoingMenu=std::make_unique<Surface>();
                    outgoingMenu->resize(framebuffer.width,framebuffer.height);
                    std::memcpy(outgoingMenu->bits,framebuffer.bits,size_t(framebuffer.width)*framebuffer.height*4);
                }
                g.scene=Scene::intro;g.movieTime=0;
            }
            else g.loadDay(g.profile.cleared);
            break;
        case A::replayIntro:g.scene=Scene::intro;g.movieTime=0;break;
        case A::worldsMenu:openAtlas(Scene::days,true);break;
#ifdef PVZ_JOINED
        case A::lawnPractice:if(g.canVisitEgypt())destination=0;break;
#endif
        case A::egyptDay:atlas.fromLevel=false;g.loadDay(4);break;
        case A::tryCounter:startPractice();break;
        case A::playCounter:playCounter();break;
        case A::butterCounter:playCounter(true);break;
        case A::leavePractice:leavePractice();break;
        case A::plantNow:g.cues.push_back(Cue::rockUp);g.beginDefense();break;
        case A::seed0:case A::seed1:case A::seed2:case A::seed3:case A::seed4:case A::seed5:case A::seed6:case A::seed7:case A::seed8:case A::seed9:case A::seed10:case A::seed11:case A::seed12:case A::seed13:case A::seed14:case A::seed15:case A::seed16:case A::seed17:
            g.togglePacket(int(a)-int(A::seed0));sync();return;
        case A::through:
            if(!g.canVisitEgypt())g.profile.choice=TutorialChoice::play;
            g.start(0);g.cues.push_back(Cue::pan);break;
        case A::skip:
            if(!g.canVisitEgypt())g.profile.choice=TutorialChoice::skip;
            openAtlas(Scene::title,true);break;
        case A::takePrize:g.takePrize();break;
        case A::days:dayPickerParent=g.scene;g.scene=Scene::days;break;
        case A::settings:g.scene=Scene::settings;break;
        case A::resetProgress:
            if(g.scene!=Scene::settings || !save.enabled())return;
            resetFailed=false;g.scene=Scene::resetPick;break;
        case A::resetNo:
            g.scene=g.scene==Scene::resetConfirm?Scene::resetPick:Scene::settings;
            resetSlot=-1;resetSnapshot={};resetFailed=false;break;
        case A::resetYes:{
            if(g.scene!=Scene::resetConfirm || resetSlot<0 || resetSlot>=3)return;
            int slot=std::exchange(resetSlot,-1);
            SaveFile target(players.slot(slot));
            resetFailed=!target.resetProgress(resetSnapshot);
            resetSnapshot={};
            if(resetFailed){g.scene=Scene::resetPick;break;}
            if(slot==players.active){
                auto seed=g.random();g=Game{};g.random.seed(seed);
                save=std::move(target);loadProfile();
            }
            resetAge=0;focus=0;g.scene=Scene::resetLoss;g.cues.push_back(Cue::loss);
            sync();return;}
        case A::album:g.scene=Scene::album;break;
        case A::playSong:album.toggle();break;
        case A::previousSong:case A::nextSong:album.start(album.current+(a==A::nextSong?1:-1));break;
        case A::previousPage:case A::nextPage:
            if(g.scene==Scene::service){
                int page=updatePage+(a==A::nextPage?1:-1);
                if(service==A::changes && page>=0 && page<int(std::size(updates))){
                    updatePage=page;focus=0;g.cues.push_back(Cue::tabUp);sync();
                }
                return;
            }
            album.page=(album.page+album.pages()+(a==A::nextPage?1:-1))%album.pages();sync();return;
        case A::song0:case A::song1:case A::song2:case A::song3:case A::song4:
            album.start(album.page*Album::rows+int(a)-int(A::song0));break;
        case A::discord:case A::github:case A::changes:openService(a);break;
        case A::music:g.profile.music=!g.profile.music;break;
        case A::effects:g.profile.effects=!g.profile.effects;break;
        case A::assist:g.profile.assist=!g.profile.assist;break;
        case A::upgrades:g.profile.gardenUpgrades=!g.profile.gardenUpgrades;break;
        case A::players:g.scene=Scene::players;break;
        case A::controls:g.scene=Scene::controls;break;
        case A::slot1:case A::slot2:case A::slot3:{
            if(g.scene==Scene::resetPick){
                resetSlot=int(a)-int(A::slot1);
                resetSnapshot=SaveFile(players.slot(resetSlot)).read();
                resetFailed=false;g.scene=Scene::resetConfirm;break;
            }
            int previous=players.active;players.active=int(a)-int(A::slot1);
            if(!players.write()){players.active=previous;failedSave=true;break;}
            save=SaveFile(players.slot(players.active));loadProfile();g.goHome();break;}
        case A::rename:g.scene=Scene::rename;editName=name();replaceName=true;break;
        case A::confirm:{
            auto first=editName.find_first_not_of(L' ');if(first==std::wstring::npos)break;
            auto old=name();players.names[players.active]=editName.substr(first,editName.find_last_not_of(L' ')-first+1);
            if(!players.write()){players.names[players.active]=old;failedSave=true;break;}
            failedSave=false;g.scene=welcome?Scene::title:Scene::players;
            players.firstVisit=false;welcome=false;break;}
        case A::back:
            if(welcome){welcome=false;g.goHome();}
            else if(g.scene==Scene::rename)g.scene=Scene::players;
            else if(g.scene==Scene::days)g.scene=dayPickerParent;
            else if(g.scene==Scene::chooser && g.pyramidDay())g.showPyramid();
            else if(g.scene==Scene::chooser && atlas.fromLevel)openAtlas(atlas.parent);
            else if(g.scene==Scene::chooser)openAtlas(Scene::title,true);
            else if(g.scene==Scene::controls)g.scene=Scene::settings;
            else if(g.scene==Scene::album){album.close();g.scene=Scene::settings;}
            else g.goHome();
            break;
        case A::home:atlas.fromLevel=false;g.goHome();break;
        case A::viewLineup:g.viewOpponents();break;
        case A::startStand:g.launchStand();break;
        case A::speed:
            if(g.paused || !g.speedAvailable())return;
            g.fast=!g.fast;
            g.cues.push_back(g.fast?Cue::fastOn:Cue::fastOff);
            break;
        case A::pause:case A::resume:g.leavePyramid=false;g.paused=!g.paused;g.holding=false;g.cancelTool();break;
        case A::retry:g.loadDay(g.stage);break;
        case A::next:g.rewardNext();if(g.scene==Scene::map)openAtlas(Scene::title);break;
        case A::advance:
            if(g.readingNote()){g.rewardNext();if(g.scene==Scene::map)openAtlas(Scene::title);}
            else {g.nextLine();if(g.scene==Scene::map)openAtlas(Scene::title);}
            break;
        default:g.loadDay(int(a)-int(A::day1));break;
        }
        if(a!=A::music && a!=A::effects && a!=A::upgrades && a!=A::assist)focus=0;
        if(a==A::worldsMenu)g.cues.push_back(Cue::universeUp);
        else if(a==A::settings)g.cues.push_back(Cue::optionsUp);
        else if(a==A::music || a==A::effects || a==A::upgrades || a==A::assist || a==A::controls || a==A::days || a==A::album)g.cues.push_back(Cue::tabUp);
        else if(a==A::back || a==A::resetNo)g.cues.push_back(Cue::backTab);
        else if(a==A::discord || a==A::github || a==A::changes || a==A::confirm)g.cues.push_back(Cue::nextUp);
        else if(a==A::play || a==A::replayIntro)g.cues.push_back(Cue::playUp);
        else if(a==A::next || a==A::through)g.cues.push_back(Cue::nextUp);
        else if(a!=A::speed && a!=A::takePrize && a!=A::advance && a!=A::plantNow && a!=A::startStand)g.cues.push_back(Cue::click);
        if(g.inMovie()){last=Clock::now();accumulator=1./120;}
        cursorTile=18;drag=false;sync();
    }
    #include "chooser_view.h"
    #include "deck_practice.h"
    RectF seedBox(int i) const {
        if(game.beltDay())return {10-fieldShift(),float(game.beltY[i]),113.f,70.f};
        return {5-fieldShift(),87.f+75*i,119.f,75.f};
    }
    int packetAt(float x,float y) const {
        if(game.beltDay() && y>=Game::beltEnd)return -1;
        for(int i=0;game.lesson!=Lesson::dig && i<game.packetCount;++i)
            if(within(seedBox(i),x,y))return i;
        return -1;
    }
    RectF shovelBox() const {return {909+fieldShift(),673,79,79};}
    Kind toolAt(float x,float y) const {
        if(game.buyDrill())return Kind::none;
        if(!game.planning && game.hasFood() && within(foodBox(),x,y))return Kind::food;
        if(game.practicing() || game.noPackets())return Kind::none;
        int slot=packetAt(x,y);
        if(slot>=0)return Kind(game.packetOrder[slot]);
        if(game.stage>=2 && within(shovelBox(),x,y))return Kind::shovel;
        return Kind::none;
    }
    PointF sunBank() const {return {46-fieldShift(),34};}
    bool collectAt(double x,double y){
        auto center=sunBank(),bank=onField(center.X,center.Y);
        return game.collect(x,y,bank.X,bank.Y);
    }
    void pointerDown(float x,float y) {
        if(game.scene==Scene::resetLoss)return;
        keyboard=false;down=true;drag=false;pressed.reset();mouseX=x;mouseY=y;
        if(game.inWorlds()){worldDown(x,y);return;}
        if(game.scene==Scene::splash){finishSplash();sync();return;}
        if(game.inMovie()){game.finishMovie();focus=0;sync();return;}
        if(game.presentingChoices()){game.skipChoicePan();sync();return;}
        for(auto& b:buttons())if(b.enabled && buttonAt(b,x,y)){
            pressed=b.action;
            // An upper-lane mummy can cross the speed and pause buttons
            // mid-jump. Keep a tap on the button, but let a swipe pass
            // through it and launch the mummy.
            if(game.scene==Scene::lawn && !game.paused && game.activePower==1 &&
               (b.action==Action::pause || b.action==Action::speed))powerPress(x,y);
            if(b.action>=Action::doomGo)doomPress(b.action);
            if(b.action==Action::worldsMenu)game.cues.push_back(Cue::universeDown);
            if(b.action==Action::settings)game.cues.push_back(Cue::optionsDown);
            if(b.action==Action::music || b.action==Action::effects || b.action==Action::upgrades || b.action==Action::assist || b.action==Action::controls ||
               b.action==Action::days || b.action==Action::album)game.cues.push_back(Cue::tabDown);
            if(b.action==Action::plantNow || b.action==Action::startStand)game.cues.push_back(Cue::rockDown);
            if(b.action==Action::discord || b.action==Action::github || b.action==Action::changes ||
               b.action==Action::confirm)game.cues.push_back(Cue::nextDown);
            if(b.action==Action::play || b.action==Action::replayIntro)game.cues.push_back(Cue::playDown);
            if(b.action==Action::through || b.action==Action::next)game.cues.push_back(Cue::nextDown);
            sync();return;
        }
        if(beforePractice || game.scene!=Scene::lawn || game.paused || game.openingPhase()<3 || game.inspecting())return;
        if(game.memoryDay()){auto p=onField(x,y);if(!game.pickLoot(p.X,p.Y))game.flipCard(p.X,p.Y);sync();return;}
        if(game.powersEnabled() && powerPress(x,y))return;
        if(game.foodShop() && (within(plusBox(),x,y) || (game.confirmFood && within(priceBox(),x,y)))){
            game.buyFood();sync();return;
        }
        game.confirmFood=false;
        if(game.buyDrill())return;
        Kind k=toolAt(x,y);
        if(k!=Kind::none){drag=game.select(k,packetAt(x,y));return;}
        auto point=onField(x,y);
        if(game.selected!=Kind::food && collectAt(point.X,point.Y))return;
        int t=game.tileAt(point.X,point.Y);
        if(t>=0 && game.selected==Kind::none && game.fireCoconut(t)){sync();return;}
        if(t>=0 && !game.practicing() && !game.shootingGallery() && game.selected==Kind::none) game.message(L"Choose a seed packet first.");
        else game.place(t);
    }
    void pointerUp(float x,float y) {
        if(!down)return;
        down=false;mouseX=x;mouseY=y;
        if(game.inWorlds()){worldUp(x,y);return;}
        if(game.holding){powerDrag(x,y);game.holding=false;}
        if(pressed) {
            auto id=*pressed;pressed.reset();
            for(const auto& b:buttons())if(b.action==id && buttonAt(b,x,y)){act(id);break;}
        } else if(drag && game.scene==Scene::lawn && !game.paused &&
                  !(game.selected==Kind::food && within(foodBox(),x,y))){
            auto point=onField(x,y);game.place(game.tileAt(point.X,point.Y));
        }
        drag=false;
    }
    void key(WPARAM key) {
        if(game.scene==Scene::resetLoss)return;
        keyboard=true;
        if(beforePractice){
            if(key==VK_ESCAPE)act(Action::leavePractice);
            else if(key=='R')act(Action::tryCounter);
            else if(key=='B' && game.pirateIndex()==6 && trialPhase==TrialPhase::waiting)act(Action::butterCounter);
            else if(key==VK_RETURN || key==VK_SPACE){
                if(trialPhase==TrialPhase::complete)act(Action::leavePractice);
                else if(trialPhase==TrialPhase::waiting)act(Action::playCounter);
            }
            return;
        }
        if(key=='T' && canPractice()){game.skipChoicePan();act(Action::tryCounter);return;}
        if(game.inWorlds()){worldKey(key);return;}
        if(game.scene==Scene::splash){if(key==VK_RETURN || key==VK_SPACE)finishSplash();return;}
        if(game.inMovie()){
            if(key==VK_RETURN || key==VK_SPACE || key==VK_ESCAPE){game.finishMovie();focus=0;sync();}
            return;
        }
        if(game.presentingChoices() && (key==VK_RETURN || key==VK_SPACE)){game.skipChoicePan();sync();return;}
        if(game.scene==Scene::pyramidHall){
            if(key==VK_ESCAPE){act(game.hall.dialogue?Action::doomTalk:Action::doomReturn);return;}
            if(key>='1' && key<='4'){act(Action(int(Action::doomCard0)+int(key-'1')));return;}
        }
        if(game.leavePyramid && (key==VK_ESCAPE || key==VK_SPACE)){act(Action::doomCancel);return;}
        if(key==VK_ESCAPE) {
            if(game.scene==Scene::resetPick || game.scene==Scene::resetConfirm)act(Action::resetNo);
            else if(game.scene==Scene::album || game.scene==Scene::settings || game.scene==Scene::days || game.scene==Scene::players || game.scene==Scene::chooser ||
               game.scene==Scene::rename || game.scene==Scene::controls || game.scene==Scene::tutorialPrompt || game.scene==Scene::service)act(Action::back);
            else if(game.scene==Scene::reward)act(Action::home);
            else if(game.scene==Scene::lawn || game.waitingForPrize()) {
                if(!game.paused && (game.selected!=Kind::none || game.confirmFood))game.cancelTool();
                else act(game.paused?Action::resume:Action::pause);
            }
            return;
        }
        if((game.scene==Scene::lawn || game.waitingForPrize()) && key==VK_SPACE){act(game.paused?Action::resume:Action::pause);return;}
        if(game.scene==Scene::service && service==Action::changes){
            if(key==VK_LEFT || key==VK_PRIOR){act(Action::previousPage);return;}
            if(key==VK_RIGHT || key==VK_NEXT){act(Action::nextPage);return;}
        }
        if(game.scene==Scene::album){
            if(key==VK_SPACE){act(Action::playSong);return;}
            if(key==VK_PRIOR || key==VK_NEXT){act(key==VK_PRIOR?Action::previousPage:Action::nextPage);return;}
            if(key==VK_RIGHT || key==VK_LEFT){act(key==VK_RIGHT?Action::nextSong:Action::previousSong);return;}
        }
        if(key>=VK_NUMPAD0 && key<=VK_NUMPAD9)key='0'+key-VK_NUMPAD0;
        if(game.scene==Scene::chooser && ((key>='0' && key<='9') || (key>=VK_F1 && key<=VK_F8))){
            int index=key>=VK_F1?10+int(key-VK_F1):key=='0'?9:int(key-'1');
            if(index<game.seedChoices())act(Action(int(Action::seed0)+index));
            return;
        }
        if(game.scene==Scene::lawn && !game.paused) {
            if(game.openingPhase()<3)return;
            if(game.planning && key=='V'){act(Action::viewLineup);return;}
            if(game.inspecting())return;
            if(game.planning && key==VK_RETURN && game.selected==Kind::none){act(Action::startStand);return;}
            if(game.beltDay() && key>=VK_F1 && key<=VK_F3)game.startPower(int(key-VK_F1));
            else if(!game.beltDay() && game.powersEnabled() && key>='7' && key<='9')game.startPower(int(key-'7'));
            else if(game.activePower>=0 && !game.powerDay() && key!='F')return;
            else if(game.powerDay() && key>='1' && key<='3')game.startPower(int(key-'1'));
            else if(key>='1' && key<'1'+game.packetCount)game.select(Kind(game.packetOrder[key-'1']),int(key-'1'));
            else if(key=='F' && game.speedAvailable())act(Action::speed);
            else if(key=='Q')game.select(Kind::shovel);
            else if((key=='E'||key=='P') && game.hasFood())game.select(Kind::food);
            else if(key=='C'){
                auto leaf=std::find_if(game.leaves.begin(),game.leaves.end(),[](auto& l){return l.travel<0;});
                if(leaf!=game.leaves.end() && game.food<game.foodCapacity())game.pickLeaf(leaf->x,leaf->y);
                else if(game.coinWaiting)game.collect(game.coinX,game.coinY);
                else if(auto it=std::find_if(game.treasure.begin(),game.treasure.end(),[](const auto& p){return p.travel<0;});it!=game.treasure.end())game.takeLoot(*it);
                else for(auto d:game.suns)if(onScreen(d.x,d.y).Y>=0){collectAt(d.x,d.y);break;}
            } else if(key==VK_RETURN||key=='X')game.place(cursorTile);
            else if((key==VK_RIGHT||key=='D') && cursorTile%9<8)++cursorTile;
            else if((key==VK_LEFT||key=='A') && cursorTile%9>0)--cursorTile;
            else if((key==VK_UP||key=='W') && game.active(cursorTile/9-1))cursorTile-=9;
            else if((key==VK_DOWN||key=='S') && game.active(cursorTile/9+1))cursorTile+=9;
            return;
        }
        auto list=buttons();if(list.empty())return;
        if(focus>=int(list.size()))focus=0;
        if(key==VK_RETURN || (key==VK_SPACE && game.scene!=Scene::rename)) {if(list[focus].enabled)act(list[focus].action);return;}
        int delta=key==VK_LEFT || key==VK_UP || (key==VK_TAB && GetKeyState(VK_SHIFT)<0)?-1:
                  key==VK_TAB || key==VK_RIGHT || key==VK_DOWN?1:0;
        if(delta)for(size_t n=0;n<list.size();++n){
            focus=(focus+int(list.size())+delta)%int(list.size());if(list[focus].enabled)break;
        }
    }
    void character(wchar_t c) {
        auto lead=std::exchange(nameLead,wchar_t{});
        if(game.scene!=Scene::rename)return;
        // WM_CHAR delivers supplementary characters as two UTF-16 units.
        if(c>=0xd800 && c<=0xdbff){nameLead=c;return;}
        bool pair=c>=0xdc00 && c<=0xdfff;
        if(pair&&(!lead||(!replaceName&&editName.size()>14)))return;
        if(c==8){
            if(replaceName)editName.clear();
            else if(!editName.empty()){
                wchar_t lastChar=editName.back();editName.pop_back();
                if(lastChar>=0xdc00 && lastChar<=0xdfff && !editName.empty())editName.pop_back();
            }
            replaceName=false;
        } else if(c>=32 && c!=127){
            if(replaceName)editName.clear();replaceName=false;
            if(pair)editName.push_back(lead);
            if(editName.size()<16)editName.push_back(c);
        }
    }
    void drawImage(Graphics& g,int id,float x,float y,float w,float h) {
        auto image=get(id);
        g.DrawImage(image,RectF(x,y,w,h),0.f,0.f,float(image->GetWidth()),float(image->GetHeight()),UnitPixel);
    }
    void fit(Graphics& g,int id,RectF r) {
        auto im=get(id);auto f=std::min(r.Width/im->GetWidth(),r.Height/im->GetHeight());
        float w=f*im->GetWidth(),h=f*im->GetHeight();
        drawImage(g,id,r.X+(r.Width-w)/2,r.Y+(r.Height-h)/2,w,h);
    }
    // Bypass the high overhead of GDI+ stretching the same transparent PNG every frame.
    void overlay(int id,RectF box,bool preserve=true){
        overlayOn(framebuffer,id,box,preserve);
    }
    // Cached UI layers share the framebuffer's viewport and clipping bounds.
    void overlayOn(Surface& layer,int id,RectF box,bool preserve=true,int brightness=256,int opacity=256){
        auto& im=*pictures.try_emplace(id,id).first->second.image;
        if(preserve){
            float f=std::min(box.Width/im.GetWidth(),box.Height/im.GetHeight());
            float w=f*im.GetWidth(),h=f*im.GetHeight();
            box={box.X+(box.Width-w)*.5f,box.Y+(box.Height-h)*.5f,w,h};
        }
        int x=int(std::round(viewport.x+box.X*viewport.scale)),y=int(std::round(viewport.y+box.Y*viewport.scale));
        int w=int(std::round(box.Width*viewport.scale)),h=int(std::round(box.Height*viewport.scale));
        int left=std::max(x,int(actorClip.left)),right=std::min(x+w,int(actorClip.right));
        if(left>=right || h<=0)return;
        auto& image=art[id];
        image.scale(im,w,h);
        const short rgb=short(brightness*opacity/256);
        const auto color=_mm_set_epi16(0,0,0,0,short(opacity),rgb,rgb,rgb);
        for(int j=std::max(y,int(actorClip.top));j<std::min(y+h,int(actorClip.bottom));++j){
            auto dst=static_cast<uint32_t*>(layer.bits)+size_t(j)*layer.width+left;
            auto src=image.data.data()+size_t(j-y)*w+(left-x);
            if(rgb==256)SpritePixels::over(dst,src,right-left);
            else for(int k=0;k<right-left;++k){
                if(!src[k])continue;
                auto shaded=_mm_srli_epi16(_mm_mullo_epi16(SpritePixels::unpack(src[k]),color),8);
                auto out=SpritePixels::blendPairs(shaded,SpritePixels::unpack(dst[k]));
                dst[k]=_mm_cvtsi128_si32(_mm_packus_epi16(out,_mm_setzero_si128()));
            }
        }
    }
    void actor(int id,double time,double x,double foot,bool reverse=false,double zoom=1,bool loop=true,bool flash=false,
               DialogueFrames* dialogue=nullptr,bool frozen=false,int opacity=256,int charge=0) {
        auto& clip=clips.try_emplace(id,id).first->second;
        if(renderingField){auto screen=onScreen(x,foot);x=screen.X;foot=screen.Y;zoom*=fieldZoom();}
        int w=std::max(1,int(std::lround(clip.width*zoom*viewport.scale)));
        int h=std::max(1,int(std::lround(clip.height*zoom*viewport.scale)));
        double anchor=reverse?clip.width-clip.pivotX:clip.pivotX;
        int left=int(std::lround(viewport.x+x*viewport.scale-w*anchor/clip.width));
        int top=int(std::lround(viewport.y+foot*viewport.scale-h*clip.pivotY/clip.height));
        if(left>=actorClip.right || top>=actorClip.bottom || left+w<=actorClip.left || top+h<=actorClip.top)return;
        const auto& pixels=dialogue?dialogue->get(id,clip,time,w,h):
                                    spriteCache.get(id,clip,clip.index(time,loop),w,h,reverse);
        pixels.draw(framebuffer,left,top,actorClip,flash,frozen,opacity,charge);
        if(renderingField && !frozen && !dialogue)spriteCache.anticipate(id,clip,time,loop,w,h,reverse);
    }
    void drawLoot(){
        using namespace gameData;
        auto bank=onField(710+fieldShift(),41);
        for(const auto& p:game.treasure){
            bool key=p.kind==Game::keyDrop;
            double u=easeInOut(std::max(0.,p.travel)/p.flight);
            double x=std::lerp(p.x(),double(bank.X)-(key?76.:0.),u);
            double y=std::lerp(p.y(),double(bank.Y),u)-135*u*(1.-u);
            double zoom=(1.-.43*u)*(key?.91:1.);
            int opacity=int(256*std::min(1.,(1.-u)*6.));
            if(!key && p.travel<0)opacity=int(256*std::clamp((p.land+coinLifetime-p.age)/coinFade,0.,1.));
            int art=key?(game.pirateDay()?deckKeySpin:keySpin):p.kind==Game::jewelDrop?diamondSpin:p.kind==Game::goldDrop?goldCoin:silverCoin;
            actor(art,p.age+std::max(0.,p.travel),x,y+(key?39.:26.)*zoom,false,zoom,true,false,nullptr,false,opacity);
        }
    }
    void sunSprite(double phase,double x,double y,double zoom,double alpha=1.) {
        // Register the center of the light, not the bottom of its padded frame.
        actor(skySun,phase,x,y+63*zoom,false,zoom,true,false,nullptr,false,
              int(256*std::clamp(alpha,0.,1.)));
    }
    void prepareActor(int id,double zoom) {
        auto& clip=clips.try_emplace(id,id).first->second;
        int w=std::max(1,int(std::lround(clip.width*zoom*viewport.scale)));
        int h=std::max(1,int(std::lround(clip.height*zoom*viewport.scale)));
        dialogueFrames[id].prepare(id,clip,clip.index(0,true),w,h);
    }
    // Raster shots have no PAM transform. Keep the aspect of their original
    // texture at every size, including Plant Food bursts and the opening.
    template<int id> double shotHeight(double width){
        static const double aspect=double(get(id)->GetHeight())/get(id)->GetWidth();
        return width*aspect;
    }
    template<int id> void fieldShot(double x,double y,double width){
        fieldImage(id,x,y,int(std::lround(width)),int(std::lround(shotHeight<id>(width))));
    }
    // Mowers, graves and seedlings share a shadow ID at different sizes.
    // Key by logical size so each variant needs only one DIB per viewport.
    void fieldImage(int id,double x,double y,int width,int height) {
        auto& layer=decals[{id,width,height}];
        float scale=fieldZoom()*viewport.scale;
        int w=std::max(1,int(std::lround(width*scale))),h=std::max(1,int(std::lround(height*scale)));
        if(layer.width!=w || layer.height!=h){
            layer.resize(w,h);Graphics g(layer.bitmap.get());quality(g);g.Clear(Color(0,0,0,0));
            drawImage(g,id,0,0,float(w),float(h));
        }
        auto point=onScreen(x,y);
        int x0=int(std::lround(viewport.x+point.X*viewport.scale))-w/2;
        int y0=int(std::lround(viewport.y+point.Y*viewport.scale))-h/2;
        int l=std::max(x0,int(actorClip.left)),r=std::min(x0+w,int(actorClip.right));
        if(l>=r)return;
        for(int j=std::max(y0,int(actorClip.top));j<std::min(y0+h,int(actorClip.bottom));++j)
            SpritePixels::over(static_cast<uint32_t*>(framebuffer.bits)+size_t(j)*framebuffer.width+l,
                               static_cast<uint32_t*>(layer.bits)+size_t(j-y0)*w+(l-x0),r-l);
    }
    static void rounded(GraphicsPath& path,RectF r,float rad=12) {
        float d=std::min({2*rad,r.Width,r.Height});
        path.AddArc(r.X,r.Y,d,d,180,90);path.AddArc(r.GetRight()-d,r.Y,d,d,270,90);
        path.AddArc(r.GetRight()-d,r.GetBottom()-d,d,d,0,90);path.AddArc(r.X,r.GetBottom()-d,d,d,90,90);path.CloseFigure();
    }
    static void panel(Graphics& g,RectF r,Color top,Color bottom,Color edge,float rad=12,float stroke=2) {
        GraphicsPath p;rounded(p,r,rad);LinearGradientBrush fill(r,top,bottom,LinearGradientModeVertical);
        Pen pen(edge,stroke);g.FillPath(&fill,&p);g.DrawPath(&pen,&p);
    }
    void label(Graphics& g,const std::wstring& s,RectF r,float size,Color color=Color::White,
                      bool bold=true,StringAlignment align=StringAlignmentCenter,bool wrap=false) {
        auto& font=fonts[{bold,size}];
        if(!font){
            if(bold)font=std::make_unique<Font>(&lettering.family,size,lettering.style,UnitPixel);
            else font=std::make_unique<Font>(L"Segoe UI",size,FontStyleRegular,UnitPixel);
        }
        StringFormat fmt;fmt.SetAlignment(align);fmt.SetLineAlignment(StringAlignmentCenter);
        if(!wrap){fmt.SetFormatFlags(StringFormatFlagsNoWrap);fmt.SetTrimming(StringTrimmingEllipsisCharacter);}
        SolidBrush ink(color);g.DrawString(s.c_str(),-1,font.get(),r,&fmt,&ink);
    }
    void title(Graphics& g,const std::wstring& s,RectF r,float size) {
        label(g,s,{r.X+1,r.Y+3,r.Width,r.Height},size,Color(220,30,22,18));label(g,s,r,size,Color(255,255,241,182));
    }
    void outlined(Graphics& g,const std::wstring& text,RectF rect,float size,Color color,bool warning=false) {
        StringFormat fmt;fmt.SetAlignment(StringAlignmentCenter);fmt.SetLineAlignment(StringAlignmentCenter);
        auto& font=warning?countdown:lettering;
        GraphicsPath letters;letters.AddString(text.c_str(),-1,&font.family,font.style,size,rect,&fmt);
        Pen pen(Color(255,36,26,20),warning?7.f:5.f);pen.SetLineJoin(LineJoinRound);
        SolidBrush fill(color);g.DrawPath(&pen,&letters);g.FillPath(&fill,&letters);
    }
    void openingText(Graphics& g,int phase) {
        static constexpr const wchar_t* words[]={L"Ready...",L"Set...",L"PLANT!"};
        StringFormat format;
        format.SetAlignment(StringAlignmentCenter);format.SetLineAlignment(StringAlignmentCenter);
        GraphicsPath letters;letters.AddString(game.shootingGallery() && phase==2?cannonText[3]:game.memoryDay()?matchWarning[phase]:words[phase],-1,&countdown.family,countdown.style,phase==2?80.f:66.f,
                                              RectF(196,294,632,166),&format);
        Pen outline(Color(255,40,13,7),8);outline.SetLineJoin(LineJoinRound);
        SolidBrush fill(Color(255,234,48,35));g.DrawPath(&outline,&letters);g.FillPath(&fill,&letters);
    }
    static void shade(Graphics& g,int opacity=135){SolidBrush b(Color(BYTE(opacity),16,25,24));RectF area;g.GetVisibleClipBounds(&area);g.FillRectangle(&b,area);}
    void card(Graphics& g,RectF r) {
        panel(g,{r.X+2,r.Y+7,r.Width,r.Height},Color(150,19,19,15),Color(150,19,19,15),Color(80,16,16,14),24);
        panel(g,r,Color(255,98,77,53),Color(255,50,42,35),Color(255,44,33,27),24,4);
        panel(g,{r.X+6,r.Y+5,r.Width-12,r.Height-12},Color(255,89,75,58),Color(255,63,54,45),Color(255,165,144,106),19);
    }
    void buttonSkin(Graphics& g,int id,RectF r,bool red=false) {
        auto im=get(id);float w=float(im->GetWidth()),h=float(im->GetHeight());
        constexpr float cap=16;
        float edge=cap*r.Height/h;
        ImageAttributes attr;attr.SetWrapMode(WrapModeTileFlipXY);
        if(red){
            // Reuse the pressed and raised green art, including its bevel and shadow.
            ColorMatrix tint={{{0,.70f,0,0,0},{1,0,0,0,0},{0,0,.92f,0,0},{0,0,0,1,0},{0,0,0,0,1}}};
            attr.SetColorMatrix(&tint);
        }
        float src[]={0,cap,w-cap,w},dest[]={r.X,r.X+edge,r.GetRight()-edge,r.GetRight()};
        for(int i=0;i<3;++i)g.DrawImage(im,RectF(dest[i],r.Y,dest[i+1]-dest[i],r.Height),
            src[i],0.f,src[i+1]-src[i],h,UnitPixel,&attr);
    }
    void button(Graphics& g,const Button& b,int i) {
        if(b.action==Action::takePrize || b.action==Action::advance || b.action==Action::doomTalk ||
           (b.action>=Action::doomCard0 && b.action<=Action::doomCard3))return;
        RectF r=b.box;bool hot=b.enabled && (keyboard?focus==i:within(r,mouseX,mouseY));
        bool pushed=pressed==b.action && hot;
        if(b.action==Action::playCounter || b.action==Action::butterCounter){
            GraphicsPath path;rounded(path,r,12);
            SolidBrush glow(Color(hot?90:45,255,242,100));g.FillPath(&glow,&path);
            Pen base(Color(235,62,35,14),7.f),line(Color(255,255,232,81),3.5f);
            g.DrawPath(&base,&path);g.DrawPath(&line,&path);return;
        }
        if(b.action>=Action::song0 && b.action<=Action::song4){
            int n=album.page*Album::rows+int(b.action)-int(Action::song0);
            auto& song=album.songs[n];
            if(n==album.current || hot)buttonSkin(g,n==album.current?buttonGreen:buttonPurple,r);
            auto cream=Color(255,255,231,168);
            label(g,std::to_wstring(n+1),{r.X+5,r.Y,49,r.Height},20,cream);
            label(g,song.title,{r.X+65,r.Y,436,r.Height},22,Color::White,true,StringAlignmentNear);
            label(g,Album::stamp(song.length),{r.GetRight()-78,r.Y,70,r.Height},19,cream);
            return;
        }
        if(b.action==Action::discord || b.action==Action::github || b.action==Action::changes){
            titleShortcut(g,b,hot,pushed);return;
        }
        if(b.action==Action::back && game.scene!=Scene::rename){
            if(hot){SolidBrush glow(Color(160,255,234,123));g.FillEllipse(&glow,r);}
            fit(g,pushed?backArrowDown:backArrow,{r.X+2,r.Y+2,r.Width-4,r.Height-4});return;
        }
        if(b.action==Action::music || b.action==Action::effects || b.action==Action::upgrades || b.action==Action::assist){
            bool music=b.action==Action::music;
            bool upgrades=b.action==Action::upgrades;
            bool assist=b.action==Action::assist;
            bool on=assist?game.profile.assist:upgrades?game.profile.gardenUpgrades:music?game.profile.music:game.profile.effects;
            drawImage(g,settingsTab,r.X,r.Y,r.Width,r.Height);
            fit(g,on?checkOn:checkOff,{r.X+12,r.Y+(r.Height-43)/2,43,43});
            label(g,assist?L"Assist":upgrades?L"Garden upgrades":music?L"Music":L"Sound effects",{r.X+71,r.Y,r.Width-80,assist || upgrades?43.f:r.Height},23,
                  Color(255,66,48,32),true,StringAlignmentNear);
            label(g,on?L"On":L"Off",{r.GetRight()-74,r.Y,60,assist || upgrades?43.f:r.Height},20,
                  on?Color(255,27,92,15):Color(255,82,49,32),true,StringAlignmentFar);
            if(upgrades || assist)label(g,assist?L"Buy Plant Food and powers with coins":L"Sun, Plant Food slot and shovel bonus",{r.X+71,r.Y+32,r.Width-80,27},16,Color(255,78,58,36),true,StringAlignmentNear);
            if(hot){GraphicsPath p;rounded(p,r,9);Pen pen(Color(255,255,233,133),3);g.DrawPath(&pen,&p);}
            return;
        }
        if(b.action==Action::startStand){
            drawImage(g,pushed?standPlayDown:standPlay,r.X,r.Y,r.Width,r.Height);
            label(g,b.text,{r.X,r.Y+(pushed?3.f:0.f),r.Width,r.Height-5},22);
            return;
        }
        if(b.action==Action::viewLineup){
            fit(g,pushed?standViewDown:standView,r);
            fit(g,game.viewInvaders?backArrow:waveHead,{r.X+10,r.Y+(pushed?13.f:8.f),50,50});
            return;
        }
        if(b.action==Action::pause || b.action==Action::settings){
            if(b.action==Action::settings)buttonSkin(g,buttonBrown,{r.X,r.Y+5,r.Width,r.Height-10});
            if(hot)panel(g,r,Color(95,255,246,179),Color(65,255,246,179),Color(205,255,239,135));
            fit(g,b.action==Action::pause?pauseIcon:settingsIcon,r);return;
        }
        if(b.action==Action::speed){
            auto saved=g.Save();g.TranslateTransform(r.X,r.Y+(pushed?2.f:0.f));
            fit(g,pauseIcon,{0,0,72,72});
            // Stretch an unobstructed strip of the original control underneath the chevrons.
            g.DrawImage(get(pauseIcon),RectF(13,11,46,47),10.f,11.f,3.f,46.f,UnitPixel);
            Pen edge(Color(255,99,69,26),2.6f);edge.SetLineJoin(LineJoinRound);
            LinearGradientBrush fill(PointF(0,16),PointF(0,55),game.fast?Color(255,255,255,255):Color(255,255,234,82),
                                     game.fast?Color(255,169,253,105):Color(255,244,177,20));
            for(float x:{14.f,35.f}){
                PointF triangle[]={{x,16},{x+22,35},{x,54}};
                g.DrawPolygon(&edge,triangle,3);g.FillPolygon(&fill,triangle,3);
            }
            g.Restore(saved);return;
        }
        if(b.action==Action::players){
            drawImage(g,nameField,r.X,r.Y,r.Width,r.Height);
            fit(g,profileIcon,{r.GetRight()-35,r.Y+11,28,32});
            label(g,b.text,{r.X+34,r.Y,r.Width-68,r.Height},b.text.size()>12?24.f:34.f,Color(255,18,15,13));
            if(hot){GraphicsPath p;rounded(p,r,7);Pen pen(Color(255,253,210,69),3);g.DrawPath(&pen,&p);}
            return;
        }
        bool day=b.action>=Action::day1 && b.action<=Action::day4;
        bool primary=b.action==Action::resetYes || (b.action==Action::resetNo && game.scene==Scene::resetConfirm) ||
                     b.action==Action::doomGo || b.action==Action::playSong || b.action==Action::play || b.action==Action::next || (welcome && b.action==Action::confirm) || b.action==Action::resume ||
                     b.action==Action::retry || b.action==Action::advance || b.action==Action::plantNow || b.action==Action::egyptDay;
        int skin=primary?(pushed?buttonGreenDown:buttonGreen):(pushed?buttonPurpleDown:buttonPurple);
        if(b.action==Action::skip)skin=buttonBrown;
        if(b.action==Action::play || b.action==Action::next || (welcome && b.action==Action::confirm))skin=pushed?buttonPurpleDown:buttonPurple;
        if(!b.enabled)skin=buttonBrown;
        if(b.action>=Action::slot1 && b.action<=Action::slot3 && int(b.action)-int(Action::slot1)==players.active)skin=buttonGreen;
        buttonSkin(g,skin,r,b.action==Action::resetNo && game.scene==Scene::resetConfirm);
        if(!b.enabled){GraphicsPath path;rounded(path,r,12);SolidBrush gray(Color(140,50,49,47));g.FillPath(&gray,&path);}
        if(hot){GraphicsPath path;rounded(path,{r.X+2,r.Y+2,r.Width-4,r.Height-4},11);Pen line(Color(255,255,236,135),3);g.DrawPath(&line,&path);}
        if(pushed)r.Y+=2;
        if(day) {
            int dayIndex=int(b.action)-int(Action::day1);
            fit(g,portraits[dayIndex],{r.X+11,r.Y+11,62,57});
            label(g,b.text,{r.X+78,r.Y+10,165,32},25,Color::White,true,StringAlignmentNear);
            std::wstring status=dayIndex<game.profile.cleared?L"Completed":b.enabled?L"Available":L"Finish Day "+std::to_wstring(dayIndex);
            label(g,status,{r.X+79,r.Y+41,165,31},15,Color(255,242,227,195),false,StringAlignmentNear);
        } else {
            float size=b.action==Action::play?36.f:primary?30.f:22.f;
            if(b.action==Action::days && r.Width<200)size=19.f;
            label(g,b.text,{r.X+1,r.Y+2,r.Width,r.Height},size,Color(255,50,39,38));
            label(g,b.text,r,size);
        }
    }
    #include "food_view.h"
    #include "power_view.h"
    #include "memory_view.h"
    #include "star_view.h"
    std::wstring hint() const {
        if(game.pendingPower>=0)return std::wstring(L"Click again to buy ")+powerTitle[game.pendingPower]+L" for "+std::to_wstring(powerRule[game.pendingPower].price)+L" coins.";
        if(game.shootingGallery()){
            if(game.feedbackTime>0)return game.feedback;
            return !game.shotsFired && game.cannonLesson()?cannonText[0]:L"";
        }
        if(game.memoryDay())return game.memoryHint();
        if(game.powerDay())return powerHint();
        if(game.buyDrill())return game.purchaseAge>=0?buyAdvice[1]:game.giftReady() && !game.confirmFood?buyAdvice[0]:L"";
        if(game.practicing())return lessonHint();
        if(game.selected==Kind::food)return foodAdvice[0];
        auto rechargeHint=[&](int i){
            return std::wstring(names[i])+L" ready in "+std::to_wstring(int(std::ceil(game.cooldown[i])))+L"s.";
        };
        if(game.selected<Kind::shovel && game.cooldown[int(game.selected)]>0)return rechargeHint(int(game.selected));
        if(game.selected==Kind::buster)return busterInfo[3];
        if(!game.planning && game.mowerGoal() && game.defenseAge<4. && game.selected==Kind::none)return protectText[2];
        if(game.coinWaiting)return coinAdvice;
        if(game.feedbackTime>0)return game.feedback;
        if(game.stage==0 && game.defenseAge>=3 && game.defenseAge<16)return onslaughtAdvice;
        Kind over=toolAt(mouseX,mouseY);
        if(!keyboard && game.lesson==Lesson::defend && over!=Kind::none && over!=Kind::food && over!=Kind::shovel && game.selected==Kind::none){
            int i=int(over);auto cost=std::to_wstring(Game::seed(i).cost);
            if(game.beltDay())return names[i];
            if(game.cooldown[i]>0)return rechargeHint(i);
            return std::wstring(names[i])+L"  \u00b7  "+cost+L" sun";
        }
        if(game.lesson==Lesson::collectSun)return fallingSunAdvice;
        if(game.lesson==Lesson::secondPea && !game.ready(Kind::pea))
            return game.sun<seeds[0].cost?collectedSunAdvice:seedRefreshAdvice;
        if(game.selected!=Kind::none) {
            if(game.selected==Kind::shovel)return game.lesson==Lesson::dig?digPlantAdvice:L"Click the plant you want to dig up.";
            if(game.lesson==Lesson::plantPea)return firstPacketAdvice;
            if(game.lesson==Lesson::secondPea)return secondPacketAdvice;
            if(game.lesson==Lesson::flowers)return game.count(Kind::flower)<2?flowerIntroAdvice:flowerAdvice;
            return L"Click an empty grass tile to plant your "+std::wstring(names[int(game.selected)])+L".";
        }
        switch(game.lesson){
        case Lesson::plantPea:return firstPacketAdvice;
        case Lesson::secondPea:return secondPacketAdvice;
        case Lesson::flowers:
            return game.count(Kind::flower)<2?flowerIntroAdvice:flowerAdvice;
        case Lesson::dig:return shovelAdvice;
        default:return {};
        }
    }
    // The imported clips are cropped to their idle bounds. Center the roots
    // on the tile, even when a leaf or loaded sling extends far to one side.
    // Scale uniformly around the same anchor for every pose and drag preview.
    struct LawnPlant {double zoom,offset,foot;int shadow;};
    static constexpr LawnPlant lawnPlants[]={
        {.93,   6,32,82}, // Peashooter
        {1.,    1,32,82}, // Sunflower
        {1.03,  0,31,94}, // Wall-nut
        {1.10,  0,32,82}, // Potato Mine
        {1.14,-13,32,82}, // Cabbage-pult
        {1.46,  0,42,74}, // Iceberg Lettuce floats above its shadow
        {.96,   0,33,94}, // Bonk Choy
        {.98,   5,32,82}, // Repeater
        {.97,   0,32,82}, // Bloomerang
        {1.,    0,busterOffset+24,0}, // Grave Buster sits on the grave
        {.94,   0,32,82}, // Twin Sunflower
        {.89,   0,32,82}, // Threepeater
        {.98, -12,33,94}, // Kernel-pult
        {1.02,-16,32,94}, // Melon-pult
        {1,0,32,75},      // Snapdragon
        {1,0,18,84},      // Spikeweed
        {1,0,33,83},      // Coconut Cannon
        {1,0,27,69}       // Spring Bean
    };
    static_assert(std::size(lawnPlants)==int(Kind::shovel));
    // Both idle labels have the same timing, basket path and registration.
    // Switch only at their common endpoint. The second contains the blink.
    static int cabbageRest(double seconds){
        static_assert(cabbageIdleFrames==cabbageIdle2Frames);
        return (animationFrame(seconds,30)/cabbageIdleFrames)%2?cabbageIdle2:cabbageIdle;
    }
    void lawnPlant(Kind kind,int id,double anim,double x,double y,bool reverse=false,double growth=1.,bool flash=false,bool loop=true){
        const auto& look=lawnPlants[int(kind)];
        actor(id,anim,x+(reverse?-look.offset:look.offset),y+look.foot,reverse,growth*look.zoom,loop,flash);
    }
    void plantActor(int t) {
        auto& p=game.plants[t];if(p.kind==Kind::none)return;
        int id=plantIdle;
        double anim=p.lobber()?p.idleTime():game.time+t*.17;
        switch(p.kind) {
        case Kind::twinSun:
            id=p.motion>0?doubleSunBloom:doubleSunIdle;
            if(p.motion>0)anim=doubleSunBloomDuration-p.motion;
            break;
        case Kind::three:
            id=p.motion>0?threeAttack:threeIdle;
            if(p.motion>0)anim=threeAttackDuration-p.motion;
            break;
        case Kind::coco:
            if(p.motion>0){id=cocoAttack;anim=cocoAttackDuration-p.motion;}
            else if(p.timer>0){
                id=p.timer<cocoRecover2Duration?cocoRecover2:cocoRecover;
                anim=id==cocoRecover2?cocoRecover2Duration-p.timer:p.age;
            }else id=int(anim)%6==2?cocoIdle2:int(anim)%6>=4?cocoIdle3:cocoIdle;
            break;
        case Kind::bean:
            if(p.motion>0){id=beanAttack2;anim=beanAttack2Duration-p.motion;}
            else if(p.timer>0){id=p.timer<beanRecover2Duration?beanRecover2:beanRecover;anim=id==beanRecover2?beanRecover2Duration-p.timer:p.age;}
            else id=int(anim)%6<2?beanIdle:int(anim)%6<4?beanIdle2:beanIdle3;
            break;
        case Kind::snap:
            if(p.motion>0){id=snapAttack;anim=snapAttackDuration-p.motion;}
            else {
                constexpr int rests[]={snapIdle,snapIdle2,snapIdle,snapIdle3};
                id=rests[(animationFrame(anim,30)/snapIdleFrames)%4];
            }
            break;
        case Kind::spike:
            if(p.motion>0){id=spikeAttack;anim=spikeAttackDuration-p.motion;}
            else {
                int f=animationFrame(anim,30)%(spikeIdleFrames+spikeIdle2Frames);
                id=f<spikeIdleFrames?spikeIdle:spikeIdle2;
                anim=(f<spikeIdleFrames?f:f-spikeIdleFrames)/30.;
            }
            break;
        case Kind::kernel:
            id=p.motion<=0?kernelIdle:p.swing?butterAttack:kernelAttack;
            if(p.motion>0)anim=(p.swing?butterAttackDuration:kernelAttackDuration)-p.motion;
            break;
        case Kind::melon:
            id=p.motion>0?melonAttack:melonIdle;
            if(p.motion>0)anim=melonAttackDuration-p.motion;
            break;
        case Kind::buster:{
            bool chew=p.age>=busterStartDuration;
            lawnPlant(p.kind,chew?busterChomp:busterStart,chew?p.age-busterStartDuration:p.age,Game::cx(t),Game::cy(t),false,1.,p.flash>0,chew);
            return;
        }
        case Kind::bloomerang:
            id=p.motion<=0?boomerIdle:p.swing==2?boomerCatch:boomerAttack;
            if(p.motion>0)anim=(p.swing==2?boomerCatchFrames:boomerAttackFrames)/30.-p.motion;
            break;
        case Kind::repeater:
            id=p.motion>0?twinAttack:twinIdle;
            if(p.motion>0)anim=twinAttackFrames/30.-p.motion;
            break;
        case Kind::bonk:
            if(p.motion>0){const auto& punch=punches[p.swing];id=punch.clip;anim=punch.frames/30.-p.motion;}
            else {
                int cycle=int(anim)%7;
                id=cycle==2?choyIdle2:cycle==5?choyIdle3:choyIdle;
            }
            break;
        case Kind::iceberg:id=p.motion>0?icePlantAttack:icePlantIdle;
            if(p.motion>0)anim=icePlantAttackFrames/30.-p.motion;
            break;
        case Kind::cabbage:id=p.motion>0?cabbageAttack:cabbageRest(anim);
            if(p.motion>0)anim=cabbageAttackFrames/30.-p.motion;
            break;
        case Kind::pea:if(p.motion>0){id=plantAttack;anim=plantAttackDuration-p.motion;}break;
        case Kind::flower:if(p.motion>0){id=flowerSun;anim=flowerSunDuration-p.motion;}else id=flowerIdle;break;
        case Kind::nut:
            id=Game::nutPose(p.hp);
            break;
        case Kind::mine:
            if(p.motion>0){id=mineLand;anim=Game::landingTime-p.motion;}
            else if(p.age<minePlantDuration){id=minePlant;anim=p.age;}
            else if(p.age<Game::mineRiseTime)id=mineBuried;
            else if(p.age<Game::armingTime){id=mineRise;anim=p.age-Game::mineRiseTime;}
            else {id=mineReady;anim=p.age-Game::armingTime;}
            break;
        default:break;
        }
        if(p.boost>=0 || p.fading>0 || p.shield>0)boostedPlant(p,t,id,anim);
        double grow=std::clamp(p.age/.24,0.,1.);
        double size=p.backwards?1.:1.-.32*std::pow(1.-grow,2)+.09*std::sin(grow*3.14159);
        bool loop=!p.lobber() || (p.motion<=0 && p.boost<0);
        double y=Game::cy(t);
        if(game.pirateDay())for(auto& z:game.zombies)if(z.perch==t && z.actionTime>0)y-=z.airY-67;
        lawnPlant(p.kind,id,anim,Game::cx(t),y,p.backwards,size,p.flash>0,loop);
    }
    bool rolling() const {return game.time>=0 && game.time<sodRollDuration && game.stage!=2 && !game.egypt() && game.scene==Scene::lawn;}
    int lawnImageId() const {int lanes=game.level().lanes;return game.pirateDay()?deckTexture:game.egypt()?egyptBase:lanes==1?lawn1:lanes==3?lawn3:lawn5;}
    int previousLawn() const {return game.pirateDay()?deckTexture:game.egypt()?egyptBase:game.stage==0?lawnBare:game.stage==1?lawn1:lawn3;}
    struct LandscapeLayout {
        int width,height,top,rows,planks;
        float x,offset,scale;
        int column(int logical) const {return int(std::lround(x+offset+logical*scale));}
        bool operator==(const LandscapeLayout&) const = default;
    };
    LandscapeLayout landscapeLayout(int width,int height) const {
        float scale=viewport.scale*fieldZoom();
        return {width+int(std::floor(670*fieldZoom()*viewport.scale)),height,
                int(std::lround(viewport.y+fieldTop()*viewport.scale)),int(std::lround(768*scale)),
                game.pirateDay()?game.voyage().mask:0,viewport.x,fieldLeft()*viewport.scale,scale};
    }
    static void buildLandscape(int id,LandscapeLayout box,uint32_t* dst,std::map<int,Picture>& sources){
        std::fill_n(dst,size_t(box.width)*box.height,0xff171b19);
        ScaledPicture local;
        auto strip=[&](int resource,int from,int to){
            int x=box.column(from),end=box.column(to);
            int l=std::max(0,x),r=std::min(box.width,end);
            if(l>=r || !box.rows)return;
            auto& im=*sources.try_emplace(resource,resource).first->second.image;
            local.width=0;local.scale(im,end-x,box.rows);
            for(int j=std::max(0,box.top);j<std::min(box.height,box.top+box.rows);++j)
                std::memcpy(dst+size_t(j)*box.width+l,local.data.data()+size_t(j-box.top)*(end-x)+(l-x),(r-l)*4);
        };
        strip(id==deckTexture?deckTextureLeft:id==egyptBase?egyptLeft:lawnLeft,-278,0);
        strip(id,0,1024);
        strip(id==deckTexture?deckTextureRight:id==egyptBase?egyptRight:lawnRight,1024,1697);
        if(id==deckTexture){
            Bitmap surface(box.width,box.height,box.width*4,PixelFormat32bppPARGB,reinterpret_cast<BYTE*>(dst));
            Graphics g(&surface);quality(g);
            auto stamp=[&](int art,int left,int top){
                auto& image=*sources.try_emplace(art,art).first->second.image;
                g.DrawImage(&image,RectF(float(box.column(left)),box.top+box.scale*top,
                                        box.scale*image.GetWidth(),box.scale*image.GetHeight()));
            };
            for(int row=0;row<5;++row)if(box.planks&(1<<row)){
                int y=245+row*98;
                stamp(row%2?deckPlank02Shadow:deckPlankShadow,647,y+20);
                stamp(row%2?deckPlank02:deckPlank,632,y-54);
            }
        }
    }
    struct ReadyLandscape {
        LandscapeLayout layout;
        int terrain;
        std::vector<uint32_t> pixels;
        std::map<int,Picture> sources;
    };
    std::future<ReadyLandscape> preparingDesert;
    void warmLandscape(int width,int height){
        // The real window usually has this from the splash. A cold level
        // start or a resize on the map also needs the wide desert strips.
        auto box=landscapeLayout(width,height);
        int terrain=game.pirateDay()?deckTexture:egyptBase;
        auto& panorama=fields[terrain==deckTexture?-box.planks:terrain];
        if(preparingDesert.valid()){
            if(preparingDesert.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
            auto ready=preparingDesert.get();
            pictures.merge(ready.sources);
            if(ready.layout==box && terrain==ready.terrain){
                panorama.resize(box.width,height);
                std::memcpy(panorama.bits,ready.pixels.data(),ready.pixels.size()*4);
                return;
            }
        }
        if(panorama.width==box.width && panorama.height==height)return;
        preparingDesert=std::async(std::launch::async,[box,terrain]{
            ReadyLandscape ready{box,terrain};
            ready.pixels.resize(size_t(box.width)*box.height);
            buildLandscape(terrain,box,ready.pixels.data(),ready.sources);
            return ready;
        });
    }
    Surface& fieldSurface(int id,int width,int height) {
        auto box=landscapeLayout(width,height);
        auto& panorama=fields[id==deckTexture?-box.planks:id];
        if(panorama.width!=box.width || panorama.height!=height){
            panorama.resize(box.width,height);
            buildLandscape(id,box,static_cast<uint32_t*>(panorama.bits),pictures);
        }
        return panorama;
    }
    void approach(Graphics& g,int width,int height) {
        auto& panorama=fieldSurface(previousLawn(),width,height);
        int extra=panorama.width-width;
        bool choosing=game.scene==Scene::chooser && !game.street.empty();
        double age=choosing?game.choiceAge:game.panTotal()+game.time;
        // Spread the packet variants across the pan before the HUD comes on.
        int warm=int((choosing || game.time<-game.panBack()?age:game.time+game.panBack())*24);
        if(warm>=0 && warm<game.seedChoices()*4)packetImage(game.seedAt(warm/4),warm%4,game.seedChoices()>12);
        auto ease=[](double t){t=std::clamp(t,0.,1.);return t*t*(3-2*t);};
        // Leave the mummy lineup in the gap between the chooser and the edge.
        int travel=game.egypt()?int(std::lround((303+.39*fieldShift())*fieldZoom()*viewport.scale)):extra;
        int shift=int(std::round(travel*(game.inspecting()?ease(game.viewPan):ease(age/game.panOut())*ease(-game.time/game.panBack()))));
        auto dest=static_cast<uint32_t*>(framebuffer.bits),src=static_cast<uint32_t*>(panorama.bits);
        for(int y=actorClip.top;y<actorClip.bottom;++y)
            std::memcpy(dest+size_t(y)*width+actorClip.left,src+size_t(y)*panorama.width+actorClip.left+shift,
                        (actorClip.right-actorClip.left)*4);
        static constexpr int positions[][2]={{1137,313},{1090,375},{1206,404},{1148,463},{1085,521},{1200,555}};
        renderingField=true;
        if(!game.street.empty()){
            constexpr int idle[]={mummyIdle,mummyConeIdle,bucketMummyIdle,raIdle,0,explorerIdle,0,raiserIdle,pharaohIdle,0};
            constexpr int panels[]={camelHeadNormIdle,camelHumpNormIdle,camelTailNormIdle};
            double move=shift/(viewport.scale*fieldZoom());
            int n=0;
            for(const auto& z:game.street){
                double x=z.x()-move,y=z.y(),t=game.streetTime+.37*n++;
                if(int id=game.pirateDay()?(z.kind==12?rollerIdle:z.kind==13?boatIdle:z.kind==14?skipperIdle:z.kind==11?gullIdle:z.kind==10?deckBucketIdle:z.kind==2?swashIdle:z.kind==1?deckConeIdle:deckIdle):idle[z.kind]){
                    fieldImage(walkerShadow,x,y-5,95,34);
                    actor(id,t,x,y,false,walkerZoom);
                }else{
                    int pieces=z.kind==4?3:z.kind==6?4:6;
                    for(int j=0;j<pieces;++j){
                        double px=x+j*camelGap;
                        fieldImage(walkerShadow,px,y-5,64,24);
                        actor(panels[j==0?0:j==pieces-1?2:1],t+j*camelPhase,px,y,false,walkerZoom);
                    }
                }
            }
        }else for(int i=0;i<(game.stage==0?5:6);++i){
            double x=positions[i][0]+25-shift/(viewport.scale*fieldZoom()),y=positions[i][1]+49;
            if(game.pyramidDay()){
                pyramidPreview(i,x,y,age+game.storyTime);
                continue;
            }
            fieldImage(walkerShadow,x,y-5,95,34);
            actor(game.egypt()?(i==1?mummyConeIdle:i==3?raIdle:mummyIdle):
                  game.stage==3 && i==3?bucketIdle:game.stage>=2 && i==1?coneIdle:zombieIdle,
                  age+game.storyTime+i*.37,x,y,false,walkerZoom);
        }
        renderingField=false;
        if(game.inspecting()){
            panOffset=shift/viewport.scale;
            lawn(g);
            panOffset=0;
        }
        title(g,game.egypt()?game.levelName():name()+L"'s House",canPractice()?RectF(397,660,519,72):RectF(136,660,752,72),46);
    }
    void scatter(Graphics& g,const Debris& piece) {
        double age=piece.age;
        double duration=piece.head?.74:.48;
        double f=std::min(1.,age/duration);
        double drop=(piece.head?88:54)*f-((piece.head?175.:110.)*f*(1-f));
        if(age>duration){
            double bounce=std::min(1.,(age-duration)/.22);
            drop-=32*bounce*(1-bounce);
        }
        float size=float(walkerZoom*std::clamp((1.1-age)*5.,0.,1.));
        if(piece.image){
            auto im=get(piece.image);
            bool helm=piece.image==lostCone || piece.image==lostBucket;
            double dx=helm?85:piece.head?-81:-49;
            double y=helm?-88:piece.head?-59:-22;
            fieldSpin(piece.image,piece.x-12+dx*std::min(.95,age)+piece.dx,Game::cy(piece.row*9)+y+drop+(helm?29*f:0)+piece.dy*(1-f),
                      im->GetWidth()*size,im->GetHeight()*size,(helm?4.:-4.)*std::min(age,duration+.15));
            return;
        }
        auto saved=g.Save();
        g.TranslateTransform(float(piece.x-12-(piece.head?81:49)*std::min(.95,age)),
                             float(Game::cy(piece.row*9)+(piece.head?-59:-22)+drop));
        g.RotateTransform(float(-230*std::min(age,duration+.15)));
        g.ScaleTransform(size,size);
        int part=piece.head?looseHead:looseArm;
        auto source=get(part);
        float w=float(source->GetWidth()),h=float(source->GetHeight());
        drawImage(g,part,-w*.5f,-h*.5f,w,h);
        g.Restore(saved);
    }
    void guidance(Graphics& g) {
        if(game.scene!=Scene::lawn || game.paused || game.openingPhase()!=3)return;
        float bob=float(std::sin(game.time*6)*7);
        if(game.lesson==Lesson::dig){
            if(game.selected!=Kind::shovel){
                auto box=shovelBox();
                drawImage(g,lessonArrow,box.X+4,box.Y-67+bob,70,57);return;
            }
            for(int t=0;t<45;++t)if(game.plants[t].backwards){
                auto pos=onScreen(Game::cx(t),Game::cy(t)-58);
                drawImage(g,lessonArrow,pos.X-35,pos.Y-70+bob,70,57);
            }
        }else if(auto k=game.required();k!=Kind::none && game.selected==Kind::none && game.ready(k)){
            auto box=seedBox(int(k));
            auto state=g.Save();g.TranslateTransform(box.GetRight()+47+bob,box.Y+37);
            g.RotateTransform(90);drawImage(g,lessonArrow,-37,-30,74,60);g.Restore(state);
        }
    }
    void lawn(Graphics& g) {
        auto state=g.Save();g.TranslateTransform(fieldLeft(),fieldTop());g.ScaleTransform(fieldZoom(),fieldZoom());renderingField=true;
        int lanes=game.level().lanes;
        if(rolling()){
            for(int row=game.firstRow();game.active(row);++row)
                if(game.stage==0 || row==game.firstRow() || row==game.firstRow()+lanes-1)
                    actor(sodRoll,game.time,625,Game::cy(row*9)+65,false,1.48,false);
        }
        auto mouse=onField(mouseX,mouseY);
        int tile=keyboard?cursorTile:game.tileAt(mouse.X,mouse.Y);
        bool choosing=game.scene==Scene::lawn && !game.paused && game.openingPhase()==3 && game.selected!=Kind::none;
        if(choosing && tile>=0){
            SolidBrush guide(Color(85,255,255,255));
            g.FillRectangle(&guide,RectF(float(Game::cx(tile)-41),Game::top,82,480));
            g.FillRectangle(&guide,RectF(Game::left,float(Game::cy(tile)-48),738,96));
        }
        for(int row=0;row<5;++row) {
            if(!game.active(row))continue;
            double cy=Game::cy(row*9);
            if(game.replayStar())goalTiles(row,cy);
            auto& mower=game.mowers[row];
            double entrance=game.secondCountdown?0.:std::max(0.,1.-game.time/mowerEntry);
            double mx=mower.x-95*entrance;
            bool converted=game.stage>=3 && game.revealAge>=Game::bonusLaunch(row);
            bool mowerVisible=!game.buyDrill() && !game.practicing() && (!mower.used || mower.running) && !converted;
            if(mowerVisible)fieldImage(plantShadow,mx,cy+30,104,38);
            if(game.pirateDay() && !game.plank(row)){
                double tick=std::max(0.,game.time);
                actor(foam,tick,671,cy+54,true,.92);
                actor(foam,tick+1.27,908,cy+54,false,.92);
                double breakerAge=std::fmod(tick,breakerInterval);
                if(breakerAge<breakerDuration)actor(breaker,breakerAge,888,cy+50,false,.8,false);
            }
            for(const auto& z:game.zombies)if(z.row==row && z.swingAge<0 && z.path<0 && z.crew!=Zombie::parrot && !(z.gull && !game.plank(row) && z.x>Game::cx(4)+Game::cell*.5))fieldImage(walkerShadow,z.x,cy+36,95,34);
            for(const auto& p:game.peas)if(p.row==row)fieldImage(peaShadow,p.x,cy+20+p.offset,p.giant?65:33,p.giant?17:9);
            for(int col=0;col<9;++col){
                int t=row*9+col;
                if(game.endangered[t])actor(protectTile,0,Game::cx(t),cy+49,false,1.);
                if(game.busterDust[t]>0)actor(busterFade,(1-game.busterDust[t]/busterDirt)*busterFadeDuration,Game::cx(t),cy+32,false,1.,false);
                if(game.plants[t].kind==Kind::buster)
                    actor(game.plants[t].age>=busterSoilDuration?busterSoilStill:busterSoil,game.plants[t].age,Game::cx(t),cy+32,false,1.,false);
                else if(game.plants[t].kind!=Kind::none)
                    fieldImage(plantShadow,Game::cx(t),cy+26,lawnPlants[int(game.plants[t].kind)].shadow,32);
            }
            for(const auto& hit:game.mowerImpacts)if(hit.row==row)mowerKnockdown(hit);
            if(mowerVisible){
                double intro=(game.pirateDay()?deckMowerTransitionFrames:game.egypt()?egyptMowerStartFrames:mowerStartFrames)/30.;
                if(!mower.running)actor(game.pirateDay()?deckMowerIdle:game.egypt()?egyptMower:mowerIdle,std::max(0.,game.time),mx,cy+35);
                else if(mower.age<intro)actor(game.pirateDay()?deckMowerTransition:game.egypt()?egyptMowerStart:mowerStart,mower.age,mx,cy+35,false,1,false);
                else actor(game.pirateDay()?deckMowerAttack:game.egypt()?egyptMowerRun:mowerRun,mower.age-intro,mx,cy+35);
            }
            if(mowerVisible && !game.noPackets() && game.stage!=2 && game.time>=0 && game.time<mowerSpawnDuration &&
               (game.stage==0 || game.egypt() || row==game.firstRow() || row==game.firstRow()+lanes-1))
                actor(mowerSpawn,game.time,mx,cy+36,false,1,false);
            for(int col=0;col<9;++col){
                if(game.stage>=6)graveArt(row*9+col);
                plantActor(row*9+col);
            }
            if(game.memoryDay())memoryRow(row,cy);
            sandAfter(row,false);
            for(const auto& z:game.zombies)if(z.row==row){
                if(z.powerKill || z.raidWait>0 || (z.crew==Zombie::parrot && z.perch<0))continue;
                if(z.swingAge>=0){
                    if(!z.missDeck || z.swingAge<swashFallDuration)
                        actor(z.missDeck?swashFall:swashSwing,z.swingAge,Game::cx(landingColumn),cy+walkerFoot,false,walkerZoom,false);
                    else actor(swashSplash,z.swingAge-swashFallDuration,Game::cx(6),cy+54,false,1,false);
                    continue;
                }
                if(z.wind>=0)sandArt(z,false);
                double foot=cy+walkerFoot-Game::liftHeight(z)-z.airY;
                if(z.barrel>0)actor(kegRoll,z.phase,z.x-.86*Game::cell,foot,false,walkerZoom,true,z.flash>0);
                int charge=z.carrier?int(112+50*std::cos(game.time*6+z.id)):0;
                actor((game.powerLesson() || z.surprise>0) && !z.headless?mummyIdle:Game::walkerClip(z),z.surprise>0?camelSurprise-z.surprise:z.phase,z.x,foot,false,walkerZoom,true,z.flash>0,nullptr,z.frozen>0,256,charge);
                if(z.carrier && z.arcTime>=0)actor(leafLand,z.arcTime,z.x,foot+42,false,.96,false);
                if(z.butter>0 && !z.headless && (z.butter>.8 || int(10*z.butter)%2==0)){
                    auto a=game.headAnchor(z);
                    if(a.pat)fieldSpin(a.pat,z.x+a.dx,foot+a.dy,a.w,a.h,a.angle*.001);
                    else fieldShot<butterMissile>(z.x+a.x,foot+a.y-15,27);
                }
                if(z.frozen>0)actor(frostSparkles,game.time+z.id*.23,z.x,cy+31,false,1.18);
                if(z.wind>=0)sandArt(z,true);
            }
            sandAfter(row,true);
            for(auto& p:game.peas)if(p.row==row){
                if(p.giant)actor(giantPea,p.age,p.x,cy+Game::projectileY+37);
                else fieldShot<peaImage>(p.x,cy+Game::projectileY+p.screenOffset(),29*p.scale);
            }
            for(auto& e:game.impacts)if(e.row==row){
                actor(e.clip(),e.age,e.x,cy+e.yOffset+(e.death?walkerFoot:Game::projectileY+e.impactOffset+(e.giant?61:17)),false,e.death?walkerZoom:1.,false);
                if(e.gull && !game.plank(row) && e.x>=Game::cx(4)+Game::cell*.5){
                    for(double at:{gullLand,birdLand})if(e.age>=at && e.age<at+swashSplashDuration)
                        actor(swashSplash,e.age-at,e.x+(at==birdLand?-30:0),cy+54,false,at==birdLand?.58:.85,false);
                }
            }
            for(const auto& piece:game.debris)if(piece.row==row)scatter(g,piece);
        }
        for(const auto& f:game.flames){
            double x=Game::cx(f.tile),y=Game::cy(f.tile)+32;
            if(f.clip==snapFire || f.clip==snapFire2){
                // Fan out from the mouth. Match one authored flame strip to
                // each of the three targeted rows, clipping at lawn edges.
                double spread=Game::lane*std::min(1.,f.age*2.4);
                int other=f.clip==snapFire?snapFire2:snapFire;
                if(f.tile/9>0)actor(other,f.age,x,y-spread,false,1,false);
                if(f.tile/9<4)actor(other,f.age,x,y+spread,false,1,false);
            }else if(f.clip==snapBall || f.clip==snapBall2){
                double u=std::min(1.,f.age/(snapBlast-snapLaunch));
                x+=u*Game::cell*1.7;
                y-=std::sin(3.14159265*u)*125;
            }
            actor(f.clip,f.age,x,y,false,1,false);
        }
        for(auto& b:game.coconuts){
            double y=Game::cy(b.row*9)-35*Game::rowUnit;
            actor(b.big?nutPower:nutBall,b.age,b.x,y+(b.big?40:23));
            if(b.big)actor(nutFuse,b.age,b.x-28,y+25);
        }
        drawSprouts();drawLobs();
        for(auto& d:game.discs)actor(boomerShot,d.age,d.x,d.y+19,d.dx<0);
        for(auto& e:game.discSparks)actor(e.clip,e.age,e.x,e.y+28,false,1,false);
        if(game.powersEnabled())drawPowerActors();
        for(auto& b:game.bursts)actor(mineBlast,b.age,Game::cx(b.tile),Game::cy(b.tile)+38,false,1,false);
        for(auto& s:game.soil)actor(s.dig?digSoil:plantSoil,s.age,Game::cx(s.tile),Game::cy(s.tile)+36,false,1,false);
        for(const auto& s:game.suns){
            if(!s.claimant) sunSprite(s.age,s.x,s.y,Game::sunZoom,(sunLifetime-s.settled)/sunFade);
            else{
                double end=sunClaimFrames/30.;
                actor(s.claim<end?sunClaim:sunRed,s.claim<end?s.claim:s.claim-end,s.x,
                      s.y+63*Game::sunZoom,false,Game::sunZoom);
            }
        }
        if(!game.treasure.empty())drawLoot();
        if(game.coinWaiting){
            SolidBrush aura(Color(90,255,239,73));float r=float(34+3*std::sin(game.time*5));
            g.FillEllipse(&aura,RectF(float(game.coinX)-r,float(game.coinY)-r,2*r,2*r));
            actor(goldCoin,game.time,game.coinX,game.coinY+27);
        }
        if(choosing && (tile>=0 || (drag && toolAt(mouseX,mouseY)==Kind::none))){
            double x=tile>=0?Game::cx(tile):mouse.X,y=tile>=0?Game::cy(tile):mouse.Y;
            if(game.selected==Kind::shovel){
                auto saved=g.Save();g.TranslateTransform(float(x),float(y));g.RotateTransform(-32);
                drawImage(g,shovelDrag,-34,-38,145,75);g.Restore(saved);
            }else if(game.selected!=Kind::food && game.ready(game.selected) && (tile<0 || game.validTile(tile,game.selected))){
                static constexpr int preview[]={plantIdle,flowerIdle,nutIdle,mineReady,cabbageIdle,icePlantIdle,choyIdle,twinIdle,boomerIdle,busterStart,doubleSunIdle,threeIdle,kernelIdle,melonIdle,snapIdle,spikeIdle,cocoIdle,beanIdle};
                int id=game.selected==Kind::cabbage?cabbageRest(game.time):preview[int(game.selected)];
                lawnPlant(game.selected,id,game.time,x,y);
            }
        }
        renderingField=false;
        if(game.inspecting()){g.Restore(state);return;}
        // Keep tile markers in the same camera transform as the actors.
        if(game.shootingGallery())cannonFeedback(g);
        else if(game.pirateDay())for(auto& z:game.zombies)if(z.perch>=0 && z.hp>0 && z.actionTime<=0){
            float x=float(Game::cx(z.perch)),y=float(Game::cy(z.perch)+26);
            // The marker drains during the actual pre-lift wait, including
            // freezes. A full ring marks the destination during approach.
            float part=float(std::clamp(z.cool/birdPlantLiftingWaitTime,0.,1.));
            Pen edge(Color(225,59,24,12),8.f),warning(part<.34f?Color(255,255,85,55):Color(255,255,221,74),4.f);
            g.DrawEllipse(&edge,x-36,y-11,72.f,22.f);
            g.DrawArc(&warning,x-36,y-11,72.f,22.f,-90.f,360.f*part);
        }
        g.Restore(state);
        if(beforePractice){practiceHud(g);return;}
        drawHud(g);
        if(game.replayStar() && game.openingPhase()==3)goalMeters(g);
        if(game.hasFood() && game.scene==Scene::lawn && game.openingPhase()==3)drawFood(g);
        if(std::any_of(game.treasure.begin(),game.treasure.end(),[](const auto& p){return p.kind==Game::keyDrop && p.travel>=0;})){
            fit(g,game.pirateDay()?mapIconKeyPirate:mapIconKeyEgypt,{603+fieldShift(),17,45,45});
            label(g,std::to_wstring(game.pirateDay()?game.profile.pirateKeys:game.profile.keys()),{638+fieldShift(),15,48,44},28);
        }
        if(game.powersEnabled() && game.scene==Scene::lawn && game.openingPhase()==3)drawPowers(g);
        guidance(g);
        for(const auto& s:game.collected) {
            const double f=std::clamp(s.age/s.duration,0.,1.);
            auto start=onScreen(s.x,s.y),bank=sunBank();
            // Preserve size, animation phase and the lawn zoom when crossing
            // into HUD coordinates. Shrink only on arrival at the counter.
            double zoom=std::lerp(Game::sunZoom*fieldZoom(),.86,std::max(0.,4*f-3));
            sunSprite(s.phase+s.age,std::lerp(start.X,bank.X,f),std::lerp(start.Y,bank.Y,f),zoom);
        }
    }
    PacketArt& packetImage(int i,int state,bool compact=false) {
        auto& layer=compact?compactArt[i][state]:seedArt[i][state];
        float scale=viewport.scale*(compact?.78f:state>=4?.94f:1.f);
        if(layer.scale==scale)return layer;
        layer.resize(std::max(1,int(std::ceil(125*scale))),std::max(1,int(std::ceil(81*scale))));
        Graphics g(layer.bitmap.get());quality(g);g.Clear(Color(0,0,0,0));g.ScaleTransform(scale,scale);
        RectF r{3,3,119,75};
        bool selected=state==3 || state==5,expensive=state==1;
        drawImage(g,selected?packetSelected:packetReady,r.X,r.Y,r.Width,r.Height);
        fit(g,portraits[i],{r.X+(state>=4?13:8),r.Y+3,93,69});
        if(expensive || state==2){SolidBrush dim(Color(102,22,35,36));g.FillRectangle(&dim,r);}
        if(state<4)outlined(g,std::to_wstring(Game::seed(i).cost),{r.GetRight()-65,r.GetBottom()-39,65,39},31,
                 expensive?Color(255,255,63,45):Color(255,255,255,255));
        if(selected)drawImage(g,packetCorners,r.X,r.Y,r.Width,r.Height);
        layer.scale=scale;return layer;
    }
    void drawBelt(){
        auto clip=actorClip;
        actorClip.bottom=std::min(clip.bottom,LONG(std::round(viewport.y+Game::beltEnd*viewport.scale)));
        float x=-fieldShift();
        for(float y=-float(game.beltScroll);y<Game::beltEnd;y+=18)
            overlay(conveyorBelt,{x+3,y,127,18.65f},false);
        overlay(conveyorSide,{x,0,13,768},false);
        overlay(conveyorSide,{x+120,0,13,768},false);
        overlay(conveyorTop,{x+3,0,127,10},false);
        actorClip.top=std::max(clip.top,LONG(std::round(viewport.y+5*viewport.scale)));
        for(int i=0;i<game.packetCount;++i){
            int seed=game.packetOrder[i];
            auto& packet=packetImage(seed,game.beltIndex==i && game.selected==Kind(seed)?5:4);
            paintPacket(packet,seedBox(i));
        }
        actorClip=clip;
    }
    void paintPacket(PacketArt& img,RectF r){
        stampPacket(framebuffer,img,r.X-3,r.Y-3);
    }
    void stampPacket(Surface& layer,PacketArt& img,float leftEdge,float topEdge){
        int x=std::lround(viewport.x+leftEdge*viewport.scale),y=std::lround(viewport.y+topEdge*viewport.scale);
        int left=std::max(x,int(actorClip.left)),right=std::min(x+img.width,int(actorClip.right));
        if(left>=right)return;
        for(int j=std::max(0,int(actorClip.top)-y);j<img.height && y+j<actorClip.bottom;++j)
            SpritePixels::over(static_cast<uint32_t*>(layer.bits)+size_t(y+j)*layer.width+left,
                               static_cast<uint32_t*>(img.bits)+size_t(j)*img.width+(left-x),right-left);
    }
    void drawPackets(){
        for(int i=0;i<game.packetCount;++i){
            int seed=game.packetOrder[i];
            int style=game.sun<Game::seed(seed).cost?1:game.scene!=Scene::lawn?2:game.selected==Kind(seed)?3:0;
            paintPacket(packetImage(seed,style),seedBox(i));
        }
    }
    void cannonFeedback(Graphics& g){
        for(int row=0;row<5;++row){
            int tile=row*9+3;
            double remaining=game.plants[tile].timer;
            if(remaining<=0)continue;
            float x=float(Game::cx(tile)),y=float(Game::cy(tile)+32);
            SolidBrush dark(Color(220,44,25,12)),lime(Color(255,194,247,57));
            g.FillRectangle(&dark,x-32,y,64.f,9.f);
            g.FillRectangle(&lime,x-30,y+2,60.f*float(std::clamp(1.-remaining/cocoWait,0.,1.)),5.f);
        }
        for(auto& hit:game.cannonAwards){
            bool combo=hit.tier>=0;
            float x=std::clamp(float(hit.x),210.f,850.f);
            float y=float(std::max(148.,Game::cy(hit.row*9)-50-33*hit.age));
            auto a=combo?combos[hit.tier]:Streak{0,1,255,236,126};
            Color tint(255,a.r,a.g,a.b);
            if(combo)outlined(g,comboCheers[hit.cheer],{x-168,y-27,336,38},24,tint);
            auto points=L"+"+std::to_wstring(hit.points);
            if(combo)points+=L"  (x"+std::to_wstring(a.multiplier)+L")";
            outlined(g,points,{x-160,y+6,320,43},combo?32.f:26.f,tint);
        }
    }
    void drawHud(Graphics& g) {
        bool playing=game.scene==Scene::lawn && !game.paused;
        int opening=game.openingPhase();
        bool explainDig=game.secondCountdown && game.time<0;
        HudState state{game.stage,game.shownCoins(),opening,game.selected==Kind::shovel,
                       game.lesson,playing,game.banner>0 || game.finalBanner(),game.finalBanner(),game.spawned!=0,game.powerLesson(),game.profile.assist,
                       playing && (opening==3 || explainDig)?hint():L""};
        int width=framebuffer.width,height=framebuffer.height;
        if(hudLayer.width!=width || hudLayer.height!=height || !lastHud || *lastHud!=state) {
            hudLayer.resize(width,height);
            {Graphics layer(hudLayer.bitmap.get());layer.Clear(Color(0,0,0,0));
             quality(layer);position(layer,viewport);hud(layer,state.hint);}
            hudRects.clear();
            auto region=[&](float x,float y,float w,float h){
                RECT r{long(std::floor(viewport.x+x*viewport.scale)),long(std::floor(viewport.y+y*viewport.scale)),
                       long(std::ceil(viewport.x+(x+w)*viewport.scale)),long(std::ceil(viewport.y+(y+h)*viewport.scale))};
                RECT visible{};
                if(IntersectRect(&visible,&actorClip,&r))hudRects.push_back(visible);
            };
            region(-fieldShift(),0,169,74);
            if(game.stage>=2){auto r=shovelBox();region(r.X-3,r.Y-3,r.Width+6,r.Height+6);}
            if(game.stage || game.spawned)region(187,59,480,44);
            if(game.profile.coins || game.buyDrill())region(678+fieldShift(),9,184,70);
            if(playing){
                if(!state.hint.empty())region(-278,512,1580,140);
                if(opening>=0 && opening<3)region(216,300,592,145);
                if(state.banner)region(108,294,808,180);
            }
            lastHud=std::move(state);
        }
        auto dest=static_cast<uint32_t*>(framebuffer.bits),src=static_cast<uint32_t*>(hudLayer.bits);
        for(auto r:hudRects)for(int y=r.top;y<r.bottom;++y){
            auto offset=size_t(y)*width+r.left;
            SpritePixels::over(dest+offset,src+offset,r.right-r.left);
        }
        if(game.practicing() || game.buyDrill())return;
        if(game.beltDay()){
            if(opening==3)drawBelt();
            if(game.spawned)drawMeter();
            return;
        }
        if(game.noPackets()){
            if(game.spawned)drawMeter();
            if(game.shootingGallery()){
                wood(g,{12-fieldShift(),9,238,87});
                label(g,L"Score: "+std::to_wstring(game.galleryScore),{18-fieldShift(),13,226,38},28);
                label(g,L"Target: "+std::to_wstring(game.course().target),{18-fieldShift(),51,226,32},23,Color(255,255,226,134));
            }
            return;
        }
        SolidBrush charge(Color(161,5,10,12));
        if(opening==3 && game.lesson!=Lesson::dig)drawPackets();
        if(opening==3 && game.lesson!=Lesson::dig)
            label(g,std::to_wstring(int(std::lround(game.displayedSun))),{73-fieldShift(),6,91,54},33);
        for(int i=0;i<game.packetCount;++i)if(opening==3 && game.lesson!=Lesson::dig && game.cooldown[game.packetOrder[i]]>0) {
            int seed=game.packetOrder[i];
            auto r=seedBox(i);float f=float(game.cooldown[seed]/Game::seed(seed).recharge);
            g.FillRectangle(&charge,r.X+4,r.Y+3,r.Width-8,(r.Height-7)*f);
        }
        if(opening==3 && game.lesson!=Lesson::dig && game.spawned)drawMeter();
    }
    void drawMeter() {
        float scale=viewport.scale*1.36f;
        int w=std::max(1,int(std::ceil(216*scale))),h=std::max(1,int(std::ceil(48*scale)));
        int progress=game.waveProgressPixels();
        int meterKey=progress+256*game.flagInterval()+16384*game.level().waves;
        if(meterLayer.width!=w || meterLayer.height!=h || lastMeter!=meterKey) {
            meterLayer.resize(w,h);Graphics layer(meterLayer.bitmap.get());
            layer.Clear(Color(0,0,0,0));quality(layer);layer.ScaleTransform(scale,scale);
            drawImage(layer,waveTrack,8,19,196,16);
            if(progress)drawImage(layer,waveFill,197.f-progress,23,float(progress),8);
            for(int wave=game.flagInterval();wave<=game.level().waves;wave+=game.flagInterval()){
                float x=10+178.f*(1.f-float(wave)/game.level().waves);
                fit(layer,flagPole,{x,5,19,25});fit(layer,waveFlag,{x+7,7,18,15});
            }
            fit(layer,waveHead,{180-178.f*progress/184,7,30,34});lastMeter=meterKey;
        }
        int x=int(std::round(viewport.x+279*viewport.scale)),y=int(std::round(viewport.y));
        auto src=static_cast<uint32_t*>(meterLayer.bits),dst=static_cast<uint32_t*>(framebuffer.bits);
        int n=std::min(w,framebuffer.width-x);
        for(int i=0;i<h && i+y<framebuffer.height;++i)
            SpritePixels::over(dst+size_t(i+y)*framebuffer.width+x,src+size_t(i)*w,n);
    }
    void hud(Graphics& g,const std::wstring& message) {
        bool bank=!game.powerLesson() && game.openingPhase()==3 && game.lesson!=Lesson::dig && !game.practicing() && !game.buyDrill();
        float left=-fieldShift();
        if(bank && !game.noPackets() && !game.beltDay()){
            buttonSkin(g,hudBack,{left+11,10,154,46});
            fit(g,hudSun,{sunBank().X-34,0,68,68});
        }
        if(bank && (game.stage || game.spawned))title(g,game.egypt()?game.levelName():name()+L"'s House - Day "+std::to_wstring(game.stage+1),{188,59,478,40},29);
        if(!game.noPackets() && !game.practicing() && !game.buyDrill() && game.stage>=2 && (game.openingPhase()==3 || game.secondCountdown)){
            auto r=shovelBox();fit(g,shovelIcon,r);
            if(game.selected==Kind::shovel || game.lesson==Lesson::dig){GraphicsPath p;rounded(p,r,13);
                Pen pen(Color(255,255,225,100),3);g.DrawPath(&pen,&p);}
        }
        if((bank && game.profile.coins) || game.buyDrill()) {
            buttonSkin(g,hudBack,{695-left,16,155,43});
            fit(g,hudCoin,{682-left,14,55,55});
            label(g,std::to_wstring(game.shownCoins()),{733-left,16,game.profile.assist?78.f:110.f,44},game.shownCoins()>999999?17.f:game.shownCoins()>9999?22.f:30.f);
            if(game.profile.assist)fit(g,hudCoinAdd,{808-left,18,48,48});
        }
        if(game.scene==Scene::lawn && !game.paused){
            if(game.openingPhase()>=0 && game.openingPhase()<3)openingText(g,game.openingPhase());
            else if(!message.empty()){
                SolidBrush band(Color(161,13,16,18));g.FillRectangle(&band,RectF(-278,512,1580,140));
                float w=std::min(1120.f,974-2*left);
                float size=message.size()>65?std::min(45.f,w/24):46.f;
                RectF area(512-w/2,512,w,140);
                std::wstring lines=message;
                if(message.size()>48){
                    auto space=lines.find(L' ',message.size()/2);
                    if(message==plantedPeaAdvice)space=lines.find(L" the seed");
                    if(message==collectedSunAdvice)space=lines.find(L" need it");
                    if(message==shovelAdvice)space=lines.find(L" Drag the");
                    if(space!=std::wstring::npos)lines[space]=L'\n';
                }
                label(g,lines,{area.X+2,area.Y+3,w,140},size,Color(225,28,22,16),true,StringAlignmentCenter,true);
                label(g,lines,area,size,Color(255,255,240,187),true,StringAlignmentCenter,true);
            }
            if(game.banner>0 || game.finalBanner()){
                outlined(g,game.finalBanner()?L"FINAL WAVE":L"A HUGE WAVE OF ZOMBIES IS APPROACHING!",
                         {117,338,790,92},32,Color(255,242,43,32),true);
            }
        }
    }
    static void quality(Graphics& g) {
        g.SetInterpolationMode(InterpolationModeBilinear);g.SetPixelOffsetMode(PixelOffsetModeHalf);
        g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    }
    static void position(Graphics& g,const Layout& layout) {
        g.TranslateTransform(layout.x,layout.y);g.ScaleTransform(layout.scale,layout.scale);
        float margin=std::min(278.f,layout.x/layout.scale);
        g.SetClip(RectF(-margin,0,1024+2*margin,768));
    }
    void awardBackground(Background& layer,const Layout& layout,int id) {
        constexpr int sourceWidth=1580,sourceHeight=768;
        auto module=GetModuleHandleW(nullptr);
        auto resource=FindResourceW(module,MAKEINTRESOURCEW(id),RT_RCDATA);
        if(!resource || SizeofResource(module,resource)!=sourceWidth*sourceHeight*4)
            throw std::runtime_error("Missing reward backdrop");
        auto src=static_cast<const uint32_t*>(LockResource(LoadResource(module,resource)));
        auto dst=static_cast<uint32_t*>(layer.bits);
        int w=actorClip.right-actorClip.left,h=actorClip.bottom-actorClip.top;
        if(w!=layer.width || h!=layer.height)std::fill_n(dst,size_t(layer.width)*layer.height,0xff171b19);
        if(w<=0 || h<=0)return;
        int inset=std::lround(278-std::min(278.f,layout.x/layout.scale));
        int visibleWidth=sourceWidth-2*inset;
        std::vector<int> columns(w);
        for(int x=0;x<w;++x)columns[x]=inset+int((2LL*x+1)*visibleWidth/(2LL*w));
        int last=-1;
        for(int y=0;y<h;++y){
            int sy=int((2LL*y+1)*sourceHeight/(2LL*h));
            auto line=dst+size_t(y+actorClip.top)*layer.width+actorClip.left;
            const auto source=src+sy*sourceWidth;
            if(sy==last)std::memcpy(line,line-layer.width,size_t(w)*4);
            else if(w==visibleWidth)std::memcpy(line,source+inset,size_t(w)*4);
            else for(int x=0;x<w;++x)line[x]=source[columns[x]];
            last=sy;
        }
    }
    void background(Background& layer,int width,int height,int id,const Layout& layout) {
        if(layer.width==width && layer.height==height && layer.id==id && (id!=awardBackdrop || layer.awardStage==game.stage))return;
        layer.resize(width,height);
        if(id==awardBackdrop || id==loadingGrass) {
            awardBackground(layer,layout,id);
            if(id==loadingGrass){layer.id=id;return;}
            Graphics labels(layer.bitmap.get());quality(labels);position(labels,layout);drawAward(labels);
            layer.awardStage=game.stage;layer.id=id;return;
        }
        if(id==titleImage) {
            Graphics g(layer.bitmap.get());quality(g);
            g.SetInterpolationMode(InterpolationModeBilinear);
            g.Clear(Color(255,23,27,25));position(g,layout);
            float margin=std::min(278.f,layout.x/layout.scale);
#ifdef PVZ_JOINED
            float w=1024+2*margin,h=w*.75f;
            drawImage(g,31000,(1024-w)/2,(768-h)*.30f,w,h);
#else
            float artScale=std::max(1.f,(1024+2*margin)/1136.f);
            float w=1136*artScale,h=768*artScale;
            drawImage(g,titleImage,(1024-w)/2,(768-h)*.67f,w,h);
#endif
        } else if(id==noteEgypt || id==pirateLetter){
            Graphics g(layer.bitmap.get());quality(g);position(g,layout);
            g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
            g.Clear(Color(255,32,20,14));
            float w=std::max(1216.f,1024+2*fieldShift()),h=768*w/1216;
            drawImage(g,id,(1024-w)/2,(768-h)*.61f,w,h);
        } else {
            auto& source=fieldSurface(id,width,height);
            auto dst=static_cast<uint32_t*>(layer.bits),src=static_cast<uint32_t*>(source.bits);
            if(actorClip.left || actorClip.top)std::fill_n(dst,size_t(width)*height,0xff171b19);
            for(int y=actorClip.top;y<actorClip.bottom;++y)
                std::memcpy(dst+size_t(y)*width+actorClip.left,src+size_t(y)*source.width+actorClip.left,
                            (actorClip.right-actorClip.left)*4);
        }
        layer.id=id;
    }
    void revealSod(int width,int height) {
        auto& underSod=fieldSurface(previousLawn(),width,height);
        auto& clip=clips.try_emplace(sodRoll,sodRoll).first->second;
        int w=std::max(1,int(std::lround(clip.width*1.48*fieldZoom()*viewport.scale)));
        int h=std::max(1,int(std::lround(clip.height*1.48*fieldZoom()*viewport.scale)));
        auto& roll=spriteCache.get(sodRoll,clip,clip.index(game.time,false),w,h,false);
        int edge=-1;
        for(int y=h*2/3;y<h;++y) {
            auto [left,right]=roll.spans[y];
            for(int x=right-1;x>=left && x>edge;--x)
                if((roll.pixels[size_t(y)*w+x]>>24)>=160){edge=x;break;}
        }
        if(edge<0)return;
        int left=std::clamp(int(std::lround(viewport.x+onScreen(625,0).X*viewport.scale-w*clip.pivotX/clip.width))+edge,0,width);
        int right=std::clamp(int(std::ceil(viewport.x+(1024+fieldShift())*viewport.scale)),left,width);
        auto* dst=static_cast<uint32_t*>(framebuffer.bits);
        auto* src=static_cast<const uint32_t*>(underSod.bits);
        for(int y=actorClip.top;y<actorClip.bottom;++y){
            std::memcpy(dst+size_t(y)*width+left,src+size_t(y)*underSod.width+left,size_t(right-left)*4);
        }
    }
    PointF prizeOrigin() const {
        double age=std::max(0.,game.rewardAge-Game::pickupDelay);
        double hop=std::min(1.,age/.68);
        auto p=onScreen(game.rewardX,game.rewardY-17-191*hop*(1-hop)-5*std::sin(age*3));
        if(game.hasFood() || game.noPackets())p.Y=std::max(130.f,p.Y);
        return p;
    }
    void drawPrize(Graphics& g) {
        if(game.stage==3 && game.revealAge<0)prepareActor(daveArrive,daveZoom);
        double age=game.rewardAge-Game::pickupDelay;
        if(age<0)return;
        double f=std::clamp(game.revealAge/2.5,0.,1.);
        f=f*f*(3-2*f);
        float size=float(1.45+.89*f);
        auto origin=prizeOrigin();
        float x=float(origin.X*(1-f)+512*f),y=float(origin.Y*(1-f)+388*f-272*f*(1-f));
        if(f>0)tint(.31*f,0xff101918);
        if(game.stage>=3)for(int row=0;row<5;++row){
            double phase=(game.revealAge-Game::bonusLaunch(row))/Game::bonusTravel;
            if(game.mowers[row].used || phase<0 || phase>=1)continue;
            auto from=onScreen(game.mowers[row].x,Game::cy(row*9));
            double u=phase*phase;
            actor(silverCoin,phase,from.X+(710+fieldShift()-from.X)*u,
                  from.Y+(40-from.Y)*u-86*std::sin(phase*3.14159)+24);
        }
        actor(prizeRays,age,x,y+95*size,false,size);
        actor(prizeTwinkle,age,x,y+58*size,false,size*.8);
        if(age<prizeSpawnDuration)actor(prizeSpawn,age,x,y+47,false,1,false);
        if(game.stage==3)overlay(tacoImage,{x-55*size,y-39*size,110*size,78*size});
        else if(game.starReward() || game.cannonChallenge())overlay(game.failedStar()?emptyStar:starPickup,{x-56*size,y-56*size,112*size,112*size});
        else if(game.bagPrize())overlay(moneyBag,{x-53*size,y-53*size,106*size,106*size});
        else if(game.beltDay())overlay(game.seaFinale()?seaActivator:pyramidActivator,{x-61*size,y-61*size,122*size,122*size});
        else if(game.noteDay())overlay(game.pirateDay()?seaPaper:noteGround,{x-43*size,y-43*size,86*size,86*size});
        else if(game.stage==6 || game.stage==7)overlay(game.stage==6?egyptKeyReward:powerJar,{x-53*size,y-53*size,106*size,106*size});
        else if(game.stage==4)overlay(mapGadget,{x-53*size,y-53*size,106*size,106*size});
        else {
            int seed=game.pirateDay()?game.deckReward():game.stage==12?7:game.memoryDay()?6:game.powerDay()?5:game.stage==5?4:game.stage+1;
            overlay(packetReady,{x-48*size,y-32*size,96*size,64*size},false);
            overlay(portraits[seed],{x-43*size,y-30*size,73*size,58*size});
            overlay(priceTab,{x+14*size,y-1*size,32*size,31*size},false);
            label(g,std::to_wstring(Game::seed(seed).cost),{x+14*size,y+6*size,32*size,23*size},
                  14*size,Color(255,35,30,23));
        }
    }
    static void wood(Graphics& g,RectF r) {
        panel(g,r,Color(255,189,136,85),Color(255,151,97,61),Color(255,74,48,28),23,4);
        panel(g,{r.X+10,r.Y+10,r.Width-20,r.Height-20},Color(255,175,120,75),Color(255,166,112,71),Color(255,107,66,39),16,3);
    }
    void drawAward(Graphics& g) {
        RectF banner{83,52,858,98};
        if(game.cannonChallenge()){
            label(g,game.deckReplay?(game.newRecord?L"New best!":L"Challenge complete!"):L"Medal earned!",banner,55,Color::White);
            label(g,game.levelName(),{195,232,632,70},44,Color::White);
            auto ink=Color(255,70,44,21);
            label(g,L"Score  "+std::to_wstring(game.galleryScore),{405,304,410,54},37,ink,true,StringAlignmentNear);
            label(g,L"Best  "+std::to_wstring(game.profile.cannonBest[game.cannonIndex()]),{405,359,410,41},26,ink,true,StringAlignmentNear);
            const wchar_t* reward=game.cannonIndex()==2?(game.profile.gardenUpgrades?L"Shovel Bonus earned! Dig up a plant to get 25% of its sun back.":L"Shovel Bonus earned! Turn on Garden upgrades to use it."):
                game.cannonIndex()==0?L"Cannons Away II is open!":L"Cannons Away III is open!";
            label(g,reward,{405,401,404,91},23,ink,true,StringAlignmentNear,true);
            return;
        }
        if(game.starReward()){
            label(g,game.mowerFailed?protectText[3]:game.failedStar()?starAdvice[5]:deliveryText[2],banner,game.mowerFailed?30:60,Color::White);
            label(g,game.levelName(),{195,232,632,70},46,Color::White);
            if(game.replayStar()){checkGoals(g,true);return;}
            std::wstring goal=game.sideGoal();
            if(game.mowerGoal())goal+=std::wstring(L"\n\n")+protectText[1];
            label(g,goal,{400,306,413,183},game.mowerGoal()?25:31,Color(255,53,43,27),true,StringAlignmentNear,true);
            return;
        }
        if(game.bagPrize()){
            label(g,bagText[0],banner,60,Color::White);
            label(g,L"+"+std::to_wstring(bagCoins*silverValue)+L" coins",{195,232,632,70},46,Color::White);
            label(g,bagText[game.bagLine],{402,309,420,162},32,Color(255,53,43,27),true,StringAlignmentNear,true);
            return;
        }
        if(game.beltDay()){
            label(g,trophyText[0],banner,60,Color::White);
            label(g,game.seaFinale()?L"Pirate Seas":L"Ancient Egypt",{195,232,632,70},46,Color::White);
            label(g,game.seaFinale()?L"You completed Pirate Seas! Replay any of the ten days from the map.":trophyText[1],{401,303,432,193},26,Color(255,53,43,27),true,StringAlignmentNear,true);
            return;
        }
        if(game.stage==6 || game.stage==7){
            bool key=game.stage==6;
            auto heading=key?L"You got a new KEY!":L"You got POWER UPS!";
            label(g,heading,{banner.X+2,banner.Y+4,banner.Width,banner.Height},60,Color(255,51,49,35));
            label(g,heading,banner,60,Color::White);
            label(g,key?keyInfo[0]:powerInfo[0],{195,232,632,70},key?46:34,Color::White);
            label(g,key?keyInfo[1]:powerInfo[1],{402,309,420,162},32,Color(255,53,43,27),true,StringAlignmentNear,true);
            return;
        }
        label(g,game.stage==4?L"You got a new MAP!":newPlantTitle,{banner.X+2,banner.Y+4,banner.Width,banner.Height},60,Color(255,51,49,35));
        if(game.stage==4){
            label(g,L"You got a new MAP!",banner,60,Color::White);
            label(g,mapTitle,{195,232,632,70},42,Color::White);
            label(g,mapText,{402,309,420,162},32,Color(255,53,43,27),true,StringAlignmentNear,true);
            return;
        }
        label(g,newPlantTitle,banner,60,Color::White);
        label(g,names[game.pirateDay()?game.deckReward():game.stage==12?7:game.memoryDay()?6:game.powerDay()?5:game.stage==5?4:game.stage+1],{195,232,632,70},46,Color::White);
        label(g,game.pirateDay()?(game.pirateIndex()==0?kernelAward[1]:game.pirateIndex()==1?infoSnap[2]:game.pirateIndex()==2?infoSpike[2]:game.pirateIndex()==4?infoCoco[2]:game.pirateIndex()==6?infoBean[2]:infoThree[2]):game.stage==12?twinInfo[2]:game.memoryDay()?bonkInfo[2]:game.powerDay()?iceInfo[2]:game.stage==5?cabbageInfo[0]:rewardDescriptions[game.stage],{402,309,420,104},36,Color(255,53,43,27),true,StringAlignmentNear,true);
    }
    void speech(bool penny,float left) {
        float scale=viewport.scale;
        int w=std::max(1,int(std::ceil(360*scale))),h=std::max(1,int(std::ceil(235*scale)));
        auto lineKey=std::make_pair(game.egypt()?game.egyptLine().text:finale[game.lines],penny);
        if(cachedLine!=lineKey || speechLayer.width!=w || speechLayer.height!=h){
            speechLayer.resize(w,h);
            auto& bubble=art[speechBubble];
            bubble.scale(*pictures.try_emplace(speechBubble,speechBubble).first->second.image,w,h);
            auto pixels=static_cast<uint32_t*>(speechLayer.bits);
            if(!penny)std::memcpy(pixels,bubble.data.data(),size_t(w)*h*4);
            else for(int j=0;j<h;++j){
                auto src=bubble.data.data()+size_t(j)*w;
                std::reverse_copy(src,src+w,pixels+size_t(j)*w);
            }
            Graphics layer(speechLayer.bitmap.get());
            quality(layer);layer.ScaleTransform(scale,scale);
            StringFormat fmt;fmt.SetAlignment(StringAlignmentCenter);fmt.SetLineAlignment(StringAlignmentCenter);
            SolidBrush ink(Color(255,43,35,26));
            layer.DrawString(lineKey.first,-1,penny?&pennyDialogue:&daveDialogue,RectF(27,10,305,156),&fmt,&ink);
            label(layer,L"TAP TO CONTINUE",{32,159,295,37},21,Color(255,57,47,36));
            cachedLine=lineKey;
        }
        int x=int(std::round(viewport.x+(penny?1024-left-595:left+236)*scale));
        int y=int(std::round(viewport.y+180*scale));
        auto src=static_cast<uint32_t*>(speechLayer.bits),dst=static_cast<uint32_t*>(framebuffer.bits);
        for(int j=0;j<h && j+y<framebuffer.height;++j)
            SpritePixels::over(dst+size_t(j+y)*framebuffer.width+x,src+size_t(j)*w,std::min(w,framebuffer.width-x));
    }
    #include "cinema.h"
    void warmEgypt(int width,int height){
        const double t=game.movieTime;
        if(t<.1)return;
        warmLandscape(width,height);
        const bool talk=game.stage==5 && game.profile.progress()<2 || game.profile.assist && game.stage==6 && game.profile.progress()<3 ||
                        game.profile.assist && game.stage==9 && game.profile.progress()<6 || game.cannonChallenge() && !game.deckReplay || game.powerDay() || game.stage==Game::pirateStage && !game.deckReplay || game.stage==4 && !game.profile.mapUnlocked;
        if(talk && t>=.22 && t<.46){
            if(t<.27)prepareActor(daveArrive,daveZoom);
            else if(t<.32)prepareActor(daveIdle,daveZoom);
            else if(t<.37)prepareActor(pennyArrive,pennyZoom);
            else if(t<.42)prepareActor(daveMedium,daveZoom);
            else prepareActor(daveLongTalk,daveZoom);
        }
        if(!game.noPackets() && t>=.48){
            int i=int((t-.48)*26);
            if(i<game.seedChoices()*4)packetImage(game.seedAt(i/4),i%4,game.seedChoices()>12);
            if(t>1.56 && t<1.62)art[choicePanel].scale(*pictures.try_emplace(choicePanel,choicePanel).first->second.image,
                int(std::round(557*viewport.scale)),int(std::round(585*viewport.scale)));
        }
    }
    void compose(int width,int height) {
        if(outgoingMenu && (game.scene!=Scene::intro || game.movieTime>=.4 ||
           outgoingMenu->width!=width || outgoingMenu->height!=height))outgoingMenu.reset();
        framebuffer.resize(width,height);
        Graphics g(framebuffer.bitmap.get());
        quality(g);
        Layout layout(width,height);
        viewport=layout;
        if(!game.inWorlds() && (game.profile.mapUnlocked || game.stage>=4))
            prepareAtlas(width,height);
        if(game.scene==Scene::splash) {
            // Warm one landscape per splash tick so Play doesn't stall on PNG decoding.
            constexpr int order[]={lawnBare,lawn1,lawn3,lawn5,egyptBase};
            for(int id:order)if(!fields.contains(id)){fieldSurface(id,width,height);break;}
            g.Clear(Color::Black);int id=splashProfiles[std::size(splashProfiles)-1][2];
            for(auto& p:splashProfiles)if(width<=p[0] && height<=p[1]){id=p[2];break;}
            auto im=get(id);int w=im->GetWidth(),h=im->GetHeight();
            drawImage(g,id,float((width-w)/2),float(std::max(0,(int(height*.45)-h)/2)),float(w),float(h));return;
        }
        float margin=std::min(layout.x,278*layout.scale);
        actorClip={std::max(0L,std::lround(layout.x-margin)),std::max(0L,std::lround(layout.y)),
                   std::min(long(width),std::lround(width-layout.x+margin)),std::min(long(height),std::lround(height-layout.y))};
        bool menu=game.scene==Scene::album || game.scene==Scene::title || game.scene==Scene::service || game.scene==Scene::days || game.scene==Scene::settings ||
                  game.scene==Scene::resetPick || game.scene==Scene::resetConfirm || game.scene==Scene::resetLoss ||
                  game.scene==Scene::players || game.scene==Scene::rename || game.scene==Scene::controls;
        int id=menu?titleImage:game.scene==Scene::tutorialPrompt?lawnBare:game.readingNote()?(game.pirateDay()?pirateLetter:noteEgypt):game.scene==Scene::reward?awardBackdrop:lawnImageId();
        position(g,layout);
        if(game.inWorlds()){worldScreen(g);return;}
        if(game.inMovie()){
            cinema(g,width,height);
            if(game.scene==Scene::loading && game.egypt())warmEgypt(width,height);
            return;
        }
        if(menu){
            if(!dialogueFrames.empty())dialogueFrames.clear();
            for(int field:{lawnBare,lawn1,lawn3,lawn5,egyptBase})fieldSurface(field,width,height);
            for(int image:{hudSun,hudBack,packetReady,packetPea,packetFlower,packetNut,packetMine,shovelIcon,
                          lessonArrow,pauseIcon,flagPole,waveFlag,waveHead,waveTrack,waveFill,priceTab,
                          introLogo,peaImage,walkerShadow,plantShadow,hudCoinBack,hudCoinAdd,speechBubble})get(image);
        }
        if(game.scene!=Scene::story || game.egypt())storyCached=false;
        if(storyCached && storyLawn.width==width && storyLawn.height==height)
            std::memcpy(framebuffer.bits,storyLawn.bits,size_t(width)*height*4);
        else {
            background(backdrop,width,height,id,layout);
            if(game.scene==Scene::pyramidHall){
                drawPyramid(g);
                auto list=buttons();
                for(size_t i=0;i<list.size();++i)pyramidButton(list[i],int(i));
                return;
            }
            std::memcpy(framebuffer.bits,backdrop.bits,size_t(width)*height*4);
            if(!menu && rolling())revealSod(width,height);
            if(game.preview() || game.inspecting() || game.scene==Scene::chooser)approach(g,width,height);
            else if(!menu && game.scene!=Scene::reward && game.scene!=Scene::tutorialPrompt &&
                    !(game.scene==Scene::story && game.egypt()))lawn(g);
            // Egypt has no live lawn under dialogue. Its static image is
            // already cached in backdrop, so avoid a second fullscreen copy.
            if(game.scene==Scene::story && !game.egypt()){
                storyLawn.resize(width,height);
                std::memcpy(storyLawn.bits,framebuffer.bits,size_t(width)*height*4);storyCached=true;
            }
        }
        switch(game.scene) {
        case Scene::title:break;
        case Scene::service:serviceWindow(g);break;
        case Scene::tutorialPrompt:
            wood(g,{198,150,628,430});
            fit(g,tutorialBoard,{259,264,506,265});
            label(g,askTutorial,{250,165,524,110},38,Color(255,255,222,150),true,StringAlignmentCenter,true);break;
        case Scene::chooser:
            drawChooser();
            if(canPractice() && !game.presentingChoices()){
                auto list=buttons();button(g,list.back(),int(list.size())-1);
            }
            if(failedSave)label(g,L"Progress could not be saved.",{274,716,476,36},18,Color(255,255,217,122));
            return;
        case Scene::days:shade(g);card(g,{212,161,600,game.canVisitEgypt()?490.f:447.f});title(g,L"Tutorial replays",{238,179,548,65},42);
            label(g,name()+L"'s House",{238,240,548,29},19,Color(255,235,220,184));break;
        case Scene::resetPick:
            shade(g);card(g,{246,120,532,470});title(g,L"Reset Progress",{270,136,484,58},37);
            label(g,L"Which player should start over?",{268,190,488,37},22);
            if(resetFailed)label(g,L"Could not reset progress. Please try again.",{260,449,504,38},19,Color(255,255,187,115));
            break;
        case Scene::resetConfirm:
            shade(g,177);card(g,{208,177,608,397});
            title(g,L"Reset Progress",{232,195,560,58},38);
            label(g,std::to_wstring(resetSlot+1)+L".  "+players.names[resetSlot],{235,250,554,48},26,Color(255,255,223,125));
            label(g,L"You are about to let the zombies eat your brains!!! Are you sure you would like to continue?",
                  {245,297,534,139},26,Color::White,true,StringAlignmentCenter,true);
            break;
        case Scene::resetLoss:
            if(resetAge<resetFade){
                // The loss scream lasts 88,997 samples at 32 kHz.
                float t=float(resetAge),u=std::min(1.f,t/.38f);
                float scale=1+2.7f*std::pow(u-1,3.f)+1.7f*std::pow(u-1,2.f);
                shade(g,180);
                fit(g,lostBrain,{512-184*scale,341-115*scale+4*std::sin(5*t),368*scale,230*scale});
                if(t>.21f)outlined(g,L"The zombies ate your brains!",{70,467,884,106},52,Color(255,255,223,120));
                if(t>2.4f)shade(g,int(255*std::clamp((t-2.4f)/.4f,0.f,1.f)));
                return;
            }
            [[fallthrough]];
        case Scene::settings:shade(g);card(g,{274,72,476,album.songs.empty()?540.f:604.f});title(g,L"Options",{300,89,424,69},42);break;
        case Scene::album:{
            shade(g);card(g,{169,60,686,642});title(g,L"Soundtrack",{259,76,506,66},43);
            auto& song=album.songs[album.current];
            panel(g,{211,152,602,111},Color(255,46,41,33),Color(255,54,47,39),Color(255,130,100,68),14,3);
            SolidBrush vinyl(Color(255,23,24,23)),gold(Color(255,244,196,54));
            g.FillEllipse(&vinyl,223,161,92,92);
            Pen groove(Color(255,65,65,59),1.4f);
            for(int d:{4,10,16})g.DrawEllipse(&groove,223+d,161+d,92-2*d,92-2*d);
            fit(g,packetFlower,{243,181,52,52});
            label(g,song.group,{330,162,436,29},18,Color(255,255,219,134),true,StringAlignmentNear);
            label(g,album.failed?L"Unable to play this recording":song.title,{330,190,465,38},26,Color::White,true,StringAlignmentNear);
            double elapsed=album.audio.elapsed();
            g.FillRectangle(&vinyl,330,237,370,7);
            if(album.audio.length>0)g.FillRectangle(&gold,330,237,int(elapsed*370/album.audio.length),7);
            label(g,Album::stamp(int(elapsed)),{710,222,86,33},19);
            label(g,std::to_wstring(album.page+1)+L"  /  "+std::to_wstring(album.pages()),{373,535,278,50},24);
            break;}
        case Scene::controls:{
            shade(g);card(g,{220,158,584,452});title(g,L"Controls",{245,179,534,62},40);
            const wchar_t* binds[][2]={{L"1 - 9  /  Q",L"Select a packet or the shovel"},{L"WASD / Arrows",L"Move on the lawn. Enter or X to plant."},
                {L"C / E",L"Collect a pickup or select Plant Food"},{L"F / Space",L"Change speed or pause"},{L"Esc",L"Cancel a selection or go back"},
                {L"B / Enter",L"Offer and buy Plant Food with Assist"}};
            for(int i=0;i<int(std::size(binds));++i){label(g,binds[i][0],{249,261.f+i*47,153,40},19,Color(255,255,226,143),true,StringAlignmentNear);
                label(g,binds[i][1],{406,261.f+i*47,370,40},17,Color::White,false,StringAlignmentNear);}
            break;}
        case Scene::players:shade(g);card(g,{259,151,506,436});title(g,L"Choose player",{284,168,456,66},39);break;
        case Scene::rename:
            if(welcome){
                shade(g);wood(g,{231,194,562,339});
                title(g,L"Welcome!",{266,211,492,66},51);
                label(g,L"Enter your name",{259,280,506,48},30,Color(255,255,242,187));
                drawImage(g,nameField,325,342,374,64);
                label(g,editName+(int(game.time*2)%2?L"|":L""),{339,345,346,56},31,Color(255,64,46,35));break;
            }
            shade(g);card(g,{262,202,500,352});title(g,L"Rename player",{286,222,452,66},37);
            label(g,L"Type a name for this garden.",{290,289,444,43},19,Color(255,245,232,197),false);
            drawImage(g,nameField,325,348,374,62);
            label(g,editName+(int(game.time*2)%2?L"|":L""),{339,351,346,55},24,Color(255,64,46,35));break;
        case Scene::pickup:if(!game.paused){if(!game.pyramidDay())drawPrize(g);break;}[[fallthrough]];
        case Scene::lawn:if(game.paused && game.leavePyramid){
                shade(g);card(g,{225,201,574,354});title(g,doomTextLeaveGameHeader,{237,221,550,75},38);
                label(g,doomTextLeaveGame,{256,295,512,127},25,Color::White,true,StringAlignmentCenter,true);
            }else if(game.paused){shade(g);card(g,{318,158,388,game.stage<4 && !game.canVisitEgypt()?458.f:399.f});title(g,L"Paused",{337,182,350,72},45);}break;
        case Scene::lost:shade(g,173);card(g,{243,223,538,339});if(game.shootingGallery()){
                label(g,cannonText[2],{257,233,509,100},24,Color::White,true,StringAlignmentCenter,true);
                label(g,L"Score: "+std::to_wstring(game.galleryScore)+L" / "+std::to_wstring(game.course().target),{255,337,514,44},28);
            }else if(game.lostPlant){
                label(g,protectText[4],{255,229,514,95},23,Color::White,true,StringAlignmentCenter,true);
            }else{
                title(g,L"The zombies got through!",{259,244,506,80},34);
                if(!game.protectDay())fit(g,lostBrain,{391,52,242,157});
            }
            if(!game.shootingGallery())label(g,game.egypt()?game.levelName():L"Try another defense on Day "+std::to_wstring(game.stage+1)+L".",{265,320,494,39},20,Color::White,false);break;
        case Scene::reward:{
            if(game.readingNote()){narrator(g);break;}
            bool unlocked=game.afterTrophy && (game.stage==Game::trialFor(int(Kind::three)) || game.stage==Game::trialFor(int(Kind::kernel)));
            if(unlocked){
                const auto message=game.stage==Game::trialFor(int(Kind::three))?L"Unlocked Threepeater!":L"Unlocked Kernel-pult and Melon-pult!";
                outlined(g,message,{127,128,770,37},30,Color(255,255,227,126));
            }
            if(game.clearKeyAward && game.stage!=6){
                float y=unlocked?162.f:149.f;
                fit(g,mapIconKeyEgypt,{404,y,34,34});
                outlined(g,L"+1 Egyptian Key",{433,y,183,34},25,Color::White);
            }
            if(game.starReward() || game.cannonChallenge()){overlay(game.failedStar()?emptyStar:starPickup,{204,340,181,181});break;}
            if(game.bagPrize()){overlay(moneyBag,{217,363,148,148});break;}
            if(game.beltDay()){overlay(game.seaFinale()?seaActivator:pyramidActivator,{201,335,187,187});break;}
            if(game.stage==6 || game.stage==7){overlay(game.stage==6?egyptKeyReward:powerJar,{217,363,148,148});break;}
            if(game.pirateDay()){
                constexpr int rewards[]={kernelIdle,snapIdle,spikeIdle,0,cocoIdle,0,beanIdle,threeIdle,0,0};
                actor(rewards[game.pirateIndex()],game.rewardAge,288,game.pirateIndex()==2?452:493,false,1.40);
                break;
            }
            if(game.stage==12){actor(twinIdle,game.rewardAge,288,523,false,2.35);break;}
            if(game.memoryDay()){actor(choyIdle,game.rewardAge,288,523,false,2.35);break;}
            if(game.powerDay()){actor(icePlantIdle,game.rewardAge,288,527,false,2.93);break;}
            if(game.stage==5){actor(cabbageRest(game.rewardAge),game.rewardAge,288,469,false,1.28);break;}
            if(game.stage==4){overlay(mapGadget,{217,374,148,148});break;}
            static constexpr int plants[]={flowerIdle,nutIdle,mineReady};
            actor(plants[game.stage],game.rewardAge,288,469,false,1.28);break;}
        case Scene::story:{
            if(game.egypt()){
                auto& line=game.egyptLine();
                float left=-fieldShift();
                double t=game.storyTime,delay=game.lineDelay();
                auto character=[&](int who,int idle,int enter,int pose,double length,double x,double foot,double zoom){
                    if(!(line.visible & who))return;
                    bool arriving=(line.entering & who) && t<delay;
                    bool talking=who==line.speaker && t>=delay && t<delay+length;
                    int id=arriving?enter:talking?pose:idle;
                    double phase=arriving?t:talking?t-delay:std::max(0.,t-(who==line.speaker?delay+length:0.));
                    actor(id,phase,x,foot,false,zoom,true,false,&dialogueFrames[id]);
                };
                constexpr int talks[]={daveIdle,daveTalk,daveMedium,daveLongTalk,daveShout};
                constexpr double spans[]={0,daveTalkDuration,daveMediumDuration,daveLongTalkDuration,daveShoutDuration};
                character(1,daveIdle,daveArrive,talks[line.pose],spans[line.pose],left+141,1062,daveZoom);
                bool longCar=line.pose>=3;
                character(2,pennyIdle,pennyArrive,longCar?pennyLongTalk:pennyTalk,
                          longCar?pennyLongTalkDuration:pennyTalkDuration,1024-left-72,808,pennyZoom);
                if(t>=delay)speech(line.speaker==2,left);
                break;
            }
            bool penny=game.lines==6 || game.lines==7;
            static constexpr int poses[]={daveTalk,daveMedium,daveTaco,daveEat,daveShout,daveLongTalk,daveIdle,daveIdle,daveMedium};
            int id=poses[game.lines];
            float left=-fieldShift();
            double t=game.storyTime;
            if(game.lines==0 && t<daveArriveDuration)id=daveArrive;
            if(game.lines==2){
                if(t<daveShowDuration)id=daveShow;
                else if((t-=daveShowDuration)>=daveTacoDuration){id=daveHold;t-=daveTacoDuration;}
            }
            if(game.lines==3 && t>=daveEatDuration){id=daveIdle;t-=daveEatDuration;}
            if(game.lines==4 && t>=daveShoutDuration){id=daveIdle;t-=daveShoutDuration;}
            if(game.storyTime>.3){
                // Give the next speaker the entire preceding line to prepare the entrance.
                constexpr int nextDave[]={daveMedium,daveShow,daveEat,daveShout,daveLongTalk,daveIdle,0,daveMedium,0};
                if(nextDave[game.lines])prepareActor(nextDave[game.lines],daveZoom);
                if(game.lines==4)prepareActor(pennyArrive,pennyZoom);
                if(game.lines==5)prepareActor(pennyTalk,pennyZoom);
                if(game.lines==6)prepareActor(pennyLongTalk,pennyZoom);
                if(game.lines==8)prepareActor(timeTunnel,tunnelZoom());
            }
            actor(id,t,left+141,1062,false,daveZoom,true,false,&dialogueFrames[id]);
            if(game.lines>=5 && game.pennyTime>=0){
                int car=game.pennyTime<pennyArriveDuration?pennyArrive:
                        game.lines==6?pennyTalk:game.lines==7?pennyLongTalk:pennyIdle;
                actor(car,car==pennyArrive?game.pennyTime:game.storyTime,1024-left-72,808,false,pennyZoom,true,false,&dialogueFrames[car]);
            }
            if((game.lines==0 && game.storyTime<1.45) || (game.lines==3 && game.storyTime<tacoBiteTime+.92))break;
            speech(penny,left);break;}
        default:break;
        }
        auto list=buttons();for(size_t i=0;i<list.size();++i)button(g,list[i],int(i));
        if(failedSave)label(g,L"Progress could not be saved.",{274,716,476,36},18,Color(255,255,217,122));
        if(game.scene==Scene::resetLoss)shade(g,int(255*(resetEnd-resetAge)/(resetEnd-resetFade)));
    }
};


static void paintFrame(View& view,HDC dc,int width,int height,HWND window=nullptr) {
#ifdef PVZ_JOINED
    if(view.game.scene==Scene::universe){
        view.viewport=Layout(width,height);
        view.universe(window,width,height);
        return;
    }
#endif
    auto& target=view.framebuffer;
    view.spriteCache.beginFrame(view.animating());
    view.compose(width,height);
    view.spriteCache.endFrame();
    BitBlt(dc,0,0,width,height,target.dc,0,0,SRCCOPY);
    GdiFlush(); // Finish reading the DIB before the next frame writes its pixels.
}

LRESULT CALLBACK windowProc(HWND window, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        auto create = reinterpret_cast<CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(create->lpCreateParams));
    }
    auto view = reinterpret_cast<View*>(GetWindowLongPtrW(window,GWLP_USERDATA));
    if (!view) return DefWindowProcW(window,msg,wp,lp);
    RECT rect{};
    GetClientRect(window,&rect);
    switch(msg) {
    case WM_CREATE:
#ifndef PORT_TEST
        view->sound.init(window);
#endif
        return 0;
    case WM_ERASEBKGND: return 1;
    case WM_SIZE:
        view->last=Clock::now();InvalidateRect(window,nullptr,FALSE);return 0;
    case WM_KILLFOCUS:
        if(view->beforePractice)view->leavePractice();
        else if(view->game.scene==Scene::lawn){view->game.paused=true;view->game.holding=false;view->game.selected=Kind::none;}
        view->down=false;view->drag=false;view->pressed.reset();view->sync();
        InvalidateRect(window,nullptr,FALSE);return 0;
    case WM_CAPTURECHANGED:
        view->atlas.pressed=View::nothing;view->atlas.moving=false;
#ifdef PVZ_JOINED
        view->selector.drag=0;
#endif
        view->down=false;view->drag=false;view->pressed.reset();return 0;
    case WM_RBUTTONDOWN: view->game.cancelTool();
        if(!view->animating())InvalidateRect(window,nullptr,FALSE);
        return 0;
    case WM_MOUSEWHEEL:{
        if(view->game.inWorlds() && view->book.visible){
            view->bookKey(GET_WHEEL_DELTA_WPARAM(wp)<0?VK_RIGHT:VK_LEFT);
            return 0;
        }
#ifdef PVZ_JOINED
        if(view->game.scene==Scene::universe){
            view->worldKey(GET_WHEEL_DELTA_WPARAM(wp)<0?VK_NEXT:VK_PRIOR);
            return 0;
        }
#endif
        POINT pt{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
        ScreenToClient(window,&pt);
        auto pos=view->viewport.point(pt.x,pt.y);
        view->changeZoom(GET_WHEEL_DELTA_WPARAM(wp)<0,pos.X,pos.Y);
        return 0;
    }
    case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_MOUSEMOVE: {
        if(!rect.right || !rect.bottom)return 0;
        view->viewport=Layout(rect.right,rect.bottom);
        auto p=view->viewport.point(GET_X_LPARAM(lp),GET_Y_LPARAM(lp));
        if(msg==WM_LBUTTONDOWN){SetCapture(window);view->pointerDown(p.X,p.Y);}
        else if(msg==WM_LBUTTONUP){view->pointerUp(p.X,p.Y);if(GetCapture()==window)ReleaseCapture();}
        else {
            bool repaint=view->keyboard;
            if(view->game.inWorlds())view->worldMove(p.X,p.Y);
            if(view->game.holding)view->powerDrag(p.X,p.Y);
            if(view->game.scene!=Scene::lawn || view->game.paused)
                for(const auto& b:view->buttons())
                    if(b.enabled && b.box.Contains(p.X,p.Y)!=b.box.Contains(view->mouseX,view->mouseY))repaint=true;
            view->mouseX=p.X;view->mouseY=p.Y;view->keyboard=false;
            if(!repaint)return 0;
        }
        // A click and its WM_CHAR can otherwise add several full draws
        // between two scheduled combat frames. Idle menus still paint immediately.
        if(!view->animating())InvalidateRect(window,nullptr,FALSE);
        return 0;
    }
    case WM_KEYDOWN:
        if(!(lp & (1u<<30)) || (wp>=VK_LEFT && wp<=VK_DOWN))view->key(wp);
        if(!view->animating())InvalidateRect(window,nullptr,FALSE);
        return 0;
    case WM_CHAR: view->character(wchar_t(wp));
        if(view->game.scene==Scene::rename)InvalidateRect(window,nullptr,FALSE);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps{}; HDC dc = BeginPaint(window,&ps);
        if(rect.right>0 && rect.bottom>0)paintFrame(*view,dc,rect.right,rect.bottom,window);
        EndPaint(window,&ps); return 0;
    }
    case WM_DESTROY: view->sync();PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(window,msg,wp,lp);
}

HWND createWindow(HINSTANCE instance, View& view) {
    WNDCLASSW wc{};
    wc.lpfnWndProc=windowProc; wc.hInstance=instance; wc.lpszClassName=L"PvZ2WindowsTutorial";
    wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(1)); wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    if (!RegisterClassW(&wc)) return nullptr;
    // Let GDI+ resolve punctuation missing from Dave's font before the
    // first animation starts. Day 2 uses an ellipsis in the second line.
    {
        Bitmap sample(64,64,PixelFormat32bppPARGB);
        Graphics text(&sample);SolidBrush ink(Color::Black);
        text.DrawString(L"\u2026",1,&view.daveDialogue,PointF(0,0),&ink);
    }
    RECT work{}; SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
    int height=std::min(768,std::max(300,int((work.bottom-work.top)*0.84)));
    int width=std::min(height*16/9,std::max(400,int((work.right-work.left)*0.9)));
    RECT size{0,0,width,width*9/16}; AdjustWindowRect(&size,WS_OVERLAPPEDWINDOW,FALSE);
    return CreateWindowExW(0,wc.lpszClassName,L"Plants vs. Zombies 2  |  Player's House",
        WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,size.right-size.left,size.bottom-size.top,
        nullptr,nullptr,instance,&view);
}

static int runGame(HWND window,View& view) {
    auto raw=CreateWaitableTimerExW(nullptr,nullptr,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                    TIMER_MODIFY_STATE|SYNCHRONIZE);
    if(!raw)raw=CreateWaitableTimerW(nullptr,FALSE,nullptr);
    std::unique_ptr<void,decltype(&CloseHandle)> timer(raw,CloseHandle);
    Clock::time_point next{};
    int previousRate=-1;
    for(;;) {
        MSG msg{};
        for(int n=0;n<64 && PeekMessageW(&msg,nullptr,0,0,PM_REMOVE);++n){
            if(msg.message==WM_QUIT)return int(msg.wParam);
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        auto& g=view.game;
#ifdef PVZ_JOINED
        if(view.destination!=View::homeCampaign){
            int destination=std::exchange(view.destination,View::homeCampaign);
            try {
                view.saveProfile();
                adventure::Host host{
                    [&](const std::string& id){view.recordBattle(id);},
                    [&](bool on){view.sound.mapPlayback(g,on);},
                    [&](int world){
                        view.atlas.tab=world-1;
                        g.profile.adventure.lastWorld=world;
                        view.saveProfile();
                    },
                    g.profile.gardenUpgrades,view.wallet(),
                    [&](int award,int thirds,unsigned seed){return view.updateWallet(award,thirds,seed);},
                    g.profile.assist,[&](int delta,adventure::Wallet& bank){return view.assistTransaction(delta,bank);},
                    [&](const std::string& day,const adventure::PinataPrize& p,adventure::Wallet& bank,adventure::PrizeBook& book){
                        bool awarded=view.grantPrize(day,p,bank);
                        book=g.profile.adventure.pinatas;
                        return awarded;
                    },
                    [&,expected=g.profile.adventure.zones](const adventure::ZoneBook& zones,int delta,adventure::Wallet& bank) mutable {
                        // Intermediate wallet saves can refresh this window's profile while the active board is older.
                        if(expected!=view.saved.adventure.zones||!view.saveZones(zones,delta,bank))return false;
                        expected=zones;return true;
                    }
                };
                bool running=adventure::visit(window,g.profile.adventure,std::move(host),
                                              g.profile.music,g.profile.effects,destination,false);
                view.saveProfile();
                if(!running)return 0;
            }catch(const std::exception& e){
                MessageBoxA(window,e.what(),"World map - Check your content folder",MB_ICONERROR);
            }
            previousRate=-1;view.last=Clock::now();view.sync();
            InvalidateRect(window,nullptr,FALSE);
            continue;
        }
#endif
        bool animate=view.animating();
        int rate=g.scene==Scene::album && animate?15:IsIconic(window)?0:animate?60:g.scene==Scene::splash?10:g.scene==Scene::rename?2:view.failedSave?1:0;
        auto now=Clock::now();
        if(rate!=previousRate) {
            // Round to the nearest simulation tick. Sub-millisecond timer jitter should
            // not alternate between a repeated pose and a two-tick catch-up.
            view.last=now;view.accumulator=1./120;next=now;previousRate=rate;
        }
        if(!rate){
            MsgWaitForMultipleObjectsEx(0,nullptr,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);continue;
        }
        auto period=std::chrono::nanoseconds(1'000'000'000/rate);
        if(now>=next) {
            auto previous=g.scene;bool failed=view.failedSave;
            // Use the scheduled time rather than wake-up jitter. A late wakeup
            // must not skip a tick and then repeat its pose at the next deadline.
            if(now-next>=period)next=now;
            view.step(std::max(next,view.last));
            if(animate || previous!=g.scene || g.scene==Scene::splash || g.scene==Scene::rename || failed!=view.failedSave) {
                InvalidateRect(window,nullptr,FALSE);UpdateWindow(window);
            }
            next+=period;
            auto after=Clock::now();
            // Recover a small overrun in the next interval. Rebase after a longer
            // stall so a temporarily busy desktop cannot create a backlog of paints.
            if(after-next>=period)next=after;
            continue;
        }
        LARGE_INTEGER due{};
        due.QuadPart=-std::max<LONGLONG>(1,std::chrono::duration_cast<std::chrono::nanoseconds>(next-now).count()/100);
        if(raw && SetWaitableTimer(raw,&due,0,nullptr,nullptr,FALSE))
            MsgWaitForMultipleObjectsEx(1,&raw,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        else
            MsgWaitForMultipleObjectsEx(0,nullptr,DWORD(std::chrono::ceil<std::chrono::milliseconds>(next-now).count()),
                                        QS_ALLINPUT,MWMO_INPUTAVAILABLE);
    }
}

#ifdef PVZ_JOINED
static void campaignChecks(HINSTANCE instance){
    auto expect=[](bool pass,const char* what){if(!pass)throw std::runtime_error(what);};
    std::ofstream log("native-check.txt",std::ios::app);
    View view(std::filesystem::path{});
    auto& game=view.game;
    auto window=createWindow(instance,view);
    expect(window!=nullptr,"Campaign window");
    game.profile.music=game.profile.effects=false;
    view.saved=game.profile;
    auto capture=[&](const wchar_t* name,int width=1366,int height=768){
        view.compose(width,height);
        const CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
        expect(view.framebuffer.bitmap->Save(name,&png)==Ok,"Campaign frame");
    };
    auto click=[&](Action a){
        for(auto& b:view.buttons())if(a==b.action){
            auto x=b.box.X+b.box.Width/2,y=b.box.Y+b.box.Height/2;
            view.pointerDown(x,y);view.pointerUp(x,y);return;
        }
        throw std::runtime_error("Missing title control");
    };
    view.finishSplash();capture(L"campaign-title.png");
    capture(L"campaign-title-compact.png",850,638);
    std::wstring requestedUrl;
    view.captureLink=&requestedUrl;
    click(Action::github);
    expect(requestedUrl==L"https://github.com/DeadHaven-dev/PVZ2_WindowPort"&&game.scene==Scene::title,"Campaign GitHub shortcut");
    view.captureLink=nullptr;
    log<<"GitHub shortcut passed.\n";
    click(Action::changes);expect(game.scene==Scene::service&&view.updatePage==0,"Campaign hammer");
    capture(L"campaign-news.png");click(Action::nextPage);expect(view.updatePage==1,"Campaign older page");
    capture(L"campaign-news-previous.png");
    click(Action::previousPage);expect(view.updatePage==0,"Campaign newest page");click(Action::back);
    click(Action::play);expect(game.scene==Scene::intro,"Opening movie");
    game.movieTime=1.8;capture(L"campaign-intro.png");
    view.key(VK_ESCAPE);expect(game.scene==Scene::tutorialPrompt,"Tutorial prompt");
    capture(L"campaign-question.png");
    view.saved.choice=TutorialChoice::skip;
    click(Action::skip);expect(game.scene==Scene::universe&&game.available(4)&&!game.available(5),"Skip to Worlds");
    view.key(VK_ESCAPE);expect(game.scene==Scene::title,"Return to title");
    click(Action::play);expect(game.scene==Scene::universe,"Return after skipping");
    view.key(VK_ESCAPE);game.profile.choice=TutorialChoice::undecided;view.saved=game.profile;
    click(Action::play);view.key(VK_ESCAPE);view.saved.choice=TutorialChoice::play;
    click(Action::through);expect(game.scene==Scene::lawn&&game.stage==0,"Tutorial start");
    view.key(VK_SPACE);capture(L"campaign-paused.png");
    view.saved.choice=TutorialChoice::skip;
    click(Action::skip);expect(game.scene==Scene::universe&&!game.paused,"Pause skip");
    view.key(VK_ESCAPE);
    game.profile.choice=TutorialChoice::play;
    game.profile.cleared=4;game.profile.mapUnlocked=true;
    view.saved=game.profile;
    for(int i=0;i<4;++i){
        game.start(i);expect(game.scene==Scene::lawn&&game.stage==i,"Campaign tutorial");
        capture((L"campaign-lawn-"+std::to_wstring(i+1)+L".png").c_str());
    }
    {
        constexpr auto mine=Kind::mine;
        constexpr int i=int(mine);
        const int cost=Game::seed(i).cost;
        view.key('4');expect(game.selected==Kind::none,"Preselection during countdown");
        game.time=Game::openingEnd+1;
        game.sun=cost-1;
        view.key('4');expect(game.selected==Kind::none,"Unaffordable preselection");
        game.sun=cost;
        view.key('4');expect(game.selected==mine && !game.ready(mine),"Keyboard preselection");
        view.key(VK_ESCAPE);expect(!game.paused && game.selected==Kind::none,"Cancel preselection");
        auto box=view.seedBox(game.packetSlot(i));
        auto target=view.onScreen(Game::cx(18),Game::cy(18));
        view.pointerDown(box.X+40,box.Y+30);view.pointerUp(target.X,target.Y);
        expect(game.selected==mine && game.sun==cost && !game.count(mine),"Early drag consumed selection");
        game.cooldown[i]=2./60;
        game.tick(1./60);view.cursorTile=18;view.key(VK_RETURN);
        expect(game.selected==mine && !game.count(mine) && game.sun==cost,"Planted one frame early");
        game.tick(1./60);
        expect(game.ready(mine) && game.selected==mine && !game.count(mine),"Preselection auto-planted");
        view.key(VK_RETURN);
        expect(game.plants[18].kind==mine && game.selected==Kind::none && !game.sun && !game.ready(mine),"Manual placement after recharge");
        game.start(1);game.time=Game::openingEnd+1;game.sun=500;game.cooldown[0]=2;
        view.key('1');expect(game.selected==Kind::none,"Preselection bypassed Sunflower lesson");
        log<<"Seed preselection, cancellation, drag, lesson and exact recharge passed.\n";
    }
    game.goHome();click(Action::play);expect(game.scene==Scene::universe,"Returning player Worlds");
    game.time+=1;capture(L"campaign-worlds.png");
    auto tap=[&](RectF box){
        float x=box.X+box.Width/2,y=box.Y+box.Height/2;
        view.pointerDown(x,y);view.pointerUp(x,y);
    };
    auto visit=[&](int world,Scene scene){
        expect(view.destination==world,"Wrong world selected");
        auto saved=game.profile;
        expect(adventure::visit(window,game.profile.adventure,{},false,false,world,true),"Return from battle map");
        expect(GetWindowLongPtrW(window,GWLP_USERDATA)==(LONG_PTR)&view &&
               GetWindowLongPtrW(window,GWLP_WNDPROC)==(LONG_PTR)windowProc &&
               game.profile==saved && game.scene==scene,"Campaign restoration");
        view.destination=View::homeCampaign;
    };
    view.key(VK_ESCAPE);click(Action::settings);click(Action::days);
    capture(L"campaign-replays.png");click(Action::lawnPractice);visit(0,Scene::days);
    click(Action::back);click(Action::back);click(Action::play);
    game.time+=1;capture(L"campaign-worlds-first-compact.png",850,638);
    tap({500,609,24,24});expect(view.selector.preview==1,"World review opens");
    capture(L"campaign-worlds-review.png");
    view.key(VK_ESCAPE);expect(!view.selector.preview&&game.scene==Scene::universe,"World review closes");
    view.pointerDown(512,350);view.worldMove(212,350);view.pointerUp(212,350);
    game.time+=1;expect(view.atlas.tab==1,"Drag to Pirate Seas");
    auto direct=[&](int index){
        if(view.atlas.tab!=index){
            tap({500.f+(index-5)*33,692,24,24});game.time+=1;
            expect(view.atlas.tab==index,"Dot selects world");
        }
        tap(view.islandBox(index));
        expect(view.destination==index+1 && view.atlas.tab==index && game.scene==Scene::universe &&
               game.profile.adventure.lastWorld==index+1,"Adventure island must open its 13.6.3 map");
        visit(index+1,Scene::universe);
    };
    direct(0);direct(1);
    expect(!game.profile.pirateUnlocked,"Opening Adventure changed a story gate");
    view.key(VK_LEFT);view.key(VK_RETURN);visit(1,Scene::universe);
    game.time+=1;capture(L"campaign-worlds-return.png");
    for(int i=0;i<2;++i){
        auto card=view.islandBox(i);
        expect(view.worldHit(card.X+card.Width/2,661)==View::nothing,"Unexpected button below Adventure counter");
    }
    view.key('C');expect(game.scene==Scene::map && view.atlas.world==0,"Egypt story shortcut");
    capture(L"campaign-egypt.png");tap(view.adventureBox());visit(1,Scene::map);
    view.key(VK_ESCAPE);
    view.key(VK_RIGHT);view.key('C');expect(game.scene==Scene::worldPreview,"Pirate story shortcut");
    capture(L"campaign-pirate-preview.png");
    tap(view.previewAdventure());visit(2,Scene::worldPreview);
    tap(view.inspectBox());expect(game.scene==Scene::map && view.atlas.world==1,"Pirate map");
    capture(L"campaign-pirates.png");tap(view.adventureBox());visit(2,Scene::map);
    view.key(VK_ESCAPE);
    for(int i=2;i<View::worldCount;++i){
        tap(view.pageBox(1));game.time+=1;
        expect(view.atlas.tab==i,"Island paging");
        if(i==4){capture(L"campaign-worlds-middle.png");capture(L"campaign-worlds-compact.png",850,638);}
        if(i==8)capture(L"campaign-worlds-last.png");
        direct(i);
    }
    view.key(VK_ESCAPE);click(Action::play);
    expect(view.atlas.tab==10,"Remember last world");
    view.key(VK_RIGHT);expect(view.atlas.tab==0,"Keyboard wrap to Egypt");
    view.key(VK_PRIOR);expect(view.atlas.tab==10,"Previous page wrap");
    view.key(VK_NEXT);expect(view.atlas.tab==0,"Next page wrap");
    view.key('C');expect(game.scene==Scene::map && view.atlas.world==0,"Classic keyboard shortcut");
    tap(view.tabRect(3));expect(view.destination==6,"Far Future shortcut");
    view.destination=View::homeCampaign;
    view.key(VK_ESCAPE);expect(game.scene==Scene::title,"One exit to title");
    // Use only isolated fixtures. No --test code reads or rewrites a live garden.
    auto scratch=std::filesystem::temp_directory_path()/("pvz2-atlas-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
    auto original=adventure::oldProgressFile(scratch,0),second=adventure::oldProgressFile(scratch,1);
    {
        auto fresh=scratch/"fresh.dat";
        expect(replaceSave(original,"skip-tutorial\negypt4\nPVZ2-W1 350 11 47 1\nPVZ2-P1 egypt4 5000 peashooter 3\n"),"Standalone wallet fixture");
        view.players=PlayerSlots(fresh);view.save=SaveFile(fresh);view.loadProfile();
        auto concurrent=view.save;
        auto initial=game.profile,other=initial;
        concurrent.importStandalone(original,other.adventure);
        view.importAdventure(scratch);
        expect(game.profile.coins==350&&game.profile.lootTicks==11&&game.profile.rollSeed==47&&
               game.profile.adventure.introPaid&&game.profile.adventure.pinatas.at("egypt4").coins==5000,
               "Import spent wallet without paying its receipt again");
        game.profile.coins=0;view.saveProfile();
        expect(concurrent.write(other,initial)&&!other.coins,"Stale migration restored spent coins");
        expect(replaceSave(original,"egypt4\negypt5\nPVZ2-W1 9900 50 88 0\nPVZ2-P1 egypt4 4500 sunflower 7\nPVZ2-P1 egypt5 200 peashooter 2\n"),"Newer standalone fixture");
        view.loadProfile();view.importAdventure(scratch);view.loadProfile();view.importAdventure(scratch);
        auto& a=game.profile.adventure;
        expect(!game.profile.coins&&game.profile.lootTicks==11&&game.profile.rollSeed==47&&a.introPaid&&
               a.pinatas.size()==2&&a.pinatas.at("egypt4").coins==5000&&a.pinatas.at("egypt5").coins==200&&
               !view.save.pendingImport(),"Reload changed joined wallet or replaced receipts");
        std::filesystem::remove(fresh);
        auto scene=game.scene;game.scene=Scene::rename;
        view.editName.assign(15,L'a');view.replaceName=false;
        view.character(0xd83c);view.character(0xdf31);
        expect(view.editName.size()==15,"Split profile character at name limit");
        view.character(8);view.character(0xd83c);view.character(0xdf31);
        expect(view.editName.size()==16,"Complete profile character at name limit");
        view.character(8);expect(view.editName.size()==14,"Profile backspace split character");
        game.scene=scene;
        log<<"Standalone wallet, historical receipts, stale migration and profile name limits passed.\n";
    }
    expect(replaceSave(original,"tutorial1\ntutorial2\negypt3\npirate7\n"),"Legacy clear fixture");
    expect(replaceSave(second,"tutorial1\n"),"Second garden fixture");
    view.players=PlayerSlots(scratch/"profile.dat");
    view.save=SaveFile(view.players.slot(0));
    expect(replaceSave(view.players.slot(0),"PVZ2-T1 2 0 0 73 0 0 0\n"),"Original save fixture");
    view.loadProfile();view.importAdventure(scratch);
    expect(game.canVisitEgypt() && game.profile.cleared==2 && game.profile.coins==73 &&
           game.profile.adventure.wins.contains("pirate7") && game.profile.egyptCleared==0,"Migrate without claiming story days");
    game.profile.adventure.lastWorld=3;view.saveProfile();
    auto oldCopy=game.profile;
    std::vector<bool> playback;
    adventure::Host fixture{
        [&](const std::string& id){view.recordBattle(id);},
        [&](bool playing){playback.push_back(playing);},
        {},true,view.wallet(),
        [&](int award,int thirds,unsigned seed){return view.updateWallet(award,thirds,seed);}
    };
    expect(adventure::visit(window,game.profile.adventure,fixture,false,false,3,true),"Win in temporary profile");
    expect(playback==std::vector<bool>{true,false,true},"Map audio should hold only during battle");
    auto stale=oldCopy;
    stale.adventure.wins.insert("future1");
    expect(view.save.write(stale,oldCopy),"Second window merge");
    view.loadProfile();
    expect(game.profile.adventure.lastWorld==3 && game.profile.adventure.wins.contains("cowboy1") &&
           game.profile.adventure.wins.contains("future1") && game.profile.adventure.wins.contains("pirate7") &&
           game.profile.coins==123 && game.profile.lootTicks==12 && game.profile.rollSeed && game.canVisitEgypt() && !game.profile.music && !game.profile.effects,"Reload merged profile");
    game.goHome();click(Action::play);game.time+=1;capture(L"campaign-worlds-saved.png");
    view.key(VK_ESCAPE);view.act(Action::slot2);view.importAdventure(scratch);view.saveProfile();
    expect(view.players.active==1 && game.profile.cleared==1 && !game.canVisitEgypt() &&
           game.profile.adventure.wins.size()==1 && game.profile.adventure.lastWorld==1 && !game.profile.coins && !game.profile.lootTicks,"Isolated second garden");
    view.act(Action::slot3);view.importAdventure(scratch);
    expect(!game.profile.cleared && !game.canVisitEgypt() && game.profile.adventure.wins.empty(),"Fresh third garden");
    view.act(Action::slot1);
    expect(game.profile.adventure.wins.contains("cowboy1") && game.profile.coins==123 && game.profile.lootTicks==12,"Restore original garden");
    auto balance=view.wallet();
    expect(!view.assistTransaction(-100,balance),"Disabled Assist accepted debit");
    game.profile.assist=true;view.saveProfile();
    expect(!view.assistTransaction(adventure::introCoins,balance),"Gift paid after a migrated Day 3 clear");
    view.act(Action::slot3);
    game.profile.assist=true;view.saveProfile();
    balance=view.wallet();
    auto staleGift=game.profile;
    expect(view.assistTransaction(adventure::introCoins,balance)&&balance.balance==4000&&balance.introPaid,"Intro coins");
    expect(!view.save.write(staleGift,staleGift,adventure::introCoins),"Duplicated intro payout");
    auto staleBuy=game.profile;
    for(int i=0;i<4;++i)expect(view.assistTransaction(-1000,balance),"Assist purchase");
    expect(!view.save.write(staleBuy,staleBuy,-1000)&&!view.assistTransaction(-800,balance),"Overdraw");
    view.loadProfile();
    expect(!game.profile.coins&&game.profile.adventure.introPaid,"Assist reload");
    auto stalePrize=game.profile;
    adventure::PinataPrize prize{5000,{{"peashooter",10},{"iceburg",10},{"cherry_bomb",5}}};
    expect(view.grantPrize("egypt4",prize,balance)&&balance.balance==5000,"First pinata");
    auto dup=stalePrize;
    dup.adventure.wins.insert("egypt4");
    dup.adventure.pinatas.emplace("egypt4",prize);
    bool awarded=true;
    expect(view.save.write(dup,stalePrize,0,&awarded)&&!awarded&&dup.coins==5000,"Stale prize");
    view.loadProfile();
    expect(game.profile.adventure.pinatas.at("egypt4")==prize&&game.profile.adventure.introPaid&&
           !view.grantPrize("egypt4",prize,balance)&&balance.balance==5000,"Pinata reload");
    auto beforeDuo=game.profile;
    expect(view.grantPrize("egypt6",adventure::PinataPrize{1000},balance)&&balance.balance==6200,"Duo stamp bonus");
    auto staleDuo=beforeDuo;
    staleDuo.adventure.wins.insert("egypt6");
    staleDuo.adventure.pinatas.emplace("egypt6",adventure::PinataPrize{1000});
    expect(view.save.write(staleDuo,beforeDuo,0,&awarded)&&!awarded&&staleDuo.coins==6200,"Stale set bonus");
    view.loadProfile();
    expect(game.profile.adventure.pinatas.at("egypt6").setBonus==200&&game.profile.coins==6200,"Duo reload");
    log<<"Prize receipt, stamp bonus, stale window, replay and profile reload passed.\n";
    view.act(Action::slot1);
    expect(game.profile.coins==123&&game.profile.adventure.pinatas.empty()&&!game.profile.adventure.introPaid&&game.profile.adventure.wins.contains("future1")&&
           !SaveFile(view.players.slot(1)).read().adventure.introPaid,"Assist player isolation");
    log<<"Assist off, one-time coin gift, purchases, stale windows, insufficient coins and profile isolation passed.\n";
    {
        // These three slots and both old standalone saves live under scratch.
        game.profile.adventure.zones[1].depth=7;
        view.saveProfile();
        SaveFile other(view.players.slot(1)),third(view.players.slot(2));
        auto first=game.profile,two=other.read(),three=third.read();
        auto roster=view.players.names;
        click(Action::settings);capture(L"campaign-options.png");
        click(Action::resetProgress);capture(L"campaign-reset-picker.png");
        click(Action::slot2);capture(L"campaign-reset-warning.png");
        view.key(VK_RETURN);
        expect(game.scene==Scene::resetPick && other.read()==two,"Reset confirmation must default to No");
        click(Action::resetNo);
        expect(game.scene==Scene::settings && view.save.read()==first && third.read()==three,"Cancel reset");
        click(Action::resetProgress);click(Action::slot3);
        auto newer=three;newer.coins++;
        expect(third.write(newer,three),"Concurrent reset fixture");
        click(Action::resetYes);
        expect(view.resetFailed && game.scene==Scene::resetPick && third.read()==newer,"Reset over a changed profile");
        click(Action::slot3);click(Action::resetYes);
        expect(game.scene==Scene::resetLoss && view.animating() && !Sound::score(game).id,"Muted reset loss");
        view.key(VK_ESCAPE);view.step(view.last+std::chrono::milliseconds(600));
        capture(L"campaign-reset-loss.png");
        expect(game.scene==Scene::resetLoss && game.profile==first && other.read()==two && view.players.active==0,"Wrong reset slot");
        auto fresh=third.read();
        expect(fresh.resetGeneration==1 && !fresh.coins && fresh.adventure==adventure::Progress{} &&
               fresh.assist && !third.write(newer,three),"Reset prize, Assist and stale writer");
        view.step(view.last+std::chrono::milliseconds(2400));capture(L"campaign-reset-fade.png");
        view.step(view.last+std::chrono::milliseconds(400));
        expect(game.scene==Scene::settings && !view.animating(),"Reset return to options");
        click(Action::resetProgress);view.key(VK_RETURN);view.key(VK_LEFT);view.key(VK_RETURN);
        expect(game.scene==Scene::resetLoss && !game.canVisitEgypt() && game.profile.resetGeneration==1,"Keyboard active reset");
        view.step(view.last+std::chrono::seconds(4));
        view.loadProfile();view.importAdventure(scratch);
        expect(!game.profile.coins && !game.profile.cleared && game.profile.adventure==adventure::Progress{} &&
               !game.profile.music && !game.profile.effects && game.profile.assist && !view.save.write(first,first) &&
               PlayerSlots(view.players.slot(0)).names==roster && other.read()==two && third.read()==fresh,
               "Reset restored old progress or changed another player");
        game.profile.cleared=1;view.saveProfile();view.loadProfile();view.importAdventure(scratch);
        expect(game.profile.cleared==1 && game.profile.resetGeneration==1 && game.profile.adventure.wins.empty(),
               "New game failed to persist after reset");
        log<<"Options reset, cancellation, stale writer, profile isolation, fade and migration guard passed.\n";
    }
    for(auto path:{original,second,view.players.slot(0),view.players.slot(1),view.players.slot(2),scratch/"profile.dat.players"})
        std::filesystem::remove(path);
    std::filesystem::remove(original.parent_path());std::filesystem::remove(scratch);
    log<<"Legacy save import, separate players, battle win, stale save merge, music handoff and reload passed.\n";
    log<<"All 11 Adventure islands opened 13.6.3 maps directly. Adventure counters, story shortcuts, gates, practice lessons, map return, paging and last world passed.\n";
    log<<"Campaign title, hammer, window return, intro, skip at prompt and pause, Play to Worlds, four tutorials, Egypt and Pirate Seas maps. Album tracks "<<view.album.songs.size()<<"\n";
    expect(view.album.songs.size()>=95,"Soundtrack import");
    DestroyWindow(window);log<<"CAMPAIGN PASS\n";
}
#endif

#ifndef PORT_TEST
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR args,int show) {
    SetProcessDPIAware();
    GdiplusStartupInput input; ULONG_PTR token{};
    if (GdiplusStartup(&token,&input,nullptr)!=Ok) return 1;
    int result=1;
#ifdef PVZ_JOINED
    auto initialized=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    bool testing=std::wstring(args)==L"--test";
#endif
    try {
#ifdef PVZ_JOINED
        wchar_t exe[32768];GetModuleFileNameW(nullptr,exe,32768);
        std::filesystem::current_path(std::filesystem::path(exe).parent_path());
        if(testing){
            result=adventure::checks(instance);
            MSG quit{};
            while(PeekMessageW(&quit,nullptr,WM_QUIT,WM_QUIT,PM_REMOVE)){}
            if(!result)campaignChecks(instance);
        }
        else
#endif
        {
        View view;
        HWND window=createWindow(instance,view);
        if (!window) throw std::runtime_error("Could not create game window");
        ShowWindow(window,show);
        result=runGame(window,view);
        }
    } catch (const std::exception& e) {
#ifdef PVZ_JOINED
        if(testing){result=1;std::ofstream("native-check.txt",std::ios::app)<<"FAIL "<<e.what()<<"\n";}
        else
#endif
        MessageBoxA(nullptr,e.what(),"PvZ2 Windows",MB_OK|MB_ICONERROR);
    }
#ifdef PVZ_JOINED
    if(SUCCEEDED(initialized))CoUninitialize();
#endif
    GdiplusShutdown(token);
    return result;
}
#endif
