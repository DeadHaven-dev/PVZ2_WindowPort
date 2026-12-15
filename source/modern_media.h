#pragma once
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <d2d1.h>
#include <dwrite_3.h>
#include <wincodec.h>
#include <xaudio2.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <vector>
#include <stdexcept>
#include <thread>
#include <tuple>
#include <string>

#include <windowsx.h>
#include <mmsystem.h>

namespace adventure {
using Microsoft::WRL::ComPtr;
using namespace std;
namespace fs=std::filesystem;
using Clock=chrono::steady_clock;
inline void check(HRESULT hr){if(FAILED(hr))throw runtime_error("Windows graphics or audio initialization failed.");}
struct Reader {
    ifstream f;
    explicit Reader(const fs::path& path):f(path,ios::binary){f.exceptions(ios::badbit|ios::failbit);}
    void bytes(void* p,size_t len){f.read((char*)p,len);}
    template<typename T>T get(){T value;bytes(&value,sizeof value);return value;}
    unsigned n(unsigned limit=100000){auto v=get<unsigned>();if(v>limit)throw runtime_error("Invalid content size");return v;}
    string str(){string s(n(1024),0);bytes(s.data(),s.size());return s;}
};
struct Layer {unsigned tile,mask;float opacity;D2D1_MATRIX_3X2_F mat;};
static_assert(sizeof(Layer)==36);
struct Track {
    unsigned fps; int trigger;float pivotX,pivotY,scale;
    bool loop=false;
    vector<vector<Layer>> frames;
    // Map PAMs store a nested display-list slot in place of an armor mask.
    // Pair those slots once. Particles can enter or leave between frames.
    vector<vector<int>> following;
    void linkScene(){
        following.resize(frames.size());
        vector<int> indices;
        for(size_t i=0;i<frames.size();++i){
            auto& next=frames[(i+1)%frames.size()];
            auto& links=following[i];
            fill(indices.begin(),indices.end(),-1);
            for(int j=0;j<int(next.size());++j){
                auto id=next[j].mask;
                if(!id||id>100000)throw runtime_error("Bad map layer identity. Rebuild the art pack.");
                if(id>=indices.size())indices.resize(id+1,-1);
                indices[id]=j;
            }
            for(auto& l:frames[i])links.push_back(l.mask<indices.size()?indices[l.mask]:-1);
        }
    }
    // Tween only a continuing layer. Normalize the interpolated axes back
    // to their authored lengths so rotation does not shrink the sprite.
    static Layer sample(const Layer& a,const Layer& b,float f){
        if(f<=0||a.tile!=b.tile||a.mask!=b.mask)return a;
        auto& x=a.mat;auto& y=b.mat;
        float dx=y._31-x._31,dy=y._32-x._32;
        if(dx*dx+dy*dy>96*96)return a;
        Layer out=a;auto& m=out.mat;
        auto axis=[&](float& u,float& v,float endX,float endY){
            if(u==endX&&v==endY)return true;
            float dot=u*endX+v*endY;
            if(dot<=0)return false;
            float l0=sqrtf(u*u+v*v),l1=sqrtf(endX*endX+endY*endY);
            if(dot<.7f*l0*l1||l1>2*l0||l0>2*l1)return false;
            u+=(endX-u)*f;v+=(endY-v)*f;
            float scale=(l0+(l1-l0)*f)/sqrtf(u*u+v*v);
            u*=scale;v*=scale;return true;
        };
        if(!axis(m._11,m._12,y._11,y._12)||!axis(m._21,m._22,y._21,y._22))return a;
        m._31+=dx*f;m._32+=dy*f;out.opacity+=(b.opacity-a.opacity)*f;
        return out;
    }
    double duration() const{return frames.size()/double(fps);}
    double release() const{return trigger<0?min(.25,duration()*.45):trigger/double(fps);}
};
// Keep the artwork file-backed so visiting one island doesn't copy every
// world's texture pages into the player's private working set.
struct AtlasFile {
    const BYTE* data=nullptr;
    size_t length=0;
    AtlasFile()=default;
    AtlasFile(const AtlasFile&)=delete;
    AtlasFile& operator=(const AtlasFile&)=delete;
    ~AtlasFile(){if(data)UnmapViewOfFile(data);}
    void open(const wchar_t* path){
        HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(file==INVALID_HANDLE_VALUE)throw runtime_error("Missing content/art.pak");
        LARGE_INTEGER n{};
        HANDLE mapping=GetFileSizeEx(file,&n)?CreateFileMappingW(file,nullptr,PAGE_READONLY,0,0,nullptr):nullptr;
        CloseHandle(file);
        if(!mapping)throw runtime_error("Cannot map content/art.pak");
        data=static_cast<const BYTE*>(MapViewOfFile(mapping,FILE_MAP_READ,0,0,0));
        CloseHandle(mapping);
        if(!data)throw runtime_error("Cannot read content/art.pak");
        length=size_t(n.QuadPart);
    }
};
struct Tile {unsigned w,h;const BYTE* pixels;ComPtr<ID2D1Bitmap> bitmap,impact,charged;
    int page=-1;
    unsigned u=0,v=0;
};
struct SpritePage {
    static constexpr unsigned width=512;
    unsigned height=0;
    vector<unsigned> parts;
    ComPtr<ID2D1Bitmap> bitmap;
};
struct Art {
    AtlasFile atlas;
    vector<Tile> tiles;
    vector<SpritePage> pages;
    // Group small animation parts in pack order. A page is uploaded only
    // when one of its frames is drawn. Large backgrounds stay independent.
    void layoutPages(){
        unsigned x=0,y=0;
        for(unsigned i=0;i<tiles.size();++i){
            auto& t=tiles[i];
            if(t.w>160||t.h>160)continue;
            if(x+t.w+2>SpritePage::width){x=0;y=pages.back().height;}
            if(pages.empty()||y+t.h+2>512){pages.emplace_back();x=y=0;}
            auto& page=pages.back();
            t.page=int(pages.size()-1);t.u=x+1;t.v=y+1;
            page.parts.push_back(i);page.height=max(page.height,y+t.h+2);
            x+=t.w+2;
        }
    }
    map<string,unsigned> images;
    map<string,Track,less<>> tracks;
    void load(bool selectorOnly=false){
        atlas.open(L"content/art.pak");
        Reader file(L"content/art.pak");
        char hdr[8];file.bytes(hdr,8);
        if(memcmp(hdr,"PVZ1363A",8))throw runtime_error("Wrong art pack version.");
        while(!file.str().empty()){
            auto w=file.n(4096),h=file.n(4096);
            const auto offset=size_t(file.f.tellg()),bytes=size_t(w)*h*4;
            if(!bytes||offset>atlas.length||bytes>atlas.length-offset)throw runtime_error("Invalid texture in content/art.pak");
            tiles.push_back({w,h,atlas.data+offset,{}});
            file.f.seekg(bytes,ios::cur);
        }
        for(auto n=file.n();n--;){auto key=file.str();images[key]=file.n(unsigned(tiles.size()-1));}
        // The campaign selector needs the portal and lock clips at the front of the pack.
        auto count=file.n();
        if(selectorOnly)count=min(6u,count);
        for(auto n=count;n--;){
            auto key=file.str();auto& t=tracks[key];t.fps=file.n(240);t.frames.resize(file.n(10000));
            t.trigger=file.get<int>();t.pivotX=file.get<float>();t.pivotY=file.get<float>();t.scale=file.get<float>();
            if(!t.fps || t.frames.empty())throw runtime_error("Empty animation.");
            for(auto& f:t.frames){
                f.resize(file.n(5000));file.bytes(f.data(),sizeof(Layer)*f.size());
                // Dragon damage overlays accumulate as each phase loses armor.
                if(key.starts_with("dragon/"))for(auto& layer:f)
                    if(layer.mask&&layer.mask<=7)layer.mask=1u<<(layer.mask-1);
                // The last layer of every chewing frame is gravebuster_dirt.
                // It stays on the lawn as the plant and stone descend together.
                if(key=="gravebuster/attack1"&&!f.empty()){
                    for(auto& layer:f)layer.mask=1;
                    f.back().mask=2;
                }
                for(auto& l:f)if(l.tile>=tiles.size())throw runtime_error("Invalid layer.");
            }
            if(key.starts_with("POPANIM_WORLDMAP_"))t.linkScene();
            t.loop=loops(key);
        }
        layoutPages();
    }
    const Track* lookup(string_view id) const{
        auto i=tracks.find(id);return i==tracks.end()?nullptr:&i->second;
    }
    double duration(string_view id)const{auto t=lookup(id);return t?t->duration():.42;}
    static bool loops(string_view key);
};

struct Sound {
    struct Clip {
        WAVEFORMATEX fmt{};vector<BYTE> pcm;vector<string> layers;
        vector<Clip*> takes;
        size_t avoidRepeat=0;
        vector<Clip*> recent;
        Clip& pick(minstd_rand& rng){
            if(takes.empty())return *this;
            size_t n=uniform_int_distribution<size_t>(0,takes.size()-1-recent.size())(rng);
            for(auto* take:takes){
                if(find(recent.begin(),recent.end(),take)!=recent.end())continue;
                if(n--)continue;
                if(avoidRepeat){
                    if(recent.size()==min(avoidRepeat,takes.size()-1))recent.erase(recent.begin());
                    recent.push_back(take);
                }
                return *take;
            }
            return *this;
        }
    };
    map<string,Clip> clips;
    ComPtr<IXAudio2> engine;
    IXAudio2MasteringVoice* master=nullptr;
    IXAudio2SourceVoice *song=nullptr,*fading=nullptr;
    IXAudio2SourceVoice *speedCue=nullptr,*speech=nullptr,*wizard=nullptr,*pickup=nullptr;
    IXAudio2SourceVoice *roll=nullptr,*bounce=nullptr,*flame=nullptr;
    IXAudio2SourceVoice *disco=nullptr,*shield=nullptr,*walk=nullptr;
    IXAudio2SourceVoice *jester=nullptr,*dragon=nullptr,*ambience=nullptr;
    IXAudio2SourceVoice *spaceAccent=nullptr,*hologram=nullptr,*imp=nullptr,*parrot=nullptr,*glow=nullptr;
    bool inSpace=false;
    IXAudio2SourceVoice *neonStun=nullptr,*sparkle=nullptr,*cactus=nullptr,*storm=nullptr,*conveyor=nullptr;
    vector<IXAudio2SourceVoice*> voices;
    // 13.6.3 Pharaoh containers have separate voice limits for knocks, breaks and speech.
    array<IXAudio2SourceVoice*,8> coffin{};
    bool coffinVocal(){return !coffin[7]&&uniform_int_distribution<int>(1,100)(soundRng)<=5;}
    bool mute=false,testing=false,musicEnabled=true,effectsEnabled=true;
    string music,genre;
    minstd_rand soundRng{GetTickCount()};
    int flagIndex=0;
    // The music bank's trigger actions target short MIDI sequences. Keep
    // their beats on the voice's sample clock across pause and fast-forward.
    array<UINT64,4> notes{};
    void trigger(UINT64 grid,initializer_list<UINT64> offsets){
        if(!song||notes[0])return;
        XAUDIO2_VOICE_STATE s{};song->GetState(&s);
        auto start=(s.SamplesPlayed/grid+1)*grid;
        size_t i=0;
        for(auto offset:offsets)notes[i++]=start+offset;
    }
    bool variedJam()const{return genre=="jam_pop"||genre=="jam_rap"||genre=="jam_metal";}
    string nextPart(){
        // Segment weights from playlists 1048519438, 878254119 and 350245687's metal branch.
        int i=genre=="jam_pop"?discrete_distribution<int>{50,60,50,30}(soundRng):
              genre=="jam_rap"?discrete_distribution<int>{45,50,50,50}(soundRng):
              uniform_int_distribution<int>(0,5)(soundRng);
        return i?genre+to_string(i):genre;
    }
    void jam(const string& next){
        if(music!="eighties"||genre==next)return;
        if(fading)fading->DestroyVoice();
        fading=song;song=nullptr;genre=next;notes={};
        play(next.empty()?music:next,fading?0.f:.34f,true);
        if(!song&&fading){fading->DestroyVoice();fading=nullptr;}
        if(!next.empty()&&next!="jam_rap")play("jamTransition"+to_string(soundRng()%6),.3f);
    }
    void waveLayers(){
        // Dark Ages and Jurassic Marsh share the wave.wav source (1202518).
        // Mix once at load so the last taps overlap the music after its entry cue.
        auto valid=[&](const char* key){
            auto it=clips.find(key);
            return it!=clips.end()&&it->second.fmt.nSamplesPerSec==32000&&it->second.fmt.nChannels==2;
        };
        if(!valid("wave"))return;
        auto& source=clips.at("wave").pcm;
        auto mix=[&](const char* key,int entry,int frames,float gain,int fade,double spacing,int taps){
            if(!valid(key)||source.size()<(2824+frames)*4)return;
            auto& pcm=clips.at(key).pcm;
            pcm.insert(pcm.begin(),entry*4,0);
            vector<float> echo(min(pcm.size()/4,size_t(round((taps-1)*spacing))+frames)*2);
            for(int t=0;t<taps;++t,gain*=.501187f){
                int offset=int(round(t*spacing))*2;
                for(int i=0;i<frames*2&&offset+i<echo.size();++i){
                    short s;memcpy(&s,source.data()+2824*4+2*i,2);
                    echo[offset+i]+=s*gain*min(1.f,(frames-i/2)/float(frames-fade));
                }
            }
            for(size_t i=0;i<echo.size();++i){
                short s;memcpy(&s,pcm.data()+2*i,2);
                s=short(clamp(s+echo[i],-32768.f,32767.f));memcpy(pcm.data()+2*i,&s,2);
            }
        };
        for(auto key:{"darkFlagIntro","darkFlag2Intro","darkFinalIntro"})mix(key,64369,44062,.501187f,3365,10000,9);
        for(auto key:{"dinoFlagIntro","dinoFlag2Intro"})mix(key,0,44062,1,3365,320000./27,9);
        for(auto key:{"beachFlagIntro","beachFlag2Intro","beachFinalIntro"})mix(key,0,44062,1,3365,10000,9);
        // Modern's ninth tap starts at the first loop sample. Mix it into
        // the first pass only, then loop from the same phase in the score.
        if(valid("modernFlagIntro")&&valid("modernFlag")){
            auto& intro=clips.at("modernFlagIntro").pcm;
            auto& body=clips.at("modernFlag").pcm;
            constexpr size_t tail=44062*4;
            if(body.size()>tail){
                intro.insert(intro.end(),body.begin(),body.begin()+tail);
                rotate(body.begin(),body.begin()+tail,body.end());
            }
        }
        for(auto key:{"modernFlagIntro","modernFlag2Intro"})mix(key,0,44062,1,3365,480000./59,9);
        mix("modernLoss",0,70974,.501187f,30276,0,1);
        mix("beachLoss",0,70974,.501187f,30276,0,1);
        mix("dinoLoss",0,70974,.501187f,30276,0,1);
    }
    void load(){
        // A launcher rebuild can leave old WAVs beside the current takes.
        // Limit playback to the recordings selected by this import.
        ifstream manifest("content/audio.tsv");
        set<string> active;
        for(string row;getline(manifest,row);)active.insert(row.substr(0,row.find('\t')));
        if(active.empty())throw runtime_error("Missing audio index. Rebuild the game in the launcher.");
        for(auto& p:fs::directory_iterator("content")){
            if(p.path().extension()!=L".wav"||!active.erase(p.path().stem().string()))continue;
            Reader f(p.path());char header[12];f.bytes(header,12);
            if(memcmp(header,"RIFF",4)||memcmp(header+8,"WAVE",4))throw runtime_error("Audio format mismatch");
            auto key=p.path().stem().string();
            auto& clip=clips[key];
            if(auto sep=key.find('+');sep!=string::npos&&key.find('@')==string::npos)
                clips[key.substr(0,sep)].layers.push_back(key);
            // @N encodes the number of recent takes to exclude. Map nodes stay
            // stable as other recordings load, including the base take.
            if(auto sep=key.find('@');sep!=string::npos){
                auto& base=clips[key.substr(0,sep)];
                if(base.takes.empty())base.takes.push_back(&base);
                base.avoidRepeat=key[sep+1]-'0';
                base.takes.push_back(&clip);
            }
            while(clip.pcm.empty()){
                auto id=f.get<DWORD>();auto n=f.n(100000000);
                auto next=f.f.tellg()+streamoff(n+(n&1));
                if(id==0x20746d66)f.bytes(&clip.fmt,min<size_t>(n,16));
                if(id==0x61746164){clip.pcm.resize(n);f.bytes(clip.pcm.data(),n);break;}
                f.f.seekg(next);
            }
            if(clip.fmt.wFormatTag!=WAVE_FORMAT_PCM||!clip.fmt.nChannels||clip.fmt.wBitsPerSample!=16)
                throw runtime_error("Invalid PCM format");
        }
        if(!active.empty())throw runtime_error("Missing imported sound: "+*active.begin());
        waveLayers();
        if(SUCCEEDED(XAudio2Create(engine.GetAddressOf()))){
            if(FAILED(engine->CreateMasteringVoice(&master)))engine.Reset();
            else master->SetVolume(testing?0.f:.8f);
        }
    }
    Clock::time_point sparkleStop{};
    float sparkleGain=0;
    void gc(){
        if(sparkle&&sparkleStop!=Clock::time_point{}){
            float left=chrono::duration<float>(sparkleStop-Clock::now()).count();
            if(left<=0)stopCue(sparkle);
            else sparkle->SetVolume(sparkleGain*left);
        }
        if(song&&(fading||variedJam()||notes[0])){
            XAUDIO2_VOICE_STATE s{};song->GetState(&s);
            while(notes[0]&&s.SamplesPlayed>=notes[0]){
                if(genre=="jam_rap")play("jamMC"+to_string(soundRng()%27),.22f);
                if(genre=="jam_pop")play("jamSparkle"+to_string(soundRng()%3),.24f);
                if(genre=="jam_punk")play("jamPunk"+to_string(soundRng()%6),.24f);
                notes={notes[1],notes[2],notes[3],0};
            }
            if(fading){
                // Both sides of switch 350245687 fade over 500 ms at 32 kHz.
                float t=min(1.f,s.SamplesPlayed/16000.f);
                fading->SetVolume(.34f*sqrtf(1-t));song->SetVolume(.34f*sqrtf(t));
                if(t==1){fading->DestroyVoice();fading=nullptr;}
            }
            if(s.BuffersQueued<2&&variedJam()){
                auto i=clips.find(nextPart());
                if(i!=clips.end()){
                    auto& pcm=i->second.pcm;
                    XAUDIO2_BUFFER b{};b.pAudioData=pcm.data();b.AudioBytes=UINT32(pcm.size());
                    song->SubmitSourceBuffer(&b);
                }
            }
        }
        erase_if(voices,[this](auto v){XAUDIO2_VOICE_STATE s{};v->GetState(&s,XAUDIO2_VOICE_NOSAMPLESPLAYED);
            if(s.BuffersQueued)return false;
            for(auto& slot:coffin)if(slot==v)slot=nullptr;
            for(auto slot:{&speedCue,&speech,&wizard,&roll,&bounce,&flame,&disco,&shield,&walk,&jester,&dragon,&neonStun,&sparkle,&cactus,&storm,&conveyor,&ambience,&pickup,&spaceAccent,&hologram,&imp,&parrot,&glow})if(*slot==v)*slot=nullptr;
            v->DestroyVoice();return true;});
        if(inSpace&&!spaceAccent){
            // Three of the six equal-weight children play the same quiet WEM.
            static constexpr float gains[]={.6531f,.3273f,.2317f,.3273f};
            int slot=min(3,uniform_int_distribution<int>(0,5)(soundRng));
            play("spaceAccent"+to_string(slot),.55f*gains[slot]);
        }
    }
    void spaceAmbience(bool wind){
        inSpace=engine&&effectsEnabled;
        if(inSpace&&wind)play("spaceWind",.55f*.125893f);
    }
    void stopCue(IXAudio2SourceVoice*& v){
        if(!v)return;
        erase(voices,v);
        v->DestroyVoice();v=nullptr;
    }
    void lawnAmbience(const string& world){
        // LEVELMODULES.AmbientAudioSuffix, with the sound's gain in dB.
        // Egypt_Wind_BG has zero actions. Later lawns omit the property.
        stopCue(ambience);
        if(world=="tutorial")play("Play_Amb_Tutorial_Garden_BG_LP",.55f*.223872f); // -13
        else if(world=="pirate")play("Play_PVZ_Pirate_BG_WaterBubble_LP_02");
        else if(world=="cowboy")play("Play_WildWest_Wind",.55f*.050119f); // -26
    }
    void play(const string& key,float volume=.55f,bool loop=false,float pitch=1){
        if(key=="Play_UI_Map_Zomboss_Hologram_Off")stopCue(hologram);
        if(key.starts_with("Play_Zomb_Beach_Zomboss_")){
            if(key.ends_with("_Suction_Off")||key.ends_with("_Stun_Start")||key.ends_with("_Tangled_On")||key.ends_with("_Die_Start"))stopCue(dragon);
            if(key.ends_with("_Stun_Stop")||key.ends_with("_Tangled_Off")||key.ends_with("_Die_Start")){stopCue(neonStun);stopCue(shield);}
        }
        if(key=="Play_Zomb_Egypt_Sandstorm_End"||key=="Play_Zomb_IceAge_IceStorm_End")stopCue(storm);
        if(key=="Play_Plant_Cactus_Plantfood_Stop"){stopCue(cactus);return;}
        if(key=="Play_Zomb_Eighties_Zomboss_Stun_End")stopCue(neonStun);
        if(key=="Play_Zomb_Zomboss_Dino_Stun_Stop"||key=="Play_Zomb_Zomboss_Dino_Die_Start")stopCue(neonStun);
        if(key=="Play_Zomb_Zomboss_Eighties_Die_Start")track("");
        // Both Stop actions in the 13.6.3 bank fade the sparkle voice for one second.
        if(sparkle&&sparkleStop==Clock::time_point{}&&
           (key=="Play_Zomb_Eighties_Zombadu_Jam_Sparkle_End"||key=="Play_Zomb_Eighties_Zombadu_Die"))
            sparkleStop=Clock::now()+chrono::seconds(1);
        if(key=="Play_LostCity_Trap_Boulder_Rolling_Stop"){stopCue(roll);stopCue(bounce);return;}
        if(key=="Play_LostCity_Trap_Flame_Stop")stopCue(flame);
        if(key=="Play_Zomb_Future_Disco_Music_Stop"||key=="Play_Zomb_Future_Disco_Mvmt_Death")stopCue(disco);
        if(key=="Play_Zomb_Future_Protector_Die"){stopCue(walk);stopCue(shield);}
        if(key=="Play_Zomb_Future_Protector_Walk_Stop"){stopCue(walk);return;}
        if(key=="Play_Zomb_Future_Protector_Shield_Stop"){stopCue(shield);return;}
        if(key=="Play_Zomb_DarkAges_Jester_Spindown"||key=="Play_Zomb_DarkAges_Jester_Die_VO"||
           key=="Play_Zomb_DarkAges_Jester_Bells_Death")stopCue(jester);
        if(key=="dragonFireStop"||key=="Play_Zomb_DarkAges_Zomboss_Fire_Attack_End"||
           key=="Play_Zomb_DarkAges_Zomboss_Vulnerable_Roar_Start"||key=="Play_Zomb_DarkAges_Zomboss_Die_Start")stopCue(dragon);
        if(!engine || !(loop?musicEnabled:effectsEnabled))return;
        if(genre=="jam_punk"&&(key=="Play_Zomb_Eighties_Punk_Idle_Jam"||key=="Play_Zomb_Eighties_Punk_Walk_Jam"))
            trigger(1,{2909});
        if(genre=="jam_pop"&&key.starts_with("Play_Zomb_Eighties_Zombadu_Jam_Sparkle"))
            trigger(12800,{0,5817,10256,13879});
        if(genre=="jam_rap"){
            if(key=="Play_Zomb_Eighties_MC_Idle_Jam_01"||key=="Play_Zomb_Eighties_MC_Walk_Jam")trigger(15360,{0,8481,11520});
            if(key=="Play_Zomb_Eighties_MC_Idle_Jam_02")trigger(7680,{0,8481,11520});
        }
        if(key=="Play_Zomb_Eighties_Zomboss_Stun_Start")play("neonStunLoop",volume);
        if(key=="Play_Zomb_Zomboss_Dino_Stun_Start")play("Play_Zomb_Eighties_Zomboss_Stun_Start",volume);
        if(key=="Play_Zomb_Zomboss_Dino_Stun_Stop")play("Play_Zomb_Eighties_Zomboss_Stun_End",volume);
        if(key=="Play_Plant_Cactus_Plantfood_Start")play("cactusLoop",volume);
        // The APK posts these names but GLOBAL_DATA has neither event.
        if(key=="Play_UI_Future_PowerTile_Nitro_Activate")return play("foodArm",volume*.35f);
        if(key=="Play_UI_Future_PowerTile_Nitro_Transfer")return play("food",volume*.45f);
        if(key=="Play_Zomb_Future_Protector_Shield_Start"&&!shield)play("shieldLoop",volume);
        if(key=="Play_Zomb_DarkAges_Jester_Spinup"&&!jester)play("jesterLoop",volume);
        if(key=="Play_LostCity_Trap_Boulder_Start")play("boulderRoll",volume);
        if(key=="Play_LostCity_Trap_Boulder_Rolling_Bounce"&&!bounce)play("boulderBounce",volume);
        if(key=="Play_LostCity_Trap_Flame_Start")play("flameLoop",volume);
        auto i=clips.find(key=="jam_metal"?nextPart():key);if(i==clips.end())return;
        // Sibling Play actions have independent rolls and voice limits.
        for(auto& layer:i->second.layers)play(layer,volume,false,pitch);
        IXAudio2SourceVoice** coffinSlot=nullptr;
        if(key.starts_with("Play_Zomb_Egypt_Pharaoh_Impact_")){
            bool vocal=key.ends_with("_Hit+1"),hit=key.ends_with("_Hit");
            if(vocal&&!coffinVocal())return;
            if(hit){
                volume*=.501187f; // -6 dB
                pitch*=exp2f(uniform_real_distribution<float>(-200,200)(soundRng)/1200);
            }else if(vocal){
                volume*=.354813f; // -9 dB
                pitch*=exp2f(uniform_real_distribution<float>(580,880)(soundRng)/1200);
            }
            int end=hit?4:vocal?8:7;
            for(int n=hit?0:vocal?7:4;n<end;++n)if(!coffin[n]){coffinSlot=&coffin[n];break;}
            if(!coffinSlot)return;
        }
        auto& c=i->second.pick(soundRng);
        bool fan=key=="Play_Zomb_Beach_Zomboss_Suction_On_Fan_Starts+1";
        auto slot=key=="Play_PrizePickup"?&pickup:
                  key=="Play_Imp_Vox"?&imp:key=="Play_Captain_Parrot"?&parrot:
                  key=="Play_Zomb_Global_Nitro_Mvmt_Glow"?&glow:
                  key.starts_with("spaceAccent")?&spaceAccent:key=="Play_UI_Map_Zomboss_Hologram_On+1"?&hologram:
                  key=="spaceWind"||key=="Play_Amb_Tutorial_Garden_BG_LP"||key=="Play_PVZ_Pirate_BG_WaterBubble_LP_02"||key=="Play_WildWest_Wind"?&ambience:
                  key=="Play_UI_PowerUp_WizardFinger"||key=="powerFlameLoop"?&wizard:
                  key.starts_with("Play_VO_CrazyDave_")||key.starts_with("Play_VO_TimeMachine_Emote_")||
                  key.starts_with("Play_VO_Zomboss_Scrawl_")?&speech:
                  key=="Play_Zomb_Egypt_Sandstorm_Start"||key=="Play_Zomb_IceAge_IceStorm_Start"?&storm:
                  key=="Play_ConveyorBelt_LP"?&conveyor:fan?&dragon:
                  key=="Play_Zomb_Beach_Zomboss_Stun_Start+1"||key=="Play_Zomb_Beach_Zomboss_Tangled_On+1"?&neonStun:
                  key=="Play_Zomb_Beach_Zomboss_Stun_Start+4"||key=="Play_Zomb_Beach_Zomboss_Tangled_Dizzy_Loop"?&shield:
                  key=="fastOn"||key=="fastOff"?&speedCue:key=="boulderRoll"?&roll:
                  key=="neonStunLoop"?&neonStun:key=="cactusLoop"?&cactus:
                  key=="Play_Zomb_Eighties_Zombadu_Jam_Sparkle_Start"?&sparkle:
                  key=="jesterLoop"?&jester:key=="dragonFireLoop"?&dragon:
                  key=="boulderBounce"?&bounce:key=="flameLoop"?&flame:key=="shieldLoop"?&shield:
                  key=="Play_Zomb_Future_Disco_Intro"?&disco:key=="Play_Zomb_Future_Protector_Walk_Start"?&walk:nullptr;
        if(slot)stopCue(*slot);
        if(voices.size()>=32&&!loop)return;
        IXAudio2SourceVoice* v=nullptr;
        if(FAILED(engine->CreateSourceVoice(&v,&c.fmt)))return;
        XAUDIO2_BUFFER buf{};buf.Flags=XAUDIO2_END_OF_STREAM;buf.pAudioData=c.pcm.data();buf.AudioBytes=UINT32(c.pcm.size());
        if(loop&&variedJam())buf.Flags=0;
        else if((loop&&key!="win"&&key!="loss"&&!key.ends_with("Win")&&!key.ends_with("Loss"))||slot==&ambience||slot==&glow||slot==&conveyor||slot==&storm||slot==&wizard||slot==&flame||slot==&bounce||slot==&walk||slot==&shield||slot==&jester||slot==&dragon||slot==&neonStun||slot==&cactus)
            buf.LoopCount=XAUDIO2_LOOP_INFINITE;
        if(fan||slot==&jester||slot==&cactus||slot==&sparkle||key=="powerFlameLoop"){
            // Authored delays for the secondary Play actions.
            static const vector<BYTE> silence(192000);
            XAUDIO2_BUFFER lead{};lead.pAudioData=silence.data();
            lead.AudioBytes=c.fmt.nAvgBytesPerSec*(slot==&jester?3:slot==&cactus?2:key=="powerFlameLoop"?5:10)/10;
            if(lead.AudioBytes>silence.size()){v->DestroyVoice();return;}
            if(FAILED(v->SubmitSourceBuffer(&lead))){v->DestroyVoice();return;}
        }
        // Both buffers share one XAudio clock. Pausing, skipping or leaving
        // the reward screen therefore affects the pickup music and menu together.
        if(loop||slot==&storm)if(auto intro=clips.find(key=="prizeMenu"&&music.ends_with("Prize")?music:
                music=="iceageFlag"&&key=="iceage"?"iceageFinalIntro":key+"Intro");intro!=clips.end()){
            XAUDIO2_BUFFER lead{};
            lead.pAudioData=intro->second.pcm.data();lead.AudioBytes=UINT32(intro->second.pcm.size());
            if(key=="egyptPreGame")lead.LoopCount=2;
            if(FAILED(v->SubmitSourceBuffer(&lead))){v->DestroyVoice();return;}
        }
        v->SetVolume(volume);v->SetFrequencyRatio(pitch);
        if(FAILED(v->SubmitSourceBuffer(&buf))||FAILED(v->Start())){v->DestroyVoice();return;}
        if(loop)song=v;else voices.push_back(v);
        if(slot)*slot=v;
        if(coffinSlot)*coffinSlot=v;
        if(slot==&sparkle){sparkleStop={};sparkleGain=volume;}
    }
    void track(const string& name){
        if(inSpace){inSpace=false;stopCue(spaceAccent);stopCue(ambience);stopCue(hologram);}
        if(name.empty()||name=="title"||name=="space"){
            for(auto& slot:coffin)stopCue(slot);
            for(auto slot:{&speech,&wizard,&roll,&bounce,&flame,&disco,&shield,&walk,&jester,&dragon,&neonStun,&sparkle,&cactus,&storm,&conveyor,&ambience,&imp,&parrot,&glow})stopCue(*slot);
        }
        bool twoFlags=name=="egyptFlag"||name=="pirateFlag"||name=="cowboyFlag"||name=="modernFlag"||
            name=="lostcityFlag"||name=="futureFlag"||name=="darkFlag"||name=="dinoFlag";
        if(name==music&&name!="iceageFlag"&&name!="beachFlag"&&!twoFlags)return;
        stopCue(pickup);
        if(song){song->DestroyVoice();song=nullptr;}
        if(fading){fading->DestroyVoice();fading=nullptr;}
        genre.clear();notes={};
        music=name;
        if(name=="iceageFlag"){
            // The three HugeWave pairs share the last loop with MainPath.
            static constexpr const char* waves[]={"iceageFlag","iceageFlag2","iceage"};
            play(waves[flagIndex++%3],.34f,true);
        }else if(name=="beachFlag"){
            static constexpr const char* waves[]={"beachFlag","beachFlag2","beachFlag3"};
            play(waves[flagIndex++%3],.34f,true);
        }else if(name=="egyptFinal"){
            play(flagIndex%2?"egyptFinal2":name,.34f,true);
            flagIndex=0;
        }else if(twoFlags){
            play(flagIndex++%2?name+"2":name,.34f,true);
        }else{
            flagIndex=0;
            if(!name.empty())play(name.ends_with("Prize")?"prizeMenu":name,.34f,true);
        }
    }
    void toggle(){mute=!mute;if(master)master->SetVolume(mute||testing?0.f:.8f);}
    void pause(bool on){if(engine){if(on)engine->StopEngine();else engine->StartEngine();}}
    ~Sound(){for(auto v:voices)v->DestroyVoice();if(song)song->DestroyVoice();if(fading)fading->DestroyVoice();if(master)master->DestroyVoice();}
};

constexpr float W=1366,H=768,OX=171;
struct Paint:Art {
    ComPtr<ID2D1Factory> factory;
    ComPtr<IDWriteFactory> dw;
    ComPtr<IDWriteFontCollection1> garden;
    void gameFont(){
        // Keep the OBB's UI and character fonts private to the game.
        ComPtr<IDWriteFactory5> factory5;
        ComPtr<IDWriteFontSetBuilder1> builder;
        ComPtr<IDWriteFontSet> set;
        if(FAILED(dw.As(&factory5))||FAILED(factory5->CreateFontSetBuilder(&builder)))return;
        for(auto name:{L"garden.ttf",L"terror.ttf",L"brianne.ttf",L"pico.ttf"}){
            ComPtr<IDWriteFontFile> file;
            auto path=fs::absolute(L"content")/name;
            if(FAILED(dw->CreateFontFileReference(path.c_str(),nullptr,&file))||
               FAILED(builder->AddFontFile(file.Get())))return;
        }
        if(FAILED(builder->CreateFontSet(&set)))return;
        factory5->CreateFontCollectionFromFontSet(set.Get(),&garden);
    }
    ComPtr<ID2D1HwndRenderTarget> hwnd;
    ComPtr<ID2D1RenderTarget> rt;
    ComPtr<ID2D1SolidColorBrush> brush;
    ComPtr<ID2D1LinearGradientBrush> headerShade;
    array<ComPtr<ID2D1RadialGradientBrush>,worldCount+1> portalGlow;
    map<int,ComPtr<IDWriteTextFormat>> fonts;
    // DirectWrite layouts are device independent. A single caption used
    // to be shaped five times per frame for the outline and the fill.
    using Caption=tuple<int,float,float,wstring,bool>;
    map<Caption,ComPtr<IDWriteTextLayout>> layouts;
    array<decltype(layouts)::iterator,384> layoutOrder{};
    size_t nextLayout=0;
    D2D1::Matrix3x2F screen;
    float zoom=1,ox=0,oy=0;
    void init(bool selectorOnly=false){
        check(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf()));
        check(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),(IUnknown**)dw.GetAddressOf()));
        gameFont();
        load(selectorOnly);
    }
    void release(){
        for(auto& t:tiles){t.bitmap.Reset();t.impact.Reset();t.charged.Reset();}
        for(auto& page:pages)page.bitmap.Reset();
        for(auto& glow:portalGlow)glow.Reset();
        headerShade.Reset();brush.Reset();rt.Reset();hwnd.Reset();
    }
    void size(UINT x,UINT y){
        if(!x||!y)return;
        zoom=min(x/W,y/H);ox=(x-W*zoom)/2;oy=(y-H*zoom)/2;
        screen=D2D1::Matrix3x2F::Scale(zoom,zoom)*D2D1::Matrix3x2F::Translation(ox,oy);
    }
    // Compare the projected rectangle with the same viewport clipped by begin().
    // Use both axes so flipped and rotated sprites keep all visible corners.
    bool visible(const D2D1::Matrix3x2F& m,float w,float h,float x=0,float y=0)const{
        auto center=m.TransformPoint(D2D1::Point2F(x+w*.5f,y+h*.5f));
        float rx=(abs(m._11)*w+abs(m._21)*h)*.5f+1;
        float ry=(abs(m._12)*w+abs(m._22)*h)*.5f+1;
        return center.x+rx>=ox&&center.x-rx<=ox+W*zoom&&center.y+ry>=oy&&center.y-ry<=oy+H*zoom;
    }
    void open(HWND window){
        RECT r;GetClientRect(window,&r);size(r.right,r.bottom);
        auto props=D2D1::RenderTargetProperties();props.dpiX=props.dpiY=96;
        check(factory->CreateHwndRenderTarget(props,D2D1::HwndRenderTargetProperties(window,
            D2D1::SizeU(max(1L,r.right),max(1L,r.bottom)),D2D1_PRESENT_OPTIONS_IMMEDIATELY),&hwnd));
        rt=hwnd;
    }
    void begin(){
        if(!brush)check(rt->CreateSolidColorBrush(D2D1::ColorF(0),&brush));
        rt->BeginDraw();rt->SetTransform(screen);rt->Clear(D2D1::ColorF(0x0c1f29));
        rt->PushAxisAlignedClip(D2D1::RectF(0,0,W,H),D2D1_ANTIALIAS_MODE_ALIASED);
    }
    void end(){
        rt->PopAxisAlignedClip();auto status=rt->EndDraw();
        if(status==D2DERR_RECREATE_TARGET)release();else check(status);
    }
    ID2D1Bitmap* texture(unsigned i){
        auto& t=tiles[i];
        if(!t.bitmap)check(rt->CreateBitmap(D2D1::SizeU(t.w,t.h),t.pixels,t.w*4,
            D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED)),&t.bitmap));
        return t.bitmap.Get();
    }
    ID2D1Bitmap* spritePage(int index){
        auto& page=pages[index];
        if(!page.bitmap){
            constexpr unsigned pitch=SpritePage::width*4;
            vector<BYTE> pixels(pitch*page.height);
            for(auto i:page.parts){
                auto& t=tiles[i];
                // Extend edge pixels one texel to keep linear filtering local.
                for(unsigned row=0;row<t.h+2;++row){
                    auto src=t.pixels+(clamp(row,1u,t.h)-1)*t.w*4;
                    auto dst=pixels.data()+(t.v+row-1)*pitch+t.u*4;
                    memcpy(dst,src,t.w*4);
                    memcpy(dst-4,src,4);
                    memcpy(dst+t.w*4,src+(t.w-1)*4,4);
                }
            }
            check(rt->CreateBitmap(D2D1::SizeU(page.width,page.height),pixels.data(),pitch,
                D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED)),&page.bitmap));
        }
        return page.bitmap.Get();
    }
    // Keep hit frames opaque inside the silhouette. Flashing with global opacity
    // lets the lawn and other body parts show through the character.
    ID2D1Bitmap* highlightTexture(unsigned i,bool carrier){
        auto& t=tiles[i];
        auto& result=carrier?t.charged:t.impact;
        if(!result){
            vector<BYTE> pixels(t.pixels,t.pixels+size_t(t.w)*t.h*4);
            for(size_t j=0;j<pixels.size();j+=4){
                if(carrier){
                    // Premultiplied BGRA. Leave the source alpha and blue channel intact.
                    pixels[j+1]=pixels[j+3];
                    pixels[j+2]=BYTE((pixels[j+2]*4+pixels[j+3])/5);
                }else for(int c=0;c<3;++c)pixels[j+c]=BYTE((pixels[j+c]*3+pixels[j+3]*2)/5);
            }
            check(rt->CreateBitmap(D2D1::SizeU(t.w,t.h),pixels.data(),t.w*4,
                D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED)),&result));
        }
        return result.Get();
    }
    void box(float x,float y,float w,float h,unsigned color,float r=0,float a=1){
        brush->SetColor(D2D1::ColorF(color,a));auto rect=D2D1::RectF(x,y,x+w,y+h);
        if(r)rt->FillRoundedRectangle(D2D1::RoundedRect(rect,r,r),brush.Get());else rt->FillRectangle(rect,brush.Get());
    }
    void shadeHeader(float left=0,float right=W){
        if(!headerShade){
            D2D1_GRADIENT_STOP stops[]={{0,D2D1::ColorF(0x030518,.91f)},
                {.55f,D2D1::ColorF(0x030518,.69f)},{1,D2D1::ColorF(0x030518,0.f)}};
            ComPtr<ID2D1GradientStopCollection> colors;
            check(rt->CreateGradientStopCollection(stops,3,&colors));
            check(rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(
                D2D1::Point2F(0,0),D2D1::Point2F(0,116)),colors.Get(),&headerShade));
        }
        rt->FillRectangle(D2D1::RectF(left,0,right,116),headerShade.Get());
    }
    void disk(float x,float y,float w,float h,unsigned color,float a=1){
        brush->SetColor(D2D1::ColorF(color,a));rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x,y),w,h),brush.Get());
    }
    void text(const wstring& s,float x,float y,float w,float h,int sz,unsigned color=0xfff9d5,bool shade=true,bool terror=false,bool bottomRight=false){
        if(s.empty())return;
        int face=terror?-sz:sz;
        auto& fmt=fonts[face];if(!fmt){
            auto family=!garden?L"Segoe UI":terror?L"MonsterFonts HouseofTerror":L"fbUsv8C5eI";
            check(dw->CreateTextFormat(family,garden.Get(),terror?DWRITE_FONT_WEIGHT_NORMAL:DWRITE_FONT_WEIGHT_BLACK,DWRITE_FONT_STYLE_NORMAL,
                DWRITE_FONT_STRETCH_NORMAL,sz*(!garden?1.f:terror?1.28f:1.25f),L"en-us",&fmt));
            fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        }
        Caption key{face,w,h,s,bottomRight};
        auto entry=layouts.find(key);
        if(entry==layouts.end()){
            ComPtr<IDWriteTextLayout> layout;
            check(dw->CreateTextLayout(s.data(),UINT(s.size()),fmt.Get(),w,h,&layout));
            if(bottomRight){
                layout->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                layout->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_FAR);
            }
            // Spread evictions across frames as new counters and map labels appear.
            if(layouts.size()==layoutOrder.size())layouts.erase(layoutOrder[nextLayout]);
            entry=layouts.emplace(std::move(key),std::move(layout)).first;
            layoutOrder[nextLayout]=entry;
            nextLayout=(nextLayout+1)%layoutOrder.size();
        }
        auto draw=[&](float dx,float dy,unsigned c){
            brush->SetColor(D2D1::ColorF(c));rt->DrawTextLayout(D2D1::Point2F(x+dx,y+dy),entry->second.Get(),brush.Get());
        };
        if(terror){
            float r=sz*.095f,d=r*.7071f;
            draw(-r,0,0);draw(r,0,0);draw(0,-r,0);draw(0,r,0);
            draw(-d,-d,0);draw(-d,d,0);draw(d,-d,0);draw(d,d,0);
        }else if(shade){
            float stroke=sz>=32?2.f:1.35f;
            draw(stroke,stroke+1,0x241d23);draw(-stroke,stroke+1,0x241d23);
            draw(-stroke,-stroke,0x241d23);draw(stroke,-stroke,0x241d23);
        }
        draw(0,0,color);
    }
    void frame(const string& id,float x,float y,float w,float h,float edge){
        unsigned key=images.at(id);auto& t=tiles[key];
        float u=min(edge,t.w*.49f),v=min(edge,t.h*.49f),a=min(u,w*.5f),b=min(v,h*.5f);
        float sx[]={0,u,t.w-u,float(t.w)},sy[]={0,v,t.h-v,float(t.h)};
        float dx[]={x,x+a,x+w-a,x+w},dy[]={y,y+b,y+h-b,y+h};
        auto tex=texture(key);
        for(int j=0;j<3;++j)for(int i=0;i<3;++i)
            rt->DrawBitmap(tex,D2D1::RectF(dx[i],dy[j],dx[i+1],dy[j+1]),1,
                D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,D2D1::RectF(sx[i],sy[j],sx[i+1],sy[j+1]));
    }
    void spin(const string& id,float x,float y,float d,float degrees,float opacity){
        rt->SetTransform(D2D1::Matrix3x2F::Rotation(degrees,D2D1::Point2F(x,y))*screen);
        pic(id,x-d/2,y-d/2,d,d,opacity);
        rt->SetTransform(screen);
    }
    void strip(const string& id,float x,float y,float w,float h){
        unsigned key=images.at(id);auto& t=tiles[key];
        float edge=t.w*.28f,d=min(w*.48f,h*edge/t.h);
        float src[]={0,edge,t.w-edge,float(t.w)},dst[]={x,x+d,x+w-d,x+w};
        for(int i=0;i<3;i++)rt->DrawBitmap(texture(key),D2D1::RectF(dst[i],y,dst[i+1],y+h),1,
            D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,D2D1::RectF(src[i],0,src[i+1],float(t.h)));
    }
    void pic(const string& id,float x,float y,float w,float h,float alpha=1,bool fit=true){
        auto it=images.find(id);if(it==images.end())return;
        auto& tile=tiles[it->second];
        if(fit){
            float scale=min(w/tile.w,h/tile.h);
            x+=(w-scale*tile.w)/2;y+=(h-scale*tile.h)/2;w=tile.w*scale;h=tile.h*scale;
        }
        rt->DrawBitmap(texture(it->second),D2D1::RectF(x,y,x+w,y+h),alpha);
    }
    void pose(string_view key,double time,float x,float foot,float scale=1,int gear=0,float opacity=1,bool impact=false,float charge=0){
        if(opacity<=0)return;
        auto track=lookup(key);if(!track)return;
        drawPose(*track,time,x,foot,scale,gear,opacity,impact,track->loop,charge);
    }
    void drawPose(const Track& t,double time,float x,float foot,float scale,int gear,float opacity,bool impact,bool loop,float charge=0){
        double ticks=max(0.,time)*t.fps+1.e-7;
        auto frame=size_t(ticks)%t.frames.size();
        auto& current=t.frames[frame];
        auto& nextFrame=t.frames[(frame+1)%t.frames.size()];
        // Keep one-shot cuts and equipment swaps on their authored frames.
        float fraction=float(ticks-floor(ticks));
        bool scene=!t.following.empty();
        bool smooth=fraction>.00001f&&t.frames.size()>1&&
            (frame+1<t.frames.size()||loop);
        // A blink or particle can change the layer count mid-stride. Match
        // unchanged runs at both ends, leaving ambiguous middle layers alone.
        size_t prefix=current.size(),suffix=0;
        if(smooth&&!scene&&current.size()!=nextFrame.size()){
            auto same=[](const Layer& a,const Layer& b){return a.tile==b.tile&&a.mask==b.mask;};
            size_t limit=min(current.size(),nextFrame.size());
            prefix=0;
            while(prefix<limit&&same(current[prefix],nextFrame[prefix]))++prefix;
            while(prefix+suffix<limit&&same(current[current.size()-1-suffix],nextFrame[nextFrame.size()-1-suffix]))++suffix;
        }
        float s=scale*t.scale;
        auto transform=D2D1::Matrix3x2F::Scale(s,s)*D2D1::Matrix3x2F::Translation(x-t.pivotX*s,foot-t.pivotY*s)*screen;
        for(size_t j=0;j<current.size();++j){
            auto& source=current[j];
            // Negative selectors combine independent layers, e.g. bull damage and rider.
            if(!scene&&source.mask&&(gear<0?!(source.mask&unsigned(-gear)):source.mask!=gear))continue;
            int pair=scene?t.following[frame][j]:int(j);
            if(!scene&&j>=prefix){
                size_t back=current.size()-j;
                pair=back<=suffix?int(nextFrame.size()-back):-1;
            }
            Layer layer=smooth&&pair>=0?Track::sample(source,nextFrame[pair],fraction):source;
            if(layer.opacity<=0)continue;
            auto matrix=(*D2D1::Matrix3x2F::ReinterpretBaseType(&layer.mat))*transform;
            const auto& tile=tiles[layer.tile];
            if(!visible(matrix,float(tile.w),float(tile.h)))continue;
            rt->SetTransform(matrix);
            if(!impact&&tile.page>=0){
                auto dst=D2D1::RectF(0,0,float(tile.w),float(tile.h));
                auto src=D2D1::RectF(float(tile.u),float(tile.v),float(tile.u+tile.w),float(tile.v+tile.h));
                rt->DrawBitmap(spritePage(tile.page),dst,opacity*layer.opacity,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,src);
            }else rt->DrawBitmap(impact?highlightTexture(layer.tile,false):texture(layer.tile),nullptr,opacity*layer.opacity);
            if(charge>0&&!impact)rt->DrawBitmap(highlightTexture(layer.tile,true),nullptr,charge*opacity*layer.opacity);
        }
        rt->SetTransform(screen);
    }
};

