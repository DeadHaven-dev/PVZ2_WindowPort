"""Read 13.6.3 Adventure in WorldMapList order. Never substitute a different level."""
from modern_art import first_projectiles, Assets, ResourceBundle, BASE, WORLDS, PLANTS, SPECIAL, island_pieces, scenery, scene_labels, Animation
from pathlib import Path
import re, json, sys
from modern_ice_plants import ice_data
from modern_future_plants import future_data
from modern_dark_plants import dark_data
from modern_dark_foes import dark_foes_data
from modern_dark import dark_board, GRAVES
from modern_today_plants import today_data
from modern_today_foes import today_foes_data
from modern_beach import beach_board
from modern_beach_foes import beach_foes_data
from modern_beach_plants import beach_data
from modern_jurassic import jurassic_board
from modern_jurassic_plants import jurassic_data
from modern_jurassic_foes import jurassic_foes_data
from modern_neon import neon_board, GENRES
from modern_neon_plants import neon_data
from modern_neon_foes import neon_foes_data
from modern_future_foes import future_foes_data
from modern_lost_plants import lost_data
from modern_ice_foes import ice_foes_data
from modern_lost_foes import lost_foes_data
from collections import Counter
from modern_lost import lost_data as lost_board


def ref(obj):
    return obj.removeprefix("RTID(").split("@")[0]


def cpp(x):
    if isinstance(x,(tuple,list)):
        return "{"+",".join(map(cpp,x))+"}"
    return json.dumps(x,allow_nan=False)


def pinata_data(res, english, days):
    # Keep the original guaranteed coin drops and localized portrait names.
    # The album replaces random PlantXP draws with first-clear stamps.
    loot = res.table("pinatacoreloot")
    slots = loot["slot_configs"]["SlotConfigs"]
    tables = loot["rewards_tables"]["RewardsTables"]
    names, by_day = {}, []
    for day, (world, key) in days.items():
        config=slots[key]
        if config["PinataType"] != world:
            raise ValueError("Mismatched Adventure pinata art: "+day)
        table=tables[config["RewardsTable"]]
        coins=table.get("Coins", [])
        if coins and (len(coins)!=1 or coins[0]["Min"]!=coins[0]["Max"]):
            raise ValueError("Unexpected pinata coin range: "+key)
        by_day.append([day, max(100,coins[0]["Min"] if coins else 0)])
        for pool in (table,tables["bonus_standard"]):
            for row in pool["PlantXP"]:
                plant=row["PlantType"]
                names[plant]=english[plant.upper()]
    return [
        "const map<string,int> pinataDays="+cpp(by_day)+";",
        "const map<string,wstring> pinataNames={"+",".join(
            "{"+cpp(k)+",L"+cpp(v)+"}" for k,v in sorted(names.items()))+"};"]


def clip_cues(pam):
    events = []
    for frame,sound in pam.samples:
        label = max((k for k,n in pam.main[1].items() if n<=frame),key=pam.main[1].get)
        events.append([label,(frame-pam.main[1][label])/pam.fps,sound])
    return events


# The lawn uses the actor's pivot in logical units. Chooser portraits
# keep their own framing, independent of the actor's animation bounds.
def lawn_art(p, shadow):
    center = p["ArtCenter"]
    offset = shadow.get("ShadowOffset",{})
    stretch = shadow.get("ShadowScaling",{})
    scale = shadow.get("ShadowScale",offset.get("z",1))
    return [center["x"],center["y"],offset.get("x",0),offset.get("y",0),
            scale*stretch.get("x",1),scale*stretch.get("y",1)]


def boss_data(res, module, enemies, world):
    mech = res.table("zombietypes")[module["ZombossMechType"]]
    props = res.table("zombieproperties")[ref(mech["Properties"])]
    actions = res.table("zombieactions")
    spawn = module["ZombossSpawnGridPosition"]
    grid = [spawn["mX"],spawn["mY"],module["ReservedColumnCount"],module["ZombossDeathColumn"],
            module["ZombossDeathRow"],props["MinColumn"],props["MaxColumn"],props["GridExtents"]["mY"],
            props.get("NumRocketGravestones",0)]
    phases = []
    for stage in props["Stages"]:
        choices = [actions[ref(x)] for x in stage["Actions"]]
        walk,portal,rush,fire,imp = [next((a for a in choices if key in a),{}) for key in
            ("WalkVerticalChance","SpawnJumpAction","RushTime","FireRocketCount","ImpLaunchCount")]
        glacier = world=="iceage"
        if glacier:
            # The mammoth replaces movement and summoning with glacier and wind.
            walk,portal=choices[:2]
            portal=dict(portal,SpawnZombieTypes=[],SpawnZombieWavePointRange={"Min":0,"Max":0},
                        SpawnChargeTime=0,SpawnCooldownTime=0)
        extra=[a for a in choices if "SpawnJumpAction" in a and a!=portal]
        assert sum(map(bool,(walk,portal,rush,fire,imp)))+len(extra)==len(choices)
        alt=[]
        if extra:
            other,=extra
            limit=other["SpawnZombieWavePointRange"]
            assert set(other["SpawnZombieTypes"])<=enemies.keys()
            assert all(other[k]==portal[k] for k in ("SpawnCooldownTime","SpawnChargeTime","RepeatMin","RepeatMax"))
            alt=[other["Weight"],limit["Min"],limit["Max"],other["SpawnZombieTypes"]]
            portal=dict(portal,Weight=portal["Weight"]+other["Weight"])
        assert set(portal["SpawnZombieTypes"])<=enemies.keys()
        points = portal["SpawnZombieWavePointRange"]
        idle = stage["IdleTime"]
        phases.append([stage["HitPoints"],stage["AnimRateModifier"],idle["Min"],idle["Max"],
            stage["StunTime"],stage["StunDamageScale"],stage["ChilledDurationFromFrozen"],
            stage["DamageIndexFull"],[v.get("Weight",0) for v in (walk,portal,rush,fire,imp)],
            walk.get("WalkVerticalChance",0),max(1,walk.get("RepeatMin",0)),max(1,walk.get("RepeatMax",0)),
            points["Min"],points["Max"],portal["SpawnZombieTypes"],portal["SpawnChargeTime"],portal["SpawnCooldownTime"],
            *[rush.get("Rush"+key,0) for key in ("LeadupTime","Time","DamageToInterrupt","LeadupBackup","Overshoot","StartRate","EndRate","Sound")],
            *[fire.get("Fire"+key,0) for key in ("MinColumn","MaxColumn","RowRange","TargetPlantWeight","TargetEmptyWeight",
                                          "RocketHitTime","RocketSpeed","RocketDropSound")],
            [imp["ImpType"],*[imp["ImpLaunch"+key] for key in ("Delay","InterruptDamageAmount","Count",
                "Time","TimeVariance","Height","MinColumn","MaxColumn")],imp["RepeatMin"],imp["RepeatMax"]] if imp else [],
            portal["RepeatMin"],portal["RepeatMax"],fire.get("FireTargetRailsWeight",0),
            fire.get("FireRocketCount",{}).get("Min",1),stage.get("DamageIndexHalf",stage["DamageIndexFull"]),fire.get("FireTargetTilesWeight",0),alt])
    pam = Animation(res.bundle.file(*res.pams[mech["PopAnim"]]))
    events = clip_cues(pam)
    jumps = [] if glacier else [actions[ref(stage["RetreatAction"])],actions[ref(portal["SpawnJumpAction"])]]
    flight = [[j["JumpHeight"],j["JumpHangTime"],j["JumpAnimRateModifier"]] for j in jumps]
    fire, muzzle = 0, []
    if world=="pirate":
        tick=pam.commands["cannon_fire"][0]
        fire=(tick-pam.main[1]["rocket_launch_fire"])/pam.fps
        # Register the flying Imp's face to the cannon blast on its release frame.
        imp_type=res.table("zombietypes")[imp["ImpType"]]
        flyer=Animation(res.bundle.file(*res.pams[imp_type["PopAnim"]]))
        def joint(anim,frame,name):
            return next(l.transform[:2,2] for l in anim.main[2][frame] if l.nested and anim.sprites[l.resource][0]==name)
        muzzle=list(map(float,joint(pam,tick,"cannon_blast_01")-joint(flyer,flyer.main[1]["fly"],"zombie_imp_jaw")))
    return "const BossScript "+world+"Boss="+cpp([grid,phases,flight,events,fire,lawn_art(props,props),*muzzle])+";"


def linked_objects(definition, byname):
    # Levels also contain retired challenges, decks and opening layouts.
    # Walk the same local references as Modules -> WaveManager -> actions.
    pending = [definition["Modules"]]
    seen = set()
    while pending:
        for alias in re.findall(r"RTID\(([^@()]+)@(?:CurrentLevel|\.)\)",str(pending.pop())):
            if alias not in seen and alias in byname:
                seen.add(alias)
                obj = byname[alias]
                yield obj
                pending.append(obj["objdata"])


