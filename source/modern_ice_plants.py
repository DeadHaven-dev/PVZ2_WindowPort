"""Frostbite Caves rewards, loaners and scripted plant placements."""
from animation import Animation

ICE_PLANTS = "hotpotato pepperpult chardguard stunion xshot hurrikale firepeashooter fumeshroom spikerock guacodile citron magnetshroom".split()
_clips = [
    (55,"idle attack"), (95,"idle idle2 idle3 attack plantfood"),
    (83,"idle_leaves3 idle_leaves2 idle_leaves1 idle_leaves0 " +
     " ".join(f"{name}_leaves{n}" for n in (3,2,1,0) for name in ("idle2","idle3"))+" "+
     " ".join(f"{name}_leaves{n}" for n in (3,2,1) for name in ("attack","attack_flip"))+" plantfood"),
    (68,"idle idle2 attack plantfood_on plantfood plantfood_off"), (99,"idle idle2 attack plantfood_on"),
    (88,"idle idle2 attack"), (87,"idle idle2 attack plantfood plantfood_loop plantfood_end"),
    (80,"idle idle2 special plantfood"), (38,"idle idle2 attack plantfood"),
    (68,"idle idle2 idle3 attack special2 special2_projectile plantfood"),
    (92,"idle idle2 charge attack plantfood recovery"),
    (81,"idle idle2 idle3 busy special catch plantfood_on plantfood_collection plantfood plantfood_off")]


def ice_art(pack,plants):
    for k,(height,labels) in zip(ICE_PLANTS,_clips,strict=True):
        pack.rig(k,plants[k]["PopAnim"],labels,height)
    for key,src,labels in (
        ("heatPulse","FROSTBITE_HEAT_PLANT","animation"),
        ("pepper","T_PEPPERPULT_PROJECTILE","animation"),
        ("pepperHit","T_PEPPERPULT_PROJECTILE_SPLAT","animation"),
        ("pepperBigHit","PEPPERPULT_PROJECTILE_PF_SPLAT","animation"),
        ("burp","STUNION_PF_BURPCLOUD_PROJECTILE","attack"),
        ("rotor","T_ROTORUTABAGA_PROJECTILE1","animation"),
        ("rotorBig","ROTORUTABAGA_PROJECTILE2","animation"),
        ("rotorHit","T_ROTORUTABAGA_PROJECTILE_HIT","animation"),
        ("rotorBigHit","ROTORUTABAGA_PROJECTILE_HIT","animation"),
        ("kaleWind","HURRIKALE_EFFECT","attack"),
        ("firePea","T_FIRE_PEA","animation"),
        ("fireHit","T_SPLAT_FIRE_PEA","animation"),
        ("peaFlame","FIREPEASHOOTER_FIRE","idle"),
        ("fumes","FUMESHROOM_BUBBLES","special plantfood"),
        ("spikes","SPIKEROCK_PLANTFOOD_SPIKES","action"),
        ("guac","T_GUACODILE_PROJECTILE","animation"),
        ("citrus","T_CITRON_CITRUS_ORB","Citron_Citrus_Orb"),
        ("citrusHit","T_CITRON_CITRUS_ORB_HIT","animation"),
        ("citrusBig","CITRON_PLANTFOOD_ORB","Plantfood_Citron_Plasma_Orb"),
        ("citrusBigHit","CITRON_PLANTFOOD_ORB_HIT","animation")):
        pack.rig(key,"POPANIM_EFFECTS_"+src,labels,0,centered=True)
    art=pack.art
    rig=Animation(art.bundle.file(*art.pams[art.table("zombietypes")["iceage"]["PopAnim"]]))
    layer=next(frames[0][0] for name,_,frames in rig.sprites if name=="zombie_armor_bucket_norm")
    pack.image("iceBucket",rig.images[layer.resource][0])


