"""Big Wave Beach plants and the five bowling tools from the 13.6.3 package."""
from animation import Animation


_PLANTS = "chomper tanglekelp bowlingbulb guacodile homingthistle banana".split()
BEACH_PLANTS = [name for name in _PLANTS if name!="guacodile"]
BEACH_PLANTS.extend("tool_projectile_bowlingbulb"+n for n in ("1","2","3","_explode","_mega"))


def beach_art(pack,plants):
    for k,h in zip(BEACH_PLANTS[:5],(104,73,82,88,88),strict=True):
        key=plants[k]["PopAnim"]
        a=Animation(pack.art.bundle.file(*pack.art.pams[key]))
        pack.rig(k,key,[l for l in a.main[1] if l not in ("water","zen_idle")],h)
    for tag,src in (("bowl1","BOWLINGBULB_PROJECTILE1"),("bowl2","BOWLINGBULB_PROJECTILE2"),
                    ("bowl3","BOWLINGBULB_PROJECTILE3"),("bowl4","BOWLINGBULB_PLANTFOOD_PROJECTILE"),
                    ("guacSeed","T_GUACODILE_PROJECTILE"),("guacPop","T_SPLAT_PEA"),
                    ("thistle","T_HOMING_THISTLE_PROJECTILE"),("thistleHit","T_HOMING_THISTLE_PROJECTILE_HIT"),
                    ("thistlePF","HOMING_THISTLE_PLANTFOOD_PROJECTILE"),("thistlePFHit","HOMING_THISTLE_PROJECTILE_HIT"),
                    ("bananaAim","BANANA_RETICLE"),("bananaShot","BANANA_PROJECTILE"),("bananaHit","T_BANANA_EXPLOSION")):
        key="POPANIM_EFFECTS_"+src
        a=Animation(pack.art.bundle.file(*pack.art.pams[key]))
        labels=["animation4","animation5","animation6"] if tag=="guacPop" else list(a.main[1])
        pack.rig(tag,key,labels,0,centered=True)


def beach_data(res,types,props,shots,cpp,ref):
    cues=[]
    for i,k in zip((74,75,76,37,77,78),_PLANTS,strict=True):
        a=Animation(res.bundle.file(*res.pams[types[k]["PopAnim"]]))
        for at,sound in a.samples:
            clip=max((l for l,n in a.main[1].items() if at>=n),key=a.main[1].get)
            if clip not in ("water","zen_idle") and not (i==76 and clip=="idle"):
                cues.append([i,clip,(at-a.main[1][clip])/a.fps,sound])
        if k=="homingthistle":
            loop=a.main[1]["plantfood_loop"]
            times=[(frame-loop)/a.fps for frame in a.commands["use_action"] if frame>=loop]
            yield "constexpr double thistleVolley[]="+cpp(times)+";"
    yield "constexpr struct {int k; const char* clip; double at; const char* sound;} beachPlantCues[]="+cpp(cues)+";"
    chew,kelp,bulb,guac,leaf,banana=(props[ref(types[k]["Properties"])] for k in _PLANTS)
    yield "constexpr const char* chewExcluded[]="+cpp(chew["ZombieChewExcludelist"])+";"
    packets={o["objdata"]["TypeName"]:o["objdata"] for o in res.objects("toolpackets")}
    balls=[]
    for i,key in enumerate(BEACH_PLANTS[5:]):
        packet=packets[key]
        s=shots[packet["TypeToSpawn"]]
        v=s["InitialVelocity"][0]
        off=packet["SpawnOffset"]
        origin=bulb["Actions"][(0,2,3,1,0)[i]]["SpawnOffset"]
        balls.append([s["BaseDamage"],s["SplashDamage"],s.get("SplashRadius",0),s["BounceAngleInDegrees"],
            s["BounceOutwardTendency"],v["Min"],v["Max"],s["InitialScale"]["Min"],s["CollisionRect"]["mWidth"]/2,
            off["x"],off["y"],origin["x"],origin["y"],packet["SpawnSound"],s["ImpactSoundEvent"]])
    yield "constexpr struct {double damage,splash,radius,angle,outward,lo,hi,scale,width,x,y,px,py;const char *launch,*impact;} beachBalls[]="+cpp(balls)+";"
    leaves=[shots[ref(a["Projectile"])] for a in leaf["Actions"]]
    yield "constexpr struct {double damage,speed,turn,life;} thistleLeaves[]="+cpp(
        [[s["BaseDamage"],s["InitialVelocity"][0]["Min"],s["MaxRotationsPerSecond"],s["Lifetime"]] for s in leaves])+";"
    rush=shots[ref(guac["Actions"][1]["Projectile"])]
    rocket=shots[ref(banana["Actions"][0]["Projectile"])]
    vals=dict(chewSeconds=chew["ChewTimeSeconds"],chewLimit=chew["GobbleCapacity"],chewDamage=chew["ChewDamage"],
        chewPower=chew["PFChewDamage"],chewTargets=chew["NumberOfPlantfoodTargets"],chewSuction=chew["SuctionSpeed"],
        chewBurp=chew["BurpingTimeSeconds"],kelpMin=kelp["MinPlantfoodWaterKills"],kelpMax=kelp["MaxPlantfoodWaterKills"],
        kelpSlap=kelp["SlapDamage"],bulbRefresh=bulb["AmmoRefreshTime"],guacRange=rush["CollisionRect"]["mWidth"]/2,
        guacCopies=guac["PlantFoodPlayCount"],thistleDuration=leaf["PlantFoodDurationSeconds"],
        thistleMin=leaf["ThistlePlantfoodMinTargets"],thistleAngle=leaf["ThistleUnaimedSlotDegrees"],
        bananaHits=banana["NumPlantfoodRockets"],bananaDelay=banana["FireTime"],bananaQuick=banana["PlantfoodFireTime"],
        bananaDamage=rocket["SplashDamage"],bananaRadius=rocket["SplashRadius"],bananaY=banana["TargetOffset"]["y"],
        bananaV0=rocket["InitialVelocity"][2]["Min"],bananaV1=rocket["InitialVelocity"][2]["Max"],
        bananaA0=rocket["InitialAcceleration"][2]["Min"],bananaA1=rocket["InitialAcceleration"][2]["Max"])
    for name,a in (("chew",chew["Actions"][0]),("kelp",kelp["Actions"][0]),("guac",guac["Actions"][1])):
        rect=a["RectTriggerRange"]
        vals[name+"Left"]=rect["mX"]
        vals[name+"Right"]=rect["mX"]+rect["mWidth"]
    yield "constexpr double "+",".join(name+"="+cpp(n) for name,n in vals.items())+";"
