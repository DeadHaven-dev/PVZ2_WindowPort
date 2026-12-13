"""Build the 1.6 world navigation from the supplied scene graphs, PAMs and Wwise data."""
import io
import json
import math
import re
import struct
import subprocess
import sys
import wave
from pathlib import Path

import numpy as np
from PIL import Image
from animation import Animation
from import_assets import ResourceBundle, ManifestReader
from soundbank import media


class WorldImport:
    def __init__(self, package, folder):
        self.bundle = ResourceBundle(package)
        self.folder = folder.resolve()
        self.folder.mkdir(parents=True, exist_ok=True)
        manifest = self.read("__MANIFESTGROUP__", r"PROPERTIES\RESOURCES.RTON")
        self.groups = {g["id"]: g for g in manifest["groups"]}
        strings = bytes(self.bundle.file("Credits_ENUS", r"LOCALES\EN-US\PROPERTIES\LAWNSTRINGS.TXT")).decode("utf-16")
        self.lines = {k: v.strip() for k, v in re.findall(r"^\[([^\]]+)\]\s*\n([^\[]*)", strings, re.M)}
        self.rc = []
        self.header = ["#pragma once", "namespace gameData {"]
        self.pams = {}

    def read(self, group, path):
        return ManifestReader(self.bundle.file(group, path)).read()

    def embed(self, name, suffix, data):
        path = self.folder / (name + suffix)
        if isinstance(data, Image.Image):
            data.save(path, compress_level=2)
        else:
            path.write_bytes(data)
        rid = 2000 + len(self.rc)
        self.rc.append(f'{rid} RCDATA "{path.as_posix()}"')
        self.header.append(f"constexpr int {name} = {rid};")
        return name

    def sprites(self, group, resolution=768):
        name = group + "_" + str(resolution)
        resources = self.groups[name]["resources"]
        parents = {r["id"]: r for r in resources if r.get("atlas")}
        atlases, result = {}, {}
        for r in resources:
            key = r.get("parent")
            if key not in parents:
                # Pirate island 10 ships as a loose PTX rather than a packed atlas.
                if not r.get("atlas") and r["id"].startswith("IMAGE_"):
                    path = "\\".join(r["path"]).upper() + ".PTX"
                    if path in self.bundle.entries(name):
                        result[r["id"]] = self.bundle.atlas(name, path)
                continue
            if key not in atlases:
                filename = "\\".join(parents[key]["path"]).upper() + ".PTX"
                atlases[key] = self.bundle.atlas(name, filename)
            x, y, w, h = (r[k] for k in ("ax", "ay", "aw", "ah"))
            result[r["id"]] = atlases[key].crop((x, y, x+w, y+h))
        return result

    def pam(self, group, name):
        key = group + "_Common", name
        if key not in self.pams:
            g = key[0]
            path = next(k for k in self.bundle.entries(g) if k.split("\\")[-1] == name + ".PAM")
            self.pams[key] = Animation(self.bundle.file(g, path))
        return self.pams[key]

    def audio(self, decoder):
        # Follow the play actions in GLOBAL_DATA. Never choose a WEM from its length.
        # Skip mixer/parent references when walking child lists.
        bank = bytes(self.bundle.file("WiseAlwaysLoaded", r"SOUNDBANKS\GLOBAL_DATA.BNK"))
        pos = bank.index(b"HIRC") + 8
        count, = struct.unpack_from("<I", bank, pos)
        pos += 4
        nodes = {}
        for _ in range(count):
            kind, size, uid = struct.unpack_from("<BII", bank, pos)
            nodes[uid] = kind, bank[pos+9:pos+5+size]
            pos += size + 5

        def event_id(event):
            uid = 2166136261
            for c in event.lower().encode():
                uid = ((uid * 16777619) & 0xffffffff) ^ c
            return uid

        def verify(event, wem, route):
            uid = event_id(event)
            for child in route:
                if struct.pack("<I", child) not in nodes[uid][1]:
                    raise ValueError("Broken Wwise route: " + event)
                uid = child
            if struct.pack("<I", wem) not in nodes[uid][1]:
                raise ValueError("Wrong WEM for " + event)

        # Match the actual Set_Switch_Music_* action IDs to the MainPath
        # decision trees, including the empty one-second tutorial win segment.
        for name, tutorial, egypt in (("GameStart",353528363,489177086), ("HugeWave",353528363,651831694),
                                      ("FinalWave",353528363,718971069), ("WinGame",424000359,95255213),
                                      ("LoseGame",1066678008,648109421)):
            event = nodes[event_id("Set_Switch_Music_"+name)][1]
            values = [v[-4:] for uid,(t,v) in nodes.items() if t==3 and v[:2]==b"\x01\x19"
                      and struct.pack("<I",uid) in event]
            value, = values
            for tree, target in ((721676136, tutorial),(532479553, egypt)):
                if value + struct.pack("<I",target) not in nodes[tree][1]:
                    raise ValueError("Unexpected music switch: "+name)
        clips = media(self.bundle.file("WiseAlwaysLoaded", r"SOUNDBANKS\UI_ALWAYS_LOADED.BNK"))
        clips.update(media(self.bundle.file("Music_MainPath_Egypt", r"SOUNDBANKS\EGYPT_MUSIC.BNK")))
        streams = self.bundle.entries("StreamingWave")
        symbols = []
        def recording(name, wem):
            path = f"STREAMINGWAVES\\{wem}.WEM"
            src, dest = self.folder / f"{name}.wem", self.folder / f"{name}.wav"
            src.write_bytes(self.bundle.file("StreamingWave", path) if path in streams else clips[wem])
            subprocess.run([decoder, "-i", "-o", str(dest), str(src)], check=True, stdout=subprocess.DEVNULL)
            with wave.open(str(dest), "rb") as pcm:
                if pcm.getsampwidth() != 2 or not pcm.getnframes():
                    raise ValueError(name)
            return dest.read_bytes()
        for name, event, wem, route in MAP_AUDIO:
            verify(event, wem, route)
            symbols.append(self.embed(name, ".wav", recording(name, wem)))

        # Playlist entries are counted in audio samples, independently of rendering.
        # Each exit cue trims the reverb tail before the next loop starts.
        def playlist(symbol, branch, entries):
            output = io.BytesIO()
            with wave.open(output,"wb") as dst:
                dst.setparams((2, 2, 44100, 0, "NONE", "not compressed"))
                for segment, track, wem, repeats in entries:
                    verify("Play_Music_World", wem, [561445794,144683016,1001223404,532479553,branch,segment,track])
                    obj = nodes[segment][1]
                    marker = obj.index(struct.pack("<I",0x5bbbd648))
                    seconds = struct.unpack_from("<d",obj,marker+4)[0]/1000
                    with wave.open(io.BytesIO(recording("segment"+str(wem),wem)), "rb") as wav:
                        rate = wav.getframerate()
                        raw = np.frombuffer(wav.readframes(wav.getnframes()), "<i2").reshape(-1,wav.getnchannels())
                        times = np.arange(round(seconds*44100))*(rate/44100)
                        channels = [np.interp(times,np.arange(len(raw)),raw[:,i%wav.getnchannels()]) for i in range(2)]
                        dst.writeframes(np.column_stack(channels).astype("<i2").tobytes()*repeats)
            symbols.append(self.embed(symbol, ".wav", output.getvalue()))
        playlist("egyptSelectLoop",518081901,[(807074104,335132105,245444516,3),(361103847, self.track_id(nodes,361103847),731514467,1)])
        playlist("egyptHugeLoop",651831694,[(245025995,6654265,136220636,1),(677737164,708802107,994741144,1)])
        playlist("egyptFinalLoop",718971069,[(348546213,505699271,167426931,1),(501784084,1031345717,561453432,1)])
        self.header.append("constexpr int worldAudio[] = {" + ", ".join(symbols) + "};")

    @staticmethod
    def track_id(nodes, segment):
        uid, = [i for i,(t,_) in nodes.items() if t==11 and struct.pack("<I",i) in nodes[segment][1]]
        return uid

    def scene(self, w, world):
        group = "WorldPackages_" + w
        data = self.read(group, next(iter(self.bundle.entries(group))))["objects"][0]["objdata"]
        group = "WorldMap_" + w.title()
        art = self.sprites(group)
        special = self.sprites(group + "_NonPVR")
        actors = self.common | special
        prefix = world["WorldResources"]["ImagePrefix"]
        rect = data["m_boundingRect"]
        left, top, width, height = (rect[k] for k in ("mX", "mY", "mWidth", "mHeight"))
        image = Image.new("RGBA", (width, height))

        def xy(p):
            return round(p["m_position"]["x"]-left), round(p["m_position"]["y"]-top)

        def stamp(im, x, y, anchor=.5):
            image.alpha_composite(im, (x-im.width//2, y-round(im.height*anchor)))

        # Island origins are top centre, event origins are on the ground.
        # Animation indices follow the last numbered island, even in the pirate
        # package where animated water is stored among the static map pieces.
        last = max(int(k.split("_ISLAND")[-1]) for k in art if "_ISLAND" in k)
        animations, effects = {}, []
        def scenery(p):
            which = p["m_imageID"]-last+1
            if which not in animations:
                key = "ANIM_"+w.upper()+str(which)+(" " if w == "egypt" else "")
                a = self.pam(group+"_NonPVR", key)
                clip, frames, _ = a.clip("idle", actors, 0, registration=(.64,200,200))
                name = self.embed(w+"Ambient"+str(which), ".clip", clip)
                delay = world["WorldResources"]["AnimationDelays"][which-1]["TimeMax"]
                animations[which] = name, frames/a.fps, delay
            name, seconds, delay = animations[which]
            x, y = xy(p)
            effects.append(f"{{{x},{y},{name},{seconds},{delay}}}")
        for p in sorted(data["m_mapPieces"], key=lambda p: (p["m_drawLayer"], p["m_position"]["y"])):
            index = p["m_imageID"]+1
            tile = art.get(prefix + "_ISLAND" + str(index))
            if tile is None:
                scenery(p)
                continue
            if p["m_isArtFlipped"]:
                tile = tile.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
            if p["m_rotationAngle"]:
                tile = tile.rotate(-p["m_rotationAngle"], Image.Resampling.BICUBIC, expand=True)
            stamp(tile, *xy(p), 0)

        events = data["m_eventList"]
        nodes = {p["m_name"]: p for p in events if p["m_name"]}
        paths = "IMAGE_WORLDMAP_PATH_" + w.upper() + "_"
        if w=="pirate":
            forkGate=nodes["pirate_keygate_chal_minigame"]
            reward=nodes["pirate_rewardupgrade_minigame_challenge_reward"]
            assert reward["m_dataString"]=="sunshovel_lvl1"
            side="left" if forkGate["m_isArtFlipped"] else "right"
            gate=self.pam(group+"_NonPVR","GATE_PIRATE")
            _,_,reg=gate.clip("gate_"+side+"_locked",actors,110)
            for action in ("locked","unlocked"):
                clip=gate.clip("gate_"+side+"_"+action,actors,110,registration=reg)[0]
                self.embed("seaGate"+action.title(),".clip",clip)
            self.embed("seaFlag",".png",self.common["IMAGE_WORLDMAP_KEYGATE_FLAG"])
        if w == "egypt":
            self.embed("mapGrassLight", ".png", special[paths+"GRASS_LIGHT"])
            self.embed("mapGrassDark", ".png", special[paths+"GRASS_DARK"])
        if w == "egypt":
            # Preserve intermediate plant rewards and forks when tracing the main path.
            # Side paths follow parent links, including reward nodes and forks.
            branches=["chal_0","chal_protect","chal_preset","chal_minigame","chal_laststand"]
            gates=[nodes["egypt_keygate_"+suffix] for suffix in branches]
            sideNames=["egyptchallenge0_1"]+["egypt_challenge_"+mode+"_"+letter for mode in ("protect","preset","minigame","laststand") for letter in "abc"]
            def branch(p):
                while p:
                    if p in gates:return gates.index(p)
                    p=nodes.get(p["m_parentEvent"])
                return -1
            self.header.append("constexpr int gateCosts[]={"+",".join(str(p["m_cost"]) for p in gates)+"};")
            self.header.append("constexpr bool leftGates[]={"+",".join(str(int(p["m_isArtFlipped"])) for p in gates)+"};")
            gate=self.pam(group+"_NonPVR","GATE_EGYPT")
            for side in ("right","left"):
                _,_,reg=gate.clip("gate_"+side+"_locked",actors,110)
                for suffix in ("locked","animation","unlocked"):
                    name="gate"+side.title()+suffix.title()
                    clip,total,_=gate.clip("gate_"+side+"_"+suffix,actors,110,registration=reg)
                    self.embed(name,".clip",clip)
                    self.header.append(f"constexpr double {name}Duration={total/gate.fps};")
            self.embed("emptyStar",".png",self.common["IMAGE_WORLDMAP_COMMON_STAR_EMPTY"])
            self.embed("earnedStar",".png",self.common["IMAGE_WORLDMAP_COMMON_STAR"])
            self.embed("starPickup",".png",self.sprites("LevelCommon")["IMAGE_ENDLEVEL_STAR_PICKUP"])
            self.embed("sproutPop",".clip",self.pam("WorldMap","SPROUT_POP").clip("animation",self.common,112)[0])
            self.header.append("struct Trail { int first, count; };")
            points,trails=[],[]
            for day in range(2,12):
                node=next(p for p in events if p["m_displayText"]==str(day))
                chain=[xy(node)]
                while node["m_displayText"]!=str(day-1):
                    node=nodes[node["m_parentEvent"]]
                    chain.append(xy(node))
                chain.reverse()
                start=len(points)
                for (x0,y0),(x,y) in zip(chain,chain[1:]):
                    steps=max(1,round(math.hypot(x-x0,y-y0)/39))
                    for i in range(steps):
                        points.append(f"{{{x0+round((x-x0)*i/steps)},{y0+round((y-y0)*i/steps)}}}")
                points.append(f"{{{x},{y}}}")
                trails.append(f"{{{start},{len(points)-start}}}")
            self.header.append("constexpr int road[][2]={"+",".join(points)+"};")
            self.header.append("constexpr Trail trails[]={"+",".join(trails)+"};")
        for p in events:
            if not p["m_parentEvent"] or p["m_parentEvent"] not in nodes:
                continue
            x, y = xy(p)
            x0, y0 = xy(nodes[p["m_parentEvent"]])
            dx, dy = x-x0, y-y0
            steps = max(1, round(math.hypot(dx, dy)/39))
            if w == "egypt" and p["m_displayText"] == "2":
                tiles = [f"{{{x0+round(dx*i/steps)}, {y0+round(dy*i/steps)}}}" for i in range(steps+1)]
                self.header.append("constexpr int firstPath[][2] = {" + ", ".join(tiles) + "};")
            for i in range(steps+1):
                if p["m_isChallengeType"]:
                    style = "LOCKED"
                else:
                    style = "EMPTY_UL_DR" if dx*dy >= 0 else "EMPTY_UR_DL"
                stamp(special[paths+style], x0+round(dx*i/steps), y0+round(dy*i/steps))
        records = []
        for p in sorted(events, key=lambda v: xy(v)[1]):
            x, y = xy(p)
            kind, key = p["m_eventType"], p["m_dataString"]
            value, cost = int(p["m_displayText"] or 0), p["m_cost"]
            label, item = "", "0"
            fork=branch(p) if w=="egypt" else -1
            stage=15+sideNames.index(key) if fork>=0 and key in sideNames else 0
            if w=="pirate":
                if p in (forkGate,reward):
                    fork,cost=5,0
                elif key.startswith("pirate_challenge_minigame_"):
                    fork,stage=5,39+"abc".index(key[-1])
            if kind == "doodad":
                scenery(p)
                continue
            if kind == "path_node":
                continue
            if kind == "level":
                if "danger" in key:
                    label = "Challenge Zone"
                    danger = self.pam(group+"_NonPVR", "DANGER_NODE_"+w.upper())
                    if w == "egypt":
                        assert p["m_unlockedFrom"]=="egypt_level_11" and p["m_eventId"]==34
                        stage=28
                        label=self.lines["EGYPT_DANGER_ROOM_NAME"]
                        _,_,reg=danger.clip("locked_idle",actors,100)
                        for action,suffix in (("locked_idle","Shut"),("unlocked_animation","Reveal"),("unlocked_idle","Open")):
                            clip,count,_=danger.clip(action,actors,100,registration=reg)
                            self.embed("pyramid"+suffix,".clip",clip)
                            self.header.append(f"constexpr double pyramid{suffix}Time={count/danger.fps};")
                    elif w != "pirate":  # Pirate locked_idle is an intentionally empty frame.
                        stamp(danger.clip("locked_idle", actors, 100, still=True), x, y, .8)
                    else:
                        stamp(special["IMAGE_WORLDMAP_DANGER_LEVEL_PIRATE"], x, y, .8)
                else:
                    if not value:
                        label = self.lines[key.upper()+"_NAME"] if w=="pirate" and stage else "Challenge"
                    # Animated day nodes are composed above the scrolling terrain.
                    if not stage and (w != "egypt" or value not in range(1,12)):
                        stamp(self.locked, x, y, .8)
            elif kind == "star_gate":
                side = "left" if p["m_isArtFlipped"] else "right"
                gate = self.pam("WorldMap", "STARGATE")
                start = p["m_name"].endswith("_start")
                if not ((w=="egypt" and not start) or (w=="pirate" and start)):
                    stamp(gate.clip(("open_" if start and w == "egypt" else "locked_") + side,
                                    actors, 167, still=True), x, y, .84)
                label = "Star Gate"
                value = -1 if start else 1
            elif kind == "key_gate":
                side = "left" if p["m_isArtFlipped"] else "right"
                gate = self.pam(group+"_NonPVR", "GATE_"+w.upper())
                if fork<0:stamp(gate.clip("gate_"+side+"_locked", actors, 110, still=True), x, y, .74)
                label = "Key Gate"
            elif kind in ("plant", "plantbox"):
                token = {"kernelpult":"KERNALPULT", "twinsunflower":"SUNFLOWER_TWIN",
                         "cherry_bomb":"CHERRYBOMB"}.get(key, key.upper())
                packet = self.packets["IMAGE_UI_PACKETS_" + token]
                item = self.embed("worldSeed"+w+token, ".png", packet)
                label = self.lines.get(key.upper(), self.lines.get(token, key.title()))
                if fork<0 and (w!="egypt" or key not in ("cabbagepult","iceburg","bonkchoy","repeater")):
                    stamp(self.sprout, x, y, .8)
                elif key=="cabbagepult":
                    self.embed("cabbageSprout", ".png",self.sprout)
            elif kind == "upgrade":
                label = {"starting_sun_lvl1":"Starting Sun", "pf_slots_lvl1":"Plant Food Slot",
                         "sunshovel_lvl1":"Shovel Bonus", "sunshovel_lvl2":"Shovel Bonus",
                         "7_slots":"Seed Slot", "pf_refresh":"Plant Food Boost",
                         "wallnut_firstaid":"Wall-nut First Aid"}[key]
                if fork<0:stamp(self.common["IMAGE_WORLDMAP_KEYGATE_FLAG"], x, y, .85)
            else:
                raise ValueError(kind)
            records.append(f"{{{x},{y},NodeKind::{kind},{value},{cost},{item},{wide(label)},{fork},{stage}}}")
        self.header.append(f"constexpr Scenery {w}Decor[] = {{\n" + ",\n".join(effects) + "};")
        self.header.append(f"constexpr MapNode {w}Nodes[] = {{\n" + ",\n".join(records) + "};")
        self.embed(w+"Terrain", ".png", image)
        return next(p["m_cost"] for p in events if p["m_name"].endswith("_stargate_exit"))

    def build(self, decoder):
        self.audio(decoder)
        self.common = self.sprites("WorldMap")
        self.packets = self.sprites("UIImages")
        self.embed("upgradeFlag",".png",self.common["IMAGE_WORLDMAP_KEYGATE_FLAG"])
        level = self.pam("WorldMap", "LEVEL_NODE")
        self.locked = level.clip("locked_idle", self.common, 77, still=True)
        self.sprout = self.pam("WorldMap", "SPROUT").clip("idle", self.common, 51, still=True)
        arrow = self.pam("WorldMap", "MAP_NODE_ARROW")
        self.embed("nodeArrow", ".clip", arrow.clip("idle", self.common, 107)[0])
        # Scale every pose around the same point on the base. The light column
        # extends much higher than the pedestal and must not shrink the node.
        for name, label in (("nodeLocked", "locked_idle"), ("nodeOpening", "locked_animation"),
                            ("nodeLight", "unlocked"), ("nodeWin", "unlocked_animation"),
                            ("nodeFinished", "finished")):
            clip, frames, _ = level.clip(label, self.common, 0, registration=(.6, 195, 200))
            self.embed(name, ".clip", clip)
            self.header.append(f"constexpr double {name}Duration = {frames / level.fps};")
        icons = self.sprites("NPC_WorldMapIcons",1536)
        for who in ("dave", "winnie"):
            self.embed(who+"MapIcon", ".png", self.pam("NPC_WorldMapIcons", "DAVEWINNIE_NARRATIONICONS")
                       .clip(who, icons, 262, still=True))
        hud = self.sprites("UI_WorldMap")
        for key in ("MENU", "MENU_DOWN", "STAR", "STAR_BANK", "ICON_KEY_EGYPT", "ICON_KEY_PIRATE",
                    "ICON_KEY_COWBOY", "KEY_BANK", "COIN", "COIN_BANK_MAP", "TOP_BAR_FADE",
                    "NAVBAR_LEFT", "NAVBAR_MID", "NAVBAR_RIGHT", "WORLDNAV_BUTTON", "WORLDNAV_BUTTON_DOWN",
                    "WORLD_SELECTED", "ZOOM_IN", "ZOOM_IN_DOWN", "ZOOM_OUT", "ZOOM_OUT_DOWN"):
            self.embed("map"+key.title().replace("_", ""), ".png", hud["IMAGE_UI_HUD_WORLDMAP_"+key])
        universe = self.sprites("UI_Universe")
        preview = self.sprites("UI_WorldPreview")
        # The two ends of the first crossing share the same artwork. The
        # original locked pose sets the ground anchor for every later pose.
        gate=self.pam("WorldMap","STARGATE")
        for side in ("left","right"):
            _,_,reg=gate.clip("locked_"+side,self.common,167)
            for suffix in ("inactive","activated","locked","locked_alt","locked_alt2","unlock","open_start","open"):
                action="open_"+side+"_start" if suffix=="open_start" else suffix.replace("locked_", "locked_"+side+"_") if "_alt" in suffix else suffix+"_"+side
                name="portal"+side.title()+suffix.title().replace("_","")
                clip,total,_=gate.clip(action,self.common,167,registration=reg)
                self.embed(name,".clip",clip)
                self.header.append(f"constexpr double {name}Duration={total/gate.fps};")
        self.embed("pirateAvailable",".png",hud["IMAGE_UI_HUD_WORLDMAP_WORLD_PIRATE"])
        self.embed("previewStar",".png",preview["IMAGE_UI_WORLD_PREVIEW_STAR"])
        self.header.append('constexpr const wchar_t* unlockLabel=L"'+self.lines["WORLD_PREVIEW_STAR_UNLOCK"]+'";')
        self.header.append('constexpr const wchar_t* balanceLabel=L"'+self.lines["WORLD_PREVIEW_STAR_BALANCE"].split("%")[0]+'";')
        for key in ("CLOSE_BTN", "CLOSE_DOWN", "LOCK_LARGE", "DIALOGTEXTURE"):
            self.embed("world"+key.title().replace("_", ""), ".png", preview["IMAGE_UI_WORLD_PREVIEW_"+key])
        # Expand the original nine-slice frame at import so the renderer can
        # composite one cached image without stretching the corners.
        border = preview["IMAGE_UI_WORLD_PREVIEW_DIALOGBORDER"]
        frame = Image.new("RGBA", (696, 606))
        src, xs, ys = (0, 51, 72, 123), (0, 51, 645, 696), (0, 51, 555, 606)
        for i in range(3):
            for j in range(3):
                if i != 1 or j != 1:
                    part = border.crop((src[i], src[j], src[i+1], src[j+1]))
                    part = part.resize((xs[i+1]-xs[i], ys[j+1]-ys[j]), Image.Resampling.BILINEAR)
                    frame.paste(part, (xs[i], ys[j]))
        self.embed("worldDialogborder", ".png", frame)
        sky = self.sprites("SpaceSpiral")
        dust = sky["IMAGE_SPACE_SPIRAL_SPACE_DUST"].resize((1920, 1080), Image.Resampling.BICUBIC)
        # Layer the original nebula and corner gradient on the universe's dark base.
        space = Image.new("RGBA", dust.size, (19, 11, 59, 255))
        space.alpha_composite(dust)
        glow = sky["IMAGE_SPACE_SPIRAL_SPACE_GRADIENT"].resize((960, 960), Image.Resampling.BILINEAR)
        glow.putalpha(glow.getchannel("A").point(lambda x: x//3))
        space.alpha_composite(glow, (0, 0))
        self.embed("worldSpace", ".png", space)
        self.header += [
            "enum class NodeKind { level, star_gate, key_gate, plant, plantbox, upgrade };",
            "struct Scenery {int x,y,clip; double seconds,delay;};",
            "struct MapNode {int x,y; NodeKind kind; int value,cost,art; const wchar_t* label; int branch,sideStage;};",
            "struct WorldInfo {const wchar_t *name,*description,*locked; int stars,cost,icon,art,preview,terrain;"
            " const MapNode* nodes; int count; const Scenery* decor; int effects;};"]
        worlds = self.read("Packages", r"PACKAGES\WORLDMAPLIST.RTON")["objects"][0]["objdata"]["MapList"]
        records, cost = [], 0
        for world in worlds:
            if world["Hidden"] or world["Disabled"]:
                continue
            w = world["MapName"]
            upper = w.upper()
            print("Building", w, flush=True)
            name = self.lines["WORLD_NAME_"+upper]
            desc = self.lines.get("WORLD_PREVIEW_DESCRIPTION_"+upper, "")
            locked = self.lines.get("WORLD_PREVIEW_LOCKED_"+upper, "")
            self.embed(w+"Icon", ".png", hud["IMAGE_UI_HUD_WORLDMAP_WORLD_"+upper+("_UNAVAILABLE" if records else "")])
            self.embed(w+"World", ".png", universe["IMAGE_UI_UNIVERSE_WORLDS_"+upper])
            pic = "0"
            if records:
                pic = self.embed(w+"Preview", ".png", preview["IMAGE_UI_WORLD_PREVIEW_WORLD_PREVIEW_"+upper])
            if not world["ComingSoon"]:
                new_cost = self.scene(w, world)
                terrain = f"{w}Terrain,{w}Nodes,int(sizeof({w}Nodes)/sizeof(MapNode))"
                terrain += f",{w}Decor,int(sizeof({w}Decor)/sizeof(Scenery))"
            else:
                terrain = "0,nullptr,0,nullptr,0"
                new_cost = 0
            records.append(f"{{{wide(name)},{wide(desc)},{wide(locked)},{world['TotalStars']},{cost},"
                           f"{w}Icon,{w}World,{pic},{terrain}}}")
            cost = new_cost
        assert len(records) == 4
        self.header.append("constexpr WorldInfo worlds[] = {\n" + ",\n".join(records) + "};")
        intro = [re.sub(r"\{[^}]*\}", "", self.lines[f"NARRATIVE_EGYPT_WORLDMAP_INTRO_{i}"]) for i in range(1,7)]
        self.header.append("constexpr const wchar_t* mapIntro[] = {" + ", ".join(map(wide, intro)) + "};")
        self.header.append("}")
        (self.folder/"worlds.rc").write_text("\n".join(self.rc)+"\n", encoding="utf-8")
        (self.folder/"world_data.h").write_text("\n".join(self.header)+"\n", encoding="utf-8")


def wide(s):
    return "L" + json.dumps(s)


MAP_AUDIO = [
    ("egyptLoss", "Play_Music_World", 275095742, [561445794,144683016,1001223404,532479553,648109421,607291922]),
    ("optionPress", "Play_UI_Button_Settings_Press", 761412859, [430136620,789679793,7542800]),
    ("optionRelease", "Play_UI_Button_Settings_Release", 255972542, [956545631,1901795,520444245]),
    ("optionBack", "Play_UI_Button_Settings_Tab_Back_Release", 688706518, [566274748,311119910,335631225]),
    ("optionTabPress", "Play_UI_Button_Settings_Tab_Press", 48388826, [43890068,745081871,408849746]),
    ("optionTabRelease", "Play_UI_Button_Settings_Tab_Release", 74198213, [555942547,545752928,992873845]),
    ("rockPress", "Play_UI_Menu_Button_LetsRock_Press", 858086060, [305201513,310949182,815378607]),
    ("rockRelease", "Play_UI_Menu_Button_LetsRock_Release", 776528417, [50290270,765672447,151330741]),
    ("mapMusic", "Play_Amb_WorldMap_Space_BG_LP", 1069598695, [489797428, 1001086787, 936763576, 534689910]),
    ("spaceLoop", "Play_Amb_WorldMap_Space_BG_LP", 961217047, [5815673, 283789779, 1026836452]),
    ("mapMenuPress", "Play_UI_Map_Select_Menu_Press", 356931941, [78944244, 716015048, 523533685]),
    ("mapMenuRelease", "Play_UI_Map_Select_Menu_Release", 266862319, [449162239, 276872033, 400420450]),
    ("universePress", "Play_UI_Map_Select_Universe_Press", 910060439, [828250720, 916799330, 723576846]),
    ("universeRelease", "Play_UI_Map_Select_Universe_Release", 826181510, [35255396, 1046109644, 858344642]),
    ("zoomPress", "Play_UI_Map_Select_Zoom_Press", 862086645, [794286664, 1060045042, 890202878]),
    ("zoomRelease", "Play_UI_Map_Select_Zoom_Release", 309983246, [391568078, 389681372, 862743760]),
    ("blueReveal", "Play_UI_Map_Blue_Node_Reveal", 772797642, [550449260, 511600697, 164343748]),
    ("pathLawn", "Play_UI_Map_Lawn_Start", 875337453, [125038361, 916798338, 1042531403]),
    ("mapDissolve", "Play_UI_Map_Screen_Dissolve", 160885923, [466956129, 565091610, 737354779]),
    ("gateEffect", "Play_UI_Map_Stargate", 755445309, [466784962, 370991050, 457871556]),
    ("gateMusic", "Play_UI_Map_Stargate", 105407100, [471946696, 701240588, 225582297]),
    ("gateDeny", "Play_UI_Menu_Stargate_Deny", 306070708, [26370514, 789006721, 401288095]),
    ("mapPrize1", "Play_UI_Map_PopUp_Reward", 627041486, [9538123, 642508983, 518685653]),
    ("mapPrize2", "Play_UI_Map_PopUp_Reward", 293806368, [9538123, 642508983, 627950843]),
    ("mapPrize3", "Play_UI_Map_PopUp_Reward", 91500463, [9538123, 642508983, 737837079]),
]

if __name__ == "__main__":
    WorldImport(Path(sys.argv[1]), Path(sys.argv[2])).build(sys.argv[3])

