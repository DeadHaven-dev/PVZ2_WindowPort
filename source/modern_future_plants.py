"""Far Future seed packets, powers, and animation timing from the imported game."""
from animation import Animation, matrix

FUTURE_PLANTS = "laser_bean blover holonut empea powerplant starfruit".split()


def future_art(pack,plants):
    for k,height in zip(FUTURE_PLANTS,(94,78,95,78,75,78),strict=True):
        key=plants[k]["PopAnim"]
        a=Animation(pack.art.bundle.file(*pack.art.pams[key]))
        # E.M.Peach is a one-shot plant. Its plantfood label has no visible layers.
        skip={"idle","water"}
        if k=="empea":skip.add("plantfood")
        pack.rig(k,key,["idle"]+[s for s in a.main[1] if s not in skip],height)
    pack.rig("holo","POPANIM_EFFECTS_INFINUT_PLANTFOOD_SHIELD",
             "plantfood_shieldIdle plantfood_shieldON plantfood_shieldIdle_damage1 plantfood_shieldIdle_damage2",104)
    for tag,src,labels in (
        ("laserHit","LASERBEAN_LASER_HIT","animation"),
        ("empBlast","EMPEACH_BLAST","animation"),
        ("empHit","EMPEACH_DAMAGE","animation animation2"),
        ("starShot","T_STARFRUIT_PROJECTILE","animation"),
        ("starHit","T_STARFRUIT_PROJECTILE_HIT","idle"),
        ("starBig","STARFRUIT_PROJECTILE_PLANTFOOD","animation")):
        pack.rig(tag,"POPANIM_EFFECTS_"+src,labels,0,centered=True)


def future_data(res,types,props,shots,cpp,ref):
    laser,_,nut,emp,power,star=(props[ref(types[k]["Properties"])] for k in FUTURE_PLANTS)
    def rig(k):
        return Animation(res.bundle.file(*res.pams[types[k]["PopAnim"]]))
    turnip,fan,bean=map(rig,("powerplant","blover","laser_bean"))
    wind=[i-fan.main[1]["attack"] for i,frame in enumerate(fan.main[2])
          if any(l.nested and fan.sprites[l.resource][0]=="windstripe_animated" for l in frame)]
    # Follow the beam as it expands, instead of applying the whole lane's damage on frame one.
    beam=[]
    for i in range(bean.main[1]["plantfood"],bean.main[1]["plantfood_off"]):
        parts=bean.parts(bean.main,i,matrix())
        beam.append(round(max((w*abs(m[0,0])*.64 for _,w,h,m,_ in parts if w>1000),default=0),2))
    yield "constexpr double laserReach[]="+cpp(beam)+";"
    vals=dict(laserStart=laser["Actions"][0]["InitialMinCooldownTime"],laserBig=laser["Actions"][1]["Damage"],
              laserFPS=bean.fps,windStart=min(wind)/fan.fps,windStop=(max(wind)+1)/fan.fps,
              windAccel=props[ref(types["blover"]["Properties"])]["WindAccel"],
              holoRegen=nut["DelayBeforeRegenFromDamage"],holoRevive=nut["DelayBeforeRecoverFromDeath"],
              holoShieldHP=res.table("griditemprops")["HoloShieldDefault"]["Hitpoints"],
              empRadius=emp["ActivationRadius"],empTime=emp["StunTime"],
              turnipRelease=(turnip.commands["use_special"][0]-turnip.main[1]["attack"])/turnip.fps,
              turnipPrice=power["FirstNonFreeCost"],turnipFactor=power["CostMultiplier"],turnipFree=power["NumberOfFreeTiles"],
              starHeight=star["FireHeight"],starBurst=star["PlantFoodDurationSeconds"],
              starBigDamage=shots[ref(star["Actions"][1]["Projectile"])]["BaseDamage"])
    yield "constexpr double "+",".join(k+"="+cpp(v) for k,v in vals.items())+";"
