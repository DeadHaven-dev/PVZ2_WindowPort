"""Lost City zombie rigs and action markers from the 13.6.3 package."""
import re
from animation import Animation


LOST_FOES = {
    "lostcity_impporter": ("idle walk eat die land", 127),
    "lostcity_excavator": ("idle walk walk_no_shovel drop_shovel shovel_attack eat eat_shovel die die_shovel", 145),
    "lostcity_jane": ("idle walk eat die", 159),
    "lostcity_lostpilot": ("idle walk eat die hang_drop hang_idle hang_eat hang_cut hang_die", 137),
    "lostcity_bug": ("idle eat walk fly_start fly fly_end die_bug die_bug_zombie", 163),
    "lostcity_crystalskull": ("idle walk eat die power_up power power_down attack", 149),
    "lostcity_imp": ("idle walk eat die land fly", 87),
    "lostcity_gargantuar": ("idle walk eat smash_left fire cannon_fire die", 222),
    "lostcity_relichunter": (["idle","walk","eat","die","swing success"], 145),
}


def lost_foes_art(pack,zt):
    for name,(labels,height) in LOST_FOES.items():
        pack.rig(name,zt[name]["PopAnim"],labels,height)
    pack.rig("lostTent",pack.art.table("griditemprops")["GridItemTentDefault"]["PopAnim"],"idle intro end",103)
    pack.rig("skullRay","POPANIM_EFFECTS_CRYSTALSKULL_BEAM","laser_beam",28)


def lost_foes_data(fields,res,cpp,clip_cues):
    types=res.table("zombietypes")
    props=res.table("zombieproperties")
    def emit(key,value,kind="auto"):
        fields.append(f"constexpr {kind} {key}="+cpp(value)+";")
    def stats(kind):
        return props[types["lostcity_"+kind]["Properties"][5:].split("@")[0]]
    for name,(labels,_) in LOST_FOES.items():
        raw=bytes(res.bundle.file(*res.pams[types[name]["PopAnim"]]))
        pam=Animation(raw)
        clips=labels.split() if isinstance(labels,str) else labels
        assert set(clips)<=pam.main[1].keys()
        lower=re.findall(rb"playsample..(Play_[a-zA-Z_0-9]+)",raw)
        pam.samples.extend((i,s.decode()) for i,s in zip(pam.commands.get("playsample",[]),lower,strict=True))
        samples=clip_cues(pam)
        cues=[cue for cue in samples if cue[0] in clips]
        if name=="lostcity_excavator":
            # Both deaths end on the same pose. The death sample is on
            # the one-frame particle marker just beyond the visible clip.
            end=next(sound for clip,_,sound in samples if clip=="particles")
            for clip,stop in (("die_shovel","die"),("die","particles")):
                cues.append([clip,(pam.main[1][stop]-pam.main[1][clip])/pam.fps,end])
        if cues:emit(name+"Cues[]",cues,"BossCue")
        for cmd,clip in (("laser_on","attack"),("use_shovel","shovel_attack"),("tent_intro","land"),("spawn_basic","die_bug")):
            if cmd in pam.commands:
                emit("lost_"+cmd,(pam.commands[cmd][0]-pam.main[1][clip])/pam.fps)
    for name,keys in (
        ("impporter","TentTargetingOffsetX"),
        ("excavator","PreferredDistanceToThrowPlant"),
        ("lostpilot","HangingNoEatTimeUntilDrop HangingAttackRectOffsetY"),
        ("bug","DamageAmountWhichAlsoKillsBasic DamageFraction"),
        ("jane","ProjectileBounceDistance ProjectileBounceHeight ProjectileBounceTime"),
        ("crystalskull","ChargingTime ChargingTimeDecrementPerFiveSun LaserBeamDamage LaserBeamLength LaserCooldownTime"),
        ("relichunter","MinLandingColumn MaxLandingColumn"),
        ("gargantuar","SmashDamage SmashDuration ThrowImpDuration ImpApex ImpFlightTime ImpTargetColumn MinPosXThrowImp")):
        for key in keys.split():emit("lost"+key,stats(name)[key])
    garg=stats("gargantuar")
    emit("lostThrowHP",garg["HealthThresholdToImpAmmoLayers"][0]["HealthPercentThrowImp"])
    emit("lostImpX",garg["ImpSpawnOffset"]["x"])
    emit("lostImpZ",garg["ImpSpawnOffset"]["z"])
    emit("lostTentHP",res.table("griditemprops")["GridItemTentDefault"]["Hitpoints"])
