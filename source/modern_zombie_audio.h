// Included in Game. Every timed action follows its 13.6.3 PAM and simulation clock.
// A simulation step may run past the end of a one-shot. Only continuous
// poses should wrap and play frame zero again.
void foeMarkers(const auto& cues,string_view clip,double before,double after,double period,auto play){
    // Snap both ends of the tick together. At 60 Hz, (3*dt - dt) can
    // otherwise miss a 30 FPS event on frame 1 by one rounding unit.
    double t=period?fmod(before+1e-9,period):before+1e-9;
    double end=t+(after-before);
    for(auto& cue:cues)if(((t<cue.time&&cue.time<=end)||(!before&&!cue.time)||
                          (period&&cue.time+period<=end))&&clip==cue.clip)
        play(cue.event);
}
void playFoeCues(const auto& cues,string_view clip,double before,double after,double period){
    foeMarkers(cues,clip,before,after,period,[&](const char* event){audio.play(event);});
}
double gullVox=0,gullFlap=0,parrotFlap=0,impWait=0,parrotWait=0;
bool glowing=false;
void resetZombieSounds(){
    groan=5;impWait=parrotWait=gullVox=gullFlap=parrotFlap=0;
    glowing=false;
    audio.stopCue(audio.imp);audio.stopCue(audio.parrot);audio.stopCue(audio.glow);
}
void gullSounds(const Enemy& e){
    string_view pose=e.dead?"die":e.eating?"eat":"walk";
    foeMarkers(gullCues,pose,e.time-dt,e.time,e.dead?0:duration(e.key()),[&](string_view event){
        if(event=="Play_Seagull_DeathSquawk_VO"){audio.play("Play_Seagull_DeathSquawk_VO");return;}
        if(gullFlap>0)return;
        gullFlap=1./6.;
        if(event=="Play_Seagull_VO_Wingflap"&&gullVox<=0){
            audio.play("Play_Seagull_VO_Wingflap");
            gullVox=uniform_real_distribution<double>(2.5,14.5)(audio.soundRng);
        }else audio.play("Play_Seagull_Wingflap");
    });
}
void zombieSounds(){
    gullVox-=dt;gullFlap-=dt;parrotFlap-=dt;
    bool imp=false,parrot=false,foodCarrier=false;
    int era=-1,eligible=0;
    // Only present actors participate. Rifts in Modern Day use the visitor's
    // own voice, and several Imps share one ambient sequence on the lawn.
    for(auto& e:enemies){
        if(e.dead||e.delay>0||e.warp||e.cube>0)continue;
        auto& id=e.b->id;
        foodCarrier|=e.food;
        if(e.b->impVoice){imp=true;continue;}
        if(id=="pirate_captain"||id=="pirate_captain_parrot"){parrot=true;continue;}
        if(groan>0||e.freeze>0||e.gas>0||e.hypnotized||*e.b->idleCue||id=="seagull"||
           id=="chicken"||id=="iceage_weasel"||id=="cannon"||id=="future_imp"||
           id=="future_gargantuar"||id=="dark_imp_dragon"||id=="modern_superfanimp"||
           id=="lostcity_impporter"||id=="lostcity_bug"||id=="west_bull"||id=="west_bull_veteran")continue;
        if(!soundPick(++eligible))era=e.origin;
    }
    if(glowing!=foodCarrier){
        glowing=foodCarrier;
        if(glowing)audio.play("Play_Zomb_Global_Nitro_Mvmt_Glow");
        else audio.stopCue(audio.glow);
    }
    auto voice=[&](bool present,double& wait,auto& channel,const char* event,double low,double high){
        if(!present){wait=0;audio.stopCue(channel);return;}
        if((wait-=dt)>0||channel)return;
        audio.play(event);
        wait=uniform_real_distribution<double>(low,high)(audio.soundRng);
    };
    voice(imp,impWait,audio.imp,"Play_Imp_Vox",1,12);
    voice(parrot,parrotWait,audio.parrot,"Play_Captain_Parrot",5.5,10.5);
    if(groan>0){if(!enemies.empty())groan-=dt;return;}
    if(era<0){groan=.25;return;}
    if(era==1)fx("egyptGroan",10);else if(era==2)fx("pirateGroan",5);else if(era==3)fx("cowboyGroan",8);
    else if(era==10)fx("beachGroan",23);else if(era==9)fx("dinoGroan",19);
    else if(era==7)fx("darkGroan",9);else if(era==6)fx("futureGroan",10);
    else if(era==5)fx("lostcityGroan",15);else fx("groan",5);
    groan=uniform_real_distribution<double>(6,13)(audio.soundRng);
}
