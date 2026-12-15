"""Level-one stats, action frames and selectable PAM layers for Modern Day."""
from animation import Animation

TODAY_PLANTS = "moonflower nightshade shadowshroom dusklobber grimrose shrinkingviolet escaperoot".split()


def today_mask(mask,j,s,tag):
    if tag=="moonflower" and s.startswith("moon_"):
        mask[j]=2 if "_dark_" in s else 1
    elif tag=="nightshade":
        if s.startswith(("shade_petal1","shade_petal2","shade_petal3")):
            mask[j]=(32 if s.endswith("_pf") else 4)<<(int(s[11])-1)
        elif s.startswith(("spin_","shade_petal_loose")):
            mask[j]=256 if s.endswith("_pf") else 512
        elif s.startswith("shade_"):
            mask[j]=2 if "_dark_" in s else 1
    elif tag=="shadowshroom" and s.startswith(("shadow_body","shadow_head","shadow_eye")):
        if not s.startswith("shadow_head_cap_drip"):mask[j]=2 if s.endswith("_dark") else 1
    elif tag=="dusklobber" and s.startswith(("lobber_","blur")):
        if s not in ("lobber_spike3","lobber_spike4","lobber_spike5","lobber_projectile","lobber_lobber_pf_white"):
            mask[j]=2 if s.endswith("_dark") else 1
    elif tag=="grimrose" and s.startswith("grim_"):
        mask[j]=2 if "_dark" in s else 1
        if s.startswith("grim_stymen") and "_dark" in s and "_regrow" not in s:
            mask[j]=4 if s.endswith("_left") else 8 if s.endswith("_middle") else 16
    elif tag=="escaperoot" and s.endswith("_attack"):
        mask[j]={"_potatomine_attack":1,"prpotato_attack":2,"_CherryBomb_attack":4,"grapeshot_attack":8}[s]


def today_art(pack,plants):
    for k,h in zip(TODAY_PLANTS,(87,84,70,96,78,72,68),strict=True):
        key=plants[k]["PopAnim"]
        a=Animation(pack.art.bundle.file(*pack.art.pams[key]))
        idle="idle_above" if k=="escaperoot" else "idle"
        pack.rig(k,key,[idle]+[l for l in a.main[1] if l not in (idle,"water")],h)
    for tag,src in (("moonAura","MOONFLOWER_EFFECT"),("moonShield","MOONFLOWER_PF_SHIELD"),
                    ("nightLeaf","T_NIGHTSHADE_PROJECTILE"),("poison","SHADOWSHROOM_CONTAGION_EFFECT"),
                    ("poisonPop","SHADOWSHROOM_SPLAT_EFFECT"),("duskShot","T_DUSKLOBBER_PROJECTILE"),
                    ("duskPop","T_DUSKLOBBER_PROJECTILE_HIT"),("duskBloom","DUSKLOBBER_PROJECTILE_PF"),
                    ("grimBeam","GRIMROSE_CONNECT_BEAM"),("grimVoid","GRIMROSE_UNDERZOMBIE_EFFECT"),
                    ("violet","SHRINKING_VIOLET_ZOMBIE_EFFECT"),("violetGiant","SHRINKING_VIOLET_GARGANTUAR_EFFECT"),
                    ("violetWave","SHRINKING_VIOLET_ATTACK_OVERLAY")):
        key="POPANIM_EFFECTS_"+src
        pack.rig(tag,key,list(Animation(pack.art.bundle.file(*pack.art.pams[key])).main[1]),0,centered=True)
    for i,key in enumerate(("POTATOMINE","PRIMALPOTATOMINE","CHERRYBOMB_TOP","GRAPESHOT","CHERRYBOMB_REAR")):
        pack.rig("escape"+str(i),"POPANIM_EFFECTS_ESCAPEROOT_EXPLOSION_"+key,"animation",0,centered=True)


