#pragma once
#include <mmsystem.h>
#include <dsound.h>
#include <filesystem>
#include <fstream>
#include <future>
#include <optional>
#include <span>
#include <sstream>

static bool replaceSave(const std::filesystem::path& path,const std::string& bytes) {
    if(path.empty())return false;
    std::error_code ec;std::filesystem::create_directories(path.parent_path(),ec);
    if(ec)return false;
    auto temp=path;temp+=L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";
    std::ofstream f(temp,std::ios::binary|std::ios::trunc);
    f.write(bytes.data(),bytes.size());f.close();
    if(f && MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return true;
    std::filesystem::remove(temp,ec);return false;
}

class PlayerSlots {
    std::filesystem::path base;
    std::filesystem::path roster() const {auto p=base;p+=L".players";return p;}
public:
    int active=0;
    bool firstVisit=false;
    std::array<std::wstring,3> names={L"Player",L"Player 2",L"Player 3"};
    explicit PlayerSlots(std::filesystem::path file):base(std::move(file)){
        std::error_code ec;
        firstVisit=!base.empty() && !std::filesystem::exists(base,ec) && !std::filesystem::exists(roster(),ec);
        std::ifstream f(roster(),std::ios::binary);std::string line;
        if(!std::getline(f,line) || line.size()!=7 || line.substr(0,6)!="PVZ2P " || line[6]<'0' || line[6]>'2')return;
        int selected=line[6]-'0';auto loaded=names;
        for(auto& name:loaded) {
            if(!std::getline(f,line) || line.empty() || line.size()>96)return;
            wchar_t text[25]{};
            int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,line.data(),int(line.size()),text,24);
            if(n<=0)return;name.assign(text,n);
        }
        active=selected;names=std::move(loaded);
    }
    std::filesystem::path slot(int i) const {
        if(i==0 || base.empty())return base;
        auto p=base;p+=L"."+std::to_wstring(i+1);return p;
    }
    bool write() const {
        if(base.empty())return false;
        std::string value="PVZ2P "+std::to_string(active)+"\n";
        for(const auto& name:names){
            char bytes[96];int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,name.c_str(),int(name.size()),
                                                     bytes,sizeof(bytes),nullptr,nullptr);
            if(n<=0)return false;value.append(bytes,n);value+="\n";
        }
        return replaceSave(roster(),value);
    }
};

