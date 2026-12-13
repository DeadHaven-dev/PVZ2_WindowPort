// Included inside Sound. Wwise action delays run in audio time. Drawing and
// advancing a game multiple ticks per frame must not also speed up these cues.
    struct PendingSound {double at;int id;LONG level;double pitch=1;};
    std::vector<PendingSound> pendingSounds;
    Scene soundScene=Scene::splash;
    double soundNow=0,sarcoAt=-1;
    void defer(double delay,int id,LONG level,double pitch=1.){
        pendingSounds.push_back({soundNow+delay,id,level,pitch});
    }
    // Preserve independent modulation at each Wwise object. A plant can
    // share its PCM with a second event that has a different mix.
    PendingSound plantVoice(int id,gameData::PlantMix mix){
        int gain=mix.gain, cents=mix.pitch;
        for(auto r:mix.random){
            if(!r.lo && !r.hi)continue;
            (r.key==0?gain:cents)+=std::uniform_int_distribution<int>(r.lo,r.hi)(variations);
        }
        // Leave 6 dB of headroom for the loudest positive bus offset.
        return {soundNow+mix.delay,id,std::min(0,gain-600),std::exp2(cents/1200.)};
    }
    void plantFx(int id,gameData::PlantMix mix){
        auto voice=plantVoice(id,mix);
        if(mix.delay>0)pendingSounds.push_back(voice);
        else effect(id,voice.level,voice.pitch);
    }
    void plantFx(int id){plantFx(id,gameData::plantMix(id));}
    static void setPitch(IDirectSoundBuffer* buffer,double pitch){
        if(pitch==1.){buffer->SetFrequency(DSBFREQUENCY_ORIGINAL);return;}
        WAVEFORMATEX format{};
        if(SUCCEEDED(buffer->GetFormat(&format,sizeof(format),nullptr)))
            buffer->SetFrequency(DWORD(std::lround(pitch*format.nSamplesPerSec)));
    }
    void syncDisc(const Game& g,bool audible){
        using namespace gameData;
        // The 700ms lead belongs to the spinning layer. A second plant
        // still winding up must not keep an earlier spin alive.
        constexpr auto mix=plantMix(sfxPlantBloomerangNitro[0]);
        bool spinning=audible && std::any_of(g.plants.begin(),g.plants.end(),[&](auto& p){
            return p.kind==Kind::bloomerang && p.boost+1.e-8>=mix.delay && p.boost<Game::burstEnd;
        });
        if(!spinning && discHum){stop(discHum);discHum=0;}
        else if(spinning && !discHum){
            discHum=take(sfxPlantBloomerangNitro,lastDiscPower);
            auto s=plantVoice(discHum,mix);
            if(auto b=get(s.id)){setPitch(b,s.pitch);play(s.id,s.level,true);}
        }
    }
    std::array<int,gameData::crowdAvoid> warningHistory{};
    std::array<int,gameData::crowdAvoid> pirateHistory{};
    int pirateCall(){
        int id;
        do id=take(gameData::deckGroans,lastPirate);
        while(std::find(pirateHistory.begin(),pirateHistory.end(),id)!=pirateHistory.end());
        std::rotate(pirateHistory.begin(),pirateHistory.begin()+1,pirateHistory.end());
        pirateHistory.back()=id;
        return id;
    }
    void pirateVoice(LONG volume){
        int id=pirateCall();
        effect(id,volume+gameData::deckGain[lastPirate]);
    }
    void warningCrowd(const Game& g,std::span<const double> calls){
        using namespace gameData;
        static_assert(crowdAvoid>0 && crowdAvoid<std::size(egyptGroans));
        static constexpr LONG gain[]={600,500,700,0,600};
        for(double delay:calls){
            if(g.pirateDay()){
                int id=pirateCall();
                defer(delay,id,-1730+deckGain[lastPirate]);continue;
            }
            if(!g.egypt()){
                int id=take(tutorialGroans,lastTutorial);
                defer(delay,id,-1730+gain[lastTutorial]);
                continue;
            }
            // Random/sequence container 517652352 has AvoidRepeatCount=4.
            int id;
            do id=take(egyptGroans,lastWarning);
            while(std::find(warningHistory.begin(),warningHistory.end(),id)!=warningHistory.end());
            std::rotate(warningHistory.begin(),warningHistory.begin()+1,warningHistory.end());
            warningHistory.back()=id;
            defer(delay,id,-1730);
        }
    }
    double windAt=-1;
    int soundingWind=0,lastWind=-1;
    void syncStorm(const Game& g,bool audible){
        using namespace gameData;
        // The tracker adds all storm zombies to the same set (4aa9ac).
        // Post one entrance on 0->1 and one end on 1->0, even across batches.
        if(!audible || !g.trackingSand){
            if(windAt>=0){
                stop(soundingWind);soundingWind=0;windAt=-1;
                if(audible)effect(take(sfxZombEgyptSandstormEnd,lastSandEnd),-930);
            }
            return;
        }
        if(windAt<0)windAt=soundNow+stormSoundLead;
        if(soundNow+1.e-8<windAt)return;
        if(!soundingWind){
            soundingWind=take(sandStart,lastSand);
            windAt+=sandStartTime[lastSand];
        }else{
            soundingWind=take(sandWind,lastWind);
            windAt=soundNow+sandWindTime[lastWind]-.5;
        }
        effect(soundingWind,-830);
    }
    void dispatchSounds(const Game& g,bool mute,double now){
        if(soundScene!=g.scene || !g.profile.effects)pendingSounds.clear();
        if(effectsMuted){
            double step=std::max(0.,now-soundNow);
            for(auto& s:pendingSounds)s.at+=step;
        }
        soundNow=now;
        soundScene=g.scene;
        if(mute)return;
        std::erase_if(pendingSounds,[this](const PendingSound& s){
            if(s.at>soundNow+1e-8)return false;
            effect(s.id,s.level,s.pitch);return true;
        });
    }
    bool chance(double p){return std::bernoulli_distribution(p)(variations);}
    void raSiphon(){
        using namespace gameData;
        auto pitch=[this](int lo,int hi){
            return std::exp2(std::uniform_int_distribution<int>(lo,hi)(variations)/1200.);
        };
        // ZombieRa::ClaimSun at 0x66f088 posts two Wwise events at once.
        if(chance(wandChance*wandAudible))
            defer(wandLead,pick({sfxRaZombieWandActivate[0],sfxRaZombieWandActivate[1],sfxRaZombieWandActivate[2]}),
                  wandLevel,pitch(wandPitchMin,wandPitchMax));
        int level=std::uniform_int_distribution<int>(suckLevelMin,suckLevelMax)(variations);
        effect(pick({raSuck1,raSuck2}),level,pitch(suckPitchMin,suckPitchMax));
    }
    void pharaohCall(){
        using namespace gameData;
        int id=take(sfxPharaohChip,lastChip);
        int cents=std::uniform_int_distribution<int>(sarcoPitchMin,sarcoPitchMax)(variations);
        double rate=std::exp2(cents/1200.);
        effect(id,sarcoLevel,rate);
        sarcoAt=soundNow+sarcoLengths[lastChip]/rate+std::uniform_real_distribution<double>(sarcoEarly,sarcoLate)(variations);
    }
    void syncPharaoh(const Game& g,bool audible){
        // ARM 242520: track the pharaoh type count separately from basic mummies.
        bool present=audible && g.egypt() && std::any_of(g.zombies.begin(),g.zombies.end(),[](const Zombie& z){
            return z.pharaoh && !z.powerKill && z.hp>0;
        });
        if(!present){
            if(sarcoAt>=0){
                for(int id:gameData::sfxPharaohChip){
                    auto pool=effects.find(id);
                    if(pool!=effects.end())for(auto& b:pool->second)b->Stop();
                }
                sarcoAt=-1;
            }
        }else if(soundNow>=sarcoAt)pharaohCall();
    }

