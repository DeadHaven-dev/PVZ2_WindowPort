"""Jurassic Marsh creatures, zombie rigs, and 13.6.3 action properties."""
import re
from animation import Animation

JURASSIC_FOES={
    "dino_imp": ("idle walk eat die land fly",87),
    "dino_bully": ("idle walk eat die grab grab_idle drop",162),
    "dino_gargantuar": ("idle walk eat die smash_left fire cannon_fire",222),
}
# The first pose anchors every clip, including off-board entrances and exits.
DINOS={
    "raptor": ("idle_left",151),
    "stego": ("idle_head1",180),
    "ptero": ("idle_1",154),
    "tyranno": ("idle",209),
    "ankylo": ("idle_1",161),
}


def jurassic_mask(mask,j,s,tag):
    if s.startswith("zombie_armor_skull_"):
        mask[j]=7 if s.endswith("norm") else 7+int(s[-1])
    if tag=="dino_gargantuar" and "zombie_imp_" in s:
        mask[j]=1


def jurassic_foes_art(pack,zt):
    for name,(labels,height) in JURASSIC_FOES.items():
        pack.rig(name,zt[name]["PopAnim"],labels,height)
    creatures=pack.art.table("creaturetypes")
    for name,(idle,height) in DINOS.items():
        key=creatures["dino"+name]["PopAnim"]
        pam=Animation(pack.art.bundle.file(*pack.art.pams[key]))
        labels=[idle]+[k for k in pam.main[1] if k!=idle]
        pack.rig(name,key,labels,height)


def jurassic_foes_data(fields,res,cpp,clip_cues):
    creatures=res.table("creaturetypes")
    props=res.table("propertysheets")
    types=res.table("zombietypes")
    cues=[]
    def emit(key,value,kind="auto"):
        fields.append("constexpr "+kind+" "+key+"="+cpp(value)+";")
    def sounds(name,key):
        raw=res.bundle.file(*res.pams[key])
        pam=Animation(raw)
        lower=re.findall(rb"playsample..(Play_[a-zA-Z_0-9]+)",raw)
        pam.samples.extend((i,s.decode()) for i,s in zip(pam.commands.get("playsample",[]),lower,strict=True))
        cues.extend([name+"/"+label,t,event] for label,t,event in clip_cues(pam))
    for name in JURASSIC_FOES:
        sounds(name,types[name]["PopAnim"])
    for name,keys in (
        ("raptor","Speed ActivationGridX MaxKicks LeftMostKickGridX TossTime TossHeight TossDistance KickRectFudgeFactor"),
        ("stego","ActivationGridRangeStartX ActivationGridRangeWidth ActivationGridX ZombieTailStaggerX ZombieAnnoyingGridX NumTimesToToss NumZombiesToFling TossReadyUpTime TossTime TossHeight TossDistanceMin TossDistanceMax TailDamageRadius TailSmashDamage TailAOEDamage"),
        ("ptero","MovementSpeed MinimumX MaximumX GrabbingRangeError NumSecondsToCooldownAfterCarryingZombie NumZombiesToCarry"),
        ("ankylo","AttackRangeMinX ActivationGridX PauseBetweenAttacks MaxZombiesToFling MaxGridDistanceToFling"),
        ("tyranno","ActivationGridX EatCooldown EatGridX MaxZombiesToEat MaxTimesToRoar RoarDelay Cooldown")):
        entry=creatures["dino"+name]
        p=props[entry["Properties"][5:].split("@")[0]]
        sounds(name,entry["PopAnim"])
        for key in (keys+" Timeout ExitSpeedup").split():
            emit(name+key,p[key])
    emit("jurassicCues[]",cues,"BossCue")
    garg=res.table("zombieproperties")[types["dino_gargantuar"]["Properties"][5:].split("@")[0]]
    for key in "SmashDamage ImpApex ImpFlightTime ImpTargetColumn MinPosXThrowImp".split():
        emit("dino"+key,garg[key])
    emit("dinoThrowHP",garg["HealthThresholdToImpAmmoLayers"][0]["HealthPercentThrowImp"])
    emit("dinoImpX",garg["ImpSpawnOffset"]["x"])
    emit("dinoImpZ",garg["ImpSpawnOffset"]["z"])