// A single small, versioned record. Replace it only after a successful write.
class SaveFile {
    std::filesystem::path path;
    struct LegacyRecords { adventure::Wallet wallet; adventure::PrizeBook receipts; adventure::ZoneBook zones; };
    std::optional<LegacyRecords> legacy;
    struct WriteLock {
        HANDLE handle=CreateMutexW(nullptr,FALSE,L"Local\\PvZ2WindowsTutorialProfileWrite");
        WriteLock(){
            if(!handle)return;
            auto status=WaitForSingleObject(handle,250);
            if(status!=WAIT_OBJECT_0 && status!=WAIT_ABANDONED){CloseHandle(handle);handle=nullptr;}
        }
        ~WriteLock(){if(handle){ReleaseMutex(handle);CloseHandle(handle);}}
    };
public:
    explicit SaveFile(std::filesystem::path file={}) : path(std::move(file)) {}
    static std::filesystem::path defaultPath() {
        wchar_t local[32768];
        auto n=GetEnvironmentVariableW(L"LOCALAPPDATA",local,DWORD(std::size(local)));
        if(!n || n>=std::size(local)) return {};
        return std::filesystem::path(local)/L"PvZ2WindowsTutorial"/L"profile.dat";
    }
    bool enabled() const {return !path.empty();}
    bool pendingImport() const {return legacy.has_value();}
    bool importStandalone(const std::filesystem::path& source,adventure::Progress& progress){
        legacy.reset();
        LegacyRecords records;
        auto& bank=records.wallet;
        adventure::Clears won;
        bool skip=adventure::importClears(source,won,&records.receipts,&bank,&records.zones);
        progress.wins.insert(won.begin(),won.end());
        std::erase_if(records.receipts,[&](const auto& entry){return progress.pinatas.contains(entry.first);});
        std::erase_if(records.zones,[&](const auto& entry){return progress.zones.contains(entry.first);});
        std::error_code ec;
        if(!records.receipts.empty() || !records.zones.empty() || (bank.introPaid&&!progress.introPaid) ||
           ((bank.balance||bank.thirds||bank.seed)&&!std::filesystem::exists(path,ec)&&!ec))
            legacy=std::move(records);
        return skip;
    }
    Profile read() const {
        std::ifstream f(path);
        std::string version;int day,music,effects;
        if(f>>version>>day>>music>>effects && version=="PVZ2-T1" &&
           day>=0 && day<=4 && (music==0 || music==1) && (effects==0 || effects==1))
        {
            int coins=0,choice=0,map=0,egypt=0,gates=0,prizes=0,stars=0,keys=0;
            int loot=0,keyClock=0,pirate=0;unsigned rollSeed=0,dayStars=0;
            f>>coins>>choice>>map>>egypt>>gates>>prizes>>stars>>keys>>loot>>keyClock>>rollSeed>>dayStars>>pirate;
            Profile result{day,music!=0,effects!=0,std::clamp(coins,0,100000000),TutorialChoice(std::clamp(choice,0,2)),map==1,std::clamp(egypt,0,25),gates&31,prizes&gates&31,stars&8191,std::clamp(keys,0,1000000),
                    std::clamp(loot,0,100000000),std::clamp(keyClock,0,100000000),rollSeed,dayStars&0x3fffffffu};
            result.pirateUnlocked=pirate==1 && result.canCross();
            // Options can be saved before the tutorial. Always consume the
            // fixed-width run and voyage, only adopting unlocked progress.
            PyramidRun saved;
            saved.read(f);
            if(result.progress()>=11)result.run=saved;
            int deckClear=0,deckKeys=0,upgrades=1;
            if(f>>deckClear>>deckKeys){
                if(result.pirateUnlocked){
                    result.pirateCleared=std::clamp(deckClear,0,Game::pirateCount);
                    result.pirateKeys=std::clamp(deckKeys,0,1000000);
                }
                if(f>>upgrades)result.gardenUpgrades=upgrades!=0;
                int assist=0;
                if(f>>assist)result.assist=assist==1;
                if(result.pirateCleared>=5)for(int i=0;i<int(result.cannonBest.size());++i){
                    int best=0;
                    if(!(f>>best) || (i && !result.medal(i-1)))break;
                    result.cannonBest[i]=std::clamp(best,0,1000000);
                }
            }
            // The optional second line leaves the original T1 record readable.
            f.clear();f.seekg(0);
            std::string line;
            if(std::getline(f,line) && std::getline(f,line)){
                std::istringstream extra(line);int world;
                if(extra>>version>>world && version=="PVZ2-A1"){
                    result.adventure.lastWorld=std::clamp(world,1,adventure::worldCount);
                    for(std::string id;extra>>id;)result.adventure.wins.insert(id);
                    while(std::getline(f,line)){
                        if(line=="PVZ2-F1 1")result.adventure.introPaid=true;
                        else if(line.starts_with("PVZ2-R1 "))std::istringstream(line.substr(8))>>result.resetGeneration;
                        else if(line.starts_with("PVZ2-Z1 "))adventure::readZone(line,result.adventure.zones);
                        else adventure::readPrize(line,result.adventure.wins,result.adventure.pinatas);
                    }
                }
            }
            return result;
        }
        return {};
    }
    // Replace only the confirmed record. Keep preferences, and leave an
    // epoch on disk to fence off both old standalone files and open games.
    bool resetProgress(const Profile& confirmed){
        WriteLock lock;
        if(!lock.handle || !enabled() || read()!=confirmed)return false;
        Profile fresh;
        fresh.music=confirmed.music;fresh.effects=confirmed.effects;
        fresh.assist=confirmed.assist;fresh.gardenUpgrades=confirmed.gardenUpgrades;
        fresh.resetGeneration=confirmed.resetGeneration+1;
        if(!fresh.resetGeneration || !store(fresh))return false;
        legacy.reset();
        return true;
    }
    bool write(Profile& v,const Profile& previous,int assistDelta=0,bool* awarded=nullptr,int zoneDelta=0) {
        WriteLock lock;
        if(!lock.handle)return false;
        auto current=read();
        if(previous.resetGeneration!=current.resetGeneration || v.resetGeneration!=current.resetGeneration)return false;
        Profile merged{std::max(v.cleared,current.cleared),v.music!=previous.music?v.music:current.music,
                       v.effects!=previous.effects?v.effects:current.effects,
                       std::clamp(current.coins+v.coins-previous.coins,0,100000000),
                       v.choice!=previous.choice?v.choice:current.choice,v.mapUnlocked || current.mapUnlocked,std::max(v.egyptCleared,current.egyptCleared),
                       current.gateMask|v.gateMask,current.prizes|v.prizes,current.sideStars|v.sideStars,
                       std::clamp(current.bonusKeys+v.bonusKeys-previous.bonusKeys,0,1000000),
                       std::clamp(current.lootTicks+v.lootTicks-previous.lootTicks,0,100000000),
                       std::clamp(current.keyTicks+v.keyTicks-previous.keyTicks,0,100000000),
                       current.rollSeed?current.rollSeed:v.rollSeed,current.dayStarBits|v.dayStarBits};
        // Reopening a second window cannot charge a second set of stars.
        merged.pirateUnlocked=(current.pirateUnlocked || v.pirateUnlocked) && merged.canCross();
        // A stale garden window cannot reclaim a retired run or duplicate its payout.
        merged.pirateCleared=merged.pirateUnlocked?std::max(v.pirateCleared,current.pirateCleared):0;
        merged.pirateKeys=std::clamp(current.pirateKeys+v.pirateKeys-previous.pirateKeys,0,1000000);
        merged.gardenUpgrades=v.gardenUpgrades!=previous.gardenUpgrades?v.gardenUpgrades:current.gardenUpgrades;
        merged.assist=v.assist!=previous.assist?v.assist:current.assist;
        merged.resetGeneration=current.resetGeneration;
        for(int i=0;i<int(merged.cannonBest.size());++i){
            if(merged.pirateCleared>=5 && (!i || merged.medal(i-1)))
                merged.cannonBest[i]=std::max(current.cannonBest[i],v.cannonBest[i]);
        }
        merged.run=current.run;
        if(v.run!=previous.run){
            if(current.run==previous.run)merged.run=v.run;
            else if(previous.run.state!=PyramidRun::idle && v.run.state==PyramidRun::idle)
                merged.coins=std::max(0,merged.coins-previous.run.payout());
            merged.run.record=std::max(merged.run.record,v.run.record);
            merged.run.seen|=v.run.seen;
        }
        // Only one window can spend the last key. Preserve unrelated progress.
        if(merged.keys()<0){merged.gateMask=current.gateMask;merged.prizes&=merged.gateMask;}
        merged.adventure=current.adventure;
        // The run and its credit or charge must commit together. A stale
        // instance cannot cash out again or undo a later card selection.
        const auto& zones=v.adventure.zones;
        if(zoneDelta||zones!=previous.adventure.zones){
            if(current.adventure.zones!=previous.adventure.zones||zones==previous.adventure.zones||
               zoneDelta< -merged.coins||zoneDelta>100000000||
               std::any_of(zones.begin(),zones.end(),[](const auto& p){return !adventure::validZone(p.first,p.second);})){
                return false;
            }
            merged.adventure.zones=zones;
            merged.coins=std::min(100000000,merged.coins+zoneDelta);
        }
        if(v.adventure.lastWorld!=previous.adventure.lastWorld)
            merged.adventure.lastWorld=v.adventure.lastWorld;
        merged.adventure.wins.insert(v.adventure.wins.begin(),v.adventure.wins.end());
        if(legacy){
            // The standalone balance already includes its prizes. Check the slot
            // under the writer lock so a second launcher cannot restore spent coins.
            auto& bank=legacy->wallet;
            std::error_code ec;
            if(!std::filesystem::exists(path,ec)&&!ec){
                merged.coins=std::min(100000000,merged.coins+bank.balance);
                merged.lootTicks=std::min(100000000,merged.lootTicks+bank.thirds);
                if(bank.seed)merged.rollSeed=bank.seed;
            }
            merged.adventure.introPaid|=bank.introPaid;
            merged.adventure.zones.insert(legacy->zones.begin(),legacy->zones.end());
            for(auto& [id,receipt]:legacy->receipts)
                if(merged.adventure.wins.contains(id))merged.adventure.pinatas.emplace(id,receipt);
        }
        // A win, its stamps and the coin credit share one atomic save.
        if(awarded)*awarded=false;
        std::string stampDay;
        for(auto& [id,p]:v.adventure.pinatas){
            if(previous.adventure.pinatas.contains(id)||!merged.adventure.wins.contains(id))continue;
            if(merged.adventure.pinatas.emplace(id,p).second){
                merged.coins=std::min(100000000,merged.coins+p.coins);
                stampDay=id;
                if(awarded)*awarded=true;
            }
        }
        merged.coins=std::min(100000000,merged.coins+adventure::payStampSets(merged.adventure.pinatas,stampDay));
        // An Assist transaction always uses the latest durable balance and options.
        // Keep the original two records readable by existing installations.
        if(assistDelta){
            if(!merged.assist||merged.coins+assistDelta<0||
               (assistDelta>0&&(assistDelta!=adventure::introCoins||merged.adventure.introPaid||
                                merged.adventure.wins.contains("egypt3")))){
                return false;
            }
            if(assistDelta>0)merged.adventure.introPaid=true;
            merged.coins=std::min(100000000,merged.coins+assistDelta);
        }
        if(!store(merged))return false;
        v=std::move(merged);legacy.reset();
        return true;
    }
private:
    bool store(const Profile& merged) const {
        std::string settings=" "+std::to_string(int(merged.gardenUpgrades))+" "+std::to_string(int(merged.assist));
        for(int best:merged.cannonBest)settings+=" "+std::to_string(best);
        std::string extra="PVZ2-A1 "+std::to_string(merged.adventure.lastWorld);
        for(const auto& id:merged.adventure.wins)extra+=" "+id;
        if(merged.resetGeneration)extra+="\nPVZ2-R1 "+std::to_string(merged.resetGeneration);
        if(merged.adventure.introPaid)extra+="\nPVZ2-F1 1";
        extra+=adventure::prizesText(merged.adventure.pinatas);
        extra+=adventure::zonesText(merged.adventure.zones);
        return replaceSave(path,"PVZ2-T1 "+std::to_string(merged.cleared)+
            " "+std::to_string(int(merged.music))+" "+std::to_string(int(merged.effects))+" "+std::to_string(merged.coins)+
            " "+std::to_string(int(merged.choice))+" "+std::to_string(int(merged.mapUnlocked))+" "+std::to_string(merged.egyptCleared)+
            " "+std::to_string(merged.gateMask)+" "+std::to_string(merged.prizes)+" "+std::to_string(merged.sideStars)+" "+std::to_string(merged.bonusKeys)+" "+
            std::to_string(merged.lootTicks)+" "+std::to_string(merged.keyTicks)+" "+std::to_string(merged.rollSeed)+" "+std::to_string(merged.dayStarBits)+" "+std::to_string(int(merged.pirateUnlocked))+merged.run.save()+" "+std::to_string(int(merged.pirateCleared))+" "+std::to_string(merged.pirateKeys)+settings+"\n"+extra+"\n");
    }
};

#include "mummy_voices.h"

