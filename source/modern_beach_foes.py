"""Big Wave Beach zombie rigs, equipment and combat parameters from 13.6.3."""
import re
from animation import Animation

BEACH_FOES={
    "beach_fem": ("walk idle eat die",135),
    "beach_imp": ("idle walk eat die land fly",87),
    "beach_gargantuar": ("idle walk eat die smash_left fire cannon_fire",222),
    "beach_snorkel": ("idle walk eat die",162),
    "beach_surfer": ("walk idle walk_board surf_idle surf_transition slam eat die die_board surf_die",135),
    "beach_octopus": ("idle walk toss eat die",175),
    "beach_fisherman": ("idle intro cast cast_loop reel toss die die2",116),
}
EFFECTS={
    "beachBoard": ("SURF_BOARD","undamaged damage1 damage2 damage3 damage4 animation2"),
    "beachSplinters": ("SURF_BOARD_PARTICLES","animation animation2 animation3 animation4 animation5"),
    "beachSquid": ("ZOMBIE_OCTOPUS_PROJECTILE","animation animation2 animation3 animation4 die"),
    "fisherHook": ("ZOMBIE_FISHERMAN_HOOK","animation"),
    "fisherBubbles": ("ZOMBIE_FISHERMAN_BUBBLES","animation"),
}


def beach_mask(mask,j,s,tag):
    if tag=="beach_fisherman" and s=="zombie_fishingpole_hook":
        mask[j]=1  # Replaced by the travelling hook during a cast.
    if tag=="beach_gargantuar" and "zombie_imp_" in s:
        mask[j]=1
    if s.startswith(("surf_board1_damage","surf_board2_damage")):
        mask[j]=int(s[-1])


def beach_foes_art(pack,zt):
    for name,(labels,height) in BEACH_FOES.items():
        pack.rig(name,zt[name]["PopAnim"],labels,height)
    for name,(key,labels) in EFFECTS.items():
        pack.rig(name,"POPANIM_EFFECTS_"+key,labels,0,centered=True)
    for size in ("IMP","GARGANTUAR"):
        pack.rig("rip"+size,"POPANIM_BACKGROUNDS_WATER_"+size+"_RIPPLE","ripple",0,centered=True)


def beach_foes_data(fields,res,cpp,clip_cues):
    from modern_art import PLANTS
    types=res.table("zombietypes")
    props=res.table("zombieproperties")
    grid=res.table("griditemprops")
    cues=[]
    def emit(key,value,kind="auto"):
        fields.append("constexpr "+kind+" "+key+"="+cpp(value)+";")
    for name in BEACH_FOES:
        raw=res.bundle.file(*res.pams[types[name]["PopAnim"]])
        pam=Animation(raw)
        # Gargantuar has both shared and beach-specific footsteps on the same frames.
        lower=re.findall(rb"playsample..(Play_[a-zA-Z_0-9]+)",raw)
        pam.samples.extend((i,s.decode()) for i,s in zip(pam.commands.get("playsample",[]),lower,strict=True))
        cues.extend([name+"/"+label,t,event] for label,t,event in clip_cues(pam))
        if name=="beach_fisherman":
            # The tip of the rod moves independently of the reel and hand.
            tip=[]
            for frame in pam.main[2][pam.main[1]["cast"]:pam.main[1]["toss"]]:
                socket=next((l for l in frame if l.nested and pam.sprites[l.resource][0]=="line_tag"),None)
                tip.append([round(float(v),2) for v in socket.transform[:2,2]] if socket else [0,0])
            emit("rodTip[][2]",tip,"double")
            for clip in ("cast_loop","reel"):
                emit("rod_"+clip,pam.main[1][clip]-pam.main[1]["cast"])
    emit("beachFoeCues[]",cues,"BossCue")
    garg=props["ZombieBeachGargantuar"]
    for key in "SmashDamage ImpApex ImpFlightTime ImpTargetColumn MinPosXThrowImp".split():
        emit("beach"+key,garg[key])
    emit("beachThrowHP",garg["HealthThresholdToImpAmmoLayers"][0]["HealthPercentThrowImp"])
    emit("beachImpX",garg["ImpSpawnOffset"]["x"])
    emit("beachImpZ",garg["ImpSpawnOffset"]["z"])
    for key in "DelayBetweenCasting DelayBeforeReeling CastTimePerGridSquare ReelTimePerGridSquare CastingAreaMinRange CastingAreaMaxRange".split():
        emit("fisher"+key,props["ZombieBeachFisherman"][key])
    for key in "SurfSpeedMultiplier SurfboardAttackRectOffsetX".split():
        emit("board"+key,props["ZombieBeachSurfer"][key])
    emit("boardHP",grid["GridItemSurfboardDefault"]["Hitpoints"],"double")
    emit("squidHP",grid["GridItemPlantConditionTarget_Squid"]["Hitpoints"],"double")
    shot=res.table("zombieactions")["ZombieOctopusProjectileAction"]
    for key in ("TimeBeforeFirst","TimeBetween"):
        for end in ("Min","Max"):
            emit("octo"+key+end,shot[key][end])
    for key in ("ApexHeight","TimeUntilHit"):
        emit("octo"+key,shot[key])
    emit("octoOffset",shot["SpawnOffset"]["z"])
    snorkel=props["ZombieBeachSnorkel"]
    emit("snorkelHits[]",[(1 if name in snorkel["DamageWhileSubmerged"]["List"] else
                          2 if name in snorkel["DamageWhileSubmergedPlantfoodOnly"]["List"] else 0)
                          for name in PLANTS],"int")
