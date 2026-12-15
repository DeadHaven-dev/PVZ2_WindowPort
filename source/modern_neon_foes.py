"""Neon Mixtape Tour jam animations, cabinet, shock wave and action data."""
import re
from animation import Animation

BASIC = "idle walk eat die"
NEON_FOES = {
    "eighties_8bit": (BASIC,137),
    "eighties_imp": (BASIC+" land fly",87),
    "eighties_gargantuar": (BASIC+" smash_left fire cannon_fire",222),
    "eighties_punk": (BASIC+" idle_jam walk_jam",154),
    "eighties_mc": (BASIC+" idle_jam walk_jam attack_jam",144),
    "eighties_breakdancer": (BASIC+" jam_idle jam_walk jam_transition_start jam_spin jam_transition_end",139),
    "eighties_glitter": (BASIC,155),
    "eighties_boombox": (BASIC+" power_up power power_down",145),
    "eighties_arcade": (BASIC+" push",145),
}


def neon_mask(mask,j,s,tag):
    if tag=="neonCab" and s.startswith("arcade_cabinet_") and s[-1].isdigit():
        mask[j]=1+int(s[-1])
    elif tag=="eighties_gargantuar" and s.startswith("zombie_imp_"):
        mask[j]=1


def neon_foes_art(pack,zt):
    for name,(labels,height) in NEON_FOES.items():
        pack.rig(name,zt[name]["PopAnim"],labels,height)
    cab=pack.art.table("griditemprops")["GridItemEightiesArcadeCabinet"]
    wave=pack.art.table("projectiletypes")["ShockWaveDefault"]
    pack.rig("neonCab",cab["PopAnim"],"idle active death",133)
    pack.rig("neonCabBreak",cab["BreakEffect"],"animation animation2 animation3 animation4",128)
    pack.rig("neonSonic",wave["AttachedPAM"],"animation",96)
    pack.rig("neonSonicHit",wave["ImpactPAM"],"animation",109)
    for tag,asset,height in (("neonLove","BOOMBOX_POWER_OF_LOVE",79),
                             ("neonGlitterHit","GLITTER_PLANT_HIT",106),
                             ("neonTrailBack","GLITTER_EFFECT_BACK",139),
                             ("neonTrailFront","GLITTER_EFFECT_FRONT",139)):
        pack.rig(tag,"POPANIM_EFFECTS_ZOMBIE_80S_"+asset,
                 "animation intro outro" if "Trail" in tag else "animation",height)


def neon_foes_data(fields,res,cpp,clip_cues):
    types=res.table("zombietypes")
    props=res.table("zombieproperties")
    def stats(name):
        return props[types["eighties_"+name]["Properties"][5:].split("@")[0]]
    def emit(key,value,kind="auto"):
        fields.append(f"constexpr {kind} {key}="+cpp(value)+";")
    for name,(labels,_) in NEON_FOES.items():
        raw=bytes(res.bundle.file(*res.pams[types[name]["PopAnim"]]))
        pam=Animation(raw)
        clips=labels.split()
        assert set(clips)<=pam.main[1].keys()
        lower=re.findall(rb"playsample..(Play_[a-zA-Z_0-9]+)",raw)
        pam.samples.extend((i,s.decode()) for i,s in zip(pam.commands.get("playsample",[]),lower,strict=True))
        cues=[cue for cue in clip_cues(pam) if cue[0] in clips]
        if cues:emit(name+"Cues[]",cues,"BossCue")
    for name,keys in (
            ("punk","PushCooldown KickFallbackDPS PushDamageToZombies"),
            ("mc","JamAttackDamage JamAttackRadius"),
            ("breakdancer","JamWalkSpeedMult TossDistance TossHeight TossTime"),
            ("glitter","RainbowTrailLength"),
            ("boombox","BoomBoxColumn BoomBoxDuration PlantFreezeRadius"),
            ("gargantuar","ArbitrarySmashDelay ArbitrarySmashDelayVariance SmashDamage ImpApex ImpFlightTime ImpTargetColumn MinPosXThrowImp")):
        for key in keys.split():emit("neon"+key,stats(name)[key])
    garg=stats("gargantuar")
    trail=res.pams["POPANIM_EFFECTS_ZOMBIE_80S_GLITTER_EFFECT_BACK"]
    emit("neonTrailCues[]",clip_cues(Animation(res.bundle.file(*trail))),"BossCue")
    emit("neonThrowHP",garg["HealthThresholdToImpAmmoLayers"][0]["HealthPercentThrowImp"])
    emit("neonImpX",garg["ImpSpawnOffset"]["x"])
    emit("neonImpZ",garg["ImpSpawnOffset"]["z"])
    emit("neonWaveX",garg["ShockWaveSpawnOffset"]["x"])
    emit("neonWaveY",garg["ShockWaveSpawnOffset"]["y"])
    wave=res.table("projectiletypes")["ShockWaveDefault"]
    emit("neonWaveDamage",wave["BaseDamage"])
    emit("neonWaveSlow",wave["InitialVelocity"][0]["Min"])
    emit("neonWaveFast",wave["InitialVelocity"][0]["Max"])
    rect=stats("breakdancer")["TossTargetRect"]
    emit("neonTossRange",rect["mWidth"])
    push=res.table("zombieactions")["ZombieEightiesArcadePushAction"]
    emit("neonPushWidth",push["PushRectangle"]["mWidth"])
    emit("neonPushTime",push["RelocationDuration"])
    cab=res.table("griditemprops")["GridItemEightiesArcadeCabinet"]
    emit("neonCabHP",cab["Hitpoints"])
    emit("neonCabPhases[]",[v["StartAtHealthPercent"] for v in cab["DamagePhases"]["Phases"]],"double")
    emit("neonCabRest",cab["TimeAfterZombieCreationWhereCabinetDoesNotMove"])
    emit("neonCabOffset",cab["ZombieSpawnPointOffset"])
    for delay in ("InitialPause","TimeBetweenSpawns"):
        for edge in ("Min","Max"):emit("neon"+delay+edge,cab[delay][edge])
    spawn=cab["ZombieTypesToSpawn"]
    emit("neonCabTypes[]",[v["ZombieTypeName"] for v in spawn],"const char*")
    emit("neonCabWeights[]",[v["Weight"] for v in spawn],"int")