def ice_data(res,types,props,projectiles,cpp,ref):
    values={}; cues=[]
    def pam(k):
        return Animation(res.bundle.file(*res.pams[types[k]["PopAnim"]]))
    def sheet(k):
        return props[ref(types[k]["Properties"])]
    for i,(k,(_,labels)) in enumerate(zip(ICE_PLANTS,_clips,strict=True),28):
        a=pam(k)
        for frame,sound in a.samples:
            name=max((n for n,j in a.main[1].items() if j<=frame),key=a.main[1].get)
            if name in labels.split() and k!="hotpotato":
                cues.append([i,name,(frame-a.main[1][name])/a.fps,sound])
    yield "constexpr struct {int k;const char* action;double at;const char* sound;} caveSounds[]="+cpp(cues)+";"
    pepper=sheet("pepperpult")
    warm={o["objdata"]["TypeName"]:o["objdata"]["WarmingRadius"] for o in res.objects("powers")
          if o["objclass"]=="PowerPropsWarmingRadius"}
    fire=sheet("firepeashooter")
    for i,prefix in enumerate(("","PF")):
        for key,radius in (("pepper",warm[pepper["Powers"]["List"][i]["Props"]]),
                           ("fire",fire[("Normal","Plantfood")[i]+"WarmingRadius"])):
            values[key+prefix+"HeatDamage"]=radius["GridItemDamageProps"]["BaseDamage"]
            for prop,suffix in (("RadiusInGridSquareWidths","Radius"),("PulseInitialDelay","Delay"),("PulseCooldown","Period")):
                values[key+prefix+suffix]=radius[prop]
        shot=projectiles[ref(pepper["Actions"][i]["Projectile"])]
        yield "constexpr Lob pepper"+prefix+"="+cpp([pepper["ProjectileTimeOfFlight"],pepper["ProjectileLobHeight"],
                                                       shot["BaseDamage"],shot["SplashDamage"]])+";"
    a=pam("pepperpult"); start=a.main[1]["plantfood"]
    yield "constexpr double pepperActions[]="+cpp([(x-start)/a.fps for x in a.commands["use_action"] if x>=start])+";"
    chard,stun,kale=map(sheet,("chardguard","stunion","hurrikale"))
    rotor=sheet("xshot"); giant=projectiles[ref(rotor["Actions"][4]["Projectile"])]
    guac=projectiles["PlantfoodGuacodileDefault"]
    magnet=sheet("magnetshroom"); metal=projectiles[ref(magnet["PlantFoodProjectileType"])]
    g=pam("guacodile")
    values.update(pepperCount=pepper["PlantfoodProjectilesToFire"],
                  chardDistance=chard["KnockbackOffset"],chardDamage=chard["Actions"][1]["Damage"],
                  burpStun=stun["Actions"][0]["StunDuration"],burpPF=stun["Actions"][1]["StunDuration"],
                  burpRange=stun["PlantfoodProjectileDistance"],burpSpeed=projectiles["StunionPlantfood"]["InitialVelocity"][0]["Min"],
                  kaleSpeed=kale["GroundZombieBlowingSpeed"],kaleTime=kale["BlowDuration"],kaleChill=kale["ChillDuration"],
                  flameTime=fire["PlantFoodDurationSeconds"],flameInterval=fire["Actions"][1]["CooldownTimeMax"],
                  flameDamage=fire["Actions"][1]["Damage"],rotorDamage=giant["BaseDamage"],rotorSpeed=giant["InitialVelocity"][0]["Min"],
                  rotorTime=rotor["PlantFoodDurationSeconds"],rotorVariance=rotor["PlantFoodAngleVarianceInDegrees"],
                  guacSpeed=guac["InitialVelocity"][0]["Min"],guacDamage=guac["DamagePerChomp"],guacRate=guac["ChompsPerSecond"],
                  guacLeap=(g.commands["start_motion"][0]-g.main[1]["special2"])/g.fps,
                  plasmaDamage=projectiles["GiantPlasmaBall"]["BaseDamage"],
                  magnetTime=magnet["DestroyPulledObjectsTime"],metalDamage=metal["BaseDamage"],metalSpeed=metal["InitialVelocity"][0]["Min"],
                  fumesDamage=sheet("fumeshroom")["Actions"][1]["Damage"],fumesSpeed=sheet("fumeshroom")["PlantFoodPushSpeed"],
                  spikeTime=sheet("spikerock")["PlantFoodDurationSeconds"],spikeSpeed=sheet("spikerock")["PFConveyorSpeed"],
                  spikeDPS=sheet("spikerock")["PlantFoodDPS"])
    yield "constexpr double "+",".join(k+"="+cpp(v) for k,v in values.items())+";"
