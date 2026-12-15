"""Lost City board properties and the Aerostatic Gondola action table."""
from animation import Animation


def lost_data(res, module, enemies, cpp, ref, clip_cues):
    mech = res.table("zombietypes")[module["ZombossMechType"]]
    props = res.table("zombieproperties")[ref(mech["Properties"])]
    actions = res.table("zombieactions")
    pam = Animation(res.bundle.file(*res.pams[mech["PopAnim"]]))
    start = module["ZombossSpawnGridPosition"]
    grid = [start["mX"],start["mY"],module["ReservedColumnCount"],module["ZombossDeathColumn"],
            module["ZombossDeathRow"],props["MinColumn"],props["MaxColumn"],props["GridExtents"]["mY"],0]
    phases, tables = [], []
    for stage in props["Stages"]:
        idle = stage["IdleTime"]
        phases.append([stage["HitPoints"],stage["AnimRateModifier"],idle["Min"],idle["Max"],stage["StunTime"],
                       stage["StunDamageScale"],stage["ChilledDurationFromFrozen"],max(1,stage["DamageIndexFull"])])
        choices = []
        for link in stage["Actions"]:
            a = actions[ref(link)]
            if "ZombieDropSpeed" in a:
                points = a["SpawnZombieWavePointRange"]
                assert set(a["SpawnZombieTypes"]) <= enemies.keys()
                region = a["ValidSpawningRegion"]
                choices.append(["zombie_drop",a["Weight"],a["MovementSpeed"],region["mX"],region["mY"],
                    region["mHeight"],points["Min"],points["Max"],a["SpawnZombieTypes"],a["ZombieDropSpeed"],
                    a["NumberOfRowsToSpawnDown"],a["SpawnWavesBetweenPlantFood"]["Min"],a["SpawnCooldownTime"]])
            elif "ProjectileTypeToSpawn" in a:
                region = a["ValidDroppingRegion"]
                choices.append(["sandbag_drop",a["Weight"],a["MovementSpeed"],region["mX"],region["mY"],region["mHeight"]])
            else:
                assert a["ZombieNames"] == ["lostcity_lostpilot"] and a["MinSpawn"]==a["MaxSpawn"]
                choices.append([a["RampUpAnimation"],a["Weight"],0,int(a["ColumnStart"])-1,0,5,
                    int(a["ColumnEnd"])-1,int(a["MaxSpawn"]),a["ZombieNames"],0,0,0,a["TimeBeforeSpawn"]])
        tables.append(choices)
    retreat = actions[ref(stage["RetreatAction"])]
    jump = [retreat["JumpHeight"],retreat["JumpHangTime"],retreat["JumpAnimRateModifier"]]
    out = ["const BossScript lostcityBoss="+cpp([grid,phases,[jump],clip_cues(pam),0])+";",
           "const vector<GondolaAction> gondolaActions[]="+cpp(tables)+";",
           "constexpr int gondolaHalf[]="+cpp([s["DamageIndexHalf"] for s in props["Stages"]])+";"]
    items = res.table("griditemprops")
    gold,tent,flame,rock,bossRock = [items[k] for k in ("GoldTile","GridItemTentDefault","FlameSpreaderTrapProps",
                                                    "BoulderFallingForwardTrapProps","ZombossBoulderFallingForwardTrapProps")]
    proj = res.table("projectiletypes")
    boulder = proj[ref(rock["ProjectileTypeToSpawn"])]
    sandbag = proj["LostCitySandbagProjectile"]
    times = tent["TimeBetweenSpawns"]
    out.append("const vector<pair<string,int>> tentPool="+cpp([[p["ZombieTypeName"],p["Weight"]]
                for p in tent["ZombieTypesToSpawn"]])+";")
    for key,value in dict(gondolaWidth=props["HitRect"]["mWidth"],goldFirst=gold["SunGrantedOnFirstPlant"],goldYield=gold["SunGrantedPerPlant"],
            goldPeriod=gold["TimeBetweenPlantSpawnedSunDrops"],tentMin=times["Min"],tentMax=times["Max"],
            tentOffset=tent["ZombieSpawnPointOffset"],fireStep=flame["TimeBetweenDamageEffectSpawnsInSeconds"],
            fireRecharge=flame["TimeBetweenTriggersInSeconds"],rockRecharge=rock["TimeBetweenTriggersInSeconds"],
            bossRockRecharge=bossRock["TimeBetweenTriggersInSeconds"],rockSpeed=boulder["RollingVelocity"]["y"],
            rockDamage=boulder["BaseDamage"],rockHeight=rock["ProjectileFireOriginOffset"]["z"],
            rockBounce=boulder["BounceElasticity"],trapWidth=rock["TriggerRect"]["mWidth"],
            bagRelease=(pam.commands["drop_sandbag"][0]-pam.main[1]["sandbag_drop"])/pam.fps).items():
        out.append(f"constexpr auto {key}={value};")
    for name,p in (("rockMotion",boulder),("bagMotion",sandbag)):
        out.append("constexpr double "+name+"[]="+cpp([p[attr][2][x] for attr in ("InitialVelocity","InitialAcceleration")
                                                      for x in ("Min","Max")])+";")
    return out
