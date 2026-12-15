"""Import the 11 Danger Room modules alongside the Adventure itinerary."""
from modern_zone_events import zone_events
from modern_zone_land import zone_land


def zone_data(res, cpp, ref, worlds, plants, enemies, english, wave_defaults):
    props = res.table("propertysheets")
    base = props["DefaultDangerRoomProps"]
    modules = res.table("levelmodules")
    rules, names = [], [""]
    for world in worlds[1:]:
        level = {o["objclass"]:o["objdata"] for o in res.objects("levels\\"+world+"_dangerroom")}
        info = level["LevelDefinition"]
        stage = modules[ref(info["StageModule"])]
        profile = props[ref(level["DangerRoomModuleProperties"]["WorldSpecificProperties"])]
        waves = level["DangerRoomJitteredWaveGenerator"]
        pool = list(dict.fromkeys([stage["BasicZombieTypeName"],*map(ref,waves["ZombiePool"])]))
        flag = stage["FlagZombieTypeName"]
        missing = set(pool+[flag])-enemies.keys()
        if missing:
            raise ValueError(f"Unresolved Endless roster in {world}: {missing}")
        names.append(english[info["Name"].strip("[]")].split("{")[0].rstrip(" -").removesuffix(" - Level"))
        sky = next((modules[ref(m)] for m in info["Modules"] if ref(m).endswith("SunDropper")), {})
        rules.append([world,flag,waves["StartingPoints"],waves["BasePointIncrementPerWave"],
                      waves["BasePointIncrementPerLevel"],[plants.index(k) for k in profile["StartingPlants"]],
                      [plants.index(k) for k in profile["ExcludeList"] if k in plants],pool,
                      *[sky.get(k,0) for k in ("InitialSunDropDelay","SunCountdownBase","SunCountdownRange",
                                                "SunCountdownIncreasePerSun","SunCountdownMax")]])
    flags = [[r["MinLevel"],r["FlagCount"],int(r["MinWavesPerFlag"]),int(r["MaxWavesPerFlag"])]
             for r in base["FlagWaveSetupList"]]
    leaves = [[r["MinLevel"],r["MinPlantfoodPerFlagWave"],r["MaxPlantfoodPerFlagWave"]]
              for r in base["PlantfoodSetupList"]]
    fields = [
        "struct ZoneRule {const char *world,*flag;int start,step,growth;vector<int> starters,excluded;"
        "vector<string> pool;double drop,base,range,inc,cap;};",
        "const ZoneRule zoneRules[]="+cpp(rules)+";",
        "constexpr const wchar_t* zoneNames[]={"+",".join("L"+cpp(n) for n in names)+"};",
        "constexpr int zoneFlags[][4]="+cpp(flags)+";",
        "constexpr int zoneLeaves[][3]="+cpp(leaves)+";",
        "constexpr int zoneRanks[]="+cpp(base["CashOutRanks"])+";",
        "constexpr double zoneFirst="+cpp(wave_defaults["ZombieCountdownFirstWaveSecs"])+";",
    ]
    for name,prop in [("Price","ExtraCardCost"),("Lives","StartingLives"),("Checkpoint","LevelsPerCheckpoint"),
                      ("RankStep","CashOutPerLevelAfterMax"),("LeafCap","MaxPlantfoodPurchases"),
                      ("PowerCap","MaxPowerupPurchases"),("MowerWeight","RewardSmallMowerWeight"),
                      ("FoodWeight","RewardSmallPlantfoodWeight"),("SunWeight","RewardSmallSunWeight")]:
        fields.append("constexpr int zone"+name+"="+cpp(base[prop])+";")
    fields.extend(zone_land(res,cpp,ref,worlds,plants,enemies))
    fields.extend(zone_events(res,cpp,ref,worlds,plants,enemies))
    return fields
