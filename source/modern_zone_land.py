"""Import the terrain designers named by the six land-based Endless zones."""


def zone_land(res, cpp, ref, worlds, plants, enemies):
    def designers(wi):
        objects = res.objects("levels\\" + worlds[wi] + "_dangerroom")
        aliases = {a: obj for obj in objects for a in obj.get("aliases", [])}
        active = aliases["DangerRoomModule"]["objdata"]["LevelDesigners"]
        selected = [aliases[ref(x)] for x in active]
        return {obj["objclass"]: obj["objdata"] for obj in selected}, aliases

    egypt, _ = designers(1)
    pirate, _ = designers(2)
    west, _ = designers(3)
    city, patterns = designers(5)
    future, _ = designers(6)
    dark, _ = designers(7)
    lines = [
        "struct LandCurve {double base,slope;int lo,hi;"
        "int at(int d)const{return int(clamp(base+slope*d,double(lo),double(hi)));}};",
        "struct LandGraves {LandCurve count,start,end;};",
        "struct LandRaid {int first;LandCurve count,size;const char* zombie;};",
    ]

    def column(p, what, edge):
        name = edge + what + "SpawnCol"
        return [p["Max"+name], p["Max"+name+"OffsetPerLevel"], p["Min"+name], p["Max"+name]]

    for key, rules in (("Egypt", egypt), ("Dark", dark)):
        p = rules["DangerRoomGravestoneGenerator"]
        count = [0, p["BaseGravestoneCountPerLevel"], p["MinGravestoneCount"], p["MaxGeneratedGravestones"]]
        lines.append("constexpr LandGraves land"+key+"="+cpp([count, column(p,"Gravestone","Starting"),
                                                               column(p,"Gravestone","Ending")])+";")
    storm = egypt["DangerRoomSandstormDesigner"]
    lines += ["constexpr LandCurve landStormStart="+cpp(column(storm,"Sandstorm","Starting"))+";",
              "constexpr LandCurve landStormEnd="+cpp(column(storm,"Sandstorm","Ending"))+";",
              "constexpr double landStormMin="+cpp(storm["MinSandstormCountPerLevel"])+
              ",landStormSizeMin="+cpp(storm["MinSandstormZombiesCountPerLevel"])+";",
              "constexpr int landStormLimit="+cpp(int(storm["MaxSandstormsPerFlagWave"]))+";"]

    for label, p, prefix, zombie in (
        ("Storm", storm, "Sandstorm", "mummy"),
        ("Party", pirate["DangerRoomRaidingPartyDesigner"], "Party", "swashbuckler"),
        ("Pilots", city["DangerRoomParachuteRainDesigner"], "SpiderRain", "lostcity_lostpilot"),
        ("Spiders", future["DangerRoomSpiderRainDesigner"], "SpiderRain", "future_imp"),
    ):
        base = "Base" + prefix
        count = [p[base+"Count"], p[base+"CountPerLevel"], 0, p.get("Max"+prefix+"Count", 45)]
        size = [p[base+("ZombieCount" if prefix=="SpiderRain" else "ZombiesCount")],
                p[base+"ZombiesCountPerLevel"], 1, p["Max"+prefix+"Zombies"]]
        assert zombie in enemies
        lines.append("constexpr LandRaid land"+label+"="+cpp([p[base+"StartWave"], count, size, zombie])+";")

    planks = pirate["DangerRoomPlankDesigner"]["PlankLayouts"]
    carts = west["DangerRoomRailcartDesigner"]
    links = future["DangerRoomPowerTileDesigner"]
    assert not links["PickByRowColumn"] and links["MaxTileSetCount"] <= 3
    assert all(len(row)==5 and '1' in row for row in planks+carts["Layouts"])
    lines += ["constexpr const char* landPlanks[]="+cpp(planks)+";",
              "constexpr const char* landRails[]="+cpp(carts["Layouts"])+";",
              "constexpr int landLinkColumns="+cpp(links["ColumnCount"])+";"]
    for name,p,key,cap in (("Carts",carts,"Railcart","MaxGeneratedRailcarts"),
                           ("Sets",links,"TileSet","MaxTileSetCount")):
        lines.append("constexpr LandCurve land"+name+"="+cpp([p["Base"+key+"Count"],
                      p["Base"+key+"CountPerLevel"],1,p[cap]])+";")
    # Keep each entry, including repeats and leading zeroes in the pattern.
    cells = [[[x,y] for y,row in enumerate(layout) for x,v in enumerate(row) if v=="1"]
             for layout in links["TileSetLayouts"]]
    lines.append("const vector<vector<Cell>> landLinks="+cpp(cells)+";")
    gold = city["GridItemPatternPlacer"]
    cells = [[[t["GridX"],t["GridY"]] for t in patterns[ref(key)]["objdata"]["InitialGridItemPlacements"]]
             for key in gold["GridItemSpawnerPatterns"]]
    lines.append("const vector<vector<Cell>> landGoldPatterns="+cpp(cells)+";")

    def curve(r):
        return [r.get("YIntercept",0),r.get("SlopeCoefficient",0),
                int(r.get("LowerLimit",{}).get("Value",0)),int(r.get("UpperLimit",{}).get("Value",45))]

    night = dark["DangerRoomDarkEventGenerator"]
    for name, field in (("Gold","NumberOfTiles"), ("GraveEvents","GravestoneSpawnEventsPerFlagWave"),
                        ("StoneCount","GravestonesPerSpawnEvent"), ("Bonus","BeneficialGravestonesPerSpawnEvent"),
                        ("StoneColumns","GravestoneSpawnColumn"), ("RiseEvents","NecromancyEventsPerFlagWave"),
                        ("Risers","ZombiesPerNecromancyEvent")):
        if name=="Gold":
            bounds = [gold[field][k] for k in ("LowerBound","UpperBound")]
        else:
            # 13.6.3 spells the maximum with "Effects" and the minimum with "Events".
            bounds = [night[field+"Min"],night[field.replace("GravestoneSpawnEvents","GravestoneSpawnEffects")+"Max"]]
        lines.append("constexpr LandCurve land"+name+"[]="+cpp([curve(b) for b in bounds])+";")
    assert night["SpawnZombieType"] in enemies
    lines += ["constexpr int landLeafPercent="+cpp(round(100*night["ChanceThatBeneficialGravestoneIsPlantfoodNotSun"]))+";",
              "constexpr const char* landRiser="+cpp(night["SpawnZombieType"])+";"]
    return lines
