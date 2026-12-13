"""Compile local 13.6.3 textures and author-timed PAM layers into a Direct2D scene pack."""
from pathlib import Path
import functools
import io
import struct
import sys
import zipfile

import numpy as np
from PIL import Image
from animation import Animation, matrix
from import_assets import ResourceBundle, ManifestReader

WORLDS = "tutorial egypt pirate cowboy iceage lostcity future dark eighties dino beach modern".split()
PLANTS = "peashooter sunflower wallnut potatomine cabbagepult bloomerang kernelpult repeater bonkchoy iceburg snapdragon gravebuster spikeweed sunshroom primalpeashooter lilypad twinsunflower melonpult springbean threepeater coconutcannon cherry_bomb splitpea chilibean peapod lightningreed wintermelon tallnut".split()
BASE = "tutorial mummy pirate cowboy iceage lostcity future dark eighties dino beach tutorial".split()
SPECIAL = "ra swashbuckler explorer future_jetpack seagull camel_segment tomb_raiser egypt_gargantuar barrelroller pirate_captain pirate_captain_parrot pharaoh pirate_gargantuar cannon pirate_imp".split()
SPECIAL.append("egypt_imp")
SPECIAL.extend(("prospector","poncho","piano"))
SPECIAL.extend(("cowboy_gargantuar","west_bullrider","chicken_farmer","chicken","west_bull"))


class Assets:
    def __init__(self, bundle):
        self.bundle = bundle
        self.ent = bundle.entries("Packages")
        self.raw = bundle.section("Packages")
        manifest = ManifestReader(bundle.file("__MANIFESTGROUP__", r"PROPERTIES\RESOURCES.RTON")).read()
        self.pics, self.pams, self.parents = {}, {}, {}
        for group in manifest["groups"]:
            g = group["id"]
            for item in group.get("resources", []):
                key = item["id"]
                if item["type"] == "PopAnim":
                    self.pams[key] = g, item["path"].upper()
                if group.get("res") == "768" or g == "TitleScreen3_1536":
                    if item.get("atlas"):
                        self.parents[g, key] = item["path"].upper()+".PTX"
                    if item.get("parent") and (g != "TitleScreen3_768" or key not in self.pics):
                        self.pics[key] = g, item

    @functools.cached_property
    def worlds(self):
        return {w["MapName"]: w for w in self.objects("worldmaplist")[0]["objdata"]["MapList"]}

    @functools.cached_property
    def maps(self):
        # The separate world packets contain explicit booleans, transforms
        # and unrounded positions, including the event-layer scenery.
        result = {}
        for world in WORLDS:
            data = self.bundle.file("WorldPackages_"+world, "PACKAGES\\WORLDS\\"+world.upper()+"\\WORLDMAP.RTON")
            objects = ManifestReader(data).read()["objects"]
            info = next(o["objdata"] for o in objects if o["objclass"]=="WorldData")
            if info["m_worldName"] != world or info["m_resGroupID"] != self.worlds[world]["WorldResources"]["ID"]:
                raise ValueError("Mismatched Adventure world: "+world)
            result[world] = info
        return result

    def objects(self, name):
        off, length, _ = self.ent["PACKAGES\\"+name.upper()+".RTON"]
        return ManifestReader(self.raw[off:off+length]).read()["objects"]

    def table(self, name):
        return {key: obj["objdata"] for obj in self.objects(name) for key in obj.get("aliases", [])}

    @functools.lru_cache(maxsize=5)
    def sheet(self, group, parent):
        return self.bundle.atlas(group, self.parents[group, parent])

    def crop(self, key):
        group, r = self.pics[key]
        im = self.sheet(group, r["parent"])
        x,y = r["ax"],r["ay"]
        return im.crop((x,y,x+r["aw"],y+r["ah"]))


def encode(x):
    data = x.encode("utf8")
    return struct.pack("<I",len(data))+data


