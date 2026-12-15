"""Dark Ages Adventure board and dragon data from the local OBB."""
from animation import Animation

GRAVES = ("gravestone_dark", "gravestoneSunOnDestruction", "gravestonePlantfoodOnDestruction",
          "gravestoneZombieTimeSpawner_wideImp")


def dark_board_art(pack, zt):
    pack.image("rewardnote_dark","IMAGE_NOTES_ZOMBIENOTE_DARK")
    pack.rig("pinata_dark","POPANIM_EFFECTS_PRIZE_PINATA_DARK","idle",145)
    for name,suffix in (("sunStone","SUN"),("leafStone","PLANTFOOD")):
        pack.rig(name,"POPANIM_GRAVESTONES_DARK_"+suffix,"undamaged damage1 damage2 damage3 damage4",101)
    for name,suffix in (("redPotion","POWER"),("pinkPotion","SPEED")):
        pack.rig(name,"POPANIM_MINIGAME_POTION_"+suffix,"animation animation2",52)
        for effect in ("POOF","DESTROYED"):
            pack.rig(name+effect,"POPANIM_EFFECTS_"+suffix+"_POTION_"+effect+"_EFFECT","animation",0,centered=True)
    for name,suffix in (("graveRise","TOMBSTONE_DARK_SPAWN_EFFECT"),("graveBreak","TOMBSTONE_DARK_BASE_DAMAGE")):
        pack.rig(name,"POPANIM_EFFECTS_"+suffix,"animation",0,centered=True)
    pack.rig("dragon",zt["zombossmech_dark"]["PopAnim"],
             "idle intro fire_attack fire_attack_idle fire_attack_end fire_bomb fire_bomb_loop fire_bomb_end "
             "summoning vulnerable vulnerable_loop vulnerable_end stun_start stun_loop stun_end die die_talk die_exit",325)
    pack.rig("dragonBall","POPANIM_EFFECTS_ZOMBOSS_DARK_FIREBALL","fall impact impact2",0,centered=True)
    pack.rig("dragonAim","POPANIM_EFFECTS_ZOMBOSS_MISSILE_EXPLOSION_DARK","missile_lock_reticle",0,centered=True)


def dark_board(res,module,enemies,cpp,ref,clip_cues):
    grid=res.table("griditemprops")
    stone=grid["GridItemGravestoneDarkDefault"]
    spawner=grid["GridItemGravestoneZombieTimeSpawner"]
    yield "constexpr int darkGraveHP={},graveSun={},timedHP={},timedFirst={},timedInterval={},timedExpiry={};".format(
        stone["Hitpoints"],grid["GridItemGravestoneSunOnDestruction"]["AmountToSpawn"],spawner["Hitpoints"],
        spawner["MinInitialSpawnWaitSeconds"],spawner["MinSpawnWaitSeconds"],spawner["MinSelfDestructWaitSeconds"])
    speeds={p["Condition"]:p["Value"] for group in res.table("propertysheets")["ZombieSpeedConditionsMapDefault"]["Groups"] for p in group}
    yield "constexpr double potionSpeed[]="+cpp([1]+[speeds[k] for k in grid["ZombiePotionSpeedDefault"]["EffectStacks"]])+";"
    mech=res.table("zombietypes")[module["ZombossMechType"]]
    props=res.table("zombieproperties")[ref(mech["Properties"])]
    actions=res.table("zombieactions")
    pam=Animation(res.bundle.file(*res.pams[mech["PopAnim"]]))
    start=module["ZombossSpawnGridPosition"]
    board=[start["mX"],start["mY"],module["ReservedColumnCount"],module["ZombossDeathColumn"],
           module["ZombossDeathRow"],props["MinColumn"],props["MaxColumn"],props["GridExtents"]["mY"],0]
    phases,flames=[],[]
    for stage in props["Stages"]:
        walk,summon,breath,balls=[actions[ref(k)] for k in stage["Actions"]]
        assert balls["PlantfoodDamageToInterrupt"]==breath["PlantfoodDamageToInterrupt"]
        assert set(summon["SpawnZombieTypes"])<=enemies.keys()
        points=summon["SpawnZombieWavePointRange"]
        phases.append([stage["HitPoints"],stage["AnimRateModifier"],stage["IdleTime"]["Min"],stage["IdleTime"]["Max"],
            stage["StunTime"],stage["StunDamageScale"],stage["ChilledDurationFromFrozen"],stage["DamageIndexFull"],
            [a["Weight"] for a in (walk,summon,breath,balls)],walk["WalkVerticalChance"],1,1,
            points["Min"],points["Max"],summon["SpawnZombieTypes"],summon["SpawnStartTime"],summon["SpawnEndTime"]])
        flames.append([summon["SpawnDistanceVariance"],breath["FlameDuration"],breath["FlameFillRowTime"],
            breath["PlantfoodDamageToInterrupt"],balls["LobbedFlameDuration"],balls["MinColumn"],balls["TargetMagnetshroomChance"],
            *[balls[k][v] for k in ("LobbedFlameCount","DragonImpCount") for v in ("Min","Max")]])
    yield "const BossScript darkBoss="+cpp([board,phases,[],clip_cues(pam),pam.commands["back_columns_flamed"][0]/pam.fps])+";"
    yield "constexpr DragonRule dragonRules[]="+cpp(flames)+";"
    yield f'constexpr double magnetStun={props["MagnetStunDuration"]};'
