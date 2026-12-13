"""Read the subset of PopCap's Android formats used by the Windows prototype."""
import argparse
import io
import struct
import zipfile
import zlib
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw
from animation import Animation, WALKER_CONTACT


def u32(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


class ResourceBundle:
    def __init__(self, path):
        self.data = path.read_bytes()
        data = self.data
        if data[:4] != b"1bsr" or u32(data, 4) != 4:
            raise ValueError("Expected a little-endian Resource Stream Bundle v4")
        self.packets = {}
        start, stride = u32(data, 0x2c), u32(data, 0x30)
        for index in range(u32(data, 0x28)):
            offset = start + index * stride
            name = data[offset:offset + 128].split(b"\0", 1)[0].decode("ascii")
            self.packets[name] = struct.unpack_from("<19I", data, offset + 128)
        start, stride = u32(data, 0x58), u32(data, 0x5c)
        self.textures = [struct.unpack_from("<4I", data, start + i * stride)
                         for i in range(u32(data, 0x54))]

    def packet(self, name):
        offset, size, *_ = self.packets[name]
        data = memoryview(self.data)[offset:offset + size]
        if len(data) != size or data[:4] != b"pgsr":
            raise ValueError(f"Bad packet {name}")
        return data

    def section(self, name, texture=False):
        packet = self.packet(name)
        start, stored, length = struct.unpack_from("<3I", packet, 40 if texture else 24)
        if start + stored > len(packet) or length > 128 * 1024**2:
            raise ValueError(f"Invalid section in {name}")
        data = packet[start:start + stored]
        flag = 1 if texture else 2
        if stored and u32(packet, 16) & flag:
            decoder = zlib.decompressobj()
            data = decoder.decompress(data, length + 1)
            if not decoder.eof:
                raise ValueError(f"Invalid zlib stream in {name}")
        if len(data) != length:
            raise ValueError(f"Unexpected section length in {name}")
        return data

    def entries(self, name):
        packet = self.packet(name)
        size, start = struct.unpack_from("<II", packet, 72)
        words = struct.unpack_from(f"<{size // 4}I", packet, start)
        # Each nonzero upper 24 bits points to a later branch with this prefix.
        branches = {}
        i = 0
        entries = {}
        while i < len(words):
            prefix = branches.pop(i, "")
            while True:
                word = words[i]
                i += 1
                if word >> 8:
                    branches[word >> 8] = prefix
                char = word & 255
                if not char:
                    break
                prefix += chr(char)
            kind, offset, length = words[i:i + 3]
            i += 3
            atlas = None
            if kind == 1:
                atlas = words[i]
                i += 5
            elif kind:
                raise ValueError(f"Unknown resource type in {name}")
            entries[prefix] = (offset, length, atlas)
        return entries

    def file(self, packet_name, path):
        offset, length, atlas = self.entries(packet_name)[path]
        data = self.section(packet_name, atlas is not None)
        if offset + length > len(data):
            raise ValueError(f"Resource exceeds packet bounds: {path}")
        return data[offset:offset + length]

    def atlas(self, packet_name, entry_name):
        offset, length, index = self.entries(packet_name)[entry_name]
        width, height, _, fmt = self.textures[self.packets[packet_name][-1] + index]
        texture = self.section(packet_name, True)[offset:offset + length]
        if fmt == 0:
            return Image.frombytes("RGBA", (width, height), bytes(texture))
        if fmt != 147:
            raise ValueError(f"Unknown texture format {fmt}")
        return decode_etc1_alpha(texture, width, height)


class ManifestReader:
    """Read the RTON v1 scalar, object and array types used in the resource manifest."""
    def __init__(self, data):
        self.stream = io.BytesIO(data)
        self.strings = []
        self.unicode_strings = []

    def byte(self):
        return self.stream.read(1)[0]

    def uint(self):
        value = 0
        for shift in range(0, 70, 7):
            byte = self.byte()
            value |= (byte & 127) << shift
            if byte < 128:
                return value
        raise ValueError("Invalid RTON integer")

    def object(self):
        result = {}
        while (tag := self.byte()) != 0xff:
            key = self.value(tag)
            result[key] = self.value(self.byte())
        return result

    def value(self, tag):
        if tag in (0, 1):
            return bool(tag)
        if tag in (0x24, 0x28, 0x44, 0x48):
            return self.uint()
        if tag in (0x25, 0x45):
            n = self.uint()
            return (n >> 1) ^ -(n & 1)
        if tag in (0x21, 0x23, 0x27, 0x41, 0x43, 0x47):
            return 0
        fixed = {0x20: "<i", 0x22: "<f", 0x26: "<I", 0x40: "<q", 0x42: "<d", 0x46: "<Q"}
        if tag in fixed:
            fmt = fixed[tag]
            return struct.unpack(fmt, self.stream.read(struct.calcsize(fmt)))[0]
        if tag in (0x81, 0x82, 0x90, 0x92):
            if tag in (0x82, 0x92):
                self.uint()
            string = self.stream.read(self.uint()).decode("utf8")
            if tag == 0x90:
                self.strings.append(string)
            if tag == 0x92:
                self.unicode_strings.append(string)
            return string
        if tag in (0x91, 0x93):
            table = self.strings if tag == 0x91 else self.unicode_strings
            return table[self.uint()]
        if tag == 0x84:
            return None
        if tag == 0x83 and self.byte() == 3:
            self.uint()
            owner = self.stream.read(self.uint()).decode("utf8")
            self.uint()
            name = self.stream.read(self.uint()).decode("utf8")
            return f"RTID({name}@{owner})"
        if tag == 0x85:
            return self.object()
        if tag == 0x86 and self.byte() == 0xfd:
            items = [self.value(self.byte()) for _ in range(self.uint())]
            if self.byte() != 0xfe:
                raise ValueError("Invalid RTON array terminator")
            return items
        raise ValueError(f"Unknown RTON tag {tag:#x} at {self.stream.tell()-1:#x}")

    def read(self):
        if self.stream.read(8) != b"RTON\1\0\0\0":
            raise ValueError("Expected RTON v1")
        obj = self.object()
        if self.stream.read(4) != b"DONE":
            raise ValueError("Missing RTON end marker")
        return obj


def decode_etc1_alpha(data, width, height):
    """Expand ETC1 blocks and the following eight-bit alpha plane to RGBA."""
    count = width * height
    if width % 4 or height % 4 or len(data) != count * 3 // 2:
        raise ValueError("Invalid ETC1+A8 texture dimensions")
    blocks = np.frombuffer(data[:count // 2], dtype=np.uint8).reshape(-1, 8)
    rgb = blocks[:, :3].astype(np.int16)
    flags = blocks[:, 3]
    diff = (flags & 2) != 0
    base1 = (rgb >> 4) * 17
    base2 = (rgb & 15) * 17
    level = rgb[diff] >> 3
    delta = ((rgb[diff] & 7) ^ 4) - 4
    base1[diff] = (level << 3) | (level >> 2)
    level += delta
    base2[diff] = (level << 3) | (level >> 2)
    tables = np.array([[2,8], [5,17], [9,29], [13,42], [18,60], [24,80], [33,106], [47,183]], dtype=np.int16)
    indices = blocks[:, 4:].copy().view(">u4").ravel().astype(np.uint32)
    colors = np.empty((height // 4, 4, width // 4, 4, 4), dtype=np.uint8)
    for y in range(4):
        for x in range(4):
            second = np.where(flags & 1, y >= 2, x >= 2)
            table = np.where(second, (flags >> 2) & 7, flags >> 5)
            bit = x * 4 + y
            magnitude = tables[table, (indices >> bit) & 1]
            modifier = np.where((indices >> (bit + 16)) & 1, -magnitude, magnitude)
            color = np.where(second[:, None], base2, base1) + modifier[:, None]
            colors[:, y, :, x, :3] = np.clip(color, 0, 255).reshape(height // 4, width // 4, 3)
    rgba = colors.reshape(height, width, 4)
    rgba[:, :, 3] = np.frombuffer(data[count // 2:], dtype=np.uint8).reshape(height, width)
    return Image.fromarray(rgba)


import json
import re
from soundbank import import_audio


def import_game(apk, obb, target, decoder):
    target.mkdir(parents=True, exist_ok=True)
    bundle = ResourceBundle(obb)
    manifest = ManifestReader(bundle.file("__MANIFESTGROUP__", r"PROPERTIES\RESOURCES.RTON")).read()
    groups = {g["id"]: g for g in manifest["groups"] if g.get("res") in ("768","1536")}
    resources = []
    definitions = []

    def embed(symbol, name, data):
        path = target / name
        path.write_bytes(data)
        identifier = 101 + len(resources)
        resources.append(f'{identifier} RCDATA "{path.resolve().as_posix()}"')
        definitions.append(f"constexpr int {symbol} = {identifier};")

    def picture(symbol, image):
        buf = io.BytesIO()
        image.save(buf, "PNG")
        embed(symbol, symbol + ".png", buf.getvalue())

    def sprites(name, wanted=None):
        group = groups[name]
        parents = {r["id"]: r for r in group["resources"] if r.get("atlas")}
        atlases, result = {}, {}
        for r in group["resources"]:
            parent = r.get("parent")
            if parent not in parents or wanted is not None and r["id"] not in wanted:
                continue
            if parent not in atlases:
                entry = "\\".join(parents[parent]["path"]).upper() + ".PTX"
                atlases[parent] = bundle.atlas(name, entry)
            x, y, w, h = (r[key] for key in ("ax", "ay", "aw", "ah"))
            result[r["id"]] = atlases[parent].crop((x, y, x+w, y+h))
        return result

    # The APK's static activity initializer registers these display sizes.
    profiles = [("hvga",480,320), ("wvga",800,480), ("fwvga",854,480), ("qhd",960,540),
                ("wsvga",1024,600), ("10in",1200,800), ("wxga",1280,768),
                ("1080p",1920,1080), ("wqxga",2560,1600)]
    with zipfile.ZipFile(apk) as archive:
        for label, _, _ in profiles:
            name = "splash_" + label
            embed(name, name + ".jpg", archive.read("res/drawable/" + name + ".jpg"))
        with Image.open(io.BytesIO(archive.read("res/drawable-xxhdpi/pvz2_icon.png"))) as icon:
            icon.save(target / "pvz2.ico", sizes=[(16,16),(32,32),(48,48),(64,64),(128,128)])
        resources.append(f'1 ICON "{(target / "pvz2.ico").resolve().as_posix()}"')
    definitions.append("constexpr int splashProfiles[][3] = {" + ", ".join(
        f"{{{w},{h},splash_{label}}}" for label, w, h in profiles) + "};")

    for symbol,path in (("gameFont",r"PRIMEFONTS\FBUSV8C5EI.TTF"),("countdownFont",r"PRIMEFONTS\HOUSE OF TERROR.TTF"),
                        ("daveFont",r"PRIMEFONTS\BRIANNETOD.TTF"),("pennyFont",r"PRIMEFONTS\PICO12__.TTF")):
        embed(symbol,symbol+".ttf",bundle.file("LoadingFonts",path))
    title = "IMAGE_MAINMENU_BACKGROUND"
    title_sprites = sprites("MainMenu_Background_768", {title})
    picture("titleImage",title_sprites[title])
    front = "IMAGE_BACKGROUNDS_FRONTLAWN_"
    group = "DelayLoad_Background_FrontLawn_768"
    bg = front + "TEXTURE"
    textures = sprites(group, {bg,bg+"_LEFT",bg+"_RIGHT", *(front + f"ROW_{n:02}" for n in (1, 3, 5))})
    coords = {r["id"]: (r.get("x", 0), r.get("y", 0)) for r in groups[group]["resources"]}
    picture("lawnBare",textures[bg])
    picture("lawnLeft",textures[bg+"_LEFT"])
    picture("lawnRight",textures[bg+"_RIGHT"])
    for lanes in (1, 3, 5):
        sod = front + f"ROW_{lanes:02}"
        lawn = textures[bg].copy()
        offset = tuple((a-b)//2 for a, b in zip(coords[sod], coords[bg]))
        lawn.alpha_composite(textures[sod], dest=offset)
        picture(f"lawn{lanes}", lawn)
    for group, mapping in [
        ("DelayLoad_Background_Egypt_Compressed_768", {"IMAGE_BACKGROUNDS_EGYPT_TEXTURE":"egyptBase",
            "IMAGE_BACKGROUNDS_EGYPT_TEXTURE_LEFT":"egyptLeft","IMAGE_BACKGROUNDS_EGYPT_TEXTURE_RIGHT":"egyptRight"}),
        ("Credits_768", {"IMAGE_CREDITS_PVZ2_LOGO_CREDITS":"introLogo"}),
        ("LevelCommon_768", {"IMAGE_ENDLEVEL_MAPGADGET":"mapGadget"}),
        ("UI_GameOver_768", {"IMAGE_UI_GAMEOVER_FAIL_SCREEN_BRAIN_ONLY":"lostBrain"}),
        ("UIImages_768", {"IMAGE_UI_HUD_INGAME_COIN_BG":"hudCoinBack","IMAGE_UI_HUD_INGAME_COIN_BUY":"hudCoinAdd"}),
        ("AlwaysLoaded_768", {"IMAGE_DOWNARROW":"lessonArrow"}),
        ("NPC_Common_768", {"IMAGE_STORE_SPEECHBUBBLE2":"speechBubble"}),
        ("UI_SkipTutorial_768", {"IMAGE_UI_SKIPTUTORIAL_CHALKBOARD":"tutorialBoard"}),
        ("UI_GameCenter_768", {"IMAGE_UI_GAMECENTER_ANDROID_GOOGLE":"googleIcon","IMAGE_UI_GAMECENTER_ANDROID_GOOGLE_SELECT":"googleDown"}),
        ("UI_MainMenu_768", {"IMAGE_UI_MAINMENU_MM_SETTINGS":"settingsIcon","IMAGE_UI_MAINMENU_MM_POPCAP":"popcapIcon",
            "IMAGE_UI_MAINMENU_MM_MERCHANDISE":"merchIcon",
            "IMAGE_UI_MAINMENU_MM_PLAYERICON":"profileIcon", "IMAGE_UI_MAINMENU_MM_NAMEENTRY":"nameField",
            "IMAGE_UI_MAINMENU_MM_SETTINGS_TAB":"settingsTab", "IMAGE_UI_MAINMENU_CHECKBOX_ENABLED":"checkOn",
            "IMAGE_UI_MAINMENU_CHECKBOX_DISABLED":"checkOff", "IMAGE_UI_MAINMENU_BACK_BTN_NORMAL":"backArrow",
            "IMAGE_UI_MAINMENU_BACK_BTN_PRESSED":"backArrowDown"}),
        ("UI_Dialog_768", {"IMAGE_UI_GENERIC_"+key:symbol for key,symbol in [
            ("GREENBUTTON","buttonGreen"),("GREENBUTTON_DOWN","buttonGreenDown"),
            ("PURPLEBUTTON","buttonPurple"),("PURPLEBUTTON_DOWN","buttonPurpleDown"),
            ("BROWNBUTTON","buttonBrown")]}),
        ("UIImages_768", {"IMAGE_UI_PACKETS_"+k:v for k,v in [
            ("PEASHOOTER","packetPea"),("SUNFLOWER","packetFlower"),("WALLNUT","packetNut"),
            ("POTATOMINE","packetMine"),("EMPTY_PACKET","packetBack"),("READY","packetReady"),
            ("SELECTED","packetSelected"),("PRICE_TAB","priceTab"),("PRICE_TAB_SELECTED","priceTabDown"),
            ("SELECT","packetCorners")]}),
        ("UIImages_768", {"IMAGE_UI_CARDS_PLANT_SUN_ICON":"sunImage",
            "IMAGE_UI_HUD_SHOVEL_SHOVEL_ICON":"shovelDrag",
            "IMAGE_UI_CARDS_BACKGROUNDS_CARD_PLANT_BG_TUTORIAL":"rewardGrass",
            "IMAGE_UI_CARDS_ALMANAC_PLANT_CARD":"rewardCard",
            "IMAGE_UI_HUD_INGAME_PAUSE_BUTTON":"pauseIcon","IMAGE_UI_HUD_INGAME_SHOVEL_BUTTON":"shovelIcon",
            "IMAGE_UI_HUD_INGAME_PROGRESS_METER":"waveTrack","IMAGE_UI_HUD_INGAME_PROGRESS_METER_ZOMBIEHEAD":"waveHead",
            "IMAGE_UI_HUD_INGAME_PROGRESS_METER_FILL":"waveFill","IMAGE_UI_HUD_INGAME_PROGRESS_METER_FLAG_DEFAULT":"waveFlag",
            "IMAGE_UI_HUD_INGAME_PROGRESS_METER_FLAG_POLE":"flagPole","IMAGE_UI_HUD_INGAME_BACKGROUND_3SLICE":"hudBack",
            "IMAGE_UI_HUD_INGAME_COIN":"hudCoin","IMAGE_UI_HUD_INGAME_SUN":"hudSun"}),
        ("LevelCommon_768", {"IMAGE_PROJECTILEPEA":"peaImage","IMAGE_ENDLEVEL_TACO":"tacoImage",
            "IMAGE_PEA_SHADOWS":"peaShadow","IMAGE_PLANTSHADOW":"plantShadow",
            "IMAGE_PLANTSHADOW2":"walkerShadow",
            "IMAGE_EFFECTS_COIN_GOLD_COIN_GOLD_98X95":"coinImage"})]:
        tiles = sprites(group, mapping)
        for key, symbol in mapping.items():
            tile=tiles[key]
            if symbol=="peaShadow":
                tile=tile.crop((0,0,tile.width//2,tile.height))
            picture(symbol, tile)

    # Render the static reward backdrop once. At runtime only the plant and text vary.
    grass = Image.open(target / "rewardGrass.png").convert("RGBA")
    card = Image.open(target / "rewardCard.png").convert("RGBA")
    award = Image.new("RGB", (1580, 768))
    tile = grass.resize((397, 393), Image.Resampling.BILINEAR)
    for row in range(2):
        for col in range(-1, 4):
            piece = tile.transpose(Image.Transpose.FLIP_LEFT_RIGHT) if col % 2 else tile
            if row:
                piece = piece.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
            award.paste(piece, (278 + col * tile.width, row * tile.height))
    embed("loadingGrass", "loading.bgra", award.convert("RGBA").tobytes("raw", "BGRA"))
    draw = ImageDraw.Draw(award)
    draw.rounded_rectangle((429, 201, 1151, 635), 23, "#ac784b", "#4a301c", 4)
    draw.rounded_rectangle((439, 211, 1141, 625), 16, "#aa7349", "#6b4227", 3)
    sx, sy = (0, 18, 47, 65), (0, 116, 345)
    dx, dy = (452, 470, 1109, 1127), (229, 310, 586)
    for row in range(2):
        for col in range(3):
            piece = card.crop((sx[col], sy[row], sx[col+1], sy[row+1]))
            piece = piece.resize((dx[col+1]-dx[col], dy[row+1]-dy[row]), Image.Resampling.BILINEAR)
            award.paste(piece, (dx[col], dy[row]), piece)
    draw.rounded_rectangle((466, 326, 666, 569), 5, "#42401f")
    award.paste(grass.resize((194, 237), Image.Resampling.BILINEAR), (469, 329))
    embed("awardBackdrop", "award.bgra", award.convert("RGBA").tobytes("raw", "BGRA"))

    clips = [
        ("TimeTunnel","TIME_TUNNEL",[("animation","timeTunnel",360)]),
        ("EgyptMowerGroup","MOWER_EGYPT",[("idle","egyptMower",62),("attack","egyptMowerRun",62)]),
        ("LoadIcon","LOAD_ICON_BACK",[("animation","loadingPetals",164)]),
        ("LoadIcon","LOAD_ICON_FRONT",[("animation","loadingFace",70)]),
        ("PlantBloomerang","BLOOMERANG",[("idle","bloomIdle",86),("attack","bloomThrow",86)]),
        ("PlantBloomerang","BLOOMERANG_PROJECTILE",[("animation","bloomShot",39)]),
        ("PlantBonkchoy","BONKCHOY",[("idle","bonkIdle",85),("attack","bonkSwing",85),("attack2","bonkSwing2",85)]),
        ("PlantTorchwood","TORCHWOOD",[("idle","torchIdle",100)]),
        ("PlantTorchwood","FIRE_PEA",[("animation","fireShot",32)]),
        ("PlantIceburg","ICEBURG",[("idle","iceIdle",56),("attack","iceBurst",56)]),
        ("ZombieEgyptBasicGroup","ZOMBIE_EGYPT_BASIC",[("walk","mummyWalk",134),("walk","mummyCone",134),
            ("walk","mummyBucket",134),("eat","mummyEat",134),("die","mummyDie",134),
            ("eat","mummyConeEat",134),("idle","mummyIdle",134),("idle","mummyConeIdle",134)]),
        ("ZombieEgyptBasicGroup","ZOMBIE_EGYPT_FLAG",[("walk","egyptFlagWalk",160),
            ("eat","egyptFlagEat",160),("die","egyptFlagDie",160)]),
        ("ZombieEgyptExplorerGroup","ZOMBIE_EXPLORER",[("walk","explorerWalk",155)]),
        ("ZombieEgyptRaGroup","ZOMBIE_EGYPT_RA",[("walk","raWalk",158),("eat","raEat",158),
            ("idle","raIdle",158),("power_up","raUp",158),("power","raPower",158),
            ("power_down","raDown",158),("die","raDie",158)]),
        ("ZombieEgyptPharaohGroup","ZOMBIE_EGYPT_SARCOPHAGUS",[("walk","pharaohWalk",173),("walk_norm","pharaohFree",173)]),
        ("LevelCommon","PRIZE_RAYS",[("animation","prizeRays",190)]),
        ("LevelCommon","PRIZE_TWINKLE",[("animation","prizeTwinkle",148)]),
        ("LevelCommon","PLANTFOOD_FX",[("plantfood_on","foodStart",148),("plantfood","foodGlow",148),("plantfood_off","foodEnd",148)]),
        ("LevelCommon","PLANT_PLANTED",[("animation","plantSoil",53)]),
        ("LevelCommon","PLANT_UNPLANTED",[("animation","digSoil",62)]),
        ("LevelCommon","MOWER_SPAWN",[("animation","mowerSpawn",92)]),
        ("LevelCommon","MOWER_ZOMBIE_HIT",[("animation","mowerHit",126)]),
        ("LevelCommon","COIN_SILVER",[("animation","silverCoin",48)]),
        ("LevelCommon","PRIZE_SPAWN",[("animation","prizeSpawn",94)]),
        ("LevelCommon","SUN",[("animation","skySun",128)]),
        ("LevelCommon","COIN_GOLD",[("animation","goldCoin",54)]),
        ("LevelCommon","SPLAT_PEA",[("animation","peaSplat",34)]),
        ("SodRollGroup","SODROLL",[("animation","sodRoll",110)]),
        ("PlantPeashooter","PEASHOOTER", [("idle","plantIdle",84),("attack","plantAttack",84),("plantfood","peaRapid",84)]),
        ("PlantSunflower","SUNFLOWER",[("idle","flowerIdle",84),("special","flowerSun",84)]),
        ("PlantWallnut","WALLNUT",[("idle","nutIdle",82),("damage","nutCrack",82),("damage2","nutSplit",82)]),
        ("PlantPotatomine","POTATOMINE",[("idle","mineReady",56),("plant","minePlant",56),
                                        ("plant_idle","mineBuried",28),("recover","mineRise",56)]),
        ("PlantPotatomine","POTATOMINE_EXPLOSION",[("animation","mineBlast",120)]),
        ("FrontLawnMowerGroup","MOWER_TUTORIAL",[("idle","mowerIdle",62),("attack","mowerRun",62)]),
        ("NPC_CrazyDave","CRAZYDAVE",[("anim_idle","daveIdle",190),("anim_enter","daveArrive",190),
            ("anim_smalltalk","daveTalk",190),("anim_mediumtalk","daveMedium",190),
            ("anim_blahblah","daveLongTalk",190),("anim_crazyblahblah","daveShout",190),
            ("anim_taco_enter","daveShow",190),("anim_taco_talk","daveTaco",190),
            ("anim_taco_idle","daveHold",190),("anim_taco_eat","daveEat",190)]),
        ("NPC_Winnie","WINNIE",[("anim_idle","pennyIdle",180),("anim_enter","pennyArrive",180),
                                 ("anim_mediumtalk","pennyTalk",180),("anim_blahblah","pennyLongTalk",180)]),
        ("ZombieTutorialGroup","ZOMBIE_TUTORIAL",[(label, prefix+suffix, height)
            for prefix,height in (("zombie",136),("cone",153),("bucket",149))
            for label,suffix in (("walk","Walk"),("eat","Eat"),("idle","Idle"))]+
            [(label, prefix+damage+suffix, 136)
             for prefix in ("cone","bucket") for damage in ("Dent","Crush")
             for label,suffix in (("walk","Walk"),("eat","Eat"))]+
            [("walk","hurtWalk",136),("eat","hurtEat",136),("die","zombieDie",100)]),
        ("ZombieTutorialGroup","ZOMBIE_TUTORIAL_FLAG",[("walk","flagWalk",160),("eat","flagEat",160),("die","flagDie",136)])]
    zombie_registration = None
    contact_clips = []
    # Pixel registration measured against the 52-pixel tiles of Day 1.
    walker_zoom, walker_foot, pea_y, pea_radius = WALKER_CONTACT
    definitions.append(f"constexpr double walkerZoom={walker_zoom}, walkerFoot={walker_foot}, "
                       f"projectileCenterY={pea_y}, projectileRadius={pea_radius};")
    for group, filename, actions in clips:
        common = group + "_Common"
        path = next(k for k in bundle.entries(common) if k.split("\\")[-1] == filename+".PAM")
        anim = Animation(bundle.file(common, path))
        portrait = group.startswith("NPC_")
        parts = sprites(group + ("_1536" if portrait else "_768"), {image[0] for image in anim.images})
        registration = zombie_registration if group == "ZombieTutorialGroup" else None
        for label,symbol,height in actions:
            if group=="LoadIcon":
                registration=(.62,275.4,200.2)
            hidden = {s[0] for s in anim.sprites if s[0].startswith(("zombie_armor_", "ground_swatch"))}
            for armor,variant in enumerate(("mummyCone","mummyBucket"),1):
                part = f"zombie_egypt_armor{armor}"
                if not symbol.startswith(variant):
                    hidden.add("_"+part+"_states")
                hidden.update((part+"_damage_01",part+"_damage_02"))
            hidden.update(("zombie_egypt_sarcophagus_damage1","zombie_egypt_sarcophagus_damage2"))
            for prefix in ("cone","bucket"):
                if symbol.startswith(prefix):
                    state="damage_01" if "Dent" in symbol else "damage_02" if "Crush" in symbol else "norm"
                    hidden.discard("zombie_armor_"+prefix+"_"+state)
            hidden.update(s[0] for s in anim.sprites if s[0].startswith("custom_"))
            hidden.update(("_custom", "butter", "_particles", "_wallnut_armor_states"))
            if symbol.startswith("hurt"):
                hidden.update(("zombie_arm_outer_upper","zombie_arm_outer_lower"))
                hidden.update(s[0] for s in anim.sprites if s[0].startswith("zombie_hand_outer_"))
            if symbol == "zombieDie":
                # The particles pose contains one separate head, arm and every helmet state.
                pieces = hidden - {"_particles"}
                picture("looseHead",anim.clip("particles",parts,63,pieces | {"particle_arm"},still=True))
                picture("looseArm",anim.clip("particles",parts,41,pieces | {"particle_head"},still=True))
            crop=None
            if portrait:
                # Keep the authored pivot and visible extent in game units. Both the
                # atlas and the baked pose now have twice the linear resolution.
                height=4*(height-2)+2
                crop=(-144,560,-276) if group=="NPC_CrazyDave" else (-600,108,-42)
            # The torso, reaching hand and flag pole move independently of
            # the foot. Build a lookup once, with no per-tick image decoding.
            collidable = group in ("ZombieTutorialGroup","ZombieEgyptBasicGroup","ZombieEgyptRaGroup")
            contacts = [] if collidable and label in ("walk","eat","power_up","power","power_down") else None
            contact_spec = None if contacts is None else (contacts, walker_zoom, walker_foot, pea_y, pea_radius)
            # The tunnel's clock is centered on (960, 608). Its comet trails
            # pass far outside the authored 1920-wide background.
            canvas = (1920,1216) if symbol=="timeTunnel" else None
            clip, count, reference = anim.clip(label,parts,height,hidden,registration,crop=crop,contacts=contact_spec,canvas=canvas)
            if contacts is not None:
                assert len(contacts)==count and anim.fps==30
                definitions.append("constexpr signed char "+symbol+"Contacts[] = {"+
                                   ",".join(map(str,contacts))+"};")
                contact_clips.append(symbol)
            if group.startswith(("Plant","NPC_","ZombieEgypt")) or group in ("ZombieTutorialGroup","FrontLawnMowerGroup","EgyptMowerGroup"):
                registration = reference
            if group == "ZombieTutorialGroup":
                zombie_registration = reference
            embed(symbol,symbol+".clip",clip)
            definitions.append(f"constexpr int {symbol}Frames = {count};")
            definitions.append(f"constexpr double {symbol}Duration = {count}.0/{anim.fps};")
            if symbol=="daveEat":
                first=anim.main[1][label]
                last=max(i for i,frame in enumerate(anim.main[2][first:first+count])
                         if any(l.nested and anim.sprites[l.resource][0]=="taco" for l in frame))
                definitions.append(f"constexpr double tacoBiteTime = {last+1}.0/{anim.fps};")
            if symbol in ("plantAttack", "flowerSun"):
                first = anim.main[1][label]
                trigger = next(f for f in anim.commands["use_action"] if first <= f < first+count)
                definitions.append(f"constexpr double {symbol}Release = {trigger-first}.0/{anim.fps};")
    definitions.append("constexpr int contactOffset(int clip, unsigned frame) { switch (clip) {")
    for name in contact_clips:
        definitions.append(f"case {name}: return {name}Contacts[frame % {name}Frames];")
    definitions.append('default: throw "Missing projectile contact profile"; } }')
    def objects(path):
        data = bundle.file("Packages", "PACKAGES\\" + path + ".RTON")
        return ManifestReader(data).read()["objects"]

    intro=json.dumps(objects("LEVELS\\INTRO1"))
    if "EgyptStage" not in intro or "IntroCinemaModule" not in intro:
        raise ValueError("Unexpected opening level")

    def indexed(objs):
        return {a: o["objdata"] for o in objs for a in o.get("aliases", [])}

    def rows(name, ctype, values):
        body = ", ".join("{"+", ".join(map(str, row))+"}" for row in values)
        definitions.append(f"constexpr {ctype} {name}[] = {{{body}}};")

    definitions += ["struct Enemy { int row, armor; bool ra=false; };", "struct Wave { int first, count; };",
                    "struct Stage { int first, waves, lanes, seeds, sun; };"]
    enemies, waves, levels = [], [], []
    for day, lanes in enumerate((1,3,3,5,5),1):
        level = objects(r"LEVELS\EGYPT1" if day==5 else fr"LEVELS\TUTORIAL{day}")
        aliases = indexed(level)
        level_def = next(o["objdata"] for o in level if o["objclass"] == "LevelDefinition")
        wave_data = aliases["WaveManagerProps"]
        if day==5:
            assert level_def["FirstRewardType"]=="mapgadget" and aliases["Egypt1SeedBank"]["SelectionMethod"]=="chooser"
        levels.append((len(waves),wave_data["WaveCount"],lanes,4 if day==5 else len(aliases["SeedBank"]["PresetPlantList"]),
                       level_def.get("StartingSun",50)))
        for index, actions in enumerate(wave_data["Waves"],1):
            first = len(enemies)
            if index % wave_data["FlagWaveInterval"] == 0 and not wave_data.get("IgnoreFlagCarriers"):
                enemies.append((-1,3))
            for ref in actions:
                for enemy in aliases[ref.removeprefix("RTID(").split("@")[0]]["Zombies"]:
                    row = str(enemy.get("Row","?"))
                    type_name = enemy["Type"].removeprefix("RTID(").split("@")[0]
                    base="mummy" if day==5 else "tutorial"
                    armor = 0 if type_name=="ra" else [base,base+"_armor1",base+"_armor2"].index(type_name)
                    enemies.append((int(row)-1 if row.isdigit() else -1,armor,int(type_name=="ra")))
            waves.append((first,len(enemies)-first))
    rows("enemies","Enemy",enemies)
    rows("waves","Wave",waves)
    rows("stages","Stage",levels)
    sheets = indexed(objects("PROPERTYSHEETS"))
    definitions.append(f'constexpr double raSpeed = {sheets["ZombieRaDefault"]["Speed"]};')
    definitions.append(f'constexpr int raCapacity = {sheets["ZombieRaDefault"]["MaxClaimedSunCurrency"]};')
    pickups = {o["objdata"]["TypeName"]:o["objdata"] for o in objects("COLLECTABLETYPES")}
    definitions.append(f'constexpr int goldValue = {pickups["coin_gold"]["CoinValue"]};')
    definitions.append(f'constexpr int silverValue = {pickups["coin_silver"]["CoinValue"]};')
    definitions.append(f'constexpr int sunValue = {pickups["sun"]["SunValue"]};')
    definitions.append(f'constexpr double sunLifetime = {pickups["sun"]["ExpireDuration"]};')
    definitions.append(f'constexpr double sunFade = {pickups["sun"]["FadeOutDuration"]};')
    definitions.append(f'constexpr double sunSize = {pickups["sun"]["Dimensions"]["x"]};')
    plant, zombie = sheets["PeashooterDefault"], sheets["ZombieTutorialDefault"]
    pea = indexed(objects("PROJECTILETYPES"))["PeaDefault"]
    assert pea["CollisionRect"]["mWidth"]==2*pea_radius
    action = plant["Actions"][0]
    sunflower = sheets["SunflowerDefault"]["Actions"][0]
    modules = indexed(objects("LEVELMODULES"))
    sky = modules["DefaultSunDropper"]
    definitions.append("struct Box { double x, y, w, h; };")
    def rectangle(rect):
        return [rect[k] for k in ("mX","mY","mWidth","mHeight")]
    zombie_types = [sheets["ZombieTutorial"+suffix+"Default"] for suffix in ("","Armor1","Armor2","Flag")]
    rows("bodyBoxes","Box",[rectangle(p["HitRect"]) for p in zombie_types])
    rows("biteBoxes","Box",[rectangle(p["AttackRect"]) for p in zombie_types])
    mine = sheets["PotatomineDefault"]
    for name,rect in [("peaBox",pea["CollisionRect"]),("mineTrigger",mine["Actions"][0]["RectTriggerRange"]),
                      ("mineHitAdjust",mine["HitRectAdjust"])]:
        definitions.append(f"constexpr Box {name} = {{{', '.join(map(str,rectangle(rect)))}}};")
    for k,v in {
        "plantCost": plant["Cost"],
        "plantHealth": plant["Hitpoints"], "packetRecharge": plant["PacketCooldown"],
        "shotMin": action["CooldownTimeMin"], "shotMax": action["CooldownTimeMax"],
        "shotX": action["SpawnOffset"]["x"], "shotY": action["SpawnOffset"]["y"],
        "sunPeriodMin": sunflower["CooldownTimeMin"], "flowerSunX": sunflower["SpawnOffset"]["x"],
        "flowerSunY": sunflower["SpawnOffset"]["y"],
        "initialSkyDelay": sky["InitialSunDropDelay"], "skyBase": sky["SunCountdownBase"],
        "skyRange": sky["SunCountdownRange"], "skyIncrease": sky["SunCountdownIncreasePerSun"],
        "skyMax": sky["SunCountdownMax"],
        "zombieSpeed": zombie["Speed"], "zombieHealth": zombie["Hitpoints"], "eatDamage": zombie["EatDPS"],
        "peaDamage": pea["BaseDamage"], "peaSpeed": pea["InitialVelocity"][0]["Min"],
        "splatInterval": pea["ImpactSoundThrottleTimer"], "mowerEntry": modules["FrontLawnMowers"]["MowerEntryAnimDuration"],
    }.items():
        definitions.append(f"constexpr auto {k} = {v};")
    definitions.append("struct Seed { int cost, hp; double recharge, initial; };")
    rows("seeds","Seed",[(p["Cost"],int(p["Hitpoints"]),p["PacketCooldown"],p.get("StartingCooldown",0))
        for p in (sheets[k+"Default"] for k in ("Peashooter","Sunflower","Wallnut","Potatomine"))])
    for name, value in [("coneHealth",sheets["ZombieTutorialArmor1Default"]["HelmHitpoints"]),
                        ("bucketHealth",sheets["ZombieTutorialArmor2Default"]["HelmHitpoints"]),
                        ("mineDamage",sheets["PotatomineDefault"]["Actions"][0]["Damage"]),
                        ("sunPeriod",sheets["SunflowerDefault"]["Actions"][0]["CooldownTimeMax"])]:
        definitions.append(f"constexpr auto {name} = {value};")

    strings = bytes(bundle.file("Credits_ENUS",r"LOCALES\EN-US\PROPERTIES\LAWNSTRINGS.TXT")).decode("utf-16")
    lines = dict(re.findall(r"^\[([^\]]+)\]\s*\n([^\[]*)",strings,re.M))
    for key,symbol in [("DIALOG_SKIP_TUTORIAL","askTutorial"),("DIALOG_YES_SKIP_TUTORIAL","skipTutorial"),
                       ("DIALOG_NO_DONT_SKIP","playTutorial"),("AWARD_SCREEN_NEW_PLANT","newPlantTitle")]:
        definitions.append(f"constexpr const wchar_t* {symbol} = L{json.dumps(lines[key].strip())};")
    definitions.append("constexpr const wchar_t* rewardDescriptions[] = {" + ", ".join(
        "L"+json.dumps(lines[name+"_TOOLTIP"].strip()) for name in ("SUNFLOWER","WALLNUT","POTATOMINE"))+"};")
    for key, name in [("CLICK_COIN","coinAdvice"),("COLLECT_COINS","collectedCoinAdvice"),
                      ("CLICK_SEED_PACKET","firstPacketAdvice"),("CLICK_PEASHOOTER","secondPacketAdvice"),
                      ("COLLECT_SUN","fallingSunAdvice"),("PLANT_SUNFLOWER4","flowerAdvice"),
                      ("CLICK_SHOVEL","shovelAdvice"),("PLANTED_PEASHOOTER","plantedPeaAdvice"),
                      ("COLLECTED_SUN","collectedSunAdvice"),("SEED_REFRESH","seedRefreshAdvice"),
                      ("ENOUGH_SUN","enoughSunAdvice"),("ZOMBIE_ONSLAUGHT","onslaughtAdvice"),
                      ("PLANT_SUNFLOWER1","flowerIntroAdvice"),("PLANT_SUNFLOWER2","flowerGoalAdvice"),
                      ("MORE_SUNFLOWERS","moreFlowersAdvice"),("CLICK_PLANT","digPlantAdvice"),
                      ("KEEP_DIGGING","keepDiggingAdvice"),("DONE_DIGGING","doneDiggingAdvice"),
                      ("PEASHOOTER_DIED","peaDiedAdvice")]:
        value = " ".join(lines["ADVICE_"+key].split())
        definitions.append(f"constexpr const wchar_t* {name} = L{json.dumps(value)};")
    dialogue = [re.sub(r"\{[^}]+\}", "",lines["NARRATIVE_"+str(n)]).strip() for n in range(1000450,1000459)]
    egypt = [re.sub(r"\{[^}]+\}", "", lines[f"NARRATIVE_EGYPT_INTRO_FIRSTLEVEL_{n}"]).strip() for n in range(1,6)]
    definitions.append("constexpr const wchar_t* arrivalLines[] = {"+", ".join("L"+json.dumps(s) for s in egypt)+"};")
    for key,symbol in (("AWARD_SCREEN_MAPGADGET_DESCRIPTION","mapText"),("AWARD_SCREEN_MAPGADGET_TITLE","mapTitle"),
                       ("CHOOSE_YOUR_PLANTS","choosePlants"),("EGYPT_LEVEL_NAME","egyptTitle")):
        definitions.append(f'constexpr const wchar_t* {symbol} = L{json.dumps(lines[key].strip().replace("{LEVEL_NUMBER}","1"))};')
    definitions.append("constexpr const wchar_t* finale[] = {" +
                       ", ".join("L"+json.dumps(line) for line in dialogue) + "};")
    import_audio(bundle,decoder,target,embed,definitions)
    (target / "game_data.h").write_text("#pragma once\nnamespace gameData {\n" +
            "\n".join(definitions) + "\n}\n", encoding="utf8")
    (target / "images.rc").write_text("#pragma code_page(65001)\n" + "\n".join(resources) + "\n", encoding="utf8")
    print(f"Imported {len(levels)} encounters, {len(waves)} waves and {len(resources)} resources.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    for arg in ("apk", "obb", "target"):
        parser.add_argument(arg, type=Path)
    parser.add_argument("decoder", type=Path)
    args = parser.parse_args()
    import_game(args.apk, args.obb, args.target, args.decoder)