def street_intro(modules, mod, stage, total, enemies, footprints):
    # PlaceStreetZombies counts authored spawner entries before filtering flags.
    large,ordinary = [],[]
    count = sum(total.values())
    for key in enemies:  # ZombieTypes registry order, large actors first
        n = total[key]
        if not n or key not in footprints:
            continue
        if max(footprints[key][:2])>2:
            large.append(key)
        else:
            ordinary.extend([key]*max(1,min(n,6*n//count)))
    mask = [0]*10
    for cell in stage["DisabledStreetCells"]:
        mask[cell["mY"]] |= 1<<cell["mX"]
    pan = next((modules[m] for m in mod if "PanRightDuration" in modules.get(m,{})), modules["StandardIntro"])
    return [pan["PanRightDuration"],pan["PanLeftDuration"],pan.get("SkipShowingStreet",False),mask,large+ordinary]


def build(obb, dest):
    dest.mkdir(parents=True,exist_ok=True)
    res = Assets(ResourceBundle(obb))
    from functools import cache
    res.table=cache(res.table)
    types, props = res.table("planttypes"),res.table("plantproperties")
    ztypes, zprops = res.table("zombietypes"),res.table("zombieproperties")
    armor, projectiles = res.table("armortypes"),res.table("projectiletypes")
    modules = res.table("levelmodules")
    pickups = {x["objdata"].get("TypeName"):x["objdata"] for x in res.objects("collectabletypes")}
    sun, leaf = pickups["sun"], pickups["plantfood"]
    fields = ["// Local build from 13.6.3. Generated by modern_levels.py.",
              f'constexpr double sunLifetime={sun["ExpireDuration"]},sunFade={sun["FadeOutDuration"]};',
              f'constexpr double leafLifetime={leaf["ExpireDuration"]},leafFade={leaf["FadeOutDuration"]},leafBlink={leaf["BlinkOutDuration"]};',
              f'constexpr int sunValue={sun["SunValue"]};',
              f'constexpr double leafRadius={leaf["Dimensions"]["x"]/2};']
    # The 1536 atlas stores trimmed rectangles and top-left offsets in a
    # common coordinate system. Round each origin before subtracting READY.
    def packet(tag):
        return res.pics["IMAGE_UI_PACKETS_"+tag][1]
    def delta(layer,axis):
        return (layer.get(axis,0)+1)//2-(packet("READY")[axis]+1)//2
    packets=[]
    for k in PLANTS:
        p={} if k.startswith("tool_") else types[k]
        card=packet(k.upper().replace("TOOL_","TOOLS_"))
        home=p.get("HomeWorld")
        premium=bool(p.get("Premium"))
        theme=home in WORLDS[1:]
        bg="premium" if premium else "frame"+home if theme else "ready"
        base=packet("MODERNDAY" if home=="modern" else home.upper()) if theme else packet("READY")
        # Bowling projectiles have transparent padding and no trim origin.
        # Center their native half-size canvas over the tool packet frame.
        if "x" not in card and "y" not in card:
            x,y = ((base[dim]-card[dim])/4 for dim in ("aw","ah"))
        else:
            x,y = delta(card,"x"),delta(card,"y")
        packets.append(["seed"+k,[bg,x,y,delta(base,"y"),premium]])
    fields.append("const map<string,PacketArt> packetArt="+cpp(packets)+";")
    suns = [pickups[k] for k in ("sun_small","sun_medium","sun","sun_large")]
    fields.append("constexpr SunRule sunRules[]="+cpp([
        [item["SunValue"],item.get("Scale",1),item["Dimensions"]["x"]/2] for item in suns])+";")
    coins = [pickups["coin_"+metal] for metal in ("silver","gold")]
    fields.append("constexpr CoinRule coinRules[]="+cpp([
        [c["CoinValue"],c["Scale"],c["ExpireDuration"],c["FadeOutDuration"],c["Dimensions"]["x"]/2] for c in coins])+";")
    coin_types = {"SilverCoin":1, "GoldCoin":2}
    fields.append("constexpr LootRule coinSchedule[]="+cpp([
        [coin_types[row["Type"]],row["Min"],row["Max"],row["Period"]]
        for row in modules["DefaultLootTable"]["Entries"]
        if row.get("LevelLootKey")=="default" and row.get("EnabledAfter")=="tutorial4" and row["Type"] in coin_types])+";")
    outro = modules["VictoryOutro"]
    fields.append("constexpr CoinShower shower="+cpp([outro[k] for k in (
        "CoinsPerMower","CoinShowerStartTime","CoinShowerDelayBetweenMowers","CoinInitialHeight",
        "CoinHorizontalMovement","CoinRiseHeight","CoinRiseTime","CoinCollectTime","AdditionalEndingDelay")])+";")
    fields.append("constexpr VictoryTiming victory="+cpp([outro[k] for k in (
        "HugeCoinSpawnTime","HugeCoinInitialScale","HugeCoinFullScale",
        "HugeCoinCollectAdditionalBumpScale","HugeCoinCollectBumpDuration")])+";")
    # Adventure applies the first level's explicit overrides to each property
    # sheet. Seed packet recharge and a planted unit's first action are separate.
    levels = {k:{stat["Name"]:stat["Values"][0] for stat in obj.get("FloatStats",[])}
              for k,obj in res.table("plantlevels").items() if k in PLANTS}
    board = res.table("propertysheets")["DefaultBoardProps"]
    fields.append(f'constexpr double mowerImmunity={board["DynamicDifficultyMowerImmunity"][3]},mowerCooldown={board["DynamicDifficultyMowerCooldown"][3]};')
    sheets=res.table("propertysheets")
    powers={o["objdata"]["TypeName"]:o["objdata"] for o in res.objects("poweruptypes")}
    order=sheets["LevelPowerupsUnlimited"]["Powerups"]
    if order!=["powerupsnowball","powerupflickzombie","powerupwizardfinger"]:
        raise ValueError("Unexpected tutorial power set")
    puzzle_powers=sheets["LevelPowerupsBeghouled"]["Powerups"]
    assert puzzle_powers==["powerupbeghouledshuffle","powerupbeghouledshovel","powerupbeghouledwizardfinger"]
    # The third puzzle button uses the ordinary Wizard Finger with its own icon.
    for key in ("ClassName","TotalTime","Cost","TimePerUse","DamageDPS","MinZombieDamagePctAsDPS","MaxDamageDPS","BoardTimerColor"):
        assert powers[puzzle_powers[2]][key]==powers[order[2]][key]
    fields.append("constexpr PowerRule powerRules[]="+cpp([[powers[key].get("TotalTime") or powers[key]["CooldownTime"],
        [powers[key]["BoardTimerColor"]["m"+c] for c in ("Red","Green","Blue","Alpha")],powers[key]["Cost"]]
        for key in order+["powerupflamethrower"]+puzzle_powers[:2]])+";")
    flame=powers["powerupflamethrower"]
    fields.append("constexpr FlameRule fireRule="+cpp([flame[k] for k in (
        "FlamethrowerRadiusInGridSquareWidths","FlamethrowerNormalDPS","FlamethrowerWarmingDPS",
        "GroundFlameDuration","GroundFlameMaxCount","GroundFlameNormalDPS")])+";")
    snow,_,zap=(powers[key] for key in order)
    ball=projectiles["SnowballDefault"]
    fields.append("constexpr double snowGap="+cpp(snow["TimePerUse"])+", snowChill="+cpp(ball["Conditions"][0]["Duration"]["Min"])+";")
    for prefix,record,names in (("snow",ball,"BaseDamage SplashDamage SplashRadius MinZombieDamagePct MaxDamage ImpactSoundThrottleTimer"),
                                ("zap",zap,"DamageDPS MinZombieDamagePctAsDPS MaxDamageDPS")):
        for prop in names.split():
            fields.append(f"constexpr double {prefix}{prop}="+cpp(record[prop])+";")
    waveDefaults = sheets["DefaultWaveManagerProperties"]
    fields.append(f'constexpr double hugeWaveDelay={waveDefaults["ZombieCountdownHugeWaveDelay"]};')
    pattern = res.table("propertysheets")["ZombieSpawnerPatternStaggered"]
    fields.extend(["constexpr double staggerStart[5]="+cpp(pattern["RowStartOffset"])+";",
                   "constexpr double staggerBetween[5]="+cpp(pattern["RowBetweenOffset"])+";",
                   "constexpr double camelSpacing="+cpp(zprops["ZombieCamelDefault"]["CamelSegmentOffset"])+";"])
    def limits(d):
        return [d["Min"],d["Max"]] if d else [0,0]
    # These projectiles have custom flight code but share the normal impact rules.
    for name in ("PepperpultDefault","PepperpultPlantfoodDefault","XShotShot","XShotGiantShot",
                 "FirePeaDefault","PlasmaBall","GiantPlasmaBall","StingerDefault","PuffSporeDefault",
                 "MagnifyingGrassPoweredShot","StarFruitShot","StarFruitGiantShot","BananaDefault",
                 "DusklobberDefault","DusklobberPlantfoodDefault"):
        shot=projectiles[name]
        dx,dy=shot["ImpactOffset"]
        fields.append("constexpr ShotImpact hit"+name+"="+cpp([
            limits(dx),limits(dy),shot.get("ImpactSoundEvent",""),shot.get("ImpactSoundThrottleTimer",0)])+";")
    for name,shot,flight,impact in first_projectiles(res):
        anchor = shot.get("AttachedPAMOffset",{})
        dx,dy = shot.get("ImpactOffset",[{},{}])
        fields.append("constexpr ShotArt art"+name+"="+cpp([
            # BloomerangProjectile posts its own cue at 0x1c66114.
            flight,impact,shot.get("ImpactSoundEvent","Play_Plant_Bloomerange_Impact" if name=="BloomerangDefault" else ""),
            [-anchor.get("x",0),-anchor.get("y",0)],
            limits(shot["InitialScale"]),limits(shot.get("InitialRotation")),
            limits(shot.get("InitialAngularVelocity")),limits(dx),limits(dy),
            shot.get("ImpactSoundThrottleTimer",0),shot.get("ImpactShowsAtZombieFeet",False)])+";")
    def edges(projectile):
        rect = projectiles[projectile]["CollisionRect"]
        return [-rect["mX"],rect["mX"]+rect["mWidth"],-rect["mY"],rect["mY"]+rect["mHeight"]]
    # Keep the asymmetric extents for forward and reverse travel.
    bounds = []
    for k in PLANTS:
        actions = [] if k.startswith("tool_") else props[ref(types[k]["Properties"])].get("Actions",[])
        shot = next((ref(a["Projectile"]) for a in actions if a.get("Projectile")),None)
        bounds.append(edges(shot) if shot else [0,0,0,0])
    fields.append("constexpr ShotBounds shotBounds[]="+cpp(bounds)+";")
    for var,key in (("giantBounds","GiantPeaDefault"),("podBounds","PeapodPlantfoodPea"),("needleBounds","CactusPlantfood")):
        fields.append("constexpr ShotBounds "+var+"="+cpp(edges(key))+";")
    kernel=props[ref(types["kernelpult"]["Properties"])]
    fields.append(f'constexpr double butterSeconds={levels["kernelpult"]["Kernelpult_ButterDuration"]};')
    for name,p,action,dmg in (("kernelArc",kernel,0,levels["kernelpult"]["ActionDamage"]),
                              ("butterArc",kernel,1,projectiles[ref(kernel["Actions"][1]["Projectile"])]["BaseDamage"])):
        fields.append("constexpr Lob "+name+"="+cpp([p["ProjectileTimeOfFlight"],p["ProjectileLobHeight"],dmg,0])+";")
    cabbage=props[ref(types["cabbagepult"]["Properties"])]
    for name,kind in (("cabbageArc","Normal"),("megaCabbage","Plantfood")):
        p=cabbage[kind+"LaunchProps"]
        fields.append("constexpr Lob "+name+"="+cpp([p["TimeOfFlight"],p["LobHeight"],
            levels["cabbagepult"]["ActionDamage"+kind],0,0,p["TimeOfFlightVariance"],p["LobHeightVariance"]])+";")
    gridprops=res.table("griditemprops")
    grave=gridprops["GridItemGravestoneDefault"]
    fields.append(f'constexpr int graveHP={grave["Hitpoints"]},graveStates={grave["DamageStateCount"]};')
    # GridItemGravestone offsets are relative to the cell, not the art pivot.
    fields.append("constexpr BodyRect graveRect="+cpp([200+grave["HitRectOffsetX"],159,
        64+grave["HitRectOffsetWidth"],76])+";")
    bloom=props[ref(types["bloomerang"]["Properties"])]
    fields.append(f'constexpr double bloomPause={bloom["BoomerangPauseDuration"]};')
    def contact_rect(values, default=(0,0,0,0)):
        return [values["m"+axis] for axis in ("X","Y","Width","Height")] if values else default
    plants, first_action, timed = [], [], []
    for k in PLANTS:
        if k.startswith("tool_"):
            plants.append([k,0,1]+[0]*11)
            first_action.append(0)
            timed.append(False)
            continue
        p = props[ref(types[k]["Properties"])]
        level = levels.get(k,{})
        act = (p.get("Actions") or [{}])[0]
        # Grapeshot uses a dummy projectile interval and explodes on placement.
        auto = act.get("Type")=="projectile" and act.get("TriggerType")!="manual" and k!="grapeshot"
        timed.append(auto)
        first_action.append(act.get("InitialMinCooldownTime",0 if auto or k=="moonflower" else .2))
        projectile = projectiles.get(ref(act.get("Projectile","")), {})
        speed = projectile.get("InitialVelocity",[{}])[0].get("Min",333)
        damage = projectile.get("BaseDamage",act.get("Damage",20))
        # Grapeshot's leveled damage is the central explosion. The small
        # ricocheting grapes use the projectile's own damage.
        if k!="grapeshot":
            damage = level.get("ActionDamageNormal",level.get("ActionDamage",damage))
        plants.append([k,level.get("Cost",p["Cost"]),level.get("Hitpoints",p["Hitpoints"]),
            level.get("PacketCooldown",p["PacketCooldown"]),level.get("StartingCooldown",p.get("StartingCooldown",0)),
            level.get("ActionCooldownMin",act.get("CooldownTimeMin",1.5)),
            level.get("ActionCooldownMax",act.get("CooldownTimeMax",1.5)),
            level.get("Potatomine_ArmingTime",p.get("TimeUntilArmed",0)),
            damage,level.get("ActionXVelocity",speed),p.get("PlantFoodProjectileCount",0),p.get("PlantFoodSunCount",0),
            act.get("SpawnOffset",{}).get("x",25),act.get("SpawnOffset",{}).get("y",-30),
            contact_rect(p.get("HitRectAdjust")),contact_rect(act.get("RectTriggerRange")),lawn_art(p,types[k])])
    fields.append("const Seed seeds[]="+cpp(plants)+";")
    # Big chooser offsets use portrait cell units, separate from lawn ArtCenter.
    fields.append("constexpr struct {double x,y,scale;} seedPortrait[]="+cpp([
        [types.get(k,{}).get("SeedChooserBig"+field,default) for field,default in
         (("HorizontalOffset",0),("VerticalOffset",.34),("Scale",1.5))] for k in PLANTS])+";")
    fields.append("constexpr int idleWeights[][3]="+cpp([
        [weights.get(label,0) for label in ("idle","idle2","idle3")]
        for k in PLANTS for weights in [props[ref(types[k]["Properties"])].get("IdleAnimationWeights",{})
                                       if not k.startswith("tool_") else {}]])+";")
    fields.append("constexpr double firstAction[]="+cpp(first_action)+";")
    fields.append("constexpr bool timedShot[]="+cpp(timed)+";")
    powers = {x["objdata"].get("TypeName"):x["objdata"] for x in res.objects("powers")}
    def sheet(k):
        return props[ref(types[k]["Properties"])]
    def power(k,context="Normal"):
        return powers[next(p["Props"] for p in sheet(k)["Powers"]["List"] if p.get("Context","Normal")==context)]
    bonk,boosted=sheet("bonkchoy")["Actions"]
    snap,blaze=[power("snapdragon",ctx)["LinearBurst"] for ctx in ("Normal","Plantfood")]
    assert all(snap["BoardAreaForDamage"][k]==blaze["BoardAreaForDamage"][k] for k in ("mY","mHeight"))
    tiles=res.table("griditemtypes")
    for name,kind in (("snap",snap["PopAnimLinearEffectName"]),("snapFood",blaze["PopAnimSquareEffectName"])):
        tile=gridprops[ref(tiles[kind]["Properties"])]
        offset=tile["PopAnimRenderOffset"]
        fields.append(f'constexpr LawnArt {name}Pivot={{{offset["x"]},{offset["y"]}}};')
        fields.append(f'constexpr double {name}Life={tile["Duration"]};')
        fields.append(f'constexpr char {name}Loop[]="{tile["AnimationLoopName"].lower()}";')
    mine=power("potatomine")["DamageRadius"]
    second=sheet("twinsunflower")["Actions"][1]["SpawnOffset"]
    fields.append(f'constexpr double twinSecondX={second["x"]},twinSecondY={second["y"]};')
    for key,value in dict(wallShield=power("wallnut")["Health"],tallShield=power("tallnut")["Health"],
                          sunflowerSun=power("sunflower")["Amount"],twinSun=power("twinsunflower")["Amount"],
                          graveEatTime=levels["gravebuster"]["Gravebuster_EatTime"],
                          graveDirtFade=sheet("gravebuster")["DirtFadeTime"],
                          graveOffsetY=sheet("gravebuster")["PlantingOffsetY"],
                          mineRadius=mine["RadiusInGridSquareWidths"],mineDamage=mine["DamageProps"]["BaseDamage"],
                          icebergFreeze=sheet("iceburg")["Actions"][0]["FreezeDuration"],
                          icebergFreezeFood=sheet("iceburg")["Actions"][1]["FreezeDuration"],
                          bonkFoodTop=boosted["RectTriggerRange"]["mY"],bonkFoodHeight=boosted["RectTriggerRange"]["mHeight"],
                          bonkFoodDamage=boosted["Damage"],bonkFoodInterval=boosted["CooldownTimeMin"],
                          snapDamage=snap["DamageProps"]["BaseDamage"],snapFoodDamage=blaze["DamageProps"]["BaseDamage"],
                          snapTop=snap["BoardAreaForDamage"]["mY"],snapHeight=snap["BoardAreaForDamage"]["mHeight"],
                          snapStep=snap["TimeBetweenGridHits"],
                          butterChance=sheet("kernelpult")["ButterChance"]).items():
        fields.append(f"constexpr double {key}={value};")
    for name,rect in (("bonk",bonk["RectTriggerRange"]),("bonkFood",boosted["RectTriggerRange"]),
                      ("snap",snap["BoardAreaForDamage"]),("snapFood",blaze["BoardAreaForDamage"])):
        fields.append(f'constexpr double {name}Left={rect["mX"]},{name}Right={rect["mX"]+rect["mWidth"]};')
    pam=Animation(res.bundle.file(*res.pams[types["snapdragon"]["PopAnim"]]))
    fields.append('constexpr double snapFoodImpact='+cpp((pam.commands["deal_damage"][0]-pam.main[1]["plantfood"])/pam.fps)+';')
    start,flap,fire=pam.commands["play_sound"]
    assert fire in pam.commands["use_action"]
    for key,frame in (("snapStartTime",start),("snapFlapTime",flap)):
        fields.append(f'constexpr double {key}='+cpp((frame-pam.main[1]["plantfood"])/pam.fps)+';')
    for k,name in (("sunflower","singleSun"),("twinsunflower","twinSun")):
        pam=Animation(res.bundle.file(*res.pams[types[k]["PopAnim"]]))
        start,loop,end=[pam.main[1][s] for s in ("plantfood_on","plantfood","plantfood_off")]
        # Twin emits from each available head per use_special, stopping at the total.
        heads=sum(action["Type"]=="sun" for action in sheet(k)["Actions"])
        cues=[(n-start+i*(end-loop))/pam.fps for i in range(sheet(k)["PlantFoodPlayCount"])
              for n in pam.commands["use_special"] if loop<=n<end
              for _ in range(heads)][:sheet(k)["PlantFoodSunCount"]]
        assert len(cues)==sheet(k)["PlantFoodSunCount"]
        fields.append(f"constexpr double {name}Times[]="+cpp(cues)+";")
    chili = props[ref(types["chilibean"]["Properties"])]
    fields.append(f'constexpr double chiliStun={chili["Actions"][0]["StunDuration"]};')
    pod = props[ref(types["peapod"]["Properties"])]
    shot = projectiles[ref(pod["Actions"][1]["Projectile"])]
    fields.append(f'constexpr double podDamage={shot["BaseDamage"]},podSpeed={shot["InitialVelocity"][0]["Min"]};')
    pam = Animation(res.bundle.file(*res.pams[types["peapod"]["PopAnim"]]))
    def times(label,command):
        start = pam.main[1][label]
        end = min(n for n in pam.main[1].values() if n>start)
        return [(n-start)/pam.fps for n in pam.commands[command] if start<=n<end]
    volleys = [[times("attack" if i==1 else f"attack {i}",f"use_action{j}")[0]
                for j in range(1,i+1)] for i in range(1,6)]
    fields.append("constexpr double podTimes[5][5]="+cpp(volleys)+";")
    fields.append("constexpr double podFoodTimes[]="+cpp(times("plantfood","use_action"))+";")
    reed = props[ref(types["lightningreed"]["Properties"])]
    fields.append(f'constexpr int reedBounces={reed["NumShotBounces"]};')
    for key,prop in dict(reedDelay="BounceDelay",reedDecay="DecayDelay",cloudSpeed="PlantFoodCloudSpeed",
                         cloudDamage="PlantFoodLightningBoltDamage",cloudCooldown="PlantFoodAttackCooldown",
                         cloudDuration="PlantFoodCloudDuration").items():
        fields.append(f'constexpr double {key}={reed[prop]};')
    for k in ("peashooter","repeater"):
        fields.append(f'constexpr double {k}Burst={sheet(k)["PlantFoodDurationSeconds"]};')
    pam=Animation(res.bundle.file(*res.pams[types["splitpea"]["PopAnim"]]))
    fields.append("constexpr double splitRearRelease="+cpp(times("attack2","use_action2")[0])+";")
    split = props[ref(types["splitpea"]["Properties"])]
    giant = projectiles[ref(split["Actions"][2]["Projectile"])]
    fields.append("constexpr double giantSpeed="+cpp(giant["InitialVelocity"][0]["Min"])+";")
    for name,plant,index in (("rearGiant","splitpea",2),("frontGiant","repeater",1),
                             ("foodCabbage","cabbagepult",1),("foodMelon","melonpult",1),("foodWinter","wintermelon",1)):
        a = props[ref(types[plant]["Properties"])]["Actions"][index]["SpawnOffset"]
        fields.append("constexpr double "+name+"X="+cpp(a["x"])+","+name+"Y="+cpp(a["y"])+";")
    fields.append(f'constexpr double splitDuration={split["PlantFoodDurationSeconds"]}, giantDamage={giant["BaseDamage"]};')
    fields.append(f'constexpr int splitFront={split["PlantFoodForwardProjectileCount"]}, splitBack={split["PlantFoodBackwardProjectileCount"]};')
    three = props[ref(types["threepeater"]["Properties"])]
    fields.append("constexpr double threeDuration="+cpp(three["PlantFoodDurationSeconds"])+";")
    coco = props[ref(types["coconutcannon"]["Properties"])]
    normal, powered = [projectiles[ref(act["Projectile"])] for act in coco["Actions"]]
    fields.append("constexpr Coconut coconut="+cpp([normal["InitialVelocity"][0]["Max"],normal["SplashDamage"],
        powered["InitialVelocity"][0]["Min"],powered["SplashDamage"],coco["ExplodeAtXPosition"],
        coco["MinimumSpeedScaleWhilePushing"],coco["NumPushedZombiesForMinSpeed"]])+";")
    bean = props[ref(types["springbean"]["Properties"])]
    for k in ("KnockbackTime","KnockbackHeight","KnockbackOffset","AttackRecoveryTime"):
        fields.append(f'constexpr double bean{k}={bean[k]};')
    for label,rect in (("Arm",bean["RectZombieProximity"]),("Trigger",bean["Actions"][0]["RectTriggerRange"])):
        fields.append(f'constexpr double bean{label}Left={rect["mX"]},bean{label}Right={rect["mX"]+rect["mWidth"]};')
    spring = Animation(res.bundle.file(*res.pams[types["springbean"]["PopAnim"]]))
    impact = (spring.commands["plantfood_impact"][0]-spring.main[1]["plantfood"])/spring.fps
    fields.append(f'constexpr double beanImpact={impact};')
    for key,tag in (("melonpult","melon"),("wintermelon","winter")):
        melon = props[ref(types[key]["Properties"])]
        pam = Animation(res.bundle.file(*res.pams[types[key]["PopAnim"]]))
        fields.append(f"constexpr double {tag}Releases[]="+cpp(times("plantfood","use_action"))+";")
        if key=="wintermelon":
            fields.append(f'constexpr double winterChill={melon["ChillDuration"]};')
        for i,kind in enumerate(("Normal","Plantfood")):
            shot = projectiles[ref(melon["Actions"][i]["Projectile"])]
            values = [melon[kind+"ProjectileTimeOfFlight"],melon[kind+"ProjectileLobHeight"],
                      shot["BaseDamage"],shot["SplashDamage"],shot["SplashRadius"]]
            fields.append("constexpr Lob "+("mega"+tag.title() if i else tag)+"="+cpp(values)+";")
    enemies = {}
    magnetic = set()
    for k,v in ztypes.items():
        base = re.sub("_armor[0-9]+$","",k)
        if base.startswith("iceage_troglobite_"):
            base = "iceage_troglobite"
        if base=="beghouled":base="tutorial"
        if base=="beghouled_newspaper":base="modern_newspaper"
        if base.startswith("camel_"):
            base = "camel_segment"
        if base in ("poncho_plate","poncho_no_plate"):
            base = "poncho"
        if base not in [*BASE,*SPECIAL,*(g+"_flag" for g in BASE)]:
            continue
        p = zprops[ref(v["Properties"])]
        ar = [armor.get(ref(x),{}) for x in p.get("ZombieArmorProps",[]) if k!="dark_armor3" or ref(x)!="ShoulderArmorDefault"]
        gear = sum(o.get("BaseHealth",0) for o in ar)
        if any("metallic" in o.get("ArmorFlags",[]) for o in ar):
            magnetic.add(k)
        if base=="cowboy" and "_armor" not in k:
            gear = 0  # Cosmetic cowboy hat passes damage through.
        # Excavator inherits both defaults from ZombiePropertySheet (13.6.3 ARM64 0x187c740).
        body = contact_rect(p.get("HitRect"), (0,0,42,125))
        bite = contact_rect(p.get("AttackRect"), (10,10,50,125))
        enemies[k] = [base,p.get("Hitpoints",190),gear,p.get("Speed",0.185),p.get("EatDPS",100),
                      p.get("WavePointCost",100),int(k[-1]) if "_armor" in k else 0,
                      body,bite,p.get("SoundOnEat",""),p.get("CanSpawnPlantFood",True)]
    game = sheets["DefaultGameProps"]
    fields.append(f'constexpr double friendlyDamageScale={game["ZombieVsFriendlyZombieDamageScale"]};')
    fields.append(f'constexpr double zombieCrushScale={game["ZombieVsZombieCrushingDamageScale"]};')
    def early(kind):
        return zprops[ref(ztypes[kind]["Properties"])]
    for kind,keys in [
        ("pharaoh","RunSpeed"), ("ra","MaxClaimedSunCurrency"), ("explorer","MaxTorchReach"),
        ("pirate_barrel","Hitpoints EatDPS BurstDelay"),
        ("pirate_captain","ParrotCooldown ParrotRetryCooldown"),
        ("pirate_captain_parrot","PlantLiftingWaitTime ReturningToCaptainWaitTime LiftSpeed"),
        ("swashbuckler","FallIntoDrinkChance MaxLandingColumn MinLandingColumn"),
        ("tomb_raiser","Ammo NumberOfTombsToSpawn TimeBetweenRaisings")]:
        for key in keys.split():
            fields.append(f'constexpr auto {kind}{key}={early(kind)[key]};')
    enemies["barrelroller"][2]=early("pirate_barrel")["Hitpoints"]
    for kind,key in (("pirate_captain_parrot","ParrotTargetExcludeList"),("pirate_barrel","PlantsWhichBreakBarrelOnCollision")):
        ids=early(kind)[key]
        if isinstance(ids,dict):ids=ids["List"]
        fields.append("constexpr std::string_view "+key+"[]="+cpp(ids)+";")
    for era in ("egypt","pirate","cowboy"):
        p=early(era+"_gargantuar")
        imp=p["ImpSpawnOffset"]
        row=[p["ImpType"],imp["x"],imp["z"],p["ImpApex"],p["ImpFlightTime"],p["ImpTargetColumn"],
             p["HealthThresholdToImpAmmoLayers"][0]["HealthPercentThrowImp"],p["MinPosXThrowImp"],
             p["SmashDamage"],p["SmashDuration"],p["ThrowImpDuration"]]
        fields.append("constexpr EarlyGiant "+era+"Giant="+cpp(row)+";")
    footprints = {}
    for key in enemies:
        if ztypes[key].get("FlagType"):
            continue
        p = early(key)
        footprints[key] = [p.get("Street"+label,{}).get(axis,default)
                           for label,x,y in (("Size",2,2),("CriticalSize",1,1),("Offset",0,-1))
                           for axis,default in (("x",x),("y",y))]
    def hypno_offset(k):
        # ZombiePropertySheet +0x128 defaults to (0,63) in the 13.6.3 ARM64 constructor.
        offset = early(k).get("HypnoshroomEffectOffset", {})
        return offset.get("x", 0), offset.get("y", 63)
    fields.append("const std::map<std::string, Breed> breeds="+cpp(
        # ZombiePropertySheet initializes SpeedVariance to 0.10 (13.6.3 ARM64 0x187c7e4).
        [(k,v+[footprints.get(k,[]),lawn_art(early(k),early(k)),early(k).get("SpeedVariance",.10),k in magnetic,*hypno_offset(k),
               ztypes[k].get("ZombieClass")=="ZombieImp",
               *[early(k).get("SoundOn"+event,"") for event in ("Idle","TakeDamage","Ash","Electrocute")]])
         for k,v in enemies.items()])+";")
    fields.extend(ice_data(res,types,props,projectiles,cpp,ref))
    fields.extend(future_data(res,types,props,projectiles,cpp,ref))
    future_foes_data(fields,res,cpp,clip_cues)
    fields.extend(dark_data(res,types,props,projectiles,cpp,ref))
    dark_foes_data(fields,res,cpp,clip_cues)
    fields.extend(neon_data(res,types,props,projectiles,cpp,ref))
    neon_foes_data(fields,res,cpp,clip_cues)
    fields.extend(jurassic_data(res,types,props,projectiles,cpp,ref))
    jurassic_foes_data(fields,res,cpp,clip_cues)
    fields.extend(today_data(res,types,props,projectiles,cpp,ref))
    today_foes_data(fields,res,cpp,clip_cues)
    fields.extend(beach_data(res,types,props,projectiles,cpp,ref))
    beach_foes_data(fields,res,cpp,clip_cues)
    lily=props[ref(types["lilypad"]["Properties"])]
    fields.append("constexpr bool noPad[]="+cpp([k in lily["PlantsWhichCannotBePlantedOnLilypads"]["List"] for k in PLANTS])+";")
    fields.append("constexpr double lilyDuration="+cpp(lily["PlantFoodDurationSeconds"])+";")
    fields.extend(lost_data(res,types,props,projectiles,cpp,ref))
    ice_foes_data(fields,res,cpp,clip_cues)
    lost_foes_data(fields,res,cpp,clip_cues)
    sliders = {tuple(contact_rect(gridprops["GridItemSliderTile_"+kind]["TriggerRect"]))
               for kind in ("Up","Down","Up_Modern","Down_Modern")}
    if len(sliders)!=1:
        raise ValueError("Slider trigger rectangles differ")
    fields.append("constexpr BodyRect sliderTrigger="+cpp(list(sliders.pop()))+";")
    ice = gridprops["GridItemPlantConditionTarget_Icecube"]
    fields.append(f'constexpr double iceHP={ice["Hitpoints"]};')
    miner = zprops[ref(ztypes["prospector"]["Properties"])]
    for key in ("Apex","LaunchCountdown","TimeToTravel","StunTime"):
        fields.append(f'constexpr double miner{key}={miner[key]};')
    fields.append(f'constexpr double ponchoHP={armor["PonchoDefault"]["BaseHealth"]}, plateHP={armor["PonchoPlateDefault"]["BaseHealth"]};')
    fields.append('constexpr double plateChance='+cpp(zprops[ref(ztypes["poncho"]["Properties"])]["PlateProbability"])+';')
    for kind,keys in (
        ("chicken_farmer","ChickeningHealthPercentage ChickeningDuration ChickeningDurationVariance ChickeningInterval ChickeningIntervalVariance"),
        ("chicken","BucketPercentage"),
        ("west_bull","BullEnterSpeed BullPawLocation BullRunSpeed"),
        ("west_bullrider","LaunchAirTime LaunchDistance LaunchHeight"),
        ("cowboy_gargantuar","SmashDamage SmashDuration ThrowImpDuration ImpApex ImpFlightTime ImpTargetColumn MinPosXThrowImp")):
        west=zprops[ref(ztypes[kind]["Properties"])]
        for key in keys.split():
            fields.append(f'constexpr auto west{key}={west[key]};')
    assert west["ImpType"]=="west_bullrider"
    fields.append(f'constexpr double westThrowHP={west["HealthThresholdToImpAmmoLayers"][0]["HealthPercentThrowImp"]};')
    fields.append(f'constexpr double westImpX={west["ImpSpawnOffset"]["x"]}, westImpZ={west["ImpSpawnOffset"]["z"]};')
    for kind,prefix in (("cowboy_gargantuar","garg"),("west_bull","bull"),
                        ("egypt_gargantuar","egyptGarg"),("pirate_gargantuar","pirateGarg"),("mummy","mummy"),("seagull","gull")):
        raw = bytes(res.bundle.file(*res.pams[ztypes[kind]["PopAnim"]]))
        pam = Animation(raw)
        # These older footsteps use a lowercase command, unlike boss clips.
        steps = re.findall(rb'playsample..(Play_Zomb_[a-zA-Z_]+)',raw)
        pam.samples.extend((i,s.decode()) for i,s in zip(pam.commands.get("playsample",[]),steps,strict=True))
        events = [list(row) for row in dict.fromkeys(map(tuple,clip_cues(pam)))]
        if kind=="west_bull":
            for cue in events:cue[0]=cue[0].removeprefix("bull ")
            start = pam.main[1]["bull jump back"]
            for key in ("jump_back_begin","jump_back_end"):
                fields.append(f'constexpr double {key}={(pam.commands[key][0]-start)/pam.fps};')
        fields.append("constexpr BossCue "+prefix+"Cues[]="+cpp(events)+";")
    cannon = zprops[ref(ztypes["cannon"]["Properties"])]
    for k in ("Ammo","ChanceImpFallsInWater","ExplosionImpLaunchHeight","ExplosionImpLaunchTime","ExplosionImpLaunchTimeVariance",
              "ExplosionImpSpawnCount","ExplosionImpTargetColumnMax","ExplosionImpTargetColumnMin","ImpShotHeight","ImpShotTime",
              "InitialShotCooldown","ShotCooldown","TimeToWalkInToPosition"):
        fields.append(f'constexpr auto cannon{k}={cannon[k]};')
    world_list = res.worlds.values()
    islands = []
    for wi, name in enumerate(WORLDS):
        entry = res.worlds[name]
        offset = entry["UniverseIconOffset"]
        if wi and (entry["Hidden"] or entry["Disabled"] or entry["WorldResources"]["ID"] != wi):
            raise ValueError("Adventure selector does not match the map list: "+name)
        islands.append(["map"+name if wi else "home",entry["Difficulty"],
                        offset["mX"],offset["mY"],entry["UseNightSpiral"]])
    fields.append("constexpr UniverseIcon worldIcons[]="+cpp(islands)+";")
    maps = res.maps
    settings = res.table("propertysheets")["DefaultWorldMapProps"]
    speeds = [settings["ParallaxSpeedLayerForeground"+str(i)] for i in range(4,0,-1)]
    speeds += [1.] + [settings["ParallaxSpeedLayer"+str(i)] for i in range(1,11)]
    fields.append("constexpr double pathUnlockSpeed="+cpp(settings["PathUnlockSpeed"])+";")
    fields.append("constexpr double parallaxSpeeds[]="+cpp(speeds)+";")
    fields.append("constexpr double mapLeft[]="+cpp([0]+[maps[w]["m_boundingRect"]["mX"] for w in WORLDS[1:]])+";")
    route = []
    positions = {}
    badges = {}
    pieces, decor, omitted, motions = [], [], [], []
    motion_id = {}
    for i,world in enumerate(WORLDS):
        if not i:
            continue
        resources = res.worlds[world]["WorldResources"]
        timing = {a["AnimNumber"]:a for a in resources["AnimationDetails"]}
        for tile, p in island_pieces(world, maps[world], res, omitted):
            if tile in res.pams and tile not in motion_id:
                info = timing.get(p["m_imageID"]-99,{})
                labels = scene_labels(Animation(res.bundle.file(*res.pams[tile])),tile)
                motion_id[tile] = len(motions)
                motions.append([info.get("AnimReplayDelayTimeMin",0),info.get("AnimReplayDelayTimeMax",0),
                                labels[0]=="defeated",[tile+"/"+s for s in labels]])
            depth=p["m_parallaxLayer"]
            if not -4<=depth<=10:
                raise ValueError("Unknown parallax layer: "+str(depth))
            pieces.append([i,tile,p["m_position"]["x"],p["m_position"]["y"],p["m_rotationAngle"],
                          p["m_isArtFlipped"],p["m_scaleX"],p["m_scaleY"],depth,
                          p["m_rotationRate"],motion_id.get(tile,-1)])
        parents={e["m_name"]:e["m_dataString"] for e in maps[world]["m_eventList"] if e["m_eventType"]=="level"}
        for event in maps[world]["m_eventList"]:
            kind, name = event["m_eventType"],event["m_dataString"]
            pos=event["m_position"]
            if kind=="level" and name.endswith("_dangerroom"):
                key="danger"+world
            elif kind=="plant":
                key="seed"+name
            elif kind=="upgrade":
                key="upgrade"+name
            elif kind=="pinata":
                key="gift"
            else:
                continue
            parent=event["m_unlockedFrom"] if kind=="level" else event["m_parentEvent"]
            decor.append([i,key,pos["x"],pos["y"],parents.get(parent,"")])
    assert len(omitted)+len(pieces)==sum(len(scenery(maps[w])) for w in WORLDS[1:])
    (dest/"map-art.tsv").write_text("world\tresource\tstatus\tplacements\n"+"".join(
        f"{w}\t{k}\t{reason}\t{n}\n" for (w,k,reason),n in sorted(Counter(omitted).items())))
    fields.append("const MapMotion mapMotions[]="+cpp(motions)+";")
    fields.append("const MapDecor decorations[]="+cpp(decor)+";")
    fields.append("const Island pieces[]="+cpp(pieces)+";")
    for w in world_list:
        world = w["MapName"]
        if world not in WORLDS:
            continue
        order = WORLDS.index(world)
        last = int(re.search(r"\d+$",w["LastLevel"][0])[0])
        days = [e for e in maps[world]["m_eventList"] if e["m_eventType"]=="level"]
        if world=="tutorial":
            days = [x for x in days if x["m_dataString"]!="intro1"]
        else:
            days = sorted([e for e in days if str(e.get("m_displayText","")).isdecimal()
                    and 1<=int(e["m_displayText"])<=last],key=lambda e:int(e["m_displayText"]))
        for no,e in enumerate(days,1):
            name = e["m_dataString"]
            badges[name] = {"minigame":"mini", "miniboss":"giant", "boss":"boss"+world}.get(e.get("m_levelNodeType"), "node")
            positions[name] = [e["m_position"]["x"],e["m_position"]["y"]]
            route.append((order,name,no if world=="tutorial" else int(e["m_displayText"])))
    assert [k for _,k,_ in route[:5]]==["tutorial1","tutorial2","tutorial3","tutorialmines","tutorial4"]
    # Map rewards provide the permanent roster. Resolve ownership per profile
    # at selection time so replays and imported saves use actual wins.
    earned = {}
    for w in WORLDS[1:]:
        for e in maps[w]["m_eventList"]:
            if e["m_eventType"]=="plant" and e["m_dataString"] in PLANTS:
                earned[e["m_dataString"]]=w+e["m_parentEvent"].split("_")[-1]
    fields.append("const char* const unlockDay[]="+cpp([earned.get(k,"") for k in PLANTS])+";")
    stages,report = [],[]
    # Keep a single progress key per node even when the level draws a random arena.
    rematches, puzzles, expanded = [], [], []
    portalRules={}
    for wi,name,num in route:
        objs = res.objects("levels\\"+name)
        variants = next(o["objdata"] for o in objs if o["objclass"]=="LevelDefinition").get("RandomLevelSet",[])
        if variants:
            for arena in variants:
                expanded.append((wi,name,num,arena.rsplit("_",1)[1],res.objects("levels\\"+arena)))
        else:
            expanded.append((wi,name,num,WORLDS[wi],objs))
    raw=res.objects("lawnstrings-en-us")[0]["objdata"]["LocStringValues"]
    english=dict(zip(raw[::2],raw[1::2]))
    def labels(key, items):
        fields.append("constexpr const wchar_t* "+key+"[]={"+",".join("L"+cpp(item) for item in items)+"};")
    labels("universeText",[english[k] for k in ("UNIVERSE_MAP_TITLE","UNIVERSE_DIFFICULTY","PREVIEW_BUTTON","REVIEW_BUTTON","WORLD_PREVIEW_CONTENTS")])
    labels("worldIntro",[""]+[english["WORLD_PREVIEW_DESCRIPTION_"+w.upper()] for w in WORLDS[1:]])
    labels("worldGate",["",""]+[english["WORLD_PREVIEW_"+w.upper()+"_UNLOCK_DESCRIPTION"] for w in WORLDS[2:]])
    titles = ["worldkey_"+w for w in WORLDS[2:]] + ["worldtrophy_modern","giftbox"]
    fields.append("const map<string,wstring> adventurePrizeNames={"+",".join(
        "{"+cpp(k)+",L"+cpp(english["AWARD_SCREEN_"+k.upper()+"_TITLE"])+"}" for k in titles)+"};")
    # Resolve only the sequences referenced by these LevelDefinitions. Numeric
    # sequences use successive keys, named ones use _1, _2, ... within a group.
    conversations=[]
    scenes={}
    def narrative(prefix):
        if not prefix:return [0,0]
        if prefix in scenes:return scenes[prefix]
        start=len(conversations)
        actors=("crazydave","winnie","zombossicon")
        speaker=present=0
        for n in range(1,100):
            key=str(prefix+n-1) if isinstance(prefix,int) else f"{prefix}_{n}"
            line=english.get("NARRATIVE_"+key)
            if not line:break
            words=re.sub(r"\{[^}]*\}","",line).strip()
            if not words and "{SPAWN_COINS}" in line:continue
            enter=leave=0
            mood="General"
            special=None
            for token in re.findall(r"\{([^}]+)\}",line.lower()):
                op,_,name=token.partition(":")
                if name:speaker=actors.index(name.strip())
                if op=="npc_enter":enter|=1<<speaker
                elif op=="npc_exit":leave|=1<<speaker
                elif op.startswith("special"):special="Special_"+op[7:].zfill(2)
                elif op=="shout":special="Emote_Shout"
                elif op in ("playful","tired","excited"):mood=op.title()
                elif op=="long":special=f"Emote_{mood}_Long"
            present=(present&~leave)|enter
            if not present&(1<<speaker):raise ValueError(f"Missing speaker for {key}")
            actor=("CrazyDave","TimeMachine","Zomboss_Scrawl")[speaker]
            # NPC fallback uses the byte length after markup has been removed.
            size=len(words.encode("utf-8"))
            span="Short" if size<9 else "Med" if size<52 else "Long"
            voice=f"Play_VO_{actor}_"+(special or f"Emote_{mood}_{span}")
            conversations.append("{L"+cpp(words)+","+cpp(voice)+f",{speaker},{enter},{leave}"+"}")
        if len(conversations)==start:raise ValueError(prefix)
        scenes[prefix]=[start,len(conversations)-start]
        return scenes[prefix]
    for key,prefix in (("cannonWelcome",4000),("cannonRetry",3900),
                       ("tileRetry","FUTURE_INTRO_FIRSTLEVEL_FAILURE"),
                       ("grassRetry","FUTURE_MAGNIFYING_GRASS_FAILURE")):
        fields.append("constexpr Dialogue "+key+"="+cpp(narrative(prefix))+";")
    for key,labels in (
        ("assistAdvice",["ADVICE_BUY_PLANTFOOD","ADVICE_BOUGHT_PLANTFOOD"]),
        ("powerNames",["POWERUP_SNOWBALL","POWERUP_FLICK","POWERUP_WIZARDFINGER","POWERUP_FLAMETHROWER",
                       "POWERUP_BEGHOULED_SHUFFLE","POWERUP_BEGHOULED_SHOVEL"]),
        ("waveAdvice",["ADVICE_HUGE_WAVE","WARNING_FINAL_WAVE","WARNING_SANDSTORM","WARNING_SNOWSTORM",
                       "WARNING_RAIDINGPARTY","WARNING_SPIDERRAIN","WARNING_PARACHUTERAIN","WARNING_GRAVESTONE_SPAWN","WARNING_LOW_TIDE"]),
        ("readyAdvice",[f"WARNING_STANDARD_{i}" for i in range(1,4)]),
        ("cannonAdvice",["CANNON_TUTORIAL_1","CANNON_TUTORIAL_2"]),
        ("cannonStart",[f"WARNING_CANNONMINIGAME_{i}" for i in range(1,4)]),
        ("cartAdvice",["MINECART_TUTORIAL_1","MINECART_TUTORIAL_2"]),
        ("tileAdvice",[f"POWERTILE_TUTORIAL_{i}" for i in range(1,4)]),
        ("grassAdvice",["ADVICE_USE_MAGNIFYING_GRASS","ADVICE_MAGNIFYING_GRASS_SUN"]),
        ("bananaAdvice",["ADVICE_BANANA_TUTORIAL_"+k for k in ("SELECT","SHOOT","GOOD_JOB","COOLDOWN")])):
        fields.append("constexpr const wchar_t* "+key+"[]={"+",".join("L"+cpp(english[k]) for k in labels)+"};")
    corral_prompts = [""]
    pinata_days = {}
    for wi,name,num,world,objs in expanded:
        remix = wi==11 and world!="modern"
        definition = next(o["objdata"] for o in objs if o["objclass"]=="LevelDefinition")
        byname = {key:o for o in objs for key in o.get("aliases",[])}
        byclass = {o["objclass"]:o["objdata"] for o in linked_objects(definition,byname)}
        def get(key):
            return byclass.get(key+"Properties",{})
        wm = get("WaveManager")
        corral = get("CowboyMinigame")
        prompt = english[corral["BeginString"].strip("[]")] if corral else ""
        if prompt not in corral_prompts:
            corral_prompts.append(prompt)
        reason = set()
        boss = name in ("egypt25","pirate25","cowboy25","iceage30","lostcity32","future25","dark20","eighties32","dino32","beach32") and get("ZombossBattleModule").get("ZombossMechType")=="zombossmech_"+world
        stage=modules.get(ref(definition.get("StageModule","")),{})
        power_set=definition.get("LevelPowerupSet",stage.get("LevelPowerupSet",""))
        unlimited=sheets.get(power_set,{}).get("UnlimitedUse")=="true"
        tray={"":0,"LevelPowerupsDisabled":0,"LevelPowerupsDefault":1,"LevelPowerupsUnlimited":1,
              "LevelPowerupsFlameThrower":2,"LevelPowerupsBeghouled":3}[power_set]
        food_intro="PlantfoodPurchaseTutorialIntroProperties" in byclass
        power_intro=get("PowerupPurchaseIntro").get("Narrative")
        if "feature_plantfood_purchase" in (definition.get("GameFeaturesToUnlock") or []):
            fields.append("constexpr char foodUnlock[]="+cpp(name)+";")
        unlocks_powers="feature_powerup_wizardfinger" in (definition.get("GameFeaturesToUnlock") or [])
        intro = "PlantfoodTutorialIntroProperties" in byclass
        if intro:
            for key,label in (("feedHint","PLANT_FOOD_TUTORIAL_1"),("pickupHint","PLANT_FOOD_TUTORIAL_5"),("foodQuestion","NARRATIVE_3800")):
                line=re.sub(r"\{[^}]*\}","",english[label])
                fields.append("constexpr wchar_t "+key+"[]=L"+cpp(line)+";")
            fields.append("constexpr Dialogue foodWelcome="+cpp(narrative("EGYPT_INTRO_FIRSTLEVEL"))+";")
        gallery = get("CannonMinigame")
        # These intro handlers create temporary encounters outside the WaveManager.
        # An empty property object still runs when referenced by LevelDefinition.
        lesson,opponent="",""
        if gallery and get("PirateCannonTutorial").get("ShowTutorial"):
            lesson,opponent="Cannon","seagull"
        for module,kind,breed in (("RailcartTutorialIntro","Cart","Basic"),
                                  ("PowerTileIntro","Tile","Armor2"),
                                  ("MagnifyingGrassTutorialIntro","Grass","Armor1"),
                                  ("BananaTutorial","Banana","Basic")):
            if module+"Properties" in byclass:
                lesson,opponent=kind,stage[breed+"ZombieTypeName"]
        if gallery:
            fields.extend([
                f'constexpr int cannonGoal={gallery["MinScore"]}, cannonKill={gallery["BaseZombieKillScore"]};',
                f'constexpr double flightSpeed={gallery["BaseMovementRate"]}, flightSlow={gallery["SlowdownMovementRate"]}, flightBuffer={gallery["BufferDistance"]};',
                "constexpr int cannonRows[5]="+cpp(gallery["RowHasCannon"])+";",
                "constexpr CannonBonus cannonBonuses[]="+cpp([[b["ZombiesKilled"],b["ScoreMultiplier"],b["AudioCue"]] for b in gallery["ComboBrackets"]])+";",
                "const vector<Cell> flightPoints[5]="+cpp([[[p["x"],p["y"]] for p in lane["SplinePoints"]] for lane in gallery["Lanes"]])+";"
            ])
        puzzle = get("BeghouledPreset")
        if puzzle:
            spawner=get("BeghouledZombieSpawner")
            thresholds=[0]+[e["MatchCount"] for e in spawner["MatchCountsToStageAdvance"]]
            rounds=[[start,row["SpawnDelay"],[e["ZombieType"] for e in row["Types"]]]
                    for start,row in zip(thresholds,spawner["Stages"],strict=True)]
            assert all(k in enemies for _,_,ids in rounds for k in ids)
            props=res.table("plantproperties")
            types=res.table("planttypes")
            # The graph includes upgrades outside the day's bank (Pepper-pult on 13 and 22).
            bank=get("BeghouledSeedBank")
            allowed=[p["PlantType"] for p in bank["PresetPlantList"]]+bank["BeghouledUpgradeList"]
            links=[[PLANTS.index(pair["BasePlant"]),PLANTS.index(k)] for k in allowed
                   for pair in puzzle["UpgradeMap"] if pair["UpgradedPlant"]==k]
            prices=[[PLANTS.index(k),props[ref(types[k]["Properties"])]["BeghouledCost"]] for k in allowed]
            puzzles.append([num,[puzzle["MatchesToWin"],[PLANTS.index(k) for k in puzzle["InitialPlants"]],
                                  links,rounds,prices]])
        if remix:
            boss=True
            module=get("ZombossBattleModule")
            assert module["ZombossMechType"]=="zombossmech_modern_"+world
            special={"beach":beach_board,"dino":jurassic_board,"dark":dark_board,"eighties":neon_board,"lostcity":lost_board}
            script=special[world](res,module,enemies,cpp,ref,clip_cues) if world in special else [boss_data(res,module,enemies,world)]
            # Only the stage tables and some action pools change. Reuse common rigs and timing.
            for line in script:
                if line.startswith("const BossScript ") or any(tag in line for tag in (" rexMoves["," sharkRules["," dragonRules[")):
                    fields.append(line.replace(world+"Boss=", "remix_"+world+"Boss=").replace(" rexMoves["," remixRex[").replace(" sharkRules["," remixShark[").replace(" dragonRules["," remixDragon["))
        elif boss and world=="beach":
            fields.extend(beach_board(res,get("ZombossBattleModule"),enemies,cpp,ref,clip_cues))
        elif boss and world=="dino":
            fields.extend(jurassic_board(res,get("ZombossBattleModule"),enemies,cpp,ref,clip_cues))
        elif boss and world=="eighties":
            fields.extend(neon_board(res,get("ZombossBattleModule"),enemies,cpp,ref,clip_cues))
        elif boss and world=="dark":
            fields.extend(dark_board(res,get("ZombossBattleModule"),enemies,cpp,ref,clip_cues))
        elif boss and world=="lostcity":
            fields.extend(lost_board(res,get("ZombossBattleModule"),enemies,cpp,ref,clip_cues))
        elif boss:
            fields.append(boss_data(res,get("ZombossBattleModule"),enemies,world))
            if world=="iceage":
                props=zprops[ref(ztypes["zombossmech_iceage"]["Properties"])]
                fields.append(f'constexpr double crustHP={props["IceCrustHealth"]},revealPeriod={props["IceCrustRevealMinTime"]};')
                columns=[[ [e["TypeName"],e["Weight"]] for e in col["Entries"] if e["Weight"] ]
                         for col in get("GlacierModule")["ZombieSpawnData"]]
                assert all(not k or k in enemies for col in columns for k,w in col)
                fields.append("const vector<pair<string,int>> glacierSpawns[]="+cpp(columns)+";")
                pam=Animation(res.bundle.file(*res.pams[ztypes["zombossmech_iceage"]["PopAnim"]]))
                def timesIn(label):
                    start=pam.main[1][label]
                    return [(n-start)/pam.fps for n in pam.commands["submerged"] if start<=n<start+160]
                fields.append("constexpr double glacierTimes[6][5]="+cpp([timesIn(f"glacier_column_{i}") for i in range(1,7)])+";")
                fields.append("constexpr double windRelease="+cpp(timesIn("wind_1")[0])+";")
        if not boss and not puzzle and not wm.get("Waves"):
            reason.add("no scripted waves")
        if not boss and ("Zomboss" in str(definition.get("Modules")) or "Boss" in str(definition.get("Modules"))):
            reason.add("boss encounter")
        stand = get("LastStandMinigame") if world in ("egypt","pirate","cowboy","iceage","future","dark","eighties","dino","beach","modern") else {}
        # OLDChallengeModule holds retired star goals. Only follow the active module.
        active = set()
        if "RTID(ChallengeModule@CurrentLevel)" in definition["Modules"]:
            active = {ref(k) for k in byname["ChallengeModule"]["objdata"]["Challenges"][0]}
            reason.update(active-{"BeatTheLevel","SaveMowers","SunUsed","PlantsLost","ZombieDistance","SunProduced","DoNotPlantBeforeLine","SimultaneousPlants","KillZombies"})
        def goal(key,field,default):
            return byname[key]["objdata"][field] if key in active else default
        protect = get("ProtectThePlantChallenge")
        guarded = [(x["GridX"],x["GridY"],x["PlantType"]) for x in protect.get("Plants",[])]
        if len(guarded)!=protect.get("MustProtectCount",0):
            reason.add("protect a subset of plants")
        if any(x.startswith(("VaseBreaker","IPlant","LastStand","SunBomb","Match3","Bowling","Penny","Zomboss","CoconutCannon","ZombieRush","StarChallengeProtect"))
               and not (world=="future" and x=="SunBombChallengeProperties")
               and not (world=="beach" and x=="BowlingMinigameProperties")
               and not (stand and x=="LastStandMinigameProperties")
               and not (boss and x=="ZombossBattleModuleProperties") for x in byclass):
            reason.add("special objective")
        belt = get("ConveyorSeedBank")
        seed = get("SeedBank")
        packets = seed.get("PresetPlantList",[]) if not belt else belt.get("InitialPlantList",[])
        if belt:
            speed,=belt["SpeedConditions"]
            assert speed["MaxPackets"]==0 and speed["Speed"]>0
            packets = [p for p in packets if p.get("Weight",1)>0]
        choices = [p["PlantType"] for p in packets]
        # Only first-clear rewards enter the Adventure pool. Scripted packets
        # and conveyor cards are loans confined to their own level.
        if any(k not in PLANTS for k in choices):
            reason.add("seed packets")
        preset = seed.get("SelectionMethod")=="preset" and bool(choices)
        loans = choices.copy() if not preset and not belt else []
        if puzzle or gallery:
            choices=[]
        elif wi and not belt and not preset:
            roster = PLANTS[:5]+list(earned)
            excluded = set(seed.get("PlantExcludeList",[]))
            if str(seed.get("ExcludeListSunProducers","")).lower()=="true":
                excluded.update(k for k in roster if types[k].get("SunProducer"))
            choices = [p for p in roster if p not in excluded and (p not in ("lilypad","tanglekelp") or world=="beach") and (p!="perfumeshroom" or world=="dino")]
            choices.extend(k for k in loans if k not in choices)
        if not choices and not puzzle and not gallery:
            reason.add("seed packets")
        initial = [(x["GridX"],x["GridY"],x["TypeName"]) for x in get("InitialPlant").get("InitialPlantPlacements",[])]
        initial.extend(guarded)
        if any(p not in PLANTS for _,_,p in initial):
            reason.add("initial plants")
        graves = [(x["GridX"],x["GridY"],GRAVES.index(x["TypeName"]) if world=="dark" else 0) for x in get("Gravestone").get("ForceSpawnData",[]) if "GridX" in x]
        planks = get("PiratePlank").get("PlankRows",[])
        terrain = []
        if "DoNotPlantBeforeLine" in active:
            mask=res.table("boardgridmaps")[ref(byclass["MoldColonyChallengeProps"]["Locations"])]["Values"]
            terrain.extend([c,r,"mold",0,0] for r,row in enumerate(mask) for c,v in enumerate(row) if v)
        for p in get("InitialGridItem").get("InitialGridItemPlacements",[]):
            if boss and p.get("TypeName")=="speaker_zomboss":
                graves.append((p["GridX"],p["GridY"],5))
            elif p.get("TypeName") not in ("goldtile","slider_down","slider_up","slider_down_modern","slider_up_modern","flame_spreader_trap",
                                        "boulder_trap_falling_forward","zomboss_boulder_trap_falling_forward"):
                reason.add("grid item")
            else:
                terrain.append([p["GridX"],p["GridY"],p["TypeName"],0,0])
        for p in get("PowerTile").get("LinkedTiles",[]):
            terrain.append([p["Location"]["mX"],p["Location"]["mY"],"link"+p["Group"],0,0,0,p.get("PropagationDelay",.25)])
        rail = get("Railcart")
        for p in rail.get("Rails",[]):
            carts = [c["Row"] for c in rail.get("Railcarts",[]) if c["Column"]==p["Column"] and p["RowStart"]<=c["Row"]<=p["RowEnd"]]
            if len(carts)!=1:
                reason.add("rail layout")
            else:
                terrain.append([p["Column"],carts[0],"cart",p["RowStart"],p["RowEnd"]])
        for p in get("InitialPlant").get("InitialPlantPlacements",[]):
            if p.get("Condition")=="icecubed":
                terrain.append([p["GridX"],p["GridY"],"ice",0,0])
        frozen = [[p["GridX"],p["GridY"],p["TypeName"]] for p in
                  get("InitialZombie").get("InitialZombiePlacements",[]) if p.get("Condition")=="icecubed"]
        waves = []
        street = Counter()
        variants = get("WaveManagerModule").get("DynamicZombies",[])
        dyn = variants[3] if len(variants)==7 else next((x for x in variants if x.get("ZombiePool")), {})
        pool = [ref(z) for z in dyn.get("ZombiePool",[])]
        unknown = (set(pool)|{z[2] for z in frozen})-enemies.keys()
        # The native manager caps existing lists at WaveCount. Zero means all.
        script = wm.get("Waves",[])[:wm.get("WaveCount") or None]
        interval = wm.get("FlagWaveInterval",10)
        extra = wm.get("AdditionalFlagWaves",[])
        # The final wave is always huge, even when it lacks a marker on the meter.
        markers = (len(script)//interval if interval>0 else 0)+len(extra)
        for wave,actions in enumerate(script,1):
            flag = wave==len(script) or (interval>0 and wave%interval==0) or wave-1 in extra
            spawn,stones,food,portals = [],[],0,[]
            grave_actions = []
            genre = ""
            dinosaurs = []
            tide = -1
            corral_packet = -1
            winds = []
            for group,key in enumerate(actions,1):
                ob = byname.get(ref(key))
                if not ob:
                    reason.add("external wave action")
                    continue
                cl,p = ob["objclass"],ob["objdata"]
                if world=="beach" and cl=="TidalChangeWaveActionProps":
                    change=p["TidalChange"]
                    assert change["ChangeType"]=="absolute"
                    tide=int(change["ChangeAmount"])
                    continue
                if cl in ("BeachStageEventZombieSpawnerProps","ParachuteRainZombieSpawnerProps","SpiderRainZombieSpawnerProps"):
                    ambush=cl=="BeachStageEventZombieSpawnerProps"
                    k=p["ZombieName" if ambush else "SpiderZombieName"]
                    if k not in enemies:unknown.add(k)
                    lo=int(p["ColumnStart"])
                    hi=max(lo,int(p["ColumnEnd"])-1)
                    fall=0 if ambush else float(p["ZombieFallTime"])
                    for j in range(int(p["ZombieCount" if ambush else "SpiderCount"])):
                        delay=min(float(p["TimeBeforeFullSpawn"]),j//int(p["GroupSize"])*float(p["TimeBetweenGroups"]))
                        spawn.append([k,-1,lo,hi,delay,False,fall,ambush,False,False,group])
                    continue
                if world in ("dino","modern") and cl=="DinoWaveActionProps":
                    dinosaurs.append([p["DinoType"],int(p["DinoRow"]),int(p.get("DinoWaveDuration",0))])
                    continue
                if world in ("eighties","modern"):
                    for event in p.get("NotificationEvents",[]):
                        if event in GENRES:genre=event
                if cl=="FrostWindWaveActionProps" and world=="iceage":
                    winds.extend(int(w["Row"]) for w in p["Winds"])
                    continue
                if cl=="ModifyConveyorWaveActionProps" and belt and world in ("cowboy","iceage","lostcity","future","dark","eighties","dino","beach","modern"):
                    if p.get("Remove") and not belt.get("ManualPacketSpawning"):
                        for entry in p["Remove"]:
                            card=entry.get("ToolType") or ref(entry["Type"])
                            for k,rule in zip(choices,packets):
                                if k==card:rule.setdefault("UntilWave",wave)
                    for entry in p["Add"]:
                        card = (entry.get("ToolType") or ref(entry["Type"]))
                        if card not in PLANTS:
                            reason.add(card)
                        elif belt.get("ManualPacketSpawning"):
                            corral_packet = PLANTS.index(card)
                        else:
                            choices.append(card)
                            packets.append(dict(entry,FromWave=wave))
                    continue
                if cl=="SpawnModernPortalsWaveActionProps":
                    if p.get("PortalType") not in WORLDS:
                        reason.add("portal type")
                    else:
                        key=p["PortalType"]
                        if key not in portalRules:
                            item=res.table("griditemtypes")["zombieportal_"+key]
                            cfg=res.table("griditemprops")[ref(item["Properties"])]
                            gap=cfg.get("TimeBetweenSpawns",{"Min":5,"Max":7})
                            ids=[z["ZombieTypeName"] for z in cfg["ZombieTypesToSpawn"]]
                            assert cfg["ZombieSpawnMethod"]=="NonRandomShuffled" and set(ids)<=enemies.keys()
                            portalRules[key]=[gap["Min"],gap["Max"],cfg["ZombieSpawnPointOffset"],ids]
                        portals.append([int(p["PortalColumn"]),int(p["PortalRow"]),key])
                    continue
                if world=="dark" and cl=="SpawnGravestonesWaveActionProps":
                    grave_positions=[[x["mX"],x["mY"]] for x in p["SpawnPositionsPool"]]
                    kinds=[GRAVES.index(ref(g["Type"])) for g in p["GravestonePool"] for _ in range(g["Count"])]
                    grave_actions.append([grave_positions,kinds,[],0])
                    continue
                if world=="dark" and cl=="SpawnZombiesFromGridItemSpawnerProps":
                    zombies=[ref(z["Type"]) for z in p["Zombies"]]
                    unknown.update(set(zombies)-enemies.keys())
                    grave_actions.append([[],[GRAVES.index(ref(t)) for t in p["GridTypes"]],zombies,
                                          float(p.get("ZombieSpawnWaitTime",0)),p.get("SuppressActionIfNoGridItemsFound",True)])
                    continue
                if cl=="SpawnGravestonesWaveActionProps":
                    stones.extend([[x["mX"],x["mY"]] for x in p.get("SpawnPositionsPool",[])])
                    continue
                if cl=="RaidingPartyZombieSpawnerProps":
                    for j in range(p["SwashbucklerCount"]):
                        delay = j//max(1,p["GroupSize"])*p["TimeBetweenGroups"]
                        spawn.append(["swashbuckler",-1,9,9,delay])
                    continue
                if cl not in ("SpawnZombiesJitteredWaveActionProps","StormZombieSpawnerProps","SpawnZombiesFromGroundSpawnerProps","SpawnZombiesWaveActionProps"):
                    reason.add(cl)
                    continue
                # Storm bounds are inclusive. Ground uses an exclusive end.
                # Jittered waves have no column fields in the native class.
                storm = cl=="StormZombieSpawnerProps"
                ground = cl=="SpawnZombiesFromGroundSpawnerProps"
                lo,hi = 9,9
                if storm:
                    lo,hi = int(p.get("ColumnStart",5)),int(p.get("ColumnEnd",8))
                elif ground:
                    lo,hi = int(p["ColumnStart"]),int(p["ColumnEnd"])-1
                # Plant Food is assigned within this action, in source order.
                # Ineligible actors do not consume a leaf. Unused leaves expire.
                drops = p.get("DynamicPlantfood", [])
                leaves = int(drops[3] if len(drops)>3 else p.get("AdditionalPlantfood",0))
                for j,z in enumerate(p.get("Zombies",[])):
                    k = ref(z["Type"])
                    if k not in enemies:
                        unknown.add(k)
                    carrier = leaves>0 and k in enemies and enemies[k][-1]
                    if carrier:
                        leaves-=1
                        food+=1
                    row = str(z.get("Row",""))
                    delay = j//max(1,int(p.get("GroupSize",1)))*float(p.get("TimeBetweenGroups",1)) if storm else 0
                    spawn.append([k,int(row)-1 if row.isdecimal() else -1,lo,hi,delay,storm,0,False,
                                  ground,p.get("ZombieSpawnPattern")=="ZombieSpawnerPatternStaggered",group,carrier])
            street.update(z[0] for z in spawn)
            # 13.6.3 appends a separate jitter action after authored spawners.
            # Only SuppressFlagZombie is registered by WaveManagerProperties.
            if flag and not wm.get("SuppressFlagZombie"):
                spawn.append([stage["FlagZombieTypeName"],-1,9,9,0,False,0,False,False,False,len(actions)+1])
            for action in grave_actions:
                street.update(action[2])
            budget = 0
            if pool and wave>=dyn.get("StartingWave",1) and wave not in wm.get("SuppressedDynamicZombieWaves",[]):
                budget = wm.get("WaveSpendingPoints",100)+dyn.get("StartingPoints",0)+(wave-1)*(wm.get("WaveSpendingPointIncrement",0)+dyn.get("PointIncrementPerWave",0))
            # A declared, empty jitter action is a valid interval (Pirate Seas 8).
            if not actions and not spawn and budget<=0 and not stones and not winds and not grave_actions:
                reason.add("empty wave")
            waves.append([flag,food,budget,spawn,stones,portals,corral_packet,winds,grave_actions]+([genre,dinosaurs,tide] if tide>=0 else [genre,dinosaurs] if dinosaurs else [genre] if genre else []))
        if unknown:
            reason.update(unknown)
        if any(not 0<=x<9 or not 0<=y<5 for x,y,*_ in initial+graves+terrain):
            reason.add("unsupported grid")
        if wi==11 and reason:
            raise ValueError(f"{name} ({world}): {sorted(reason)}")
        if not remix or not stages or stages[-1][2]!=name:
            report.append([WORLDS[wi],num,name,len(waves),sum(len(row[3]) for row in waves),", ".join(sorted(reason)) or "enabled"])
        if reason:
            continue
        mod = [ref(k) for k in definition["Modules"]]
        bomb = get("SunBombChallenge") if world=="future" else {}
        sky = get("SunDropper") or next((modules[k] for k in mod if k.endswith("SunDropper") and k in modules),{})
        # No active module means no sky sun, whatever the world or game mode.
        rows = (1,3,3,3,5)[num-1] if wi==0 else 5
        scale = modules["SeedPacketHalfTimeModule"]["CooldownMultiplier"] if "SeedPacketHalfTimeModule" in mod else 1
        # Pinata parameters select loot tables. A worldtrophy parameter is
        # already the exact prize ID, including world and Danger Room keys.
        kind = definition.get("FirstRewardType")
        reward = definition.get("FirstRewardParam","")
        if kind=="pinata":
            pinata_days[name] = (WORLDS[wi],reward)
            reward = kind+"_"+WORLDS[wi]
        elif kind=="giftbox":reward=kind
        elif kind=="mapgadget":
            reward = kind
        stones = get("Gravestone") if world in ("egypt","dark") else {}
        pots = get("ZombiePotionModule") if world=="dark" else {}
        timer = pots.get("PotionSpawnTimer",{})
        timed = byname["KillZombies"]["objdata"] if "KillZombies" in active else {}
        sun_goal = goal("SunProduced","TargetSun",0)
        stages.append([wi,num,name,world,rows,stand.get("StartingSun",definition.get("StartingSun",50)),reward,
            wm.get("ZombieCountdownFirstWaveSecs",waveDefaults["ZombieCountdownFirstWaveConveyorSecs" if belt else "ZombieCountdownFirstWaveSecs"]),wm.get("MinNextWaveHealthPercentage",.70),wm.get("MaxNextWaveHealthPercentage",.85),
            scale,*(sky[k] if sky else 0 for k in ("InitialSunDropDelay","SunCountdownBase","SunCountdownRange","SunCountdownIncreasePerSun","SunCountdownMax")),
            bool(belt),bool(wi and not belt and not puzzle and not gallery),boss,[PLANTS.index(k) for k in choices],
            [[p.get("Weight",1),p.get("MinCount",0),p.get("MaxCount",-1),
              p.get("MinWeightFactor",10),p.get("MaxWeightFactor",.1),p.get("FromWave",0),p.get("UntilWave",999),
              p.get("MaxDelivered",-1),p.get("MaxCountCooldownSeconds",0),p.get("ForceBoosted",False)] for p in packets] if belt else [],
            sorted([d["MaxPackets"],d["Delay"]] for d in belt.get("DropDelayConditions",[])),
            [[x,y,PLANTS.index(k),(x,y,k) in guarded] for x,y,k in initial],graves,planks,pool,terrain,int(get("Tide").get("StartingWaveLocation",0)),
            stand.get("StartingPlantfood",-1),stones.get("GravestoneCount",0),
            stones.get("SpawnColumnStart",1)-1,stones.get("SpawnColumnEnd",9)-1,
            timed.get("ZombiesToKill",0),timed.get("Time",0),sun_goal,
            goal("SunUsed","MaximumSun",-1),goal("PlantsLost","MaximumPlantsLost",-1),
            goal("ZombieDistance","TargetDistance",0),"SaveMowers" in active,
            belt.get("ManualPacketSpawning",False),definition.get("MusicType",""),frozen,preset,waves,
            goal("SimultaneousPlants","MaximumPlants",-1),
            [bomb.get(k,0) for k in ("PlantBombExplosionRadius","PlantDamage","ZombieBombExplosionRadius","ZombieDamage")],
            [pots.get("InitialPotionCount",0),pots.get("MaxPotionCount",0),timer.get("Min",0),timer.get("Max",0)],get("BowlingMinigame").get("BowlingFoulLine",0),
            [PLANTS.index(k) for k in loans],get("InitialPlant").get("IsInitialIntensiveCarrotPlacements",False),
            any(modules.get(m,{}).get("UnlimitedMowers") for m in mod),any(m.endswith("Mowers") for m in mod),intro,unlimited,
            *[narrative(definition.get(key)) for key in ("FirstIntroNarrative","ReplayIntroNarrative","FirstOutroNarrative","ReplayOutroNarrative")],
            definition.get("ForceToWorldMap",False),definition.get("RepeatPlayForceToWorldMap",False),definition.get("ForceNextLevel",""),lesson,opponent,
            street_intro(modules,mod,stage,street,enemies,footprints),markers,
            ref(definition.get("Loot",""))=="DefaultLoot",tray,narrative("BUY_PLANTFOOD" if food_intro else power_intro),
            unlocks_powers,definition.get("FlickPowerupRightEdgeOffset",0),speed["Speed"] if belt else 0,
            corral_prompts.index(prompt),corral.get("ShowTutorial",False)])
        if remix:
            variant=stages.pop()
            if stages[-1][2]!=name:stages.append(variant)
            rematches.append((WORLDS.index(world),world,variant))
    fields.append("constexpr const wchar_t* corralAdvice[]={"+",".join("L"+cpp(p) for p in corral_prompts)+"};")
    fields.extend(pinata_data(res,english,pinata_days))
    fields.append("constexpr StoryLine conversations[]={\n"+",\n".join(conversations)+"\n};")
    fields.append("const map<string,RiftRule> riftRules="+cpp(list(portalRules.items()))+";")
    fields.append("const map<int,MatchRules> matchGames="+cpp(puzzles)+";")
    fields.append("const Rematch rematches[]={"+",".join("{"+str(wi)+",&remix_"+world+"Boss,"+cpp(stage)+"}" for wi,world,stage in rematches)+"};")
    (dest/"levels.tsv").write_text("\n".join("\t".join(map(str,line)) for line in report)+"\n")
    assert [s[2] for s in stages[:6]]==[x[1] for x in route[:6]]
    # Keep MSVC from emitting every nested wave vector in one huge initializer.
    fields.append("const Stage stages[]={\n"+",\n".join("[]()->Stage{return "+cpp(s)+";}()" for s in stages)+"\n};")
    by_id = {s[2]:i for i,s in enumerate(stages)}
    # Cross-check key awards against the map unlock nodes and route order.
    # Egypt's Endless Zone opens on its boss clear without its own key.
    for wi,key,_,_,parent in decor:
        if wi>1 and key.startswith("danger"):
            assert stages[by_id[parent]][6]=="dangerroom_"+WORLDS[wi], parent
    for wi,world in enumerate(WORLDS[1:],1):
        last = res.worlds[world]["LastLevel"][0]
        prize = "worldkey_"+WORLDS[wi+1] if wi+1<len(WORLDS) else "worldtrophy_modern"
        assert stages[by_id[last]][6]==prize, last
    stops = [[wi,n,k,badges[k],positions[k],by_id.get(k,-1)] for wi,k,n in route]
    assert len({s[2] for s in stops})==len(stops)
    fields.append("const MapDay itinerary[]="+cpp(stops)+";")
    fields.append("const int stageDay[]="+cpp([i for i,s in enumerate(stops) if s[-1]>=0])+";")
    print(f"Imported {len(pieces)} island pieces and {len(decor)} map rewards and challenges.")
    fields.append("const int daysPerWorld[]="+cpp([sum(w==i for w,*_ in route) for i in range(12)])+";")
    from modern_zone import zone_data
    fields.extend(zone_data(res,cpp,ref,WORLDS,PLANTS,enemies,english,waveDefaults))
    (dest/"campaign.h").write_text("\n".join(fields)+"\n")
    print(f"Read {len(route)} Adventure maps, enabled {len(stages)} battles with {sum(len(s[43]) for s in stages)} waves.")


if __name__=="__main__":
    build(*map(Path,sys.argv[1:]))