// Compute the interpolation boundary once per imported clip.
inline bool Art::loops(string_view key){
    return key.starts_with("POPANIM_EFFECTS_")||key.starts_with("powerFire/")||key=="fireCell/animation2"||
        key=="drop/animation"||key=="drop/red"||key=="silverCoin/animation"||key=="goldCoin/animation"||
        key.ends_with("/idle")||key.ends_with("/walk")||key.ends_with("/eat")||
        key.ends_with("/loop")||key.ends_with("_loop")||key.ends_with("_walk")||key.ends_with("_eat")||
        key.starts_with("chardguard/idle_leaves")||key=="magnetshroom/busy"||
        key=="gravebuster/attack1"||key=="spikerock/plantfood"||key=="guacodile/plantfood"||
        key=="west_bull/run"||key=="chicken_farmer/walk with chickens"||
        key=="speakers/idle2"||key=="band/idle_zombie_band"||key.starts_with("concert/idle_")||
        key=="chicken/idle2"||key=="chicken/chicken_bucket"||
        key.ends_with("/walk_norm")||key.ends_with("/eat_norm")||key.ends_with("/fly")||
        key.ends_with("/idle_stage1")||key.ends_with("/idle_stage2")||key.ends_with("/idle_stage3")||
        key.ends_with("/damage")||key.ends_with("/damage2")||
        key.ends_with("_idle")||key.ends_with("/finished")||key.ends_with("/unlocked")||key.ends_with("/active")||
        key=="stunStars/stun_fx"||key=="sunCarrier/animation"||key=="fanWind/animation"||key.starts_with("breaker/");
}
