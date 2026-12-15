"""Far Future mechs, spider bots, laser effects and PAM event timings."""
from animation import Animation


MECH = "idle walk eat die stun_start stun_idle stun_end"
FUTURE_FOES = {
    "mech_cone": (MECH,150),
    "football_mech": (MECH,155),
    "disco_mech": (MECH+" dance_start dance_idle dance_end",155),
    "future_protector": (MECH+" shield_start shield_idle shield_end",145),
    "future_gargantuar": (MECH+" smash_left smash_right fire cannon_fire laser_start laser_idle laser_end",222),
    "future_imp": (MECH+" fall drop impact idle_ball2 transition",87),
    "future_jetpack_disco": ("idle walk eat enter die",137),
}


def future_mask(mask,j,s,tag):
    if tag in ("football_mech","mech_cone","disco_mech") and s.startswith("damage") and s[6:7].isdigit():
        mask[j]=int(s[6])
    elif tag=="future_protector" and s.startswith("Damage_State_"):
        mask[j]=int(s.split("_")[2])
    elif tag=="future_gargantuar" and s=="pod":
        mask[j]=1
    elif tag in ("future_jetpack","future_jetpack_disco") and s=="_ground":
        mask[j]=-1


def future_foes_art(pack,zt):
    for name,(labels,height) in FUTURE_FOES.items():
        pack.rig(name,zt[name]["PopAnim"],labels,height)
    for suffix,labels,height in (("BASE","laser_start laser_idle laser_end",55),
                                 ("BEAM","laser_beam",24),("SCORCH","laser_hit",60)):
        pack.rig("mech"+suffix,"POPANIM_EFFECTS_ZOMBIE_FUTURE_GARGANTUAR_"+suffix,labels,height)
    for suffix in ("CORNER","BOTTOM_CORNER","SIDE"):
        pack.image("force"+suffix,"IMAGE_EFFECTS_ZOMBIE_PROTECTOR_ENERGY_SHIELD_ENERGY_SHIELD_BOX_"+suffix)


def future_foes_data(fields,res,cpp,clip_cues):
    types=res.table("zombietypes")
    props=res.table("zombieproperties")
    def emit(key,value,kind="auto"):
        fields.append(f"constexpr {kind} {key}="+cpp(value)+";")
    def stats(name):
        return props[types[name]["Properties"][5:].split("@")[0]]
    for name,(labels,_) in {**FUTURE_FOES,"future_jetpack":FUTURE_FOES["future_jetpack_disco"]}.items():
        pam=Animation(res.bundle.file(*res.pams[types[name]["PopAnim"]]))
        clips=labels.split()
        assert set(clips)<=pam.main[1].keys()
        cues=[cue for cue in clip_cues(pam) if cue[0] in clips]
        if name=="football_mech":
            emit("futurePushTime",(pam.commands["push"][0]-pam.main[1]["eat"])/pam.fps)
        if name=="future_gargantuar":
            # The socket itself is off-center. Use the transformed center of
            # the glowing eyes in each frame, including the head's recoil.
            start=pam.main[1]["laser_start"]
            eye=[]
            for frame in pam.main[2][start:]:
                socket=next((l for l in frame if l.nested and pam.sprites[l.resource][0]=="eyes_glowing"),None)
                if socket is None:
                    eye.append([0,0])
                    continue
                sprite=pam.sprites[socket.resource][2][0][0]
                _,w,h,local=pam.images[sprite.resource]
                point=socket.transform @ sprite.transform @ local @ [w/2,h/2,1]
                eye.append([round(float(v),2) for v in point[:2]])
            emit("futureEye[][2]",eye,"double")
            emit("futureEyeIdle",pam.main[1]["laser_idle"]-start)
            emit("futureEyeEnd",pam.main[1]["laser_end"]-start)
        for clip,sound in (("die","Death"),("stun_start","Deactivate"),("stun_end","Activate"),("enter","Walk")):
            event=stats(name).get("SoundOn"+sound)
            if event and clip in clips and not any(c[0]==clip and event==c[2] for c in cues):
                cues.append([clip,0,event])
        emit(name+"Cues[]",cues,"BossCue")
    for name,keys in (
        ("disco_mech","DanceCountdown DanceDuration SummonDuration"),
        ("football_mech","PushDamageToZombies"),
        ("future_protector","ShieldActivationColumn ShieldHP ShieldReactivationDelay ShieldSizeX ShieldSizeY"),
        ("future_gargantuar","SmashDamage ImpApex ImpFlightTime ImpTargetColumn MinPosXThrowImp EyeLaserDelayBetweenShots EyeLaserMaxDistance EyeLaserMinDistance EyeLaserSweepLength EyeLaserSweepTime EyeLaserTotalDamage EyeLaserWarmUpTime")):
        for key in keys.split():emit("future"+key,stats(name)[key])
    garg=stats("future_gargantuar")
    emit("futureThrowHP",garg["HealthThresholdToImpAmmoLayers"][0]["HealthPercentThrowImp"])
    emit("futureImpX",garg["ImpSpawnOffset"]["x"])
    emit("futureImpZ",garg["ImpSpawnOffset"]["z"])