class Sound {
    using Buffer=Microsoft::WRL::ComPtr<IDirectSoundBuffer>;
    Microsoft::WRL::ComPtr<IDirectSound> device;
    std::map<int,Buffer> clips;
    std::map<int,DWORD> attackOffset;
    std::map<int,std::vector<Buffer>> effects;
    std::mt19937 variations{std::random_device{}()};
    MummyVoices mummies;
    int lastCrew[15]{};
    int lastPirate=-1,lastRope=-1,lastGull=-1,lastWing=-1,lastSquawk=-1,lastBreath=-1,spikes=0;
    PirateVoices pirates;
    std::array<Buffer,std::size(gameData::deckVoices)> pirateBuffers{};
    double mummyClock=0;
    std::array<Buffer,std::size(gameData::egyptGroans)> mummyBuffers{};
    int lastWarning=-1;
    int theme=0, voice=0;
    int lastTutorial=-1,lastEgypt=-1,lastSun=-1,lastSplat=-1,lastApply=-1,lastThrow=-1,lastLand=-1,lastSand=-1,lastSandEnd=-1,lastGrave=-1,lastBoard=-1,lastPanel=-1,lastFall=-1,lastMummyFall=-1,lastPower=-1,lastFlick=-1;
    int lastKernel=-1,lastButter=-1,lastKernelImpact=-1,lastMelon=-1,lastMelonImpact=-1;
    int zapHum=0,lastShock=-1,beltHum=0,discHum=0,lastDiscPower=-1,lastDiscHit=-1,lastDiscAttack=-1,lastDiscEnd=-1;
    int lastCannon=-1,lastNote=-1,lastShell=-1,lastChip=-1,lastShellBreak=-1;
    static LONG mixLevel(LONG level){
#ifdef PORT_TEST
        // Run the same mixer in the live pacing test without playing out loud.
        return DSBVOLUME_MIN;
#else
        return level;
#endif
    }
    size_t warmed=0;
    int ambience=0;
    bool holding=false, effectsMuted=false, wasOnLawn=false, wasIntro=false, wasTunnel=false;
    bool tunnelTail=false;
    static unsigned leadInMs(int id){
        using namespace gameData;
        // Trim the low-level pre-roll before the first transient of these
        // specific WEMs. The attack of each splat is at 102, 80 or 59 ms.
        if(id==splat1)return 95;
        if(id==splat2)return 73;
        if(id==splat3)return 52;
        if(id==chomp2)return 111;
        if(id==chomp1 || id==chewSound)return 93;
        return 0;
    }
    // Logical track sharing the two-segment PCM buffer with HugeWave.
    // A separate play cursor keeps the previous section fading independently.
    static constexpr int secondHuge=0x10000+gameData::egyptHugeLoop;
    // The two long wave loops each hold about 30 MB of PCM. Stage one
    // independent DirectSound buffer at a time while the flower is on screen.
    // Only the mixer thread owns the cache, play cursors and transition clock.
    struct Prepared {Buffer buffer;DWORD offset;};
    std::future<Prepared> preparing;
    int preparingId=0;
    void commitPrepared(){
        auto track=preparing.get();
        if(track.buffer){
            attackOffset[preparingId]=track.offset;
            clips.try_emplace(preparingId,std::move(track.buffer));
        }
        preparingId=0;
    }
    void stageMusic(const Game& g){
        using namespace gameData;
        if(!device || !g.profile.music)return;
        if(preparing.valid()){
            if(preparing.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
            commitPrepared();
        }
#ifdef PVZ_JOINED
        if(g.scene==Scene::splash||g.scene==Scene::title){
            // Stage the full two-minute loop before the first visit to Worlds.
            constexpr int atlas[]={mapMusic,spaceLoop,firstAccent,firstAccent+1,firstAccent+2,firstAccent+3};
            stageBuffers(atlas);return;
        }
#endif
        if(!g.egypt() || g.scene!=Scene::loading)return;
        bool a=g.musicMode()==1,b=g.musicMode()==2;
        int stages[6]={a?miniASelect:b?miniBSelect:egyptSelectLoop,
                      a?sfxMinigameEgyptA[0]:b?sfxMinigameEgyptB[0]:egyptMain,
                      (a || b)?0:egyptFinalLoop,
                      g.hasMidFlag() && !(a || b)?egyptHugeLoop:0};
        if(g.pirateDay()){
            stages[0]=deckChoose;stages[1]=deckBattle;stages[2]=deckFinalIntro;stages[3]=deckFinal;
            if(g.hasMidFlag()){stages[4]=deckHugeIntro;stages[5]=deckHuge;}
            if(a || b){
                stages[0]=g.shootingGallery()?0:a?seaASelect:seaBSelect;
                stages[1]=a?seaA:seaB;stages[2]=a?seaAWin:seaBWin;stages[3]=seaMiniLoss;
                stages[4]=stages[5]=0;
            }
        }
        stageBuffers(stages);
    }
    void stageBuffers(std::span<const int> stages){
        for(int id:stages){
            if(!id || clips.contains(id))continue;
            preparingId=id;
            preparing=std::async(std::launch::async|std::launch::deferred,[id,dev=device]{
                auto ready=prepareBuffer(dev.Get(),id);
                // DirectSound can spend a full frame starting a new stream.
                // Prime its first play while this buffer is still private.
                if(ready.buffer && SUCCEEDED(ready.buffer->SetVolume(DSBVOLUME_MIN)) &&
                   SUCCEEDED(ready.buffer->Play(0,0,0))){
                    ready.buffer->Stop();
                    ready.buffer->SetCurrentPosition(0);
                }
                return ready;
            });
            break;
        }
    }
    IDirectSoundBuffer* get(int id) {
        if(!device) return nullptr;
        if(id==preparingId && preparing.valid())commitPrepared();
        auto it=clips.find(id);
        if(it!=clips.end()) return it->second.Get();
        if(id==secondHuge){
            Buffer alt;
            auto original=get(gameData::egyptHugeLoop);
            if(original && SUCCEEDED(device->DuplicateSoundBuffer(original,&alt)))
                return clips.emplace(id,std::move(alt)).first->second.Get();
            // Drivers which cannot share PCM still support an independent copy.
        }
        auto track=prepareBuffer(device.Get(),id);
        if(!track.buffer)return nullptr;
        attackOffset[id]=track.offset;
        return clips.emplace(id,std::move(track.buffer)).first->second.Get();
    }
    static Buffer readWave(IDirectSound* dev,const std::filesystem::path& path,WAVEFORMATEX& format,DWORD& bytes){
        std::ifstream in(path,std::ios::binary|std::ios::ate);
        auto length=in.tellg();
        if(!in || length<44 || length>64*1024*1024)return {};
        std::vector<BYTE> data(static_cast<size_t>(length));
        in.seekg(0);
        if(!in.read(reinterpret_cast<char*>(data.data()),data.size()))return {};
        return decode(dev,data.data(),data.size(),format,bytes);
    }
#ifdef PVZ_JOINED
    // File-backed 13.6.3 cues. Keep their IDs separate from embedded resources.
    enum { islandPress=0x20000,islandPage,firstAccent };
    int playingAccent=0;
    static const char* mapWave(int id){
        switch(id){
        case gameData::tutorialTheme:return "tutorial";
        case gameData::rewardTheme:return "tutorialLoss";
        case gameData::mapMusic:return "space";
        case gameData::spaceLoop:return "spaceWind";
        case gameData::mapMenuPress:return "worldMenuPress";
        case gameData::mapMenuRelease:return "worldMenuRelease";
        case gameData::mapDissolve:return "Play_UI_Map_Screen_Dissolve";
        case islandPress:return "worldPress";
        case islandPage:return "worldPage";
        }
        static constexpr const char* accents[]={"spaceAccent0","spaceAccent1","spaceAccent2","spaceAccent3"};
        return id>=firstAccent&&id<firstAccent+4?accents[id-firstAccent]:nullptr;
    }
    void spaceAccents(bool enabled){
        if(playingAccent){
            DWORD status=0;
            auto b=get(playingAccent);
            if(enabled&&b&&SUCCEEDED(b->GetStatus(&status))&&(status&DSBSTATUS_PLAYING))return;
            stop(playingAccent);playingAccent=0;
        }
        if(enabled&&device){
            // Wwise playlist 648027303 has three tones and three quiet slots.
            int slot=std::min(3,std::uniform_int_distribution<int>(0,5)(variations));
            static constexpr int gain[]={-370,-970,-1270,-970};
            playingAccent=firstAccent+slot;play(playingAccent,gain[slot]);
        }
    }
#endif
    static Prepared prepareBuffer(IDirectSound* dev,int id){
        auto mod=GetModuleHandleW(nullptr);
        int resource=id==secondHuge?gameData::egyptHugeLoop:id;
#ifdef PVZ_JOINED
        if(id==gameData::titleTheme)resource=31014; // 13.6.3 StartupMusic from title.wav
        if(auto name=mapWave(id)){
            // space.wav already ends exactly at the exit marker.
            WAVEFORMATEX format{};DWORD bytes=0;
            return {readWave(dev,std::string("content/")+name+".wav",format,bytes),0};
        }
#endif
        auto res=FindResourceW(mod,MAKEINTRESOURCEW(resource),RT_RCDATA);
        if(!res)return {};
        auto data=static_cast<const BYTE*>(LockResource(LoadResource(mod,res)));
        size_t length=SizeofResource(mod,res);
        WAVEFORMATEX format{};DWORD bytes=0;
        // These are authored Wwise music segment entry/exit cues in milliseconds.
        // The separate Soundtrack files keep the entire recording, including tails.
        double start=0,end=0;
        if(id==gameData::mapMusic){start=535.714;end=120535.714;}
        if(id==gameData::egyptMain){start=gameData::pathEntry;end=gameData::pathExit;}
        if(id==gameData::sfxMinigameEgyptA[0])end=gameData::miniAExit;
        if(id==gameData::sfxMinigameEgyptB[0])end=gameData::miniBExit;
        if(id==gameData::tutorialTheme){start=548.25;end=182113.467;}
        if(id==gameData::egyptVictory)start=4235.294;
        auto buf=decode(dev,data,length,format,bytes,start,end);
        if(!buf)return {};
        DWORD offset=(format.nSamplesPerSec*leadInMs(id)/1000)*format.nBlockAlign;
        return {std::move(buf),offset<bytes?offset:0};
    }
    static Buffer decode(IDirectSound* device,const BYTE* data,size_t length,WAVEFORMATEX& format,DWORD& bytes,
                         double startMs=0,double endMs=0){
        if(!device || length<12 || memcmp(data,"RIFF",4) || memcmp(data+8,"WAVE",4))return {};
        const BYTE* pcm=nullptr;
        for(size_t off=12;off+8<=length;) {
            DWORD n=0;memcpy(&n,data+off+4,4);
            if(n>length-off-8) return nullptr;
            if(!memcmp(data+off,"fmt ",4) && n>=16) memcpy(&format,data+off+8,16);
            if(!memcmp(data+off,"data",4)) {pcm=data+off+8;bytes=n;}
            off+=8+size_t(n)+(n&1);
        }
        if(!pcm || !bytes || format.wFormatTag!=WAVE_FORMAT_PCM || format.wBitsPerSample!=16 ||
           (format.nChannels!=1 && format.nChannels!=2) || format.nBlockAlign!=2*format.nChannels ||
           // Two short bank segments use 3 and 6 kHz PCM.
           format.nSamplesPerSec<3000 || format.nSamplesPerSec>192000 ||
           format.nAvgBytesPerSec!=format.nSamplesPerSec*format.nBlockAlign || bytes%format.nBlockAlign) return {};
        auto offset=[&](double ms){return DWORD(std::lround(ms*format.nSamplesPerSec/1000))*format.nBlockAlign;};
        if(endMs>0)bytes=std::min(bytes,offset(endMs));
        DWORD start=offset(startMs);if(start>=bytes)return {};
        pcm+=start;bytes-=start;
        DSBUFFERDESC desc{};desc.dwSize=sizeof(desc);desc.dwFlags=DSBCAPS_CTRLVOLUME|DSBCAPS_CTRLFREQUENCY|DSBCAPS_LOCSOFTWARE;
        desc.dwBufferBytes=bytes;desc.lpwfxFormat=&format;
        Buffer buf;
        if(FAILED(device->CreateSoundBuffer(&desc,&buf,nullptr)))return nullptr;
        void *p1,*p2;DWORD n1,n2;
        if(FAILED(buf->Lock(0,bytes,&p1,&n1,&p2,&n2,0)))return nullptr;
        memcpy(p1,pcm,n1);if(n2)memcpy(p2,pcm+n1,n2);
        buf->Unlock(p1,n1,p2,n2);
        return buf;
    }
    void play(int id,LONG volume,bool loop=false) {
        if(auto b=get(id)){b->SetCurrentPosition(0);b->SetVolume(mixLevel(volume));b->Play(0,0,loop?DSBPLAY_LOOPING:0);}
    }
    void stop(int id) {auto it=clips.find(id);if(it!=clips.end())it->second->Stop();}
    int pick(std::initializer_list<int> ids) {
        return ids.begin()[std::uniform_int_distribution<size_t>(0,ids.size()-1)(variations)];
    }
    template<size_t N> int take(const int (&ids)[N],int& last) {
        static_assert(N>1);
        int next=std::uniform_int_distribution<int>(0,int(N)-1-(last>=0))(variations);
        if(last>=0 && next>=last)++next;
        last=next;
        return ids[next];
    }
    // The four-second spoken warning has its own cursor. A pause can stop
    // short impacts, but must preserve the rest of the sentence on resume.
    bool incomingActive=false,incomingPaused=false;
    void syncIncoming(const Game& g){
        using namespace gameData;
        constexpr int id=sfxAwooga[0];
        if(!incomingActive)return;
        auto b=get(id);
        if(!b || !g.profile.effects || g.scene!=Scene::lawn || !g.spawned){
            if(b)b->Stop();
            incomingActive=incomingPaused=false;return;
        }
        if(!incomingPaused){
            DWORD status=0;
            if(FAILED(b->GetStatus(&status)) || !(status&DSBSTATUS_PLAYING)){
                incomingActive=false;return;
            }
        }
        if(g.paused!=incomingPaused){
            if(g.paused)b->Stop();else b->Play(0,0,0);
            incomingPaused=g.paused;
        }
    }
    void announceIncoming(const Game& g){
        using namespace gameData;
        if(g.scene!=Scene::lawn)return;
        constexpr int id=sfxAwooga[0];
        static_assert(incomingMedia==946690717 && id==levelWem946690717);
        play(id,-450);
        incomingActive=true;incomingPaused=false;
#ifdef PORT_TEST
        selectedEffect=id;selectedPitch=1;selectedLevel=-450;
#endif
        // Second action of Play_Awooga, container 314092591 at 4000 ms.
        constexpr double firstCalls[]={4.};
        warningCrowd(g,firstCalls);
    }
    void syncVoiceLayers(int count,double elapsed,auto& mixer,auto& buffers,const auto& ids,const int* gains){
        if(!count && !mixer.active())return;
        if(!count)for(auto& b:buffers)if(b)b->Stop();
        mixer.advance(count,elapsed,variations,[&](int index){
            int id=ids[index];
            if(!id)return; // The optional repeated silence consumes time only.
#ifdef PORT_TEST
            selectedEffect=id;
#endif
            // Use a private duplicate. Stopping this event on an empty lawn
            // must not truncate the same WEM in a final-wave warning.
            auto& buf=buffers[index];
            if(!buf){
                auto src=get(id);
                if(!src || FAILED(device->DuplicateSoundBuffer(src,&buf)))return;
            }
            buf->SetVolume(mixLevel(-1500+(gains?gains[index]:0)));
            buf->SetCurrentPosition(0);buf->Play(0,0,0);
        });
    }
    void syncMummies(const Game& g,bool audible){
        double elapsed=std::max(0.,soundNow-mummyClock);
        mummyClock=soundNow;
        int n=audible && g.egypt()?MummyVoices::basicCount(g):0;
        syncVoiceLayers(g.pirateDay()?0:n,elapsed,mummies,mummyBuffers,gameData::egyptGroans,nullptr);
        syncVoiceLayers(g.pirateDay()?n:0,elapsed,pirates,pirateBuffers,gameData::deckVoices,gameData::deckGain);
    }
    void walkerVoice(bool crowd){
        // Per-take volume offsets on the five children of the Tutorial switch.
        static constexpr LONG gain[]={600,500,700,0,600};
        static_assert(std::size(gain)==std::size(gameData::tutorialGroans));
        int id=take(gameData::tutorialGroans,lastTutorial);
        effect(id,(crowd?-1730:-1120)+gain[lastTutorial]);
    }
    int dialogueTake(int line) {
        using namespace gameData;
        static constexpr std::span<const int> lines[]{daveHello,davePlayful,daveLong,daveAmazing,
            daveExcited,davePlayful,pennyGeneral,pennyTired,daveGeneral};
        static_assert(std::size(lines)==std::size(finale));
        auto takes=lines[line];
        return takes[std::uniform_int_distribution<size_t>(0,takes.size()-1)(variations)];
    }
    #include "sound_actions.h"
    void effect(int id,LONG volume,double rate=1.) {
#ifdef PORT_TEST
        selectedEffect=id;selectedPitch=rate;selectedLevel=volume;
#endif
        auto source=get(id);
        if(!source)return;
        auto& voices=effects[id];
        if(voices.empty())voices.emplace_back(source);
        IDirectSoundBuffer* available=nullptr;
        for(const auto& b:voices) {
            DWORD status=0;
            if(SUCCEEDED(b->GetStatus(&status)) && !(status&DSBSTATUS_PLAYING)){available=b.Get();break;}
        }
        if(!available) {
            if(voices.size()>=3)return;
            Buffer duplicate;
            if(FAILED(device->DuplicateSoundBuffer(source,&duplicate)))return;
            available=duplicate.Get();voices.push_back(std::move(duplicate));
        }
        setPitch(available,rate);
        available->SetVolume(mixLevel(volume));available->SetCurrentPosition(attackOffset.at(id));available->Play(0,0,0);
    }
public:
    // The optional listening library is separate from the embedded game score.
    // Read just one local recording at a time, off the rendering thread.
    struct Recording {
        Buffer buffer;
        DWORD bytes=0;
        double length=0;
        double elapsed() const {
            DWORD pos=0;
            if(buffer && bytes)buffer->GetCurrentPosition(&pos,nullptr);
            return bytes?length*pos/bytes:0;
        }
        bool playing() const {
            DWORD status=0;
            return buffer && SUCCEEDED(buffer->GetStatus(&status)) && (status&DSBSTATUS_PLAYING);
        }
    };
    std::future<Recording> loadRecording(std::filesystem::path path) const {
        return std::async(std::launch::async,[path,output=device]{
            Recording song;
            WAVEFORMATEX format{};
            song.buffer=readWave(output.Get(),path,format,song.bytes);
            if(song.buffer){
                song.length=double(song.bytes)/format.nAvgBytesPerSec;
                song.buffer->SetVolume(mixLevel(-1000));
            }
            return song;
        });
    }
#ifdef PORT_TEST
    int selectedEffect=0;
    int lineRecording() const {return voice;}
    double selectedPitch=1.;
    LONG selectedLevel=0;
    int spinningDisc()const{return discHum;}
    void seedVoices(unsigned seed){variations.seed(seed);}
    auto& scheduled() const {return pendingSounds;}
    int currentAmbience() const {return ambience;}
    int currentMusic() const {return theme;}
    bool hasDevice() const {return device.Get()!=nullptr;}
    bool warningPlaying() {
        auto b=get(gameData::sfxAwooga[0]);DWORD status=0;
        return b && SUCCEEDED(b->GetStatus(&status)) && (status&DSBSTATUS_PLAYING);
    }
    bool verifyResources() {
        if(!device)return false;
        for(int id:gameData::audioResources)
            if(!get(id))throw std::runtime_error("DirectSound failed to load an embedded clip");
        for(int id:gameData::egyptAudio)
            if(!get(id))throw std::runtime_error("Plant Food or Ancient Egypt sound unavailable");
        for(int id:gameData::worldAudio)
            if(!get(id))throw std::runtime_error("DirectSound failed to load a map recording");
        for(int id:gameData::deckVoices)
            if(id && !get(id))throw std::runtime_error("Missing Pirate Seas voice");
        auto checkDeck=[&](const auto& ids){for(int id:ids)if(!get(id))throw std::runtime_error("Missing deck effect");};
        checkDeck(gameData::crewSoundIds);checkDeck(gameData::gullCalls);checkDeck(gameData::gullWings);checkDeck(gameData::gullDeath);
        checkDeck(gameData::snapBreath);checkDeck(gameData::snapRoar);checkDeck(gameData::spikeLoop);checkDeck(gameData::spikeWhirl);
        for(int id:gameData::deckSwing)if(!get(id))throw std::runtime_error("Missing rope swing");
        for(int id:{gameData::seaA,gameData::seaB,gameData::seaASelect,gameData::seaBSelect,gameData::seaAWin,gameData::seaBWin,
                    gameData::seaMiniLoss,gameData::deckEngine[0],gameData::deckSea[0],gameData::deckChoose,gameData::deckBattle,
                    gameData::deckHugeIntro,gameData::deckHuge,gameData::deckFinalIntro,gameData::deckFinal,gameData::deckWin,gameData::deckLoss,gameData::deckPrize})
            if(!get(id))throw std::runtime_error("Missing Pirate Seas score or ambience");
        auto alt=get(secondHuge);
        if(!alt || alt==get(gameData::egyptHugeLoop))throw std::runtime_error("Missing independent wave music cursor");
        return true;
    }
#endif
    void init(HWND window) {
        if(SUCCEEDED(DirectSoundCreate(nullptr,&device,nullptr)) &&
           FAILED(device->SetCooperativeLevel(window,DSSCL_NORMAL)))device.Reset();
    }
    struct Track {int id; bool loop=false; LONG volume=-1300;};
    static Track score(const Game& g){
        using namespace gameData;
        if(!g.profile.music)return {};
        if(g.scene==Scene::resetLoss)return {rewardTheme,false,-1450};
        if(g.pirateDay()){
            if((g.scene==Scene::pickup || g.scene==Scene::reward) && g.revealAge>=0 && g.revealAge<7.45)
                return {deckPrize,false,-1450};
            if(g.scene==Scene::story && g.finalTalk && g.egyptLine().underscore)return {storyTheme,true,-1600};
            if(g.musicMode()){
                bool a=g.musicMode()==1;
                if(g.scene==Scene::chooser || g.preview())return {a?seaASelect:seaBSelect,true,-1400};
                if(g.scene==Scene::lawn)return {a?seaA:seaB,true,-1300};
                if(g.scene==Scene::lost)return {seaMiniLoss,false,-1400};
                if(g.scene==Scene::pickup)return {a?seaAWin:seaBWin,false,-1350};
            }
            if(g.scene==Scene::lost)return {deckLoss,false,-1300+deckLossGain};
            if(g.deckPractice || g.scene==Scene::story || g.scene==Scene::chooser || (g.scene==Scene::lawn && g.preview()))return {deckChoose,true,-1300+deckChooseGain};
            if(g.scene==Scene::lawn){
                bool last=(g.waveMusicDue() && !g.midWarning()) || g.wave+1==g.level().waves;
                if(!last && g.hasMidFlag() && (g.waveMusicDue() || g.wave+1>=g.flagInterval()))
                    return {deckHuge,true,-1300+deckHugeGain};
                return {last?deckFinal:deckBattle,true,-1300+(last?deckFinalGain:deckBattleGain)};
            }
            if(g.scene==Scene::pickup)return {deckWin,false,-1300+deckWinGain};
        }
        // The reward animation ends before the musical phrase resolves.
        // Let it carry across the cut to the card (or Dave's first line).
        if((g.scene==Scene::reward || g.scene==Scene::story) && g.revealAge>=0 &&
           g.revealAge<(g.egypt()?5.9:4.0))return {g.egypt()?egyptPrize:prizeTheme,false,-1450};
        int mini=g.musicMode();
        Track choose=mini==1?Track{miniASelect,true,-1400}:mini==2?Track{miniBSelect,true}:Track{egyptSelectLoop,true};
        switch(g.scene){
#ifdef PVZ_JOINED
        // The tutorial intro uses the same recording. Keep its cursor on Play.
        case Scene::intro:
#else
        case Scene::intro:return {openingTheme,false,-1050};
#endif
        case Scene::title:case Scene::service:case Scene::settings:case Scene::players:
        case Scene::resetPick:case Scene::resetConfirm:
        case Scene::rename:case Scene::controls:case Scene::days:return {titleTheme,true,-1650};
        case Scene::map:case Scene::universe:case Scene::worldPreview:return {mapMusic,true,-1250};
        case Scene::outro:return {tunnelMusic,false,-500};
        // Tutorial LoseGame selects 630004059. Its legacy resource symbol
        // predates decoding the switch table. WinGame has no music children.
        case Scene::lost:return {g.egypt()?egyptLoss:rewardTheme,false,g.egypt()?-1250L:-1450L};
        case Scene::pyramidHall:
            if((g.profile.run.state==PyramidRun::failed || g.profile.run.state==PyramidRun::over) && g.hall.age<3.4)
                return {egyptLoss,false,-1450};
            return {egyptSelectLoop,true};
        case Scene::chooser:return choose;
        case Scene::lawn:
            if(!g.egypt())return {tutorialTheme,true};
            if(g.preview() || g.planning || g.buyDrill() || g.practicing() || g.powerLesson())return choose;
            if(mini==1)return {sfxMinigameEgyptA[0],true,-1600};
            if(mini==2)return {sfxMinigameEgyptB[0],true};
            if((g.waveMusicDue() && !g.midWarning()) || g.wave+1==g.level().waves)return {egyptFinalLoop,true,-1600};
            if(g.hasMidFlag() && (g.waveMusicDue() || g.wave+1>=g.flagInterval())){
                int flags=(g.wave+1+int(g.waveMusicDue()))/g.flagInterval();
                return {flags%2?egyptHugeLoop:secondHuge,true,-1600};
            }
            return {egyptMain,true};
        case Scene::pickup:
            if(g.revealAge>=0)return {g.egypt()?egyptPrize:prizeTheme,false,-1450};
            if(mini==1)return {miniAWin,false,-1650};
            if(mini==2)return {miniBWin,false,-1450};
            return {g.egypt()?egyptVictory:0,false,-1350};
        case Scene::reward:return {cardTheme,true};
        case Scene::story:
            // Only a START_DIALOG_MUSIC command requests DaveTimeMachine.
            // Keep the selection phrase playing across untagged lines, even
            // if a practice attempt goes back to its opening line.
            if(g.egypt() && !(g.finalTalk && g.egyptLine().underscore))return choose;
            return {storyTheme,true,-1600};
        default:return {};
        }
    }
    #include "score.h"
#ifdef PVZ_JOINED
    void worldPress(const Game& g){if(g.profile.effects&&!g.paused)effect(islandPress,-1100);}
    void worldPage(const Game& g){if(g.profile.effects&&!g.paused)effect(islandPage,-950);}
    void worldDissolve(const Game& g){if(g.profile.effects&&!g.paused)play(gameData::mapDissolve,-1250);}
    // Hold the existing DirectSound playheads while a battle owns the audio.
    void mapPlayback(Game& g,bool on){
        // The day-map renderer runs its own accent playlist while the host sleeps.
        if(on)sync(g);
        spaceAccents(false);
        if(on)return;
        if(!holding){
            holding=true;
            for(auto part:{&activeMusic,&outgoing,&accent})pausePart(*part,true);
        }
        stop(ambience);ambience=0;
        stop(gameData::mapDissolve);
        stop(gameData::gateMusic);
    }
#endif
    void sync(Game& g,double now=std::chrono::duration<double>(Clock::now().time_since_epoch()).count()) {
        using namespace gameData;
        // Amortize DirectSound buffer creation over the splash and title frames.
        // No sound is started here. A skipped splash uses the regular on-demand path.
        if(device && (g.scene==Scene::splash || g.scene==Scene::title || g.scene==Scene::rename)){
            auto until=std::min(std::size(audioResources),warmed+8);
            while(warmed<until){
                int id=audioResources[warmed++];
                if(id!=terminalSting)get(id);
            }
        }
        stageMusic(g);
        transport(g,score(g),now);
        bool arrival=g.egypt() && g.scene==Scene::story;
        if((g.scene!=Scene::story && !g.readingNote() && !(g.scene==Scene::map && g.mapLine>=0)
             && !(g.scene==Scene::pyramidHall && g.hall.dialogue)
             && !(g.shootingGallery() && (g.scene==Scene::lawn || g.scene==Scene::pickup) && !g.paused)) || !g.profile.effects){
            stop(voice);voice=0;
        }
        if(!g.inWorlds() || !g.profile.music)stop(gateMusic);
        bool onLawn=g.scene==Scene::lawn;
        bool muted=!g.profile.effects || g.paused;
        bool intro=g.scene==Scene::intro && g.movieTime<Game::battleEnd;
        bool tunnel=g.scene==Scene::outro;
        if((muted && !effectsMuted) || (wasOnLawn && !onLawn) || (wasIntro && !intro) || (wasTunnel && !tunnel && !arrival))
            for(auto& [id,voices]:effects)for(auto& b:voices)b->Stop();
        syncIncoming(g);
        dispatchSounds(g,muted,now);
        syncMummies(g,onLawn && !muted);
        syncPharaoh(g,onLawn && !muted);
        syncStorm(g,onLawn && !muted);
        int wizard=onLawn && !muted && g.zapping()?sfxUIPowerUpWizardFinger[0]:0;
        if(wizard!=zapHum){stop(zapHum);zapHum=wizard;if(zapHum)play(zapHum,-940);}
        int conveyor=onLawn && !muted && g.beltDay() && g.openingPhase()==3?sfxConveyorBeltLP[0]:0;
        if(conveyor!=beltHum){stop(beltHum);beltHum=conveyor;if(beltHum)play(beltHum,-1850,true);}
        syncDisc(g,onLawn && !muted);
        int scratching=onLawn && !muted && std::any_of(g.plants.begin(),g.plants.end(),[](const Plant& p){
            return p.kind==Kind::spike && p.motion>0 && p.boost<0;
        })?spikeLoop[0]:0;
        if(scratching!=spikes){stop(spikes);spikes=scratching;if(spikes)play(spikes,-1600,true);}
        int garden=muted?0:g.inWorlds()?(g.scene==Scene::map && g.harbor?deckSea[0]:spaceLoop):
                   onLawn?(g.pirateDay()?deckSea[0]:g.egypt()?desertWind:gardenAmbience):0;
#ifdef PVZ_JOINED
        spaceAccents(garden==spaceLoop);
        if(garden!=spaceLoop&&ambience==spaceLoop)stop(mapDissolve);
#endif
        if(garden!=ambience || (garden && wasOnLawn!=onLawn)) {
            stop(ambience);ambience=garden;
            if(ambience){
                if(auto b=get(ambience)){
                    if(!wasOnLawn)b->SetCurrentPosition(0);
                    LONG volume=g.inWorlds()?-1600:-950;
#ifdef PVZ_JOINED
                    if(garden==spaceLoop)volume=-1800;
#endif
                    b->SetVolume(mixLevel(volume));b->Play(0,0,DSBPLAY_LOOPING);
                }
            }
        }
        wasOnLawn=onLawn;effectsMuted=muted;wasIntro=intro;wasTunnel=tunnel;
        if(g.profile.music && g.inWorlds() &&
           std::find(g.cues.begin(),g.cues.end(),Cue::gate)!=g.cues.end())play(gateMusic,-1250);
        if(g.profile.effects && !g.paused) for(Cue cue:g.cues) {
            if(cue==Cue::dave || cue==Cue::penny) {
                if(g.scene!=Scene::story)continue;
                stop(voice);
                if(g.egypt()){
                    auto& line=g.egyptLine();
                    voice=line.takes[std::uniform_int_distribution<int>(0,line.count-1)(variations)];
                }else voice=dialogueTake(g.lines);
                play(voice,-550);
            } else {
                switch(cue) {
                // The four old Play_CrazyDave_* aliases have no events in
                // this bank. Use its short, two shout and long excited takes.
                case Cue::cheerShort:case Cue::cheerShout:case Cue::cheerShout2:case Cue::cheerCrazy:{
                    stop(voice);
                    auto choose=[&](const auto& ids){return ids[std::uniform_int_distribution<size_t>(0,std::size(ids)-1)(variations)];};
                    voice=cue==Cue::cheerShort?choose(daveExcited):cue==Cue::cheerCrazy?choose(sfxVOCrazyDaveEmoteExcitedLong):
                          sfxVOCrazyDaveEmoteShout[cue==Cue::cheerShout2];
                    play(voice,-800);break;
                }
                case Cue::mapVoice:{
                    stop(voice);voice=0;
                    if(auto line=g.portraitLine()){
                        voice=line->takes[std::uniform_int_distribution<int>(0,line->count-1)(variations)];
                        play(voice,-550);
                    }
                    break;}
                case Cue::mapMenuDown:effect(mapMenuPress,-950);break;
                case Cue::mapMenuUp:effect(mapMenuRelease,-950);break;
                case Cue::optionsDown:effect(optionPress,-950);break;
                case Cue::optionsUp:effect(optionRelease,-950);break;
                case Cue::tabDown:effect(optionTabPress,-950);break;
                case Cue::tabUp:effect(optionTabRelease,-950);break;
                case Cue::backTab:effect(optionBack,-950);break;
                case Cue::rockDown:effect(rockPress,-950);break;
                case Cue::rockUp:effect(rockRelease,-950);break;
                case Cue::universeDown:effect(universePress,-950);break;
                case Cue::universeUp:effect(universeRelease,-950);break;
                case Cue::zoomDown:effect(zoomPress,-950);break;
                case Cue::zoomUp:effect(zoomRelease,-950);break;
                case Cue::revealNode:effect(blueReveal,-950);break;
                case Cue::revealPath:effect(pathLawn,-1050);break;
                case Cue::dissolve:effect(mapDissolve,-1250);break;
                case Cue::gate:effect(gateEffect,-1050);break;
                case Cue::deny:effect(gateDeny,-950);break;
                case Cue::mapPrize:effect(pick({mapPrize1,mapPrize2,mapPrize3}),-950);break;
                case Cue::mapLevel:effect(playRelease,-950);break; // Select_Level shares 858372075 with Play.
                case Cue::loss:effect(lossScream,-750);break;
                case Cue::tunnel:if(tunnel)effect(tunnelSound,-750);break;
                case Cue::offerSeeds:effect(chooserIn,-950);break;
                case Cue::startSeeds:effect(chooserOut,-950);break;
                case Cue::foodDrop:plantFx(sfxFoodDrop[0]);break;
                case Cue::foodPick:plantFx(sfxFoodPickup[0]);break;
                case Cue::foodArm:plantFx(sfxFoodArm[0]);break;
                case Cue::foodOff:plantFx(sfxUIGamePlantFoodDisarm[0]);break;
                case Cue::foodFail:plantFx(sfxUIGameNitroFail[0]);break;
                case Cue::foodApply:plantFx(take(sfxFoodApply,lastApply));break;
                case Cue::foodBuy:plantFx(sfxUIGamePlantFoodBuy[0]);break;
                case Cue::specialDrop:effect(sfxUIPrizeDropGeneral[0],-670);break;
                case Cue::gateDown:effect(sfxUIMenuUnlockGatePress[0],-850);break;
                case Cue::gateUp:effect(sfxUIMenuUnlockGateRelease[0],-850);break;
                case Cue::gateOpen:effect(sfxUIMapKeygateEgypt[0],-820);break;
                case Cue::goalMiss:effect(sfxUIGameObjectiveFail[0],-690);break;
                case Cue::goalFlash:effect(sfxUIGameObjectiveFlash[0],-940);break;
                case Cue::goalMet:effect(sfxUIGameObjectiveSuccessFlower[0],-670);break;
                case Cue::moldWin:effect(sfxUIGameObjectiveSuccessMoldLP[0],-1120);break;
                case Cue::starPurchaseDown:effect(sfxUIMapStargateBuyWithStarsPress[0],-680);break;
                case Cue::starPurchaseUp:effect(sfxUIMapStargateBuyWithStarsRelease[0],-670);break;
                case Cue::bookDown:effect(sfxUIMenuAlmanacOpenPress[0],-820);break;
                case Cue::bookUp:effect(sfxUIMenuAlmanacOpenRelease[0],-820);break;
                case Cue::bookCloseDown:effect(sfxUIMenuAlmanacClosePress[0],-820);break;
                case Cue::bookCloseUp:effect(sfxUIMenuAlmanacCloseRelease[0],-820);break;
                case Cue::bookPlant:effect(sfxUIMenuAlmanacTabPlant[0],-820);break;
                case Cue::bookZombie:effect(sfxUIMenuAlmanacTabZombie[0],-820);break;
                case Cue::bookUpgrade:effect(sfxUIMenuAlmanacTabUpgrades[0],-820);break;
                case Cue::bookSelect:effect(sfxUIButtonAlmanacTabSmall[0],-820);break;
                case Cue::doomReveal:effect(sfxUIMapDangerRevealEgypt[0],-820);break;
                case Cue::doomFlip:effect(sfxUIDangerCardFlip[0],-820);break;
                case Cue::doomReverse:effect(sfxUIDangerCardFlipBack[0],-820);break;
                case Cue::doomSlide:effect(sfxUIDangerCardSlide[0],-820);break;
                case Cue::doomSlideBack:effect(sfxUIDangerCardSlideBack[0],-820);break;
                case Cue::doomSelect:effect(sfxUIMiniGameCardSelect[0],-820);break;
                case Cue::doomAcceptDown:effect(sfxUIMiniGameCardAcceptPress[0],-820);break;
                case Cue::doomAcceptUp:effect(sfxUIMiniGameCardAcceptRelease[0],-820);break;
                case Cue::doomStartDown:effect(sfxUIDangerStartGameButtonPress[0],-820);break;
                case Cue::doomStartUp:effect(sfxUIDangerStartGameButtonRelease[0],-820);break;
                case Cue::doomQuitDown:effect(sfxUIDangerSaveQuitButtonPress[0],-820);break;
                case Cue::doomQuitUp:effect(sfxUIDangerSaveQuitButtonRelease[0],-820);break;
                case Cue::doomNextDown:effect(sfxUIDangerContinueButtonPress[0],-820);break;
                case Cue::doomNextUp:effect(sfxUIDangerContinueButtonRelease[0],-820);break;
                case Cue::doomCashDown:effect(sfxUIDangerCashOutButtonPress[0],-820);break;
                case Cue::doomCashUp:effect(sfxUIDangerCashOutButtonRelease[0],-820);break;
                case Cue::starGateUp:effect(sfxUIMenuStargateRelease[0],-720);break;
                case Cue::starAward:effect(sfxUIStarAchieveSuccess[0],-650);break;
                case Cue::starSpin:
                    defer(spinFirst,take(sfxUIMapSpinStarWhoosh,lastNote),-700);
                    defer(spinSecond,take(sfxUIMapSpinStarWhoosh,lastNote),-700);break;
                case Cue::beltArrive:effect(sfxUIGameConveyorArrive[0],-720);break;
                case Cue::pyramid:effect(sfxUIGameRewardPyramid[0],-670);break;
                case Cue::discAttack:plantFx(take(sfxPlantBloomerangeAttack,lastDiscAttack));break;
                case Cue::discHit:plantFx(take(sfxPlantBloomerangeImpact,lastDiscHit));break;
                case Cue::discPower:break; // The sustained layer follows boost, pause and scene changes.
                case Cue::discEnd:plantFx(take(sfxPlantBloomerangeNitroLPEnd,lastDiscEnd));break;
                case Cue::noteOpen:effect(sfxUIGameRewardMap[0],-670);break;
                case Cue::cannon:plantFx(sfxRepeaterCannonFire[0]);break;
                case Cue::cannonHit:plantFx(take(sfxPlantPeapodImpactNitro,lastCannon));break;
                case Cue::rapidFire:
                    for(int id:sfxPeashooterFood)plantFx(id);
                    break;
                case Cue::bloom:plantFx(sfxPlantSunflowerNitro[0]);break;
                case Cue::fortify:plantFx(sfxPlantWallNutNitro[0]);break;
                case Cue::cloneMines:plantFx(sfxPlantPotatoNitro[0]);break;
                case Cue::cabbageVolley:plantFx(sfxPlantCabbagePultNitro[0]);break;
                case Cue::lob:plantFx(take(sfxCabbagePultThrow,lastThrow));break;
                case Cue::lobImpact:plantFx(take(sfxCabbagePultImpact,lastLand));break;
                case Cue::volleyImpact:plantFx(sfxPlantCabbagePultImpactNitro[0]);break;
                case Cue::bagDrop:effect(sfxUIGamePrizeMoneyBagDrop[0],-830);break;
                case Cue::bagOpen:effect(sfxUIGameRewardCoinBag[0],-670);break;
                case Cue::freezeOne:plantFx(sfxIcebergLettuceFreeze[0]);break;
                case Cue::freezeBoard:plantFx(sfxIcebergLettuceFreezePF[0]);break;
                case Cue::boneCharge:effect(sfxTombRaiserPuke[0],-780);break;
                case Cue::boneThrow:effect(sfxTombRaiserThrow[0],-770);break;
                case Cue::tombRise:effect(sfxTombRise[0],-790);break;
                case Cue::shellHit:
                    effect(take(sfxPharaohShell,lastShell),-860);
                    if(chance(pharaohChance))pharaohCall();
                    break;
                case Cue::shellBreak:effect(take(sfxZombEgyptPharaohImpactBreak,lastShellBreak),-730);break;
                case Cue::bonk:for(int id:sfxBonk)plantFx(id);break;
                case Cue::uppercut:for(int id:sfxPlantBonkChoyImpactFinal)plantFx(id);break;
                case Cue::flurry:plantFx(sfxPlantBonkChoyNitro[0],flurryMix);break;
                case Cue::flurryHit:plantFx(sfxPlantBonkChoyImpactNitro[0]);break;
                case Cue::scorch:effect(sfxZombEgyptExplorerMvmtBurn[0],-755);break;
                case Cue::powerOn:
                    effect(powerClick,-690);defer(powerVoiceLead,take(sfxUIPowerUpMenuSelect,lastPower),-800);break;
                case Cue::powerOff:effect(sfxUIPowerUpMenuTimeUp[0],-650);break;
                case Cue::pinch:effect(sfxUIPowerUpPincher[0],-610);break;
                case Cue::sweep:effect(take(sfxUIPowerUpFlick,lastFlick),-720);break;
                case Cue::zap:{
                    // Electrocute entry 5e5808. The bank varies volume
                    // by 2 dB and pitch by 50 cents with two takes.
                    auto pitch=std::uniform_int_distribution<int>(-50,50)(variations);
                    auto volume=std::uniform_int_distribution<int>(-200,200)(variations);
                    effect(take(sfxLightningReedElectrocutePF,lastShock),-1040+volume,std::exp2(pitch/1200.));break;
                }
                case Cue::panelHit:effect(take(sfxCamelPanelHit,lastBoard),-620);break;
                case Cue::panelBreak:
                    effect(take(sfxCamelPanel,lastPanel),-630);
                    if(chance(panelChance))defer(panelLead,take(sfxCamelFall,lastFall),-780);
                    break;
                case Cue::crumble:effect(take(sfxZombEgyptGraveCrumble,lastGrave),-670);break;
                case Cue::sandWarning:effect(sfxUIGameSandstorm[0],-770);break;
                case Cue::sandRumble:effect(sfxGravestonerumble[0],-900);break;
                case Cue::siphon:raSiphon();break;
                case Cue::raDeath:effect(sfxRaZombieDeath[0],std::uniform_int_distribution<int>(-600,-400)(variations));break;
                case Cue::logo:effect(logoSound,-650);break;
                case Cue::pan:effect(panSound,-1300);break;
                case Cue::playDown:effect(playPress,-950);break;
                case Cue::playUp:effect(playRelease,-950);break;
                case Cue::nextDown:effect(continuePress,-950);break;
                case Cue::nextUp:effect(continueRelease,-950);break;
                case Cue::limb:effect(limbSound,-850);break;
                case Cue::mummyFall:effect(take(sfxZombGlobalBasicMvmtFall,lastMummyFall),-840);break;
                case Cue::ice:effect(iceSound,-1200);break;
                case Cue::fire:effect(fireSound,-1900);break;
                case Cue::toss:effect(pick({toss1,toss2}),-1950);break;
                case Cue::punch:effect(punchSound,-1750);break;
                case Cue::coinFall:effect(coinFalls,-950);break;
                case Cue::doubleBloom:plantFx(sfxPlantTwinSunflowerNitro[0]);break;
                case Cue::kernelStart:plantFx(take(sfxPlantKernelPultAttack,lastKernel));break;
                case Cue::kernelFood:plantFx(take(sfxPlantKernelPultNitro,lastButter));break;
                case Cue::kernelLand:plantFx(take(sfximpactkernelpult,lastKernelImpact));break;
                case Cue::melonStart:plantFx(take(sfxPlantMelonPultAttack,lastMelon));break;
                case Cue::melonFood:plantFx(sfxPlantMelonPultNitro[0]);break;
                case Cue::melonLand:plantFx(take(sfxPlantMelonPultImpact,lastMelonImpact));break;
                case Cue::busterBite:plantFx(sfxGraveBusterChomp[0]);break;
                case Cue::jewelSpawn:effect(sfxChime[0],-900);break;
                case Cue::jewelGround:effect(sfxGrassStep[0],-950);break;
                case Cue::jewelGet:effect(sfxUIGameRewardJewel[0],-900);break;
                case Cue::keyGround:effect(sfxUIGameRewardKeyDrop[0],-850);break;
                case Cue::keyGet:effect(sfxUIGameRewardKey[0],-700);break;
                case Cue::silver:effect(coinReward,-1300);break;
                case Cue::mowerEnter:effect(newMower,-1550);break;
                case Cue::arrival:effect(daveEnter,-1350);break;
                case Cue::tacoBite:stop(voice);effect(tacoChomp,-950);break;
                case Cue::shot:effect(pick({peaSound,peaSound2}),-1100);break;
                case Cue::splat:{
                    static constexpr int hits[]={splat1,splat2,splat3};
                    effect(take(hits,lastSplat),-780);break;
                }
                case Cue::bite:effect(chewSound,softLevel);break;
                case Cue::crunch:{
                    int cents=std::uniform_int_distribution<int>(chompFlat,chompSharp)(variations);
                    int db=std::uniform_int_distribution<int>(chompMin,chompMax)(variations);
                    effect(pick({chomp1,chomp2}),db,std::exp2(cents/1200.));break;
                }
                case Cue::finishBite:effect(sfxGulp[0],gulpLevel);break;
                case Cue::coneHit:effect(pick({coneHit1,coneHit2}),-1150);break;
                case Cue::bucketHit:effect(pick({bucketHit1,bucketHit2}),-1150);break;
                case Cue::prize:effect(prizePickup,-700);break;
                case Cue::mineRise:effect(mineRiseSound,-1050);break;
                case Cue::gullCall:
                    effect(take(gullCalls,lastGull),std::uniform_int_distribution<int>(-1300,-600)(variations),
                           std::exp2(std::uniform_int_distribution<int>(-125,125)(variations)/1200.));
                    break;
                case Cue::gullFlap:
                    effect(take(gullWings,lastWing),std::uniform_int_distribution<int>(-4100,-3100)(variations));
                    break;
                case Cue::gullLoss:effect(take(gullDeath,lastSquawk),std::uniform_int_distribution<int>(-1400,-900)(variations),
                           std::exp2(std::uniform_int_distribution<int>(-202,328)(variations)/1200.));break;
                case Cue::barrelHit:effect(take(fxbarrelHit,lastCrew[0]),-1550);break;
                case Cue::barrelBreak:effect(take(fxbarrelBreak,lastCrew[1]),-1050);break;
                case Cue::parrotVoice:effect(take(fxparrotVoice,lastCrew[2]),-1050);break;
                case Cue::parrotWings:effect(take(fxparrotWings,lastCrew[3]),-3100);break;
                case Cue::impVoices:effect(take(fximpVoices,lastCrew[4]),-1050);break;
                case Cue::boatShoot:effect(fxboatShoot[0],-1050);break;
                case Cue::boatBreak:effect(fxboatBreak[0],-1050);break;
                case Cue::boatEnd:effect(fxboatEnd[0],-1050);break;
                case Cue::boatRoll:effect(fxboatRoll[0],-1050);break;
                case Cue::cocoFire:effect(fxcocoFire[0],-1050);break;
                case Cue::cocoBoom:effect(fxcocoBoom[0],-1050);break;
                case Cue::cocoPower:effect(fxcocoPower[0],-1050);break;
                case Cue::beanKick:effect(fxbeanKick[0],-1050);break;
                case Cue::beanPower:effect(fxbeanPower[0],-1050);break;
                case Cue::beanPick:effect(fxbeanPick[0],-1050);break;
                case Cue::snapAttack:effect(take(snapBreath,lastBreath),-1100);break;
                case Cue::snapPower:effect(snapRoar[0],-700);break;
                case Cue::spikePower:effect(spikeWhirl[0],-700);break;
                case Cue::swingRope:{
                    int gain=std::uniform_int_distribution<int>(ropeLow,ropeHigh)(variations);
                    int cents=std::uniform_int_distribution<int>(ropePitchMin,ropePitchMax)(variations);
                    effect(take(deckSwing,lastRope),gain,std::exp2(cents/1200.));break;}
                case Cue::mower:effect(g.pirateDay()?deckEngine[0]:g.egypt()?sfxEgyptLawnmower[0]:mowerSound,-800);break;
                case Cue::blast:effect(mineSound,-650);break;
                case Cue::click:effect(clickSound,-1050);break;
                case Cue::plant:effect(pick({plantSound,plantSound2}),-900);break;
                case Cue::dig:effect(pick({digSoil1,digSoil2,digSoil3}),-900);break;
                case Cue::shovelLift:effect(digSound,-1150);break;
                case Cue::select:effect(seedSound,-1600);break;
                case Cue::coin:effect(coinSound,-650);break;
                case Cue::sun:effect(take(sunTakes,lastSun),-900);break;
                case Cue::hugeWarning:case Cue::secondWarning:case Cue::lastWarning:
                    effect(logoSound,-950);
                    if(cue==Cue::hugeWarning)warningCrowd(g,hugeCalls);
                    if(cue==Cue::secondWarning)warningCrowd(g,secondHugeCalls);
                    break;
                case Cue::flagSiren:effect(sfxSiren[0],std::uniform_int_distribution<int>(-1150,-750)(variations));break;
                case Cue::finalWave:effect(waveSound,-1250);warningCrowd(g,finalCalls);break;
                case Cue::incoming:announceIncoming(g);break;
                // This bank predates fast-forward. Pair the tab sweep with
                // the zoom accent, leaving speech and music at native pitch.
                case Cue::fastOn:effect(optionTabPress,-920,1.30);effect(zoomRelease,-640,1.24);break;
                case Cue::fastOff:effect(optionTabRelease,-920,.92);effect(zoomPress,-620,.83);break;
                case Cue::groan:case Cue::crowd:
                    if(incomingActive)break;
                    if(g.pirateDay())pirateVoice(cue==Cue::crowd?-1730:-1500);
                    else if(g.egypt())effect(take(egyptGroans,lastWarning),cue==Cue::crowd?-1730:-1500);
                    else walkerVoice(cue==Cue::crowd);
                    break;
                case Cue::egyptGroan:
                    if(g.pirateDay())pirateVoice(-1580);
                    else effect(take(egyptGroans,lastEgypt),-1580);
                    break;
                case Cue::ready:effect(readySound,-1050);break;
                case Cue::set:effect(setSound,-1050);break;
                case Cue::startPlant:effect(g.memoryDay()?sfxUIGameWaveMatch[0]:startPlantSound,-950);break;
                case Cue::cardFlip:effect(sfxZombEgyptMatchFlip[0],-640);break;
                case Cue::cardSuccess:effect(sfxZombEgyptMatchSuccess[0],-600);break;
                default:break;
                }
            }
        }
        g.cues.clear();
    }
};

