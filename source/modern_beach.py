"""Big Wave Beach scenery and Sharktronic attack tables from the local game."""
from animation import Animation


def beach_board_art(pack,zt):
    pack.image("rewardnote_beach","IMAGE_NOTES_ZOMBIENOTE_BEACH")
    pack.rig("pinata_beach","POPANIM_EFFECTS_PRIZE_PINATA_BEACH","idle",145)
    mech=zt["zombossmech_beach"]["PopAnim"]
    pam=Animation(pack.art.bundle.file(*pack.art.pams[mech]))
    pack.rig("shark",mech,["idle"]+[k for k in pam.main[1] if k!="idle"],305)
    pack.rig("fin","POPANIM_EFFECTS_ZOMBOSS_SHARK_PROJECTILE","idle idle2 walk submerge attack",0,centered=True)
    pack.rig("breakers","POPANIM_BACKGROUNDS_WAVE_BIG","wave wave_crash",0,centered=True)
    pack.rig("splash","POPANIM_EFFECTS_WATER_SPLASH","water_splash_01 water_splash_02",0,centered=True)
    pack.rig("drown","POPANIM_EFFECTS_PLANT_DROWNING","animation animation2",0,centered=True)


def beach_board(res,module,enemies,cpp,ref,clip_cues):
    mech=res.table("zombietypes")[module["ZombossMechType"]]
    p=res.table("zombieproperties")[ref(mech["Properties"])]
    actions=res.table("zombieactions")
    start=module["ZombossSpawnGridPosition"]
    grid=[start["mX"],start["mY"],module["ReservedColumnCount"],module["ZombossDeathColumn"],module["ZombossDeathRow"],
          p["MinColumn"],p["MaxColumn"],p["GridExtents"]["mY"],0]
    phases,rules=[],[]
    for stage in p["Stages"]:
        moves=[actions[ref(k)] for k in stage["Actions"]]
        dive,spawn,fan,launch=moves
        assert set(spawn["SpawnZombieTypes"])<=enemies.keys()
        pts=spawn["SpawnZombieWavePointRange"]
        summon=[pts["Min"],pts["Max"],spawn["SpawnStartTime"],spawn["SpawnEndTime"],
                spawn["SpawnWavesBetweenPlantFood"]["Min"],spawn["SpawnDistanceVariance"],0,spawn["SpawnZombieTypes"]]
        phases.append([stage["HitPoints"],stage["AnimRateModifier"],stage["IdleTime"]["Min"],stage["IdleTime"]["Max"],
            stage["StunTime"],stage["StunDamageScale"],stage["ChilledDurationFromFrozen"],stage["DamageIndexFull"],
            [m["Weight"] for m in moves]])
        rules.append([summon,[m["RepeatMin"] for m in moves],[m["RepeatMax"] for m in moves],
            dive["SubmergedDuration"],fan["FanDuration"],fan["PlantfoodDamageToInterrupt"],fan["BasePullTimePerGridSquare"],
            fan["AdditionalPullTimePerSquaredDistanceFromFan"],fan["AdditionalPullTimePerLinearDistanceFromFan"],launch["SharksToLaunch"]])
    yield "const SharkRule sharkRules[]="+cpp(rules)+";"
    m=p["MinionParameters"]
    yield "constexpr double kelpStun={},sharkWait={},finDelay={},finAppear={},finDive={},finDistance={},finWait={};".format(
        p["TangleKelpStunDuration"],p["RetreatSubmergedDuration"],m["AppearanceMaxRandomDelay"],m["AppearanceMotionDuration"],
        m["SubmergeMotionDuration"],m["SubmergeMotionDistanceInTiles"],m["DelayFromSubmergeToAttack"])
    pam=Animation(res.bundle.file(*res.pams[mech["PopAnim"]]))
    yield "const BossScript beachBoss="+cpp([grid,phases,[],clip_cues(pam),0])+";"
