"""Neon Mixtape Tour plant clips, triggers and level-one properties."""
from animation import Animation

NEON_PLANTS = "phatbeet celerystalker thymewarp garlic sporeshroom intensivecarrot cactus electricblueberry".split()


def neon_art(pack, plants):
    for k,height in zip(NEON_PLANTS,(77,92,76,73,78,84,97,70),strict=True):
        key=plants[k]["PopAnim"]
        a=Animation(pack.art.bundle.file(*pack.art.pams[key]))
        pack.rig(k,key,[label for label in a.main[1] if label!="water"],height)
    for name,source,labels in (
        ("beet","PHATBEETS_IDLE_PULSE","animation"),
        ("beetStrong","PHATBEETS_ATTACK_PULSE","animation"),
        ("beetPF","PHATBEETS_PF_PULSE","animation"),
        ("beetHit","PHATBEETS_TILE_HIT","animation"),
        ("beetSmall","PHATBEETS_TILE_HIT_SMALL","animation"),
        ("thyme","THYMEWARP_ZOMBIE_WARP","warp_out warp_in"),
        ("thymeGarg","THYMEWARP_GARGANTUAR_WARP","warp_out warp_in"),
        ("badBreath","GARLIC_PROJECTILE","animation"),
        ("garlicStink","GARLIC_STINK_LINES","stink"),
        ("sporeBall","T_SPORESHROOM_PROJECTILE","animation hit"),
        ("needle","T_CACTUS_PROJECTILE","idle"),
        ("needlePF","CACTUS_PROJECTILE_PLANTFOOD","idle"),
        ("needleHit","CACTUS_PROJECTILE_HIT","animation"),
        ("blueCloud","ELECTRICBLUEBERRY_CLOUD_PROJECTILE","start idle attack death")):
        pack.rig(name,"POPANIM_EFFECTS_"+source,labels,0,centered=True)


def neon_data(res,types,props,shots,cpp,ref):
    cues=[]
    for i,k in enumerate(NEON_PLANTS,60):
        a=Animation(res.bundle.file(*res.pams[types[k]["PopAnim"]]))
        for at,sound in a.samples:
            clip=max((k for k,n in a.main[1].items() if at>=n),key=a.main[1].get)
            if clip!="water":
                cues.append([i,clip,(at-a.main[1][clip])/a.fps,sound])
        if k=="sporeshroom":
            times=[(t-a.main[1]["plantfood"])/a.fps for t in a.commands["use_action"] if t>=a.main[1]["plantfood"]]
            yield "constexpr double sporeFire[]="+cpp(times)+";"
    yield "constexpr struct {int k;const char* clip;double at;const char* sound;} neonPlantCues[]="+cpp(cues)+";"
    beet,celery,thyme,garlic,spore,carrot,cactus,blue=(props[ref(types[k]["Properties"])] for k in NEON_PLANTS)
    powers={z["objdata"]["TypeName"]:z["objdata"]["DamageRadius"] for z in res.objects("powers") if "DamageRadius" in z["objdata"]}
    beats=[powers[s["Props"]] for s in beet["Powers"]["List"]]
    yield "constexpr struct {double radius,damage,delay,spread;} beetAttacks[]="+cpp(
        [[p["RadiusInGridSquareWidths"],p["DamageProps"]["BaseDamage"],p.get("PopAnimEffectStartDelay",0),p["PulsePropagationTime"]] for p in beats])+";"
    for key,src in (("Bites","ZombiesAffectedByEating"),("Breath","ZombiesAffectedByPlantfood")):
        yield "constexpr const char* noGarlic"+key+"[]="+cpp(garlic[src]["List"])+";"
    normal,pf=shots["CactusDefault"],shots["CactusPlantfood"]
    yield "constexpr struct {double damage,speed,chance,decay,spike,interval;} needleStats[]="+cpp(
        [[q["BaseDamage"],q["InitialVelocity"][0]["Min"],q["InitialPierceChance"],q["PierceChanceReductionPerHit"],
          cactus[p+"SpikeDamage"],cactus[p+"SpikeCooldown"]] for q,p in ((normal,""),(pf,"PF"))])+";"
    yield "constexpr struct {double height,seconds,variance;} sporeFlight[]="+cpp(
        [[v["LobHeight"],v["TimeOfFlight"],v["TimeOfFlightVariance"]] for v in (spore["NormalLaunchProps"],spore["PlantfoodLaunchProps"])])+";"
    bite,breath=garlic["FromEating"],garlic["FromPlantfood"]
    rect=celery["Actions"][0]["RectTriggerRange"]
    vals=dict(beetMin=beet["PowerfulAttackRatioMin"],beetMax=beet["PowerfulAttackRatioMax"],
              celeryDown=celery["RetractionDelay"],celeryCount=celery["PlantFoodPlantsToSpawn"],
              celeryLeft=rect["mX"],celeryRight=rect["mX"]+rect["mWidth"],
              celeryWear1=celery["HitPointRemainingForDamage1"],celeryWear2=celery["HitPointRemainingForDamage2"],
              warpStart=thyme["TimeBeforeWarpStart"],warpOut=thyme["TimeOfWarpOut"],warpGone=thyme["TimeZombieIsGone"],
              warpIn=thyme["TimeOfWarpIn"],warpHealth=thyme["WarpZombieHP"],
              garlicEat=bite["EatDuration"],garlicRegret=bite["RegretfulDuration"],garlicMove=bite["LaneChangeDuration"],
              garlicImmune=bite["IndifferenceDuration"],garlicWait=garlic["PlantFoodGasEffectDelay"],garlicStun=breath["StunDuration"],
              sporePF=shots["MegaSporeshroomDefault"]["BaseDamage"],carrotHP=carrot["PercentageOfHealthForRaisedPlant"],
              carrotFade=carrot["NewPlantFadeInTime"],
              blueCount=blue["PlantFoodLightningTargets"],blueSpeed=blue["NormalCloudSpeed"],blueDamage=blue["NormalLightningBoltDamage"],
              blueResist=blue["NormalResistantLightningBoltDamage"],blueNormal=blue["WeightTargetNormalZombie"],
              blueGarg=blue["WeightTargetGargantuarZombie"],blueOther=blue["WeightTargetOtherZombie"])
    yield "constexpr double "+",".join(k+"="+cpp(v) for k,v in vals.items())+";"

