"""Jurassic Marsh plant rigs, authored timings, projectile and power properties."""
from animation import Animation

JURASSIC_PLANTS = "primalwallnut perfumeshroom primalsunflower primalpotatomine grapeshot coldsnapdragon".split()


def jurassic_art(pack,plants):
    for k,height in zip(JURASSIC_PLANTS,(88,65,90,62,77,88),strict=True):
        key=plants[k]["PopAnim"]
        a=Animation(pack.art.bundle.file(*pack.art.pams[key]))
        pack.rig(k,key,["idle"]+[l for l in a.main[1] if l not in ("idle","water")],height)
    for tag,key in (("perfume","PERFSHROOM_CLOUDS"),("primalBlast","PRIMAL_POTATOMINE_EXPLOSION"),
                    ("grape","GRAPESHOT_PROJECTILE"),("grapeHit","GRAPESHOT_HIT"),
                    ("snapIce","COLD_SNAPDRAGON_ICE"),("snapIcePF","COLD_SNAPDRAGON_ICE_PF"),
                    ("snapFloor","COLD_SNAPDRAGON_ICE_PF_BOTTOM")):
        key="POPANIM_EFFECTS_"+key
        a=Animation(pack.art.bundle.file(*pack.art.pams[key]))
        pack.rig(tag,key,list(a.main[1]),0,centered=True)


def jurassic_data(res,types,props,shots,cpp,ref):
    cues=[]
    for i,k in [(14,"primalpeashooter"),*enumerate(JURASSIC_PLANTS,68)]:
        a=Animation(res.bundle.file(*res.pams[types[k]["PopAnim"]]))
        for at,sound in a.samples:
            clip=max((l for l,n in a.main[1].items() if at>=n),key=a.main[1].get)
            if clip!="water":
                cues.append([i,clip,(at-a.main[1][clip])/a.fps,sound])
        if k=="primalsunflower":
            times=[(t-a.main[1]["plantfood"])/a.fps for t in a.commands["use_special"]]
            yield "constexpr double primalSunTimes[]="+cpp(times)+";"
            yield "constexpr int primalSunLoops="+cpp(props[ref(types[k]["Properties"])]["PlantFoodPlayCount"])+";"
        if k=="coldsnapdragon":
            snapTime=(a.commands["deal_damage"][0]-a.main[1]["plantfood"])/a.fps
    yield "constexpr struct {int k;const char* clip;double at;const char* sound;} jurassicPlantCues[]="+cpp(cues)+";"
    nut,perf,sun,mine,grape,cold=(props[ref(types[k]["Properties"])] for k in JURASSIC_PLANTS)
    powers={z["objdata"].get("TypeName"):z["objdata"] for z in res.objects("powers")}
    def power(p,i=0): return powers[p["Powers"]["List"][i]["Props"]]
    attacks=[]
    for i in (0,1):
        v=power(cold,i)["LinearBurst"]
        damage=v["DamageProps"]
        attacks.append([v["GridAreaForAnimation"]["mWidth"],v["BoardAreaForDamage"]["mWidth"],
                        v["TimeBetweenGridHits"],damage["BaseDamage"],damage["Conditions"][0]["Duration"]["Min"]])
    yield "constexpr struct {int cols;double width,delay,damage,seconds;} snapAttacks[]="+cpp(attacks)+";"
    normal,pf=(shots["PrimalPeashooter"+suffix] for suffix in ("Pea","PlantfoodPea"))
    yield "constexpr struct {double damage,speed,stun,chance,knockTime,dist,height;} primalPeas[]="+cpp(
        [[v["BaseDamage"],v["InitialVelocity"][0]["Min"],v["StunDuration"],v["KnockbackChance"],
          v["KnockbackTime"],v["KnockbackDistance"],v["KnockbackHeight"]] for v in (normal,pf)])+";"
    blast=power(mine)["DamageRadius"]
    dup=power(mine,1)["DuplicationProps"]
    cloud=perf["CharmBurstProps"]
    ball=shots["GrapeshotDefaultProjectile"]
    bounds=mine["Actions"][0]["RectTriggerRange"]
    vals=dict(primalPeaTime=props[ref(types["primalpeashooter"]["Properties"])]["PlantFoodDurationSeconds"],
              primalSplash=pf["SplashDamage"],primalRadius=pf["SplashRadius"],primalSmash=nut["SmashDamage"],
              primalArmor=power(nut)["Health"],perfDelay=cloud["PropagationDelay"],perfLoops=cloud["EffectLoopCount"],
              primalSun=power(sun)["Amount"],primalMineRange=blast["RadiusInGridSquareWidths"],
              primalMineDamage=blast["DamageProps"]["BaseDamage"],primalCopies=dup["NumberOfDuplicates"],
              minePreferred=dup["PlantingRanges"][0]["LeftColumn"],mineLeft=bounds["mX"],mineRight=bounds["mX"]+bounds["mWidth"],
              mineBlastTime=next(t for k,l,t,s in cues if k==71 and s.endswith("Attack_Explode")),
              grapeDamage=grape["Actions"][1]["Damage"],grapeRadius=grape["Actions"][1]["ExplodeRadius"]**.5,
              grapeMax=ball["BouncesUntilSelfDestruct"],grapeAngle=ball["BounceAngleInDegrees"],
              grapeTendency=ball["BounceOutwardTendency"],grapeSpeed=ball["InitialVelocity"][0]["Max"],
              coldSnapTime=snapTime)
    yield "constexpr double "+",".join(k+"="+cpp(v) for k,v in vals.items())+";"

