// Inside Sound. The music timeline advances in real seconds even during
// fast forward. Each of the source, destination and accent has its own
// DirectSound cursor. Only the short exit fade needs per-frame gain work.
private:
    struct Part {
        Track track{};
        bool resume=false;
        double start=0;
    };
    struct Transition {
        double wait=0,fade=0;
        int curve=4;
    };
    Part activeMusic,outgoing,accent;
    Track queuedMusic{};
    Transition transition{},exitRamp{};
    double musicClock=0,lastMusicTime=-1,switchAt=0,fadeAt=0,loopAt=0;
    bool waitingForLoop=false;
    static bool mainPath(int id){
        using namespace gameData;
        return id==egyptMain || id==egyptHugeLoop || id==secondHuge || id==egyptFinalLoop;
    }
    static int miniSet(int id){
        using namespace gameData;
        if(id==sfxMinigameEgyptA[0] || id==miniASelect || id==miniAWin)return 1;
        if(id==sfxMinigameEgyptB[0] || id==miniBSelect || id==miniBWin)return 2;
        return 0;
    }
    static double untilBeat(double elapsed,double period){
        double phase=std::fmod(std::max(0.,elapsed),period);
        return phase<.001?0.:period-phase;
    }
    static Transition musicTransition(int from,int to,double elapsed){
        using namespace gameData;
        // Source sync types in this bank are grid (1), bar (2) or next
        // marker (4). The selection playlist is three short clips and a
        // longer ending. Returning to the map cancels any pending switch.
        if(from==seaA || from==seaB || from==seaASelect || from==seaBSelect){
            bool a=from==seaA || from==seaASelect;
            if(to==(a?seaA:seaB) || to==(a?seaAWin:seaBWin) || to==seaMiniLoss){
                double wait=untilBeat(elapsed,a?seaAGrid:seaBGrid);
                // Keep the preview switch inside the countdown and the
                // victory phrase ahead of the earliest possible pickup.
                if(wait>1.)wait=untilBeat(elapsed,a?seaABeat:seaBBeat);
                return {wait,a?seaAFade:seaBFade,3};
            }
        }
        if(from==deckChoose && to==deckBattle)
            return {untilBeat(elapsed,deckChooseGrid),deckStartFade,deckStartCurve};
        if(from==deckBattle || from==deckHuge || from==deckFinal){
            double bar=from==deckBattle?deckBattleBar:from==deckHuge?deckHugeBar:deckFinalBar;
            double wait=untilBeat(elapsed,bar);
            if(to==deckHuge)return {wait,deckHugeFade,deckHugeCurve};
            if(to==deckFinal)return {wait,deckFinalFade,deckFinalCurve};
            if(to==deckWin)return {wait,deckWinFade,deckWinCurve};
            if(to==deckLoss)return {wait,deckLossFade,deckLossCurve};
        }
        if(from==egyptSelectLoop && to==egyptMain){
            double t=std::fmod(elapsed,3*chooseShortSpan+chooseLongSpan);
            double wait=t>=3*chooseShortSpan?untilBeat(t-3*chooseShortSpan,chooseLongSpan):untilBeat(t,chooseShortSpan);
            return {wait,gameStartFade,gameStartCurve};
        }
        int mini=miniSet(from);
        if(mini && (miniSet(to)==mini || to==egyptLoss)){
            bool a=mini==1;
            double wait=untilBeat(elapsed,a?miniAGrid:miniBGrid);
            if((to==miniAWin || to==miniBWin) && wait>1.)wait=untilBeat(elapsed,(a?miniABar:miniBBar)/4.);
            return {wait,a?miniAFade:miniBFade,3};
        }
        if(!mainPath(from))return {};
        if(from!=egyptMain){
            elapsed=std::fmod(elapsed,waveFirstSpan+waveSecondSpan);
            if(elapsed>=waveFirstSpan)elapsed-=waveFirstSpan;
        }
        double wait=untilBeat(elapsed,pathBar);
        if(to==egyptFinalLoop)return {wait,finalFade,finalCurve};
        if(to==egyptHugeLoop || to==secondHuge)return {wait,hugeFade,hugeCurve};
        // The reward can be tapped after 1.15 seconds. Use the next
        // beat when waiting for the full bar could skip the win entirely.
        if(to==egyptVictory)return {wait>1.?untilBeat(elapsed,pathBar/4.):wait,victoryFade,victoryCurve};
        if(to==egyptLoss)return {wait,lossFade,lossCurve};
        return {};
    }
    void clearPart(Part& p){
        if(p.track.id)stop(p.track.id);
        p={};
    }
    void pausePart(Part& p,bool pause){
        if(!p.track.id)return;
        if(auto b=get(p.track.id)){
            if(pause){
                DWORD status=0;
                p.resume=SUCCEEDED(b->GetStatus(&status)) && (status&DSBSTATUS_PLAYING);
                b->Stop();
            }else if(p.resume){
                b->Play(0,0,p.track.loop?DSBPLAY_LOOPING:0);
                p.resume=false;
            }
        }
    }
    static double entryOffset(int id){
        return id==secondHuge?gameData::waveFirstSpan:0.;
    }
    void startPart(Part& p,Track track,double when){
        p={track,false,when};
        if(!track.id)return;
        if(auto b=get(track.id)){
            DWORD offset=0;
            double start=entryOffset(track.id)+std::max(0.,musicClock-when);
            if(start>.001){
                WAVEFORMATEX fmt{};DSBCAPS caps{};caps.dwSize=sizeof(caps);
                if(SUCCEEDED(b->GetFormat(&fmt,sizeof(fmt),nullptr)) && SUCCEEDED(b->GetCaps(&caps)) && caps.dwBufferBytes){
                    auto bytes=std::uint64_t(start*fmt.nSamplesPerSec)*fmt.nBlockAlign;
                    if(!track.loop && bytes>=caps.dwBufferBytes)return;
                    offset=DWORD(bytes%caps.dwBufferBytes);
                }
            }
            b->SetCurrentPosition(offset);b->SetVolume(mixLevel(track.volume));
            if(holding)p.resume=true;
            else b->Play(0,0,track.loop?DSBPLAY_LOOPING:0);
        }
    }
    double musicPosition(){
        // Prefer the actual speaker play cursor over elapsed wall time.
        if(activeMusic.track.id)if(auto b=get(activeMusic.track.id)){
            WAVEFORMATEX fmt{};DWORD at=0;
            if(SUCCEEDED(b->GetCurrentPosition(&at,nullptr)) && SUCCEEDED(b->GetFormat(&fmt,sizeof(fmt),nullptr)) && fmt.nAvgBytesPerSec)
                return double(at)/fmt.nAvgBytesPerSec;
        }
        return entryOffset(activeMusic.track.id)+std::max(0.,musicClock-activeMusic.start);
    }
    void beginSwitch(bool arrival){
        using namespace gameData;
        int source=activeMusic.track.id;
        int target=queuedMusic.id;
        clearPart(outgoing);clearPart(accent);
        if(source==tunnelMusic && arrival && target){
            if(auto b=get(source))b->SetVolume(mixLevel(-1700));
            tunnelTail=true;
        }else if(transition.fade>0 && source && !waitingForLoop){
            outgoing=activeMusic;fadeAt=switchAt;exitRamp=transition;
        }else clearPart(activeMusic);
        activeMusic={};waitingForLoop=false;
        if(target==deckHuge && source==deckBattle){
            startPart(accent,{deckHugeIntro,false,-1300+deckHugeGain},switchAt);
            loopAt=switchAt+hugeLead;waitingForLoop=true;
        }else if(target==deckFinal && (source==deckBattle || source==deckHuge)){
            startPart(accent,{deckFinalIntro,false,-1300+deckFinalGain},switchAt);
            loopAt=switchAt+deckLead;waitingForLoop=true;
        }else if((target==egyptHugeLoop || target==secondHuge || target==egyptFinalLoop) && mainPath(source)){
            bool final=target==egyptFinalLoop,alt=target==secondHuge;
            int hit=final?finalAccent:alt?secondWaveAccent:waveAccent;
            double gain=final?finalAccentGain:alt?secondWaveAccentGain:waveAccentGain;
            startPart(accent,{hit,false,-1900+LONG(gain)},switchAt);
            loopAt=switchAt+waveHitSpan;
            waitingForLoop=true;
        }else{
            if(target==egyptVictory)startPart(accent,{victoryAccent,false,-1350+LONG(victoryAccentGain)},switchAt);
            if(target==egyptLoss && !miniSet(source))startPart(accent,{lossAccent,false,-1450+LONG(lossAccentGain)},switchAt);
            startPart(activeMusic,queuedMusic,switchAt);
        }
    }
    void transport(const Game& g,Track desired,double now){
        using namespace gameData;
        if(!holding && lastMusicTime>=0)musicClock+=std::max(0.,now-lastMusicTime);
        lastMusicTime=now;
        bool arrival=g.egypt() && g.scene==Scene::story;
        if(tunnelTail && (!arrival || !g.profile.music)){stop(tunnelMusic);tunnelTail=false;}
        if(holding!=g.paused){
            holding=g.paused;
            for(auto p:{&activeMusic,&outgoing,&accent})pausePart(*p,holding);
        }
        if(theme!=desired.id){
            theme=desired.id;
            queuedMusic=desired;
            int current=activeMusic.track.id;
            transition=musicTransition(current,theme,musicPosition());
            switchAt=musicClock+transition.wait;
            if(theme==current && !waitingForLoop){
                if(!theme){clearPart(outgoing);clearPart(accent);}
                queuedMusic={};
            }else if(transition.wait==0){
                beginSwitch(arrival);
                if(!waitingForLoop)queuedMusic={};
            }
        }
        if(queuedMusic.id && !waitingForLoop && musicClock+1.e-8>=switchAt){
            beginSwitch(arrival);
            if(!waitingForLoop)queuedMusic={};
        }
        if(waitingForLoop && musicClock+1.e-8>=loopAt){
            if(accent.track.id==deckFinalIntro || accent.track.id==deckHugeIntro)clearPart(accent);
            startPart(activeMusic,queuedMusic,loopAt);waitingForLoop=false;queuedMusic={};
        }
        if(outgoing.track.id && !holding){
            double u=exitRamp.fade>0?std::clamp((musicClock-fadeAt)/exitRamp.fade,0.,1.):1.;
            if(u>=1)clearPart(outgoing);
            else if(auto b=get(outgoing.track.id)){
                // Approximate the authored inverse-S and exponential ramps.
                double gain=1-u;
                if(exitRamp.curve==3)gain=.5-std::asin(2*u-1)/3.141592653589793;
                if(exitRamp.curve==5)gain=.5+.5*std::cos(u*3.141592653589793);
                if(exitRamp.curve==6)gain*=gain;
                LONG level=outgoing.track.volume+LONG(2000*std::log10(std::max(.00001,gain)));
                b->SetVolume(mixLevel(std::max<LONG>(DSBVOLUME_MIN,level)));
            }
        }
    }
public:
#ifdef PORT_TEST
    int activeTrack() const {return activeMusic.track.id;}
    double activeEntry() const {return entryOffset(activeMusic.track.id);}
    int tailTrack() const {return outgoing.track.id;}
    int accentTrack() const {return accent.track.id;}
    double switchDelay() const {return std::max(0.,switchAt-musicClock);}
#endif

