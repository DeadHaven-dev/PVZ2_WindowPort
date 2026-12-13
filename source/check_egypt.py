"""Cross-check generated C++ wave tables with the Android LevelDefinition data."""
import argparse
import json
import re
from pathlib import Path

from worlds import WorldImport


def reference(token):
    return token[5:token.index("@")]


def generate(obb, header):
    # Read the C++ data back. Keep this independent of Egypt's export methods.
    w = WorldImport(obb, header.parent)
    source = header.read_text(encoding="utf-8") + "\n" + header.with_name("pirate_data.h").read_text(encoding="utf-8")

    def array(name):
        pattern = r"\b" + name + r"\[\]\s*=\s*({[^;]+});"
        block = re.search(pattern, source).group(1)
        return json.loads(block.replace("{", "[").replace("}", "]"))

    def records(group):
        return w.read("Packages", "PACKAGES\\" + group + ".RTON")["objects"]

    def lookup(group):
        return {k: o["objdata"] for o in records(group) for k in o.get("aliases", [])}

    types, sheets = lookup("ZOMBIETYPES"), lookup("PROPERTYSHEETS")
    levels, waves = array("moreEgypt"), array("egyptWaves")
    flags, graves = array("flagIntervals"), array("placedGraves")
    events, spawns, units = array("egyptEvents"), array("egyptSpawns"), array("egyptEnemies")
    # Day 1 has its own campaign header. Normalize its local indices before
    # comparing against the complete sequence from the expansion.
    def scalar(name):
        return int(re.search(r"\b" + name + r"\s*=\s*(\d+);", source).group(1))

    opening = list(map(int, re.search(r"arrivalStageData=\{([^}]+)\}", source).group(1).split(",")))
    first_waves = array("arrivalWaves")
    first_units = array("arrivalEnemies")
    levels = [opening] + [[i+len(first_waves), *rest] for i,*rest in levels]
    waves = first_waves + [[i+len(first_units), n] for i,n in waves]
    units = first_units + units
    flags = [scalar("arrivalInterval")] + flags
    events = array("arrivalEvents") + events
    spawns = array("arrivalSpawns") + spawns
    modes = array("egyptMusicMode")
    categories = ("mummy", "mummy_armor1", "mummy_armor2", "flag", "camel_onehump",
                  "explorer", "camel_twohump", "tomb_raiser", "pharaoh", "camel_manyhump")
    days = [(str(n), "Day " + str(n)) for n in range(1, 12)]
    days.append(("CHALLENGE0-1", "Special Delivery"))
    for key, title in [("PROTECT", "Save Our Seeds"), ("PRESET", "Locked and Loaded"),
                       ("MINIGAME", "Mummy Memory"), ("LASTSTAND", "Last Stand")]:
        for suffix, roman in zip("ABC", ("I", "II", "III")):
            days.append(("_CHALLENGE_" + key + "_" + suffix, title + " " + roman))
    report = []
    wave_pos = unit_pos = storms = food_total = 0
    assert len(levels) == len(flags) == len(days)
    for idx, (suffix, title) in enumerate(days):
        level = records("LEVELS\\EGYPT" + suffix)
        by_id = {k: o for o in level for k in o.get("aliases", [])}
        definition = next(o["objdata"] for o in level if o["objclass"] == "LevelDefinition")
        manager = next(o["objdata"] for o in level if o["objclass"] == "WaveManagerProperties")
        first, count, lanes, slots, sun = levels[idx]
        assert (first, lanes, flags[idx]) == (wave_pos, 5, manager["FlagWaveInterval"]), title
        assert count == manager.get("WaveCount", len(manager["Waves"])), title
        fixed = by_id.get("Gravestones", {}).get("objdata", {}).get("ForceSpawnData", [])
        assert sorted((n % 9, n // 9) for stage, n in graves if stage == idx + 4) == sorted(
            (t["GridX"], t["GridY"]) for t in fixed), title
        music = definition.get("MusicType", "Egypt").replace("_", " ")
        assert modes[idx] == ("Egypt", "MiniGame A", "MiniGame B").index(music), title
        start = unit_pos
        food_waves, wind, flag_count = [], 0, 0
        for number in range(1, count + 1):
            where = (title, number)
            offset, size = waves[wave_pos]
            assert offset == unit_pos, where
            flag = number % flags[idx] == 0 and not any(manager.get(k) for k in
                    ("IgnoreFlagCarriers", "SuppressFlagZombie"))
            if flag:
                assert units[unit_pos] == [-1, 3, 0] and spawns[unit_pos] == [0, 0], where
                unit_pos += 1
                flag_count += 1
            weather = [0, 0, 0, 0, 1]
            carriers = 0
            for instruction in manager["Waves"][number - 1]:
                action = by_id[reference(instruction)]
                data = action["objdata"]
                if action["objclass"] == "ModifyConveyorWaveActionProps":
                    assert suffix == "5" and not any("Conveyor" in m for m in definition["Modules"]), where
                    continue
                rows = data["Zombies"]
                if action["objclass"] == "SandstormZombieSpawnerProps":
                    assert all(reference(z["Type"]) == "mummy" for z in rows), where
                    weather = [len(rows), data["ColumnStart"], data["ColumnEnd"],
                               data["TimeBetweenGroups"], data["GroupSize"]]
                    wind += len(rows)
                    continue
                assert action["objclass"] == "SpawnZombiesJitteredWaveActionProps", where
                quota = data.get("AdditionalPlantfood", 0)
                eligible = 0
                previous_lane = None
                for spec in rows:
                    row, kind, ra = units[unit_pos]
                    width, drop = spawns[unit_pos]
                    actual = "ra" if ra else categories[kind]
                    expected = reference(spec["Type"])
                    assert actual == expected.removesuffix("_touch"), (where, actual, expected)
                    lane = spec.get("Row", "?")
                    if lane == "prev":
                        assert previous_lane is not None and row == previous_lane, (where, spec)
                    else:
                        assert row == (-1 if lane == "?" else int(lane) - 1), (where, spec)
                    previous_lane = row
                    properties = sheets[reference(types[expected]["Properties"])]
                    assert width == properties["HitRect"]["mWidth"], where
                    allowed = properties["CanSpawnPlantFood"]
                    eligible += int(allowed)
                    assert drop == (allowed and eligible <= quota), (where, expected)
                    carriers += drop
                    unit_pos += 1
            assert unit_pos - offset == size, where
            assert events[wave_pos] == [carriers, *weather], (where, events[wave_pos], carriers, weather)
            if carriers:
                food_waves.append(str(number) if carriers == 1 else f"{number} × {carriers}")
            food_total += carriers
            wave_pos += 1
        storms += wind
        report.append(f"| {title} | {count} | {unit_pos-start-flag_count} | {flag_count} | {wind} | "
                      + (", ".join(food_waves) or "—") + f" | {music} |")
    assert wave_pos == len(waves) == len(events)
    assert unit_pos == len(units) == len(spawns)
    return "\n".join([
        "# Ancient Egypt level check", "",
        f"The Windows tables match {wave_pos} active waves across {len(days)} levels in **{obb.name}**. "
        f"The comparison covers {unit_pos:,} entries including flags, {storms} sandstorm mummies "
        f"and {food_total} assigned Plant Food drops.", "",
        "A camel formation counts as one entry before it splits into panels. Flags and storm mummies "
        "are counted separately from the ordinary entries. Plant Food numbers identify waves. "
        "The music column shows the level’s music setting, with Egypt as the default.", "",
        "| Level | Waves | Ordinary entries | Flags | Storm mummies | Plant Food waves | Music |",
        "| --- | ---: | ---: | ---: | ---: | --- | --- |", *report, "",
        "## What was checked", "",
        "The check reads the compiled level definitions in the generated C++ header and compares "
        "each wave with the expansion’s RTON records. It checks the music switch, sequence, fixed lanes, hit widths, "
        "flag rules, eligible carriers, storm columns, group sizes, group intervals and fixed grave locations.", "",
        "Save Our Seeds III and Mummy Memory I have unused wave definitions after their declared limits. "
        "Day 5 includes an instruction for a conveyor, but that level has no conveyor module. "
        "Its powers lesson runs before the six waves.", "",
        "These comparisons cover level data. Runtime movement, sound timing, animation blending and "
        "random choices still need separate testing against a device.", ""
    ])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("obb", type=Path)
    parser.add_argument("header", type=Path)
    parser.add_argument("--report", type=Path)
    args = parser.parse_args()
    if not __debug__:
        parser.error("Run without -O so all comparisons are enabled")
    text = generate(args.obb, args.header)
    if args.report:
        args.report.write_text(text, encoding="utf-8")
    else:
        print(text)

