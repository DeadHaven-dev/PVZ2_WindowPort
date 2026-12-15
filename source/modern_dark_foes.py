"""Dark Ages enemy rigs and action markers from the player's 13.6.3 bundle."""
import re
from animation import Animation

DARK_FOES = {
    "dark_king": ("idle idle2 intro special die", 156),
    "dark_wizard": ("idle walk eat sheep die", 158),
    "dark_juggler": ("idle walk eat spinup spin spin_walk spindown die", 144),
    "dark_gargantuar": ("idle walk eat smash_left fire cannon_fire die", 222),
    "dark_imp": ("idle walk eat fly land die", 87),
    "dark_imp_dragon": ("idle walk eat fly land transition die", 93),
}


def dark_mask(mask,j,s,tag):
    if tag=="dark" and s.startswith("zombie_shoulder_armor_"):
        mask[j]=7+(1 if s.endswith("damage_01") else 2 if s.endswith("damage_02") else 0)
    if tag=="dark_gargantuar" and s.startswith("zombie_imp_"):
        mask[j]=1


def dark_foes_art(pack,zt):
    for name,(labels,height) in DARK_FOES.items():
        pack.rig(name,zt[name]["PopAnim"],labels,height)
    zap=pack.art.table("zombieactions")["ZombieDarkWizardZap"]
    pack.rig("sheep",zap["SheepPopAnim"],"idle animation idle2 idle3 animation2",76)
    pack.rig("wizardBolt",zap["ProjectilePopAnim"],"animation animation2 animation3",36)
    pack.rig("wizardHit","POPANIM_EFFECTS_ZOMBIE_DARK_WIZARD_PROJECTILE_HIT","idle idle2 idle3 idle4",84)


def dark_foes_data(fields,res,cpp,clip_cues):
    types=res.table("zombietypes")
    props=res.table("zombieproperties")
    zap=res.table("zombieactions")["ZombieDarkWizardZap"]
    def stats(name):
        return props[types["dark_"+name]["Properties"][5:].split("@")[0]]
    def emit(key,value,kind="auto"):
        fields.append(f"constexpr {kind} {key}="+cpp(value)+";")
    for name,(labels,_) in DARK_FOES.items():
        raw=bytes(res.bundle.file(*res.pams[types[name]["PopAnim"]]))
        pam=Animation(raw)
        clips=labels.split()
        assert set(clips)<=pam.main[1].keys()
        lower=re.findall(rb"playsample..(Play_[a-zA-Z_0-9]+)",raw)
        pam.samples.extend((i,s.decode()) for i,s in zip(pam.commands.get("playsample",[]),lower,strict=True))
        cues=[cue for cue in clip_cues(pam) if cue[0] in clips]
        if cues:emit(name+"Cues[]",cues,"BossCue")
        if name=="dark_king":
            for key,clip in (("knight","special"),("hit_ground","intro")):
                emit("dark_"+key,(pam.commands[key][0]-pam.main[1][clip])/pam.fps)
    for name,keys in (
        ("king","DelayBetweenKnightings KnightingAreaX KnightingAreaY"),
        ("juggler","CatchArcDegrees JuggleLaunchDelay MaxProjectilesToJuggle MoveSpeedMultiplierWhileJuggling ProjectileBounceDistance ProjectileBounceHeight ProjectileBounceTime"),
        ("gargantuar","SmashDamage ImpApex ImpFlightTime ImpTargetColumn MinPosXThrowImp")):
        for key in keys.split():emit("dark"+key,stats(name)[key])
    garg=stats("gargantuar")
    emit("darkThrowHP",garg["HealthThresholdToImpAmmoLayers"][0]["HealthPercentThrowImp"])
    emit("darkImpX",garg["ImpSpawnOffset"]["x"])
    emit("darkImpZ",garg["ImpSpawnOffset"]["z"])
    emit("darkLaunchSpeed",stats("juggler")["LaunchVelocity"]["x"])
    emit("darkLaunchHeight",stats("juggler")["LaunchHeight"]["Min"])
    for timing in ("TimeBeforeFirst","TimeBetween"):
        for edge in ("Min","Max"):emit("dark"+timing+edge,zap[timing][edge])
    emit("darkSheepOffset",zap["SheepOffset"]["mY"])
    sheep=Animation(res.bundle.file(*res.pams[zap["SheepPopAnim"]]))
    emit("darkSheepCues[]",clip_cues(sheep),"BossCue")
