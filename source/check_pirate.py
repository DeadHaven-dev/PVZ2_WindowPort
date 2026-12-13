"""Compare Pirate Seas Days 1 through 10 tables and exported clip timing with the supplied expansion."""
import argparse
import json
import re
import struct
from pathlib import Path

from check_egypt import reference
from worlds import WorldImport


def verify(obb, assets):
    world = WorldImport(obb, assets)
    table = (assets / "pirate_data.h").read_text(encoding="utf-8")
    art = (assets / "pirate_art_data.h").read_text(encoding="utf-8")

    def rows(name):
        raw = re.search(r"\b" + name + r"\[\]=(\{[^;]+\});", table + art).group(1)
        return json.loads(raw.replace("{", "[").replace("}", "]"))

    def records(path):
        return world.read("Packages", "PACKAGES\\" + path + ".RTON")["objects"]

    def lookup(objects):
        return {name: o["objdata"] for o in objects for name in o.get("aliases", [])}

    types = lookup(records("ZOMBIETYPES"))
    sheets = lookup(records("PROPERTYSHEETS"))
    art += (assets / "voyage_art_data.h").read_text(encoding="utf-8")
    lines = ["# Pirate Seas verification", "", f"Source file **{obb.name}**", ""]
    for day,reward in enumerate(("kernelpult","snapdragon","spikeweed",None,"coconutcannon",None,"springbean","threepeater","note_pirate","worldtrophy_pirate"),1):
        prefix="pirate"+(str(day) if day>1 else "")
        level=records("LEVELS\\PIRATE"+str(day))
        names=lookup(level)
        manager, = [o["objdata"] for o in level if o["objclass"] == "WaveManagerProperties"]
        definition, = [o["objdata"] for o in level if o["objclass"] == "LevelDefinition"]
        planks = sorted(names.get("PiratePlanks",{}).get("PlankRows",[]))
        mask = int(re.search(prefix+r'Interval,(\d+),-?\d+,\d+,L"Pirate Seas - Day '+str(day)+'"', table).group(1))
        assert [i for i in range(5) if mask & (1 << i)] == planks
        assert definition.get("FirstRewardParam") == reward, (day, definition.get("FirstRewardParam"))
        if day not in (5,10): assert names["PirateSeedBank"]["SelectionMethod"] == "chooser"
        waves, roster = rows(prefix+"Waves"), rows(prefix+"Enemies")
        events, spawns = rows(prefix+"Events"), rows(prefix+"Spawns")
        assert len(waves) == len(events) == manager["WaveCount"]
        assert len(roster) == len(spawns)
        assert bool(manager.get("SuppressFlagZombie") or manager.get("IgnoreFlagCarriers")) == (day==5), day
        assert int(re.search(prefix+r"Interval=(\d+)", table).group(1)) == manager["FlagWaveInterval"]
        lines.extend([f"## Day {day}", "", ("Planks occupy lanes " + ", ".join(str(x+1) for x in planks) if planks else "Open water")
                      + ". The first clear awards " + ("Kernel-pult", "Snapdragon", "Spikeweed", "coins", "Coconut Cannon", "coins", "Spring Bean", "Threepeater", "a map", "the trophy")[day-1] + ".", "",
                      "| Wave | Pirates | Cones | Swings | Flags | Buckets | Gulls | Rollers | Cannons | Captains | Raid | Plant Food |",
                      "| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |"])
        start = 0
        for i, (offset, count) in enumerate(waves):
            assert offset == start
            expected = []
            if day != 5 and (i + 1) % manager["FlagWaveInterval"] == 0:
                expected.append(([-1, 3, 0], [0, 0]))
            for action in manager["Waves"][i]:
                group = names[reference(action)]
                if "SwashbucklerCount" in group:
                    count_raid=group["SwashbucklerCount"]
                    assert [day,i+1,group["GroupSize"],count_raid,group["TimeBetweenGroups"]] in rows("raids")
                    expected.extend([([-1,15,0],[sheets["ZombieSwashbucklerDefault"]["HitRect"]["mWidth"],0])]*count_raid)
                    continue
                leaves = group.get("AdditionalPlantfood", 0)
                for z in group["Zombies"]:
                    key = reference(z["Type"])
                    slot = {"pirate":0, "pirate_armor1":1, "swashbuckler":2, "pirate_armor2":10, "seagull":11,"barrelroller":12,"cannon":13,"pirate_captain":14}[key]
                    props = sheets[reference(types[key]["Properties"])]
                    carrier = int(leaves > 0 and props["CanSpawnPlantFood"])
                    leaves -= carrier
                    expected.append(([-2 if z.get("Row")=="prev" else int(z.get("Row", 0))-1, slot, 0], [props["HitRect"]["mWidth"], carrier]))
                if leaves:
                    assert sum(sheets[reference(types[reference(z["Type"])]["Properties"])]["CanSpawnPlantFood"] for z in group["Zombies"]) == group["AdditionalPlantfood"] - leaves
                    lines.insert(lines.index(f"## Day {day}")+2, f"Wave {i+1} has {leaves} surplus Plant Food request(s) beyond eligible carriers.\n")
            start += count
            assert list(zip(roster[offset:start], spawns[offset:start])) == expected, i + 1
            food = sum(p[1] for _, p in expected)
            assert events[i] == [food, 0, 0, 0, 0, 1]
            values = [sum(enemy[1] == j for enemy, _ in expected) for j in (0,1,2,3,10,11,12,13,14,15)]
            lines.append("| " + " | ".join(map(str, [i+1, *values, food])) + " |")
        assert start == len(roster)
        lines.extend(["", f"All {len(roster)} entries matched in order, including lane rules, hit widths and carrier eligibility.", ""])
    lines.extend([
                  "## Animation timing", "",
                  "Each row compares the native clip header with the frame range between labels in the original animation. "
                  "Walking and eating also have one contact sample per frame.", "",
                  "| Rig | Idle | Walk | Eat | Death |", "| --- | ---: | ---: | ---: | ---: |"])
    for group, name, prefix, title in [("Basic", "PIRATE_BASIC", "deck", "Pirate"),
                                       ("Basic", "PIRATE_BASIC_FLAG", "deckFlag", "Flag pirate"),
                                       ("Seagull", "PIRATE_SEAGULL", "gull", "Seagull"),
                                       ("Swashbuckler", "SWASHBUCKLER", "swash", "Swashbuckler")]:
        rig = world.pam("ZombiePirate"+group+"Group", "ZOMBIE_"+name)
        marks = rig.main[1]

        def clip_frames(label, key):
            start = marks[label]
            end = min((n for n in marks.values() if n > start), default=len(rig.main[2]))
            with (assets / ("voyage_art" if prefix=="gull" or key.startswith(("deckBucket","deckTin","snap","spike")) else "pirate_art") / (key + ".clip")).open("rb") as file:
                fps, length = struct.unpack_from("<II", file.read(24), 16)
            assert (fps, length) == (rig.fps, end-start), key
            if label in ("walk", "eat"):
                assert len(rows(key+"Edge")) == length
            return length

        counts = [clip_frames(k, prefix+k.title()) for k in ("idle", "walk", "eat", "die")]
        lines.append("| " + title + " | " + " | ".join(map(str, counts)) + " |")
        if prefix == "deck":
            for tag in ("deckBucket","deckTinDent","deckTinCrush"):
                for label in ("walk","eat"):
                    clip_frames(label,tag+label.title())
        if prefix == "swash":
            swing = clip_frames("swing success", "swashSwing")
            fall = clip_frames("swing failure", "swashFall")
            lines.extend(["", f"The successful swing lasts {swing} frames and the failed swing lasts {fall} frames at {rig.fps} fps."])
    lines.extend(["", "## Plants", ""])
    for i,(plant,tag) in enumerate((("Snapdragon","snap"),("Spikeweed","spike"))):
        rig=world.pam("Plant"+plant,plant.upper())
        marks=rig.main[1]
        values=[clip_frames(k,tag+("Food" if k=="plantfood" else k.title())) for k in marks]
        p=sheets[plant+"Default"]
        assert rows("deckSeeds")[i]==[p["Cost"],p["Hitpoints"],p["PacketCooldown"],p.get("StartingCooldown",0)]
        lines.append(f"* {plant} uses {sum(values)} frames at {rig.fps} fps across its idle, attack and Plant Food animations.")
    lines.extend(["", "## Boarding parties", ""])
    for group,anim,tag,labels in (
            ("Imp","IMP","imp","idle walk eat die land fly"),
            ("Captain","CAPTAIN","skipper","idle walk eat die parrot_release parrot_land"),
            ("Captain","CAPTAIN_PARROT","bird","fly die fly_back carry feather_burst"),
            ("Cannon","CANNON","boat","idle walk prep fire die final_die"),
            ("BarrelPusher","BARREL_PUSHER","roller","walk2 walk idle eat2 die2"),
            ("BarrelPusher","BARREL_PUSHER_BARREL","keg","roll die")):
        rig=world.pam("ZombiePirate"+group+"Group","ZOMBIE_PIRATE_"+anim)
        marks=rig.main[1]
        total=0
        for key in labels.split():
            label="fly back" if key=="fly_back" else key
            start=marks[label]
            end=min((n for n in marks.values() if n>start), default=len(rig.main[2]))
            name=tag+key.title().replace("_","")
            with (assets/"crew_art"/(name+".clip")).open("rb") as clip:
                fps,length=struct.unpack_from("<II",clip.read(24),16)
            assert (fps,length)==(rig.fps,end-start), (name,length,end-start)
            total+=length
        lines.append(f"* {anim.replace('_',' ').title()} uses {total} frames across {len(labels.split())} clips at {rig.fps} fps.")
    from egypt import routes
    lookup_event=routes(world)
    for key,event,parent in (("gullCalls","Seagull",244947646),("gullWings","Seagull",768131024),
                             ("gullDeath","Seagull_DeathSquawk",0),("snapBreath","SnapDragon",0),("snapRoar","SnapDragon_PF",0),
                             ("spikeLoop","PVZ_SpikeWeed_LP",0),("spikeWhirl","SpikeWeed_PF",0)):
        exported=re.search(key+r"\[\]=\{(.*?)\}",table).group(1)
        expected=[mid for mid,path in lookup_event("Play_"+event).items() if not parent or parent in path]
        assert list(map(int,re.findall(r"deckWem(\d+)",exported)))==expected
        for mid in expected:
            assert (assets/"pirate"/f"deckWem{mid}.wav").stat().st_size>44
    lines.extend(["", "All 20 Seagull, Snapdragon and Spikeweed sound files match the media IDs on their Wwise event paths."])
    crew=set()
    for tag,suffix in {"barrelHit":"BarrelHit","barrelBreak":"BarrelBreak","parrotVoice":"Captain_Parrot","parrotWings":"Parrot_WingFlap","impVoices":"Imp_Vox","boatShoot":"PVZ_IMPCannon_PF","boatBreak":"Zomb_Pirate_Imp_Mvmt_Cannon_Death","boatEnd":"Zomb_Pirate_Imp_Mvmt_Cannon_Final","boatRoll":"Zomb_Pirate_Imp_Mvmt_Cannon_Roll","cocoFire":"Coconut_Cannon_Fire","cocoBoom":"PVZ_CoconutCannon_PF_Impact","cocoPower":"CoconutCannon_PF_Fire","beanKick":"SpringBean_Activate","beanPower":"SpringBean_PF","beanPick":"SpringBean_Select"}.items():
        ids={int(t) for t in re.findall(r"crewWem(\d+)", re.search(r"fx"+tag+r"\[\]=\{([^}]+)",table).group(1))}
        assert ids==set(lookup_event("Play_"+suffix)), tag
        assert all((assets/"pirate"/f"crewWem{mid}.wav").stat().st_size>44 for mid in ids)
        crew.update(ids)
    lines.append(f"The additional {len(crew)} crew and plant clips match all 15 source event paths.")
    lines.extend(["", "This checks source data and clip lengths. It does not measure Android display timing, contact positions, audio latency or the final mix.", ""])
    return "\n".join(lines)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("obb", type=Path)
    parser.add_argument("assets", type=Path)
    parser.add_argument("--report", type=Path)
    args = parser.parse_args()
    if not __debug__:
        parser.error("Run without -O to enable comparisons")
    report = verify(args.obb, args.assets)
    if args.report:
        args.report.write_text(report, encoding="utf-8")
    else:
        print(report)