def today_data(res,types,props,shots,cpp,ref):
    cues=[]
    for i,k in enumerate(TODAY_PLANTS,84):
        a=Animation(res.bundle.file(*res.pams[types[k]["PopAnim"]]))
        for at,sound in a.samples:
            label=max((l for l,n in a.main[1].items() if n<=at),key=a.main[1].get)
            if label!="water" and not sound.endswith("_Idle_Spit"):
                cues.append([i,label,(at-a.main[1][label])/a.fps,sound])
        if k=="escaperoot":
            boom=(a.commands["go_boom"][0]-a.main[1]["unwrap"])/a.fps
    yield "constexpr struct {int k;const char* clip;double at;const char* sound;} todayPlantCues[]="+cpp(cues)+";"
    moon,shade,shroom,dusk,grim,violet,root=(props[ref(types[k]["Properties"])] for k in TODAY_PLANTS)
    levels=res.table("plantlevels")
    powers={o["objdata"].get("TypeName"):o["objdata"] for o in res.objects("powers")}
    packs=[]
    for w,a in zip(root["ExplodingPlantWeights"],root["Powers"]["List"],strict=True):
        hit=powers[a["Props"]]["DamageRadius"]
        packs.append([w["Weight"],hit["RadiusInGridSquareWidths"],hit["DamageProps"]["BaseDamage"]])
    yield "constexpr struct {int weight;double radius,damage;} escapeTypes[]="+cpp(packs)+";"
    leaves=[shots[ref(shade["Actions"][i]["Projectile"])] for i in (0,1,3)]
    yield "constexpr struct {double damage,speed,lo,hi;const char *clips[3];} shadeLeaves[]="+cpp(
        [[s["BaseDamage"],s["InitialVelocity"][0]["Min"],s["InitialScale"]["Min"],s["InitialScale"]["Max"],
          s["AttachedPAMAnimationToPlay"]] for s in leaves])+";"
    yield "constexpr const char* grimExclude[]="+cpp(grim["ZombieDeathExcludeList"])+";"
    yield "constexpr const char* violetExclude[]="+cpp(violet["UnshrinkableZombies"]["List"])+";"
    boost=moon["BoostRadius"]
    bulb,mega=[shots[ref(a["Projectile"])] for a in dusk["Actions"]]
    flower=Animation(res.bundle.file(*res.pams["POPANIM_EFFECTS_DUSKLOBBER_PROJECTILE_PF"]))
    burst,pop=[(n-flower.main[1]["animation2"])/flower.fps for n in flower.commands["use_action"][:2]]
    vals=dict(moonInitial=boost["PulseInitialDelay"],moonPulse=boost["PulseCooldown"],moonRange=boost["RadiusInGridSquareWidths"],
        moonTime=boost["Conditions"][0]["Duration"]["Min"],moonMax=moon["MaxSunProduction"],moonNeighbor=moon["SunPerNeighbor"],
        moonBase=powers[moon["Powers"]["List"][0]["Props"]]["Amount"],shadeSlap=shade["MeleeDamage"],shadeStrong=shade["PFMeleeDamage"],
        shadeReload=shade["LeafRespawnCooldown"],poisonDuration=shroom["PoisonDuration"],poisonDps=shroom["PoisonDPS"],
        duskTime=dusk["ProjectileTimeOfFlight"],duskHeight=dusk["ProjectileLobHeight"],duskCount=dusk["PlantfoodProjectilesToFire"],
        duskSplash=bulb["SplashDamage"],duskRadius=bulb["SplashRadius"]**.5,duskMega=mega["SplashDamage"],
        duskDirect=mega["BaseDamage"],duskSplinters=mega["ShrapnetDamage"],duskBurstAt=burst,duskPopAt=pop,
        grimSingle=grim["NumTimesToActivateWhenNotPowered"],
        grimBoost=grim["NumTimesToActivateWhenPowered"],grimSpeed=grim["ShadowStretcherProps"]["StretchSpeed"],
        grimSlap=next(a["Values"][0] for a in levels["grimrose"]["FloatStats"] if a["Name"]=="Grimrose_SlapDamage"),
        grimFood=grim["MaxPlantfoodKills"],grimDuration=grim["PlantFoodDurationSeconds"],
        violetTime=violet["ShrinkTime"],violetMultiplier=violet["DamageMultiplier"],violetRadius=violet["Actions"][0]["ExplodeRadius"]**.5,
        escapeBoom=boom,escapeCount=root["PlantfoodAttackCount"],escapeCooldown=root["SwapCooldownTime"])
    for name,action in (("shade",shade["Actions"][2]),("violet",violet["Actions"][0]),("escape",root["Actions"][0])):
        box=action["RectTriggerRange"]
        vals[name+"Left"]=box["mX"]
        vals[name+"Right"]=box["mX"]+box["mWidth"]
    yield "constexpr double "+",".join(k+"="+cpp(v) for k,v in vals.items())+";"