class Pack:
    def __init__(self, art, out):
        self.art, self.out = art, out
        self.tiles = {}
        self.tracks = []
        self.ids = {}
        self.detail = []

    def tile(self, name, tint=(255,255,255), picture=None):
        k = name, tint
        if k in self.tiles:
            return self.tiles[k]
        im = self.art.crop(name) if picture is None else picture
        p = np.array(im,dtype=np.uint32)[:,:,[2,1,0,3]]
        p[:,:,:3] = (p[:,:,:3]*np.array(tint[::-1],np.uint32)*p[:,:,3:4]+32512)//65025
        self.out.write(encode(name)+struct.pack("<II",*im.size)+p.astype(np.uint8).tobytes())
        self.tiles[k] = len(self.tiles), im.width, im.height
        return self.tiles[k]

    def image(self, name, src, picture=None):
        self.ids[name] = self.tile(src,picture=picture)[0]

    def rig(self, tag, key, labels, height, scene=False, centered=False):
        group, name = self.art.pams[key]
        a = Animation(self.art.bundle.file(group,name))
        # Keep all object-space transforms. Each armor state uses the same hand and foot pivot.
        hidden = {"ink","butter","zombie_shoulder_armor","_custom","_particles","ground_swatch","ground_swatch_plane"}
        mask = {}
        if tag=="west_bull":
            # The bull reuses damaged eye and leg sprites across several joints.
            for _,_,frames in a.sprites:
                layers=[v.resource for v in frames[0] if v.nested]
                if any(a.sprites[i][0].startswith("damage2_") for i in layers):
                    mask[layers[0]]=1 if len(layers)==3 else 3
        for j,(s,_,_) in enumerate(a.sprites):
            if tag=="cowboy_gargantuar" and ("zombie_imp" in s or s=="Zombie_gargantuar_whiterope"):
                mask[j]=1
            if tag=="west_bull":
                if "zombie_imp" in s:mask[j]=8
                if s.startswith("damage1_"):mask[j]=2
                if s.startswith("damage2_"):mask[j]=4
                if s=="ink_imp":mask[j]=-1
            if s in hidden or s.startswith(("custom_","ground_swatch")):
                mask[j] = -1
            # Each damage variant occupies the same space. Only draw one,
            # as with a zombie's detachable helmet.
            if s.startswith("ice_block_damage"):
                mask[j] = 1+int(s[-1])
            if s.startswith("Zomboss_Damage_State_"):
                mask[j] = int(s.split("_")[3])
            elif s.startswith("Zomboss_") and "_Damage_" in s and s[-1].isdigit():
                mask[j] = int(s[-1])
            if "bounding_box" in s:mask[j]=-1
            if s.startswith("wallnut_plantfood_armor_"):
                mask[j] = int(s[-1])
            if s.startswith("tallnut_plantfood_armor_"):
                mask[j] = 1 if s.endswith("norm") else 1+int(s[-1])
            if tag=="poncho" and s=="poncho":
                mask[j] = 4
            if s.startswith("zombie_poncho_armor1_"):
                mask[j] = 1 if s.endswith("norm") else 1+int(s[-1])
            if tag=="prospector" and s.startswith("_dynamite_burning_"):
                mask[j] = int(s[-1])
            if tag=="prospector" and s=="_dynamite_extinguished":
                mask[j] = 4
            for kind, helmet in enumerate(("cone","bucket","brick")):
                if "_armor_"+helmet+"_" in s or (kind==2 and "_armor_crown_" in s):
                    mask[j] = 1+kind*3+(1 if s.endswith("damage_01") else 2 if s.endswith("damage_02") else 0)

        # Scene layers use the mask field for a stable nested display-list
        # identity. An extra particle must not shift every interpolation pair.
        slots = {}
        def parts(sprite, tick, trans, opacity=1, tint=(255,255,255), armor=0, path=()):
            frames = sprite[2]
            tick %= len(frames)
            for layer in frames[tick]:
                alpha = opacity*layer.alpha
                if alpha<=0 or layer.name in hidden:
                    continue
                t = trans @ layer.transform
                color = tint if layer.tint==(255,255,255) else tuple((p*c+127)//255 for p,c in zip(tint,layer.tint))
                identity = path+((layer.slot,layer.resource),) if scene else ()
                if layer.nested:
                    m = mask.get(layer.resource,armor)
                    if m>=0:
                        sub = int((tick-layer.start)*layer.speed)+layer.subframe
                        yield from parts(a.sprites[layer.resource],sub,t,alpha,color,m,identity)
                else:
                    resource,w,h,local = a.images[layer.resource]
                    if resource not in self.art.pics:
                        raise KeyError((tag,resource))
                    tile,tw,th = self.tile(resource,color)
                    x = t @ local
                    if abs(x[0,0]*x[1,1]-x[1,0]*x[0,1])<1e-8:
                        continue
                    yield tile,slots.setdefault(identity,len(slots)+1) if scene else armor,alpha,x,w,h,tw,th
        ref = None
        if scene:
            labels=scene_labels(a,key)
        if scene or centered:
            _,_,w,h = struct.unpack_from("<hhHH", self.art.bundle.file(group,name),9)
            ref = (w/40,h/40,.64)
            # The animated starting islands use the same local origin as a
            # 390-unit node, but have larger canvases at higher art density.
            # Keep both axes and every nested layer at one uniform scale.
            if scene and w>950*20:
                ref = (195,195,.40)
        for label in (labels.split() if isinstance(labels,str) else labels):
            if label not in a.main[1]:
                continue
            start = a.main[1][label]
            end = min((n for n in a.main[1].values() if n>start),default=len(a.main[2]))
            release = next((v-start for command in ("use_action","use_special","freeze","throw","use_action2","explode")
                            for v in a.commands.get(command,[]) if start<=v<end),-1)
            if tag in ("west_bull","west_bullrider"):
                if label=="bull jump back":release=a.commands["launch"][0]-start
                label=label.split(" ",1)[1]
            payload = bytearray()
            lo,hi = np.full(2,np.inf),np.full(2,-np.inf)
            for i in range(start,end):
                ls = list(parts(a.main,i,matrix()))
                payload.extend(struct.pack("<I",len(ls)))
                for tile,arm,alpha,m,w,h,tw,th in ls:
                    if ref is None and not arm:
                        corners = m[:2]@np.array([[0,w,0,w],[0,0,h,h],[1,1,1,1]])
                        lo = np.minimum(lo,corners.min(axis=1))
                        hi = np.maximum(hi,corners.max(axis=1))
                    payload.extend(struct.pack("<II7f",tile,arm,alpha,m[0,0]*w/tw,m[1,0]*w/tw,m[0,1]*h/th,m[1,1]*h/th,m[0,2],m[1,2]))
            if ref is None:
                if not np.isfinite(lo).all() or hi[1]<=lo[1]:
                    raise ValueError("No visible reference for "+tag)
                # The throwing arm extends well behind the base. Center
                # the plant on its authored pivot, even as the arm moves.
                center = 195 if tag in ("kernelpult","cabbagepult","melonpult","wintermelon") else (hi[0]+lo[0])/2
                ref = (center,hi[1],height/(hi[1]-lo[1]))
            if tag=="peapod":
                label=label.replace(" ","")
            self.tracks.append(encode(tag+"/"+label)+struct.pack("<IIi3f",a.fps,end-start,release,*ref)+payload)
            self.detail.append((tag,label,a.fps,end-start,release))
        if ref is None or not labels:
            raise ValueError("No matching labels for "+key)

    def save(self):
        self.out.write(encode("")+struct.pack("<I",len(self.ids)))
        for name, tile in self.ids.items():
            self.out.write(encode(name)+struct.pack("<I",tile))
        self.out.write(struct.pack("<I",len(self.tracks)))
        for chunk in self.tracks:
            self.out.write(chunk)
        print(f"Packed {len(self.tiles)} images and {len(self.tracks)} animation tracks.",flush=True)


def scene_labels(animation, key):
    # Live Pirate Seas has no wreck. The final two-frame pose holds after
    # the ship sinks. Its empty active/transition labels are intentional.
    if key=="POPANIM_WORLDMAP_PIRATE_ANIM14":
        return ["defeated","defeated2"]
    labels=[k for k in animation.main[1] if k.lower().startswith("idle")]
    if not labels:
        raise ValueError("Missing map idle clip: "+key)
    return labels


def scenery(info):
    return info["m_mapPieces"]+[e for e in info["m_eventList"] if e["m_eventType"]=="doodad"]


def island_pieces(world, info, art, omitted=None):
    resources=art.worlds[world]["WorldResources"]
    def depth(p):
        return -p["m_parallaxLayer"],p["m_drawLayer"],p["m_position"]["y"]
    for p in sorted(scenery(info),key=depth):
        index=p["m_imageID"]
        if index>=100:
            tile=resources["AnimationPrefix"]+"_ANIM"+str(index-99)
        else:
            tile=resources["ImagePrefix"]+"_ISLAND"+str(index+1)
        if tile in art.pics or tile in art.pams:
            yield tile,p
        elif omitted is not None:
            omitted.append((world,tile,"absent from manifest"))


def graphics(apk, obb, dest, campaign=None):
    dest.mkdir(exist_ok=True,parents=True)
    art = Assets(ResourceBundle(obb))
    (dest/"garden.ttf").write_bytes(art.bundle.file("LoadingFonts",r"PRIMEFONTS\FBUSV8C5EI.TTF"))
    banner = art.crop("IMAGE_TITLEBACKGROUNDS_BACKDROP_C").convert("RGBA")
    banner.save(dest/"title.png")
    with zipfile.ZipFile(apk) as z:
        icon = Image.open(io.BytesIO(z.read("res/qC.webp"))).convert("RGBA")
        icon.save(dest/"pvz2.ico",sizes=[(16,16),(32,32),(48,48),(64,64),(128,128)])
    with (dest/"art.tmp").open("wb") as out:
        out.write(b"PVZ1363A")
        pack = Pack(art,out)
        pack.image("opening","opening",banner)
        for key,src in dict(title="MAINMENU_BACKGROUND",green="UI_GENERIC_GREENBUTTON",purple="UI_GENERIC_PURPLEBUTTON",
            brown="UI_GENERIC_BROWNBUTTON",back="UI_MAINMENU_BACK_BTN_NORMAL",sun="UI_HUD_INGAME_SUN",
            shovel="UI_HUD_INGAME_SHOVEL_BUTTON",pause="UI_HUD_INGAME_PAUSE_BUTTON",packet="UI_PACKETS_EMPTY_PACKET",
            price="UI_PACKETS_PRICE_TAB",pea="PROJECTILEPEA",shadow="PLANTSHADOW",plank="BACKGROUNDS_PIRATE_PLANK",
            butter="EFFECTS_KERNELPULT_PROJECTILE_BUTTER",bar="UI_HUD_INGAME_PROGRESS_METER",
            head="UI_HUD_INGAME_PROGRESS_METER_ZOMBIEHEAD").items():
            if "IMAGE_"+src in art.pics:
                pack.image(key,"IMAGE_"+src)
            else:
                print("Optional image unavailable",src)
        for key,src in dict(speed="2X",quick="2X_SELECTED",bank="BACKGROUND_3SLICE",
                            leafBank="PLANTFOOD_BANK",leafOn="PLANTFOOD_BANK_FILLED_SLOT",
                            leafBtn="PLANTFOOD_BUTTON",leafDown="PLANTFOOD_BUTTON_DOWN",
                            fill="PROGRESS_METER_FILL",flag="PROGRESS_METER_FLAG_DEFAULT",
                            pole="PROGRESS_METER_FLAG_POLE").items():
            pack.image(key,"IMAGE_UI_HUD_INGAME_"+src)
        # The white recharge mask is color-modulated by the original UI.
        pack.ids["recharging"] = pack.tile("IMAGE_UI_PACKETS_COOLDOWN",(15,24,46))[0]
        pack.image("star","IMAGE_WORLDMAP_COMMON_STAR")
        pack.image("return","IMAGE_UI_HUD_WORLDMAP_BUTTONS_HUD_BACK_NORMAL")
        pack.image("glow","IMAGE_UI_MAINMENU_RADIAL_GLOW_BLUE")
        pack.image("next","IMAGE_UI_MAINMENU_MM_ARROW_RIGHT")
        pack.image("prev","leftArrow",art.crop("IMAGE_UI_MAINMENU_MM_ARROW_RIGHT").transpose(Image.Transpose.FLIP_LEFT_RIGHT))
        for key,src in dict(
            ready="UI_PACKETS_READY",chosen="UI_PACKETS_SELECTED",selection="UI_PACKETS_SELECT",
            chosenPrice="UI_PACKETS_PRICE_TAB_SELECTED",
            shovelDown="UI_HUD_INGAME_SHOVEL_BUTTON_DOWN",spade="UI_HUD_INGAME_SHOVEL_ICON",
            belt="UI_CONVEYOR_CONVEYOR_BELT",beltTop="UI_CONVEYOR_CONVEYOR_TOP",beltSide="UI_CONVEYOR_CONVEYOR_SIDE",
            border="UI_DIALOG_ASSET_DIALOGBORDER",well="UI_GENERIC_CONTENT_WELL",paper="UI_DIALOG_ASSET_INNER_BKGD",
            grassTop="UI_PAUSEMENU_WINDOWTOPPER",grassBack="UI_PAUSEMENU_WINDOWTOPPER_BACK_HALF",
            daveFlower="UI_PAUSEMENU_SUNFLOWER_TOPPER",boss="UI_PAUSEMENU_ZOMBOSS_TOPPER",
            brain="UI_GAMEOVER_FAIL_SCREEN_BRAIN_ONLY",rays="UI_STORE_GACHA_PINATA_RAYS_IMG",
            dots="UI_GENERIC_NAVDOT",dotOn="UI_GENERIC_NAVDOT_FILL",counter="UI_GENERIC_COUNTER_BG",
            plank2="BACKGROUNDS_PIRATE_PLANK_02",plankShade="BACKGROUNDS_PIRATE_PLANK_SHADOW",
            shore="BACKGROUNDS_BEACH_WATERSIGN",rewardtaco="CRAZYDAVE_CRAZYDAVE_CRAZYDAVE_222X139",
            hotSauce="ENDLEVEL_TACO",rewardpowerupgadget="ENDLEVEL_POWERUPGADGET",
            rewardnote_pirate="NOTES_ZOMBIENOTE_PIRATE",rewardupgrade_pf_slots_lvl1="WORLDMAP_COMMON_UPGRADE_PLANTFOOD_SLOT",
            rewardupgrade_sunshovel_lvl1="WORLDMAP_COMMON_UPGRADE_SUN_SHOVEL",
            rewardupgrade_starting_sun_lvl1="WORLDMAP_COMMON_UPGRADE_STARTING_SUN",
            rewardupgrade_sunshovel_lvl2="WORLDMAP_COMMON_UPGRADE_SUN_SHOVEL").items():
            pack.image(key,"IMAGE_"+src)
        pack.image("rewardmapgadget","IMAGE_ENDLEVEL_MAPGADGET")
        pack.image("rewardworldtrophy_pirate","IMAGE_ENDLEVEL_PIRATE_TROPHY")
        pack.image("rewardworldtrophy_egypt","IMAGE_ENDLEVEL_EGYPT_TROPHY")
        pack.image("rewardworldtrophy_cowboy","IMAGE_ENDLEVEL_COWBOY_TROPHY")
        pack.image("rewardnote_cowboy","IMAGE_NOTES_ZOMBIENOTE_COWBOY")
        pack.image("rewardupgrade_7_slots","IMAGE_WORLDMAP_COMMON_UPGRADE_SEEDBANK_SLOT")
        for tag,key in (("bossMeter","ZOMBOSS_PROGRESS_METER"),("bossFill","PROGRESS_METER_ZOMBOSS_FILL"),
                        ("bossHead","PROGRESS_METER_ZOMBOSS_HEAD"),("bossNotch","PROGRESS_METER_ZOMBOSS_NOTCH")):
            pack.image(tag,"IMAGE_UI_HUD_INGAME_"+key)
        for world in ("egypt","pirate","cowboy"):
            pack.rig("pinata_"+world,"POPANIM_EFFECTS_PRIZE_PINATA_"+world.upper(),"idle",145)
        for key,src,labels in [
            ("node","WORLDMAP_LEVEL_NODE","unlocked unlocked_animation locked_idle locked_animation finished"),
            ("mini","WORLDMAP_LEVEL_NODE_MINIGAME","unlocked unlocked_animation locked_idle locked_animation finished"),
            ("giant","WORLDMAP_LEVEL_NODE_GARGANTUAR","unlocked unlocked_animation locked_idle locked_animation finished"),
            ("gift","WORLDMAP_GIFTBOX_WORLD_MAP","idle open_idle"),
            ("hologram","WORLDMAP_ZOMBOSS_NODE_HOLOGRAM","open idle idle2 idle3 idle4 laugh"),
            ("ring","UI_UNIVERSE_UNIVERSE_PORTAL","idle"),
            ("iceFront","EFFECTS_FROSTBITE_ICE_BLOCK_PLANT","freeze_idle"),
            ("iceBack","EFFECTS_FROSTBITE_ICE_BLOCK_PLANT_BEHIND","idle"),
            ("iceEnemy","EFFECTS_FROSTBITE_ICE_BLOCK_ZOMBIE","idle"),
            ("iceBehind","EFFECTS_FROSTBITE_ICE_BLOCK_ZOMBIE_BEHIND","idle"),
            ("water","BACKGROUNDS_WATER_SQUARE","Water"),
            ("foam","EFFECTS_WATER_FOAM","water_foam_right water_foam_left"),
            ("ripple","BACKGROUNDS_WATER_ZOMBIE_RIPPLE","ripple"),
            ("flameTop","BACKGROUNDS_BACKGROUND_DARK_BRAZIER_TOP","animation"),
            ("flameBase","BACKGROUNDS_BACKGROUND_DARK_BRAZIER_BOTTOM","animation"),
            ("aura","EFFECTS_PLANTFOOD_FX","plantfood")]:
            pack.rig(key,"POPANIM_"+src,labels,0,centered=True)
        maps = art.maps
        pack.image("home","IMAGE_UI_UNIVERSE_WORLDS_TWISTER")
        upgrades = dict(manual_mowers_1="MANUAL_MOWERS",sunshovel_lvl1="SUN_SHOVEL",
                        sunshovel_lvl2="SUN_SHOVEL",pf_refresh="PLANTFOOD_REFRESH",
                        pf_slots_lvl1="PLANTFOOD_SLOT",starting_sun_lvl1="STARTING_SUN",
                        wallnut_firstaid="WALLNUT_FIRSTAID")
        upgrades["7_slots"]="SEEDBANK_SLOT"
        for key,src in upgrades.items():
            pack.image("upgrade"+key,"IMAGE_WORLDMAP_COMMON_UPGRADE_"+src)
            if key in ("wallnut_firstaid","pf_refresh"):
                pack.ids["rewardupgrade_"+key]=pack.ids["upgrade"+key]
        imported=set()
        for world in WORLDS[1:]:
            pack.rig("boss"+world,"POPANIM_WORLDMAP_ZOMBOSS_NODE_"+world.upper(),"active Active defeated",0,centered=True)
            # The Pirate Seas chest starts completely submerged.
            label=("locked_idle " if world!="pirate" else "")+"unlocked_animation unlocked_idle"
            pack.rig("danger"+world,"POPANIM_WORLDMAP_DANGER_NODE_"+world.upper(),label,0,centered=True)
            for event in maps[world]["m_eventList"]:
                if event["m_eventType"]=="plant":
                    k=event["m_dataString"]
                    pack.image("seed"+k,"IMAGE_UI_PACKETS_"+k.upper())
            for key,p in island_pieces(world,maps[world],art):
                if key in imported:
                    continue
                imported.add(key)
                if key in art.pams:
                    pack.rig(key,key,"",0,scene=True)
                else:
                    pack.image(key,key)
        for k in ("BOTTOM","MID","MINING_CART","TOP"):
            pack.image("rail"+k,"IMAGE_RAILCART_COWBOY_"+k)
        for i,k in enumerate(("alpha","beta","gamma","delta","epsilon"),1):
            pack.rig("link"+k,f"POPANIM_BACKGROUNDS_LINKTILE_{i:02}","animation animation2 animation3",0,centered=True)
        for k in PLANTS+"hotpotato redstinger laser_bean phatbeet moonflower spikerock".split():
            pack.image("seed"+k,"IMAGE_UI_PACKETS_"+k.upper())
        # The campaign's GDI renderer uses these same island sprites as resources.
        for index, k in enumerate(WORLDS[1:], 1):
            key = "IMAGE_UI_UNIVERSE_WORLDS_"+k.upper()
            pack.image("map"+k,key)
            if campaign:
                art.crop(key).save(dest/f"world{index}.png")
        if campaign:
            arrow = art.crop("IMAGE_UI_MAINMENU_MM_ARROW_RIGHT")
            arrow.transpose(Image.Transpose.FLIP_LEFT_RIGHT).save(dest/"world12.png")
            arrow.save(dest/"world13.png")
        for k in WORLDS:
            bg = dict(tutorial="frontlawn",cowboy="oldwest",future="future_temp",modern="frontlawn").get(k,k)
            base = "IMAGE_BACKGROUNDS_"+bg.upper()+"_"
            for suffix in ("","_LEFT","_RIGHT"):
                pack.image(k+suffix,base+"TEXTURE"+suffix)
        for rows in [1,3,5]:
            pack.image("grass"+str(rows),f"IMAGE_BACKGROUNDS_FRONTLAWN_ROW_{rows:02}")
        for key,src,height,labels in [
            ("goldtile","BACKGROUNDS_GOLDTILE",94,"inactive_unused active_idle active inactive_used"),
            ("portal","EFFECTS_MODERN_PORTAL",177,"loop spawn end"),
            ("slider_down","EFFECTS_TILESLIDER_ICEAGE_DOWN",92,"idle"),
            ("slider_up","EFFECTS_TILESLIDER_ICEAGE_UP",92,"idle"),
            ("tide","BACKGROUNDS_WATER_TIDE_LINE",488,"idle"),
            ("drop","EFFECTS_SUN",130,"animation"),("food","EFFECTS_PLANTFOOD_PICKUP",64,"idle animation"),
            ("splat","EFFECTS_SPLAT_PEA",38,"animation"),("soil","EFFECTS_PLANT_PLANTED",53,"animation"),
            ("splatCabbage","EFFECTS_SPLAT_CABBAGEPULT",61,"animation"),
            ("melon","EFFECTS_T_MELON_PROJECTILE",52,"animation"),
            ("splatMelon","EFFECTS_T_SPLAT_MELONPULT",91,"animation"),
            ("megaMelon","EFFECTS_MELON_EXPLODE",151,"plantfood_MelonExplode"),
            ("winter","EFFECTS_T_WINTERMELON_PROJECTILE",52,"animation"),
            ("splatWinter","EFFECTS_T_SPLAT_WINTERMELON",91,"animation"),
            ("megaWinter","EFFECTS_WINTERMELON_EXPLODE",151,"plantfood_WintermelonExplode"),
            ("flowers","EFFECTS_STAR_OBJECTIVE_FLOWER",24,"idle zombies_idle fail_idle win_idle"),
            ("stormBack","EFFECTS_SANDSTORM_REAR",166,"loop intro outro"),
            ("stormFront","EFFECTS_SANDSTORM_TOP",166,"loop intro outro"),
            ("splatKernel","EFFECTS_SPLAT_KERNALPULT_KERNAL",48,"animation"),
            ("splatButter","EFFECTS_SPLAT_KERNALPULT_BUTTER",54,"animation"),
            ("splatRock","EFFECTS_T_SPLAT_PEA_ROCK",48,"animation"),
            ("breath","EFFECTS_SNAPDRAGON_FIRE",177,"animation"),
            ("darkStone","GRAVESTONES_DARK_NOOP",101,"undamaged damage1 damage2 damage3 damage4"),
            ("boom","EFFECTS_POTATOMINE_EXPLOSION",126,"animation"),("cabbage","EFFECTS_T_CABBAGEPULT_PROJECTILE",40,"animation"),
            ("kernel","EFFECTS_T_KERNALPULT_PROJECTILE",30,"animation"),
            ("bloom","EFFECTS_T_BLOOMERANG_PROJECTILE",39,"animation"),
            ("shot","EFFECTS_T_PEA_PROJECTILE",27,"animation"),("glow","EFFECTS_PLANTFOOD_FX",145,"plantfood plantfood_on plantfood_off"),
            ("grave","GRAVESTONES_TUTORIAL_GRAVESTONE",101,"undamaged damage1 damage2 damage3 damage4"),
            ("tomb","GRAVESTONES_EGYPT_HIEROGLYPH",101,"undamaged damage1 damage2 damage3 damage4")]:
            pack.rig(key,"POPANIM_"+src,labels,height)
        plants = art.table("planttypes")
        # Sun-shroom's first label is its small form. The other growth
        # stages share that reference and already include their scale.
        for k,h in zip(PLANTS[:18],[84,84,82,56,95,86,94,86,85,91,88,78,37,30,91,43,90,96],strict=True):
            pack.rig(k,plants[k]["PopAnim"],"idle attack special plantfood damage damage2 plant_idle recover attack2 idle_stage1 special_stage1 idle_stage2 special_stage2 idle_stage3 special_stage3 plantfood_stage1 plantfood_stage2 plantfood_stage3 plantfood_on plantfood_off plantfoodON plantfoodOFF growth_stage1 growth_stage2 plant",h)
        for k,h in zip(PLANTS[18:22],[57,109,89,80],strict=True):
            pack.rig(k,plants[k]["PopAnim"],"idle idle2 idle3 attack attack2 plantfood recover recover2",h)
        for side in ("Rear","Top"):
            pack.rig("cherry"+side,"POPANIM_EFFECTS_CHERRYBOMB_EXPLOSION_"+side.upper(),"explosion",0,centered=True)
        pack.rig("splitpea",plants["splitpea"]["PopAnim"],"idle attack attack2 attack3 plantfood",86)
        pack.rig("chilibean",plants["chilibean"]["PopAnim"],"idle idle2 idle3 plantfood",65)
        pack.rig("peapod",plants["peapod"]["PopAnim"],
                 ["idle","idle2","idle3","idle4","idle5","attack","attack 2","attack 3","attack 4","attack 5",
                  "plantfood_on","plantfood","plantfood_off"],85)
        pack.rig("lightningreed",plants["lightningreed"]["PopAnim"],"idle idle2 idle3 idle4 attack plantfood",94)
        pack.rig("wintermelon",plants["wintermelon"]["PopAnim"],"idle attack plantfood",96)
        pack.rig("tallnut",plants["tallnut"]["PopAnim"],"idle damage damage2",119)
        for tag,src,labels in [
            ("chiliGas","CHILIBEAN_GAS_ATTACK","animation"),("chiliStun","CHILIBEAN_STUN_CLOUD","animation"),
            ("podPea","PEAPOD_PLANTFOOD_GIANTPEA","animation"),("podSplat","SPLAT_GIANTPEA","animation"),
            ("reedCloud","LIGHTNINGREED_PLANTFOOD_CLOUD","plant idle die"),
            ("reedHit","LIGHTNINGREED_HIT","idle"),("reedBolt","LIGHTNINGREED_BOLT","animation"),
            ("cloudBolt","LIGHTNINGREED_PLANTFOOD_BOLT","animation")]:
            pack.rig(tag,"POPANIM_EFFECTS_"+src,labels,0,centered=True)
        pack.rig("coconut","POPANIM_EFFECTS_T_COCONUT_PROJECTILE_EXPLOSION","coconut_projectile coconut_projectile_plantfood",49)
        pack.rig("coconut","POPANIM_EFFECTS_T_COCONUT_PROJECTILE_EXPLOSION","coconut_explosion",193)
        pack.rig("protected","POPANIM_BACKGROUNDS_PROTECT_TILE","animation",96)
        zt = art.table("zombietypes")
        for world,tag,launch in (("egypt","sphinx","rocket_launch"),
                                 ("cowboy","warwagon","rocket_launch"),
                                 ("pirate","plank","rocket_launch_start rocket_launch_loop rocket_launch_fire")):
            pack.rig(tag,zt["zombossmech_"+world]["PopAnim"],
                     "idle intro walk_forward walk_backwards walk_down walk_up jump_start jump_mid jump_land stomp "
                     f"zombie_portal_start zombie_portal_loop zombie_portal_end missile_start {launch} "
                     "die die_idle die_talk die_exit stun_start stun_loop stun_end",298)
        for label,height in (("missile_lock_reticle",87),("missile_explosion",169),("missile",115)):
            pack.rig("rocket","POPANIM_EFFECTS_ZOMBOSS_MISSILE_EXPLOSION_EGYPT",label,height)
            pack.rig("cowboyRocket","POPANIM_EFFECTS_ZOMBOSS_MISSILE_EXPLOSION_COWBOY",label,height)
        for k in WORLDS:
            print("Importing "+k+" animations",flush=True)
            base = BASE[WORLDS.index(k)]
            if k!="modern":
                for code in [base,base+"_flag"]:
                    labels = "walk eat die idle"
                    if code=="cowboy":
                        labels = labels.split()+["dance start","dance loop","dance stop"]
                    pack.rig(code,zt[code]["PopAnim"],labels,160 if code.endswith("flag") else 135)
            pack.rig("mower"+k,"POPANIM_MOWERS_MOWER_"+("WILDWEST" if k=="cowboy" else k.upper()),"idle attack",62)
        for k in SPECIAL:
            if k in ("cowboy_gargantuar","west_bullrider","chicken_farmer","chicken","west_bull"):
                labels,h={
                    "cowboy_gargantuar":("idle walk eat smash_left fire cannon_fire die",222),
                    "west_bullrider":(["zombie idle","zombie walk","zombie eat","zombie die",
                                      "imp fly","imp land","imp get up"],95),
                    "west_bull":(["bull idle","bull walk","bull run","bull eat","bull jump back",
                                  "bull stamp","bull run lead in","bull die"],140),
                    "chicken_farmer":(["idle","walk with chickens","walk","eat","die"],139),
                    "chicken":("idle idle2 chicken_bucket feather_burst",53),
                }[k]
                pack.rig(k,zt[k]["PopAnim"],labels,h)
                continue
            if k in ("prospector","piano","poncho"):
                pack.rig(k,zt[k]["PopAnim"],"idle walk eat die blastoff fly land play",153 if k=="piano" else 139)
                continue
            if k=="egypt_imp":
                pack.rig(k,zt[k]["PopAnim"],"walk idle eat die",86)
                continue
            if k=="cannon":
                pack.rig(k,zt[k]["PopAnim"],"walk idle prep fire die final_die",162)
                continue
            if k=="pirate_imp":
                pack.rig(k,zt[k]["PopAnim"],"walk idle fly land eat die",99)
                continue
            pack.rig(k,zt[k]["PopAnim"],["walk","eat","die","idle","power_up","power","power_down","swing success",
                "fly","attack","fire","walk_norm","eat_norm","break_power","parrot_release","enter"],{"pirate_gargantuar":222,"pharaoh":170,"egypt_gargantuar":222,"ra":158,"explorer":155,"pirate_captain_parrot":64}.get(k,137))
        pack.save()
        (dest/"tracks.tsv").write_text("\n".join("\t".join(map(str,r)) for r in pack.detail))
    (dest/"art.tmp").replace(dest/"art.pak")


if __name__ == "__main__":
    graphics(*map(Path,sys.argv[1:]))
