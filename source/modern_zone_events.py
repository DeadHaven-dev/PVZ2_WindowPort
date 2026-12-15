"""Import the active Endless wave and board designers from the player's OBB."""
from modern_jurassic_foes import DINOS
from modern_neon import GENRES


def zone_events(res, cpp, ref, worlds, plants, enemies):
    def designers(wi):
        objects = res.objects("levels\\" + worlds[wi] + "_dangerroom")
        aliases = {a: o for o in objects for a in o.get("aliases", [])}
        active = aliases["DangerRoomModule"]["objdata"]["LevelDesigners"]
        return {ref(a): aliases[ref(a)]["objdata"] for a in active}

    frost, neon, marsh, shore, today = map(designers, (4, 8, 9, 10, 11))
    lines = [
        "struct ZoneRamp {int lo,hi,first,last;"
        "int at(int d)const{d=clamp(d,first,last);return (lo*(last-d)+hi*(d-first))/(last-first);}};",
        "struct ZoneSpan {ZoneRamp low,high;};",
        "struct TideLine {double slope,base;int lo,hi;"
        "int at(int d)const{return clamp(int(slope*d+base),lo,hi);}};",
        "struct TideBand {TideLine low,high;};",
    ]

    def emit(typ, name, val):
        lines.append("constexpr " + typ + " zone" + name + "=" + cpp(val) + ";")

    def endpoints(p):
        return [p["Min"], p["Max"]]

    floes = frost["SliderTileDesigner"]
    patterns = res.table("boardgridmaps")
    layouts = [[[c, r, floes["GridItemTypes"][v-1], 0, 0]
                for r, row in enumerate(patterns[ref(key)]["Values"])
                for c, v in enumerate(row) if v] for key in floes["GridMaps"]]
    lines.append("const vector<Terrain> zoneFloes[]=" + cpp(layouts) + ";")
    ice = frost["IceBlockDesigner"]
    for designer in (ice, frost["FreezingWindDesigner"]):
        for key, value in designer.items():
            if isinstance(value, dict) and key != "LevelRange":
                emit("ZoneRamp", key, endpoints(value) + endpoints(designer["LevelRange"]))
    assert set(ice["ZombieTypeNames"]) <= enemies.keys()
    emit("int", "IcePlants[]", [plants.index(p) for p in ice["PlantTypeNames"]])
    emit("const char*", "IceZombies[]", ice["ZombieTypeNames"])

    # For these three designers each Min/Max field is itself the roll range
    # at one end of LevelRange (e.g. the first jam moves from waves 3–4 to 1–2).
    jam = neon["JamDesigner"]
    for data in (jam, marsh["DinosaurDesigner"], today["PortalDesigner"]):
        for key in data:
            if not key.endswith("Min"):
                continue
            levels = data["ZombieAddLevelRange" if key.startswith("JamZombies") else "LevelRange"]
            emit("ZoneSpan", key[:-3], [[data[key][k], data[key[:-3]+"Max"][k], *endpoints(levels)]
                                         for k in ("Min", "Max")])
    emit("int", "MetalLevel", jam["LevelToIntroduceMetalJam"])
    emit("const char*", "Dinosaurs[]", list(DINOS))
    # Ballad is triggered by Boombox, separate from the five scheduled jams.
    band = [["eighties_punk"], ["eighties_glitter"], ["eighties_mc", "eighties_breakdancer"],
            ["eighties_arcade"], ["eighties_gargantuar"]]
    assert GENRES == ("jam_punk", "jam_pop", "jam_rap", "jam_8bit", "jam_metal", "jam_ballad")
    assert {k for row in band for k in row} <= enemies.keys()
    lines.append("const vector<string> zoneBand[]=" + cpp(band) + ";")

    tide = shore["BeachTideChanger"]
    def tide_line(p):
        return [p.get("SlopeCoefficient", 0), p["YIntercept"],
                int(p.get("LowerLimit", {}).get("Value", 0)), int(p.get("UpperLimit", {}).get("Value", 45))]
    for data in (tide, shore["BeachLilypadPlacer"]):
        for key, value in data.items():
            if isinstance(value, dict) and "LowerBound" in value:
                emit("TideBand", key, [tide_line(value[k]) for k in ("LowerBound", "UpperBound")])
    emit("int", "LilyPad", plants.index("lilypad"))
    basic = tide["BasicLowTideZombieType"]
    special = tide["SpecialLowTideZombieTypes"]
    assert basic in enemies and set(special) <= enemies.keys()
    emit("const char*", "LowBasic", basic)
    emit("const char*", "LowSpecial[]", special)

    # Endless has its own portal pools, even for worlds with Adventure portals.
    rifts = []
    for key, item in res.table("griditemtypes").items():
        if not key.startswith("zombieportal_dangerroom_"):
            continue
        rule = res.table("griditemprops")[ref(item["Properties"])]
        ids = [z["ZombieTypeName"] for z in rule["ZombieTypesToSpawn"]]
        assert rule["ZombieSpawnMethod"] == "NonRandomShuffled" and set(ids) <= enemies.keys()
        gap = rule.get("TimeBetweenSpawns", {"Min": 5, "Max": 7})
        rifts.append([rule["World"], [gap["Min"], gap["Max"], rule["ZombieSpawnPointOffset"], ids]])
    lines.append("const map<string,RiftRule> zoneRifts=" + cpp(rifts) + ";")
    return lines
