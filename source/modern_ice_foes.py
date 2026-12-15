"""13.6.3 Frostbite Caves enemies. Preserve PAM labels and action timing."""
import re
from animation import Animation


ICE_FOES = {
    "iceage_hunter": ("idle walk eat die throw", 147),
    "iceage_imp": ("idle walk eat die fly land", 90),
    "iceage_dodo": ("idle walk eat fly_start fly_loop fly_end die", 162),
    "iceage_gargantuar": ("idle walk eat smash_left fire cannon_fire die", 222),
    "iceage_troglobite": ("idle walk eat push die", 158),
    "iceage_weaselhoarder": ("tree_idle tree_walk tree_eat weasel_attack idle walk eat die", 164),
    "iceage_weasel": ("idle walk eat_loop weasel_die", 52),
}


def ice_mask(mask, j, name, tag):
    if tag=="iceage_gargantuar":
        if name in ("imp_1","imp_2","imp_3"):
            mask[j]=1<<(int(name[-1])-1)
    elif name.startswith("dodo_") and name.endswith("1"):
        mask[j]=1
    elif name.startswith("damage1_dodo_"):
        mask[j]=6 if name=="damage1_dodo_body_back" else 2
    elif name.startswith("damage2_dodo_"):
        mask[j]=4


def ice_foes_art(pack, zt):
    for kind,(labels,height) in ICE_FOES.items():
        pack.rig(kind,zt[kind]["PopAnim"],labels,height)
    shot=pack.art.table("projectiletypes")["HunterSnowballDefault"]
    pack.image("hunterBall",shot["RenderImage"])
    pack.rig("hunterHit",shot["ImpactPAM"],shot["ImpactPAMAnimationToPlay"],36)


def ice_foes_data(fields,res,cpp,clip_cues):
    types=res.table("zombietypes")
    props=res.table("zombieproperties")
    actions=res.table("zombieactions")
    def ref(x):
        return x.removeprefix("RTID(").split("@")[0]
    def emit(key,value,kind="auto"):
        fields.append(f"constexpr {kind} {key}="+cpp(value)+";")
    def stats(kind):
        return props[ref(types[kind]["Properties"])]
    for kind,(labels,_) in ICE_FOES.items():
        raw=bytes(res.bundle.file(*res.pams[types[kind]["PopAnim"]]))
        pam=Animation(raw)
        assert set(labels.split())<=pam.main[1].keys()
        steps=re.findall(rb"playsample..(Play_[a-zA-Z_]+)",raw)
        pam.samples.extend((i,s.decode()) for i,s in zip(pam.commands.get("playsample",[]),steps,strict=True))
        cues=[x for x in clip_cues(pam) if x[0] in labels.split()]
        if cues:
            emit(kind+"Cues[]",cues,"BossCue")
    for name,keys in (
        ("iceage_hunter","FarAttackRange NearAttackRange SnowballsPerBarrage"),
        ("iceage_dodo","AddRandomChanceForJumpPerGridWalked InitialSetRandomChanceForJump LandedResetRandomChanceForJump MaximumGridSquaresToFlyOver MinRandomGridSquaresToFlyOver MaxRandomGridSquaresToFlyOver"),
        ("iceage_weaselhoarder","ChickeningHealthPercentage ChickeningDuration ChickeningDurationVariance ChickeningInterval ChickeningIntervalVariance"),
        ("iceage_troglobite","NumberOfIceblocksToSpawnWith"),
        ("iceage_gargantuar","SmashDamage SmashDuration ThrowImpDuration ImpApex ImpFlightTime ImpTargetColumn MinPosXThrowImp")):
        for key in keys.split():
            emit("ice"+key,stats(name)[key])
    garg=stats("iceage_gargantuar")
    emit("iceThrowHP[]",[v["HealthPercentThrowImp"] for v in garg["HealthThresholdToImpAmmoLayers"]],"double")
    emit("iceImpX",garg["ImpSpawnOffset"]["x"])
    emit("iceImpZ",garg["ImpSpawnOffset"]["z"])
    emit("dodoOver[]",stats("iceage_dodo")["PlantsToFlyOver"]["List"],"const char*")
    emit("icePushTime",actions["ZombiePushGridItemAction"]["RelocationDuration"])
    hunter=actions[ref(stats("iceage_hunter")["Actions"][0])]
    for key in ("TimeBeforeFirst","TimeBetween","TimeBetweenBarrages"):
        for limit in ("Min","Max"):
            emit("ice"+key+limit,hunter[key][limit])
    emit("hunterTime",hunter["TimeUntilHit"])
    emit("hunterApex",hunter["ApexHeight"])
    emit("hunterX",hunter["SpawnOffset"]["x"])
    emit("hunterZ",hunter["SpawnOffset"]["z"])
    emit("hunterHeal",res.table("projectiletypes")[ref(hunter["Projectile"])]["HealAmount"])
    ice=res.table("griditemtypes")["zombietarget_iceblock"]
    emit("impCubeHP",res.table("griditemprops")[ref(ice["Properties"])]["Hitpoints"])
