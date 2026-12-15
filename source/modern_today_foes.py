"""Modern Day rigs, collision parameters and animation events from 13.6.3."""
import re
from animation import Animation

TODAY_FOES={
    "tutorial_gargantuar": ("idle walk eat smash_left fire cannon_fire die",222),
    "tutorial_imp": ("idle walk eat die land fly",87),
    "modern_newspaper": ("walk idle_newspaper walk_newspaper eat_newspaper newspaper_defeat eat die",135),
    "modern_balloon": ("idle walk eat die idle_fly eat_fly walk_fly fly_start fly fly_end die_balloon die_balloon_zombie",135),
    "modern_allstar": ("idle walk eat run tackle kick die",148),
    "modern_superfanimp": ("idle walk eat die fly land eplode",143),
    "west_bull_veteran": (["bull idle","bull walk","bull run","bull eat","bull jump back",
                          "bull stamp","bull run lead in","bull die"],140),
}


def today_mask(mask,j,s,tag):
    if tag=="tutorial_gargantuar" and ("zombie_imp" in s or s=="Zombie_gargantuar_whiterope"):
        mask[j]=1
    if tag=="modern_newspaper":
        if s=="_zombie_newspaper":mask[j]=1
        if s=="_zombie_newspaper_dmg1":mask[j]=2
        if s in ("_zombie_newspaper_dmg2","newspaper_dmg2_flame"):mask[j]=3
        if s=="_zombie_newspaper_flame":mask[j]=-1


def today_foes_art(pack,zt):
    for name,(labels,height) in TODAY_FOES.items():
        pack.rig(name,zt[name]["PopAnim"],labels,height)
    pack.rig("airNeedle","POPANIM_EFFECTS_CACTUS_AIRATTACK","idle",0,centered=True)


def today_foes_data(fields,res,cpp,clip_cues):
    types=res.table("zombietypes")
    props=res.table("zombieproperties")
    def emit(key,value,kind="auto"):
        fields.append("constexpr "+kind+" "+key+"="+cpp(value)+";")
    cues=[]
    for name in TODAY_FOES:
        raw=bytes(res.bundle.file(*res.pams[types[name]["PopAnim"]]))
        pam=Animation(raw)
        # Gargantuar and Rodeo Legend still have lowercase footstep commands.
        walk=re.findall(rb'playsample..(Play_Zomb_[a-zA-Z_0-9]+)',raw)
        pam.samples.extend((i,s.decode()) for i,s in zip(pam.commands.get("playsample",[]),walk,strict=True))
        for label,t,event in clip_cues(pam):
            cues.append([name+"/"+label.removeprefix("bull "),t,event])
    emit("todayFoeCues[]",cues,"BossCue")
    paper=res.table("armortypes")["NewspaperDefault"]
    for i,h in enumerate(paper["ArmorLayerHealth"],1):
        emit("paperWear"+str(i),h*paper["BaseHealth"])
    for prefix,key,items in (
        ("paper","ZombieModernNewspaperDefault","EnragedDamageScale EnragedSpeedScale"),
        ("star","ZombieModernAllStarDefault","RunningSpeedScale SmashDamage"),
        ("fan","ZombieModernSuperfanImpDefault","ExplosionDamage ExplosionRadius MinTriggerColumn MaxTriggerColumn"),
        ("rodeo","ZombieBullVeteranDefault","BullEnterSpeed BullRunSpeed BullPawLocation BullRunAgainDelay BullRammingDamage"),
        ("today","ZombieTutorialGargantuar","SmashDamage ImpApex ImpFlightTime ImpTargetColumn MinPosXThrowImp")):
        p=props[key]
        for item in items.split():
            emit(prefix+item,p[item])
    p=props["ZombieTutorialGargantuar"]
    emit("todayThrowHP",p["HealthThresholdToImpAmmoLayers"][0]["HealthPercentThrowImp"])
    emit("todayImpX",p["ImpSpawnOffset"]["x"])
    emit("todayImpZ",p["ImpSpawnOffset"]["z"])
    cactus=res.table("plantproperties")["CactusDefault"]["Actions"][2]
    needle=res.table("projectiletypes")["CactusAirAttack"]
    emit("airNeedleSpeed",needle["InitialVelocity"][0]["Min"])
    emit("airNeedleX",cactus["SpawnOffset"]["x"])
    emit("airNeedleY",cactus["SpawnOffset"]["y"])
    emit("airNeedleMin",cactus["CooldownTimeMin"])
    emit("airNeedleMax",cactus["CooldownTimeMax"])
