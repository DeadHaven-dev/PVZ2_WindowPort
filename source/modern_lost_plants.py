"""Lost City plant rigs, level-one powers, projectile and animation parameters."""
from animation import Animation

LOST_PLANTS = "redstinger akee endurian stallia goldleaf lavaguava puffshroom sunbean toadstool magnifyinggrass".split()
_HEIGHTS = (87,93,79,76,72,68,55,73,89,81)


def lost_art(pack, plants):
    for k, height in zip(LOST_PLANTS, _HEIGHTS, strict=True):
        key=plants[k]["PopAnim"]
        a=Animation(pack.art.bundle.file(*pack.art.pams[key]))
        pack.rig(k,key,[label for label in a.main[1] if label!="water"],height)
    for tag,src,labels in (
        ("sting","T_REDSTINGER_PROJECTILE","animation"),
        ("stingHit","T_REDSTINGER_PROJECTILE_HIT","animation"),
        ("stingBeam","REDSTINGER_BEAM","laser_beam"),
        ("akeeShot","AKEE_PROJECTILE","animation"),
        ("akeeBig","AKEE_PLANTFOOD_PROJECTILE","animation"),
        ("akeeHit","AKEE_PROJECTILE_HIT","animation"),
        ("akeeBigHit","AKEE_PROJECTILE_PLANTFOOD_HIT","animation"),
        ("stall","STALLIA_ZOMBIE_EFFECT","idle"),
        ("stallPF","STALLIA_PF_EFFECT","animation"),
        ("lava","LAVAGUAVA_LAVA","spawn loop end"),
        ("crack","LAVAGUAVA_CRACK","mid_spawn_0 mid_loop_0 mid_end_0"),
        ("puff","T_PUFFSHROOM_PROJECTILE","animation"),
        ("puffHit","T_PUFFSHROOM_HIT","animation"),
        ("beanSun","SUNBEAN_PLANTFOOD_EFFECT_OVERLAY1","animation"),
        ("tongue","TOADSTOOL_TONGUE_PROJECTILE_BASE","tongue_base"),
        ("tongueTip","TOADSTOOL_TONGUE_PROJECTILE_TIP","tongue_base"),
        ("magBeam","MAGNIFYING_GRASS_PLANTFOOD_BEAM","idle"),
        ("magHit","MAGNIFYING_GRASS_HIT","animation"),
        ("magShot","MAGNIFYING_GRASS_BLAST","animation2")):
        pack.rig(tag,"POPANIM_EFFECTS_"+src,labels,0,centered=True)


def lost_data(res,types,props,shots,cpp,ref):
    sheets=[props[ref(types[k]["Properties"])] for k in LOST_PLANTS]
    red,akee,durian,stall,leaf,lava,puff,bean,toad,mag=sheets
    cues=[]
    rigs=[]
    for i,k in enumerate(LOST_PLANTS,40):
        a=Animation(res.bundle.file(*res.pams[types[k]["PopAnim"]]))
        rigs.append(a)
        for frame,sound in a.samples:
            label=max((n for n,j in a.main[1].items() if j<=frame),key=a.main[1].get)
            if label!="water":
                cues.append([i,label,(frame-a.main[1][label])/a.fps,sound])
    yield "constexpr struct {int k;const char* action;double at;const char* sound;} citySounds[]="+cpp(cues)+";"
    def time(k,action,label,i=0):
        a=rigs[k-40]
        return (a.commands[action][i]-a.main[1][label])/a.fps
    forms=next(o["objdata"]["LocationData"] for o in res.objects("powers")
               if o["objdata"].get("TypeName")==red["Powers"]["List"][0]["Props"])
    yield "constexpr struct {int last,hp;} stingForms[]="+cpp([[f["RightmostColumn"],f["Hitpoints"]] for f in forms])+";"
    a,b=[shots[ref(x["Projectile"])] for x in akee["Actions"]]
    pit=res.table("griditemprops")["GridItemLavaDefault"]
    blast=shots[ref(mag["Actions"][1]["Projectile"])]
    vals=dict(stingFirst=time(40,"use_attack","attack1"),stingNext=time(40,"use_attack","attack1",1),
              stingSingle=time(40,"use_attack","attack2",2),stingLaser=time(40,"fire_laser","plantfood1"),
              stingTime=red["PlantFoodDurationSeconds"],stingDamage=red["Actions"][2]["Damage"],
              akeeHeight=akee["ProjectileLobHeight"],
              akeeFlight=akee["ProjectileTimeOfFlight"],akeeBigDamage=b["BaseDamage"],
              akeeBounces=akee["NormalProjectileBounceCount"],akeePFBounces=akee["PFProjectileBounceCount"],
              akeeLoss=a["DamageReductionAmountPerBounce"],akeePFLoss=b["DamageReductionAmountPerBounce"],
              akeeDecay=a["PropertyReductionMultiplierPerBounce"],akeeRadius=a["ProjectileRetargetingRadius"],
              durianArmor=durian["PlantFoodShieldHitpoints"],durianPF=durian["Actions"][1]["Damage"],
              stallTime=stall["StallDuration"],stallPFTime=stall["PlantfoodStallDuration"],stallRadius=stall["Actions"][0]["ExplodeRadius"],
              leafAt=time(44,"_special","attack"),lavaAt=time(45,"spawn_lava","attack"),
              lavaDamage=lava["ExplosionDamage"],lavaRadius=lava["ExplosionRadius"],lavaTime=pit["Lifetime"],
              lavaDPS=pit["DamagePerSecond"],crackTime=lava["PlantFoodDurationSeconds"],
              crackDamage=lava["Actions"][1]["Damage"],crackRate=lava["Actions"][1]["CooldownTimeMax"],
              puffTime=puff["ExpirationDurationSeconds"],puffBurst=puff["PlantFoodDurationSeconds"],
              puffRange=puff["Actions"][0]["RectTriggerRange"]["mWidth"],puffDelay=puff["PlantfoodPropagationDelayBaseSeconds"],
              puffTravel=puff["PlantfoodPropagationDelayPerTileDistanceSeconds"],
              beanFactor=bean["SunPerHitpoint"],beanLimit=bean["MaxSunPerZombie"],
              beanPFMult=bean["SunMultiplierOnPlantfoodBurst"],beanPFLimit=bean["MaxSunPerZombieOnPlantfoodBurst"],
              magPrice=mag["SunMoneyPerShot"],magSpeed=blast["InitialVelocity"][0]["Min"],magDamage=blast["BaseDamage"],
              magTime=mag["PlantFoodDurationSeconds"],magDPS=mag["PlantFoodBeamDPS"],
              magPulse=mag["PlantFoodPulseDamage"],magDistance=mag["PlantFoodBeamMaxTargetingDistance"],
              toadMax=toad["PFMaxNumberOfTargets"],toadRows=toad["TongueOffRowRangeOffset"])
    for prefix in ("Normal","PF"):
        for name in ("TongueRange","TongueSlapDamage","ChewTimeSeconds","AmountOfSunProducedPerZombie"):
            vals["toad"+prefix+name]=toad[prefix+name]
    yield "constexpr double "+",".join(k+"="+cpp(v) for k,v in vals.items())+";"
