"""Compile local 13.6.3 textures and author-timed PAM layers into a Direct2D scene pack."""
from pathlib import Path
import functools
import re
import io
import struct
import sys
import zipfile

import numpy as np
from PIL import Image
from animation import Animation, matrix
from modern_ice_plants import ICE_PLANTS, ice_art
from modern_future_plants import FUTURE_PLANTS, future_art
from modern_dark_plants import DARK_PLANTS, dark_art
from modern_dark_foes import DARK_FOES, dark_foes_art, dark_mask
from modern_dark import dark_board_art
from modern_today_plants import TODAY_PLANTS, today_art, today_mask as shadow_mask
from modern_today_foes import TODAY_FOES, today_foes_art, today_mask
from modern_beach import beach_board_art
from modern_beach_plants import BEACH_PLANTS, beach_art
from modern_beach_foes import BEACH_FOES, beach_foes_art, beach_mask
from modern_jurassic import jurassic_board_art
from modern_jurassic_plants import JURASSIC_PLANTS, jurassic_art
from modern_jurassic_foes import JURASSIC_FOES, jurassic_foes_art, jurassic_mask
from modern_neon import neon_board_art, neon_board_mask
from modern_neon_foes import NEON_FOES, neon_foes_art, neon_mask
from modern_neon_plants import NEON_PLANTS, neon_art
from modern_future_foes import FUTURE_FOES, future_foes_art, future_mask
from modern_lost_plants import LOST_PLANTS, lost_art
from modern_ice_foes import ICE_FOES, ice_foes_art, ice_mask
from modern_lost_foes import LOST_FOES, lost_foes_art
from import_assets import ResourceBundle, ManifestReader

WORLDS = "tutorial egypt pirate cowboy iceage lostcity future dark eighties dino beach modern".split()
PLANTS = "peashooter sunflower wallnut potatomine cabbagepult bloomerang kernelpult repeater bonkchoy iceburg snapdragon gravebuster spikeweed sunshroom primalpeashooter lilypad twinsunflower melonpult springbean threepeater coconutcannon cherry_bomb splitpea chilibean peapod lightningreed wintermelon tallnut".split()
BASE = "tutorial mummy pirate cowboy iceage lostcity future dark eighties dino beach tutorial".split()
SPECIAL = "ra swashbuckler explorer seagull camel_segment tomb_raiser egypt_gargantuar egypt_imp barrelroller pirate_captain pirate_captain_parrot pharaoh pirate_gargantuar cannon pirate_imp".split()
SPECIAL.extend(("prospector","poncho","piano"))
SPECIAL.extend(("cowboy_gargantuar","west_bullrider","chicken_farmer","chicken","west_bull"))
PLANTS.extend(ICE_PLANTS)
PLANTS.extend(LOST_PLANTS)
SPECIAL.extend(ICE_FOES)
SPECIAL.extend(LOST_FOES)
SPECIAL.extend(FUTURE_FOES)
PLANTS.extend(FUTURE_PLANTS)
PLANTS.extend(("tool_powertile_alpha","tool_powertile_beta"))
PLANTS.extend(DARK_PLANTS)
SPECIAL.extend(DARK_FOES)
PLANTS.extend(NEON_PLANTS)
SPECIAL.extend(NEON_FOES)
PLANTS.extend(JURASSIC_PLANTS)
SPECIAL.extend(JURASSIC_FOES)
PLANTS.extend(BEACH_PLANTS)
SPECIAL.extend(BEACH_FOES)
PLANTS.extend(TODAY_PLANTS)
PLANTS.append("tool_powertile_gamma")
SPECIAL.extend(TODAY_FOES)


# These textures are drawn at explicit UI sizes or through the PAM's logical
# image rectangle. Raw 768-pixel slices (HUD bank, shadow, butter) and the
# large board / map backdrops keep their native coordinates and page budget.
HD_SPRITES = ("IMAGE_PLANT_", "IMAGE_ZOMBIE_", "IMAGE_EFFECTS_", "IMAGE_MOWERS_",
              "IMAGE_CRAZYDAVE_", "IMAGE_WINNIE_", "IMAGE_STORE_SPEECHBUBBLE2", "IMAGE_NPC_", "IMAGE_GRAVESTONES_",
              "IMAGE_MINIGAME_", "IMAGE_UI_PACKETS_", "IMAGE_UI_DANGERROOM_", "IMAGE_DANGERROOM_",
              "IMAGE_UI_UNIVERSE_", "IMAGE_SPACE_SPIRAL_", "IMAGE_CREDITS_SPACE_DEBRIS_",
              "IMAGE_UI_GENERIC_JALAPENO_DIFFICULTY_", "IMAGE_UI_GENERIC_NAVDOT",
              "IMAGE_UI_MAINMENU_MM_ARROW_RIGHT", "IMAGE_UI_MAINMENU_RADIAL_GLOW_BLUE",
              "IMAGE_NOTES_", "IMAGE_WORLDKEY_", "IMAGE_ENDLEVEL_", "IMAGE_WORLDMAP_COMMON_UPGRADE_")


class Assets:
    def __init__(self, bundle):
        self.bundle = bundle
        self.ent = bundle.entries("Packages")
        self.raw = bundle.section("Packages")
        manifest = ManifestReader(bundle.file("__MANIFESTGROUP__", r"PROPERTIES\RESOURCES.RTON")).read()
        self.pics, self.pams, self.parents = {}, {}, {}
        high = {}
        for group in manifest["groups"]:
            g = group["id"]
            res = group.get("res")
            for item in group.get("resources", []):
                key = item["id"]
                if item["type"] == "PopAnim":
                    self.pams[key] = g, item["path"].upper()
                if res in ("768", "1536"):
                    if item.get("atlas"):
                        self.parents[g, key] = item["path"].upper()+".PTX"
                    if not item.get("parent"):
                        continue
                    if res == "768":
                        self.pics[key] = g, item
                    elif g == "TitleScreen3_1536" or (key.startswith(HD_SPRITES)
                                                     and key != "IMAGE_EFFECTS_KERNELPULT_PROJECTILE_BUTTER"):
                        high[key] = g, item
        self.pics.update(high)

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

    def rig(self, tag, key, labels, height, scene=False, centered=False, origin=None):
        group, name = self.art.pams[key]
        a = Animation(self.art.bundle.file(group,name))
        if not a.main[1] and len(a.main[2])==1:a.main[1]["idle"]=0
        # Keep all object-space transforms. Each armor state uses the same hand and foot pivot.
        hidden = {"ink","butter","zombie_shoulder_armor","_custom","_particles","ground_swatch","ground_swatch_plane"}
        if tag=="dark":hidden.discard("zombie_shoulder_armor")
        mask = {}
        if tag in ("west_bull","west_bull_veteran"):
            # The bull reuses damaged eye and leg sprites across several joints.
            for _,_,frames in a.sprites:
                layers=[v.resource for v in frames[0] if v.nested]
                if any(a.sprites[i][0].startswith("damage2_") for i in layers):
                    mask[layers[0]]=1 if len(layers)==3 else 3
        for j,(s,_,_) in enumerate(a.sprites):
            if tag=="primalwallnut" and s.startswith("wallnut_plantfood_armor_0"):mask[j]=int(s[-1])
            if tag=="bowlingbulb" and s.startswith(("bulb1_","bulb2_","bulb3_")) and not s.endswith(("_stem","_unloaded")):mask[j]=1<<(int(s[4])-1)
            if tag in TODAY_FOES:today_mask(mask,j,s,tag)
            if tag in TODAY_PLANTS:shadow_mask(mask,j,s,tag)
            if tag in BEACH_FOES or tag in ("beach","beach_flag","beachBoard"):beach_mask(mask,j,s,tag)
            if tag in JURASSIC_FOES or tag in ("dino","dino_flag"):jurassic_mask(mask,j,s,tag)
            if tag in NEON_FOES or tag=="neonCab":neon_mask(mask,j,s,tag)
            if tag in ("stageTop","stageBase","speakers","band"):neon_board_mask(mask,j,s,tag)
            if tag=="celerystalker" and s.startswith("celery_wally_arm") and s.endswith(("damaged1","damaged2","undamaged")):
                mask[j]=1 if s.endswith("undamaged") else 1+int(s[-1])
            if tag in DARK_FOES or tag=="dark":dark_mask(mask,j,s,tag)
            if tag=="peanut" and s.startswith("Plantfood_Helmet2"):
                mask[j]=1 if s=="Plantfood_Helmet2" else 1+int(s[-1])
            if tag=="dragon" and s.startswith("dragon_damage_"):
                mask[j]=1<<("jaw","nose","snout","cheek","beak","eye","eyeball").index(s[14:])
            if tag in FUTURE_FOES or tag=="future_jetpack":future_mask(mask,j,s,tag)
            if tag in ("iceage_gargantuar","iceage_dodo"):ice_mask(mask,j,s,tag)
            if tag=="endurian":
                if s.startswith("armor_damage_"):mask[j]=int(s[13])
                elif s.startswith("PF_spike") or s=="PF_armor_1":mask[j]=1
                elif s in ("armor2","armor_3"):mask[j]=int(s[-1])
            if tag=="gondola" and s.startswith("Damage_State_"):
                mask[j]=int(s.split("_")[2])
            if tag=="mammoth" and "_damage" in s and s[-1].isdigit():
                mask[j]=int(s[-1])+1
            if tag=="glacier" and s.startswith("damage_0"):
                mask[j]=int(s[-1])+1
            if tag=="iceWall" and s.startswith("glacier_block_damage"):
                mask[j]=int(s[-1])+1
            if tag=="lostTent" and s.startswith("tent_full"):
                mask[j]=1 if s=="tent_full" else int(s[-1])+1
            if tag=="lostcity_bug" and s.endswith(("_dmg","neardmg")):mask[j]=8
            if tag in ("cowboy_gargantuar","lostcity_gargantuar","egypt_gargantuar","pirate_gargantuar") and ("zombie_imp" in s or s=="Zombie_gargantuar_whiterope"):
                mask[j]=1
            if tag=="explorer" and s.startswith(("torch_fire","torch_end_lit")):mask[j]=1
            if tag=="pirate_captain" and s.startswith("parrot_"):mask[j]=1
            if tag=="camel_segment":
                board = re.fullmatch(r"_zombie_camel_board_(head|hump|tail)_(norm|damage1|damage2)",s)
                if board:
                    mask[j]=1+3*("head","hump","tail").index(board[1])+("norm","damage1","damage2").index(board[2])
            if tag=="pharaoh" and s.startswith("zombie_egypt_sarcophagus_"):
                mask[j]=1 if s.endswith("norm") else 1+int(s[-1])
            if tag in ("west_bull","west_bull_veteran"):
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
            # Shark and Rex accumulate damage. Their PAMs mix bare and
            # Zomboss-prefixed state names, including on the same cockpit.
            if tag in ("shark","rex") and "damage_state_" in s.lower():
                mask[j]=1<<(int(s.lower().split("damage_state_")[1][0])-1)
            elif s.startswith("Zomboss_Damage_State_"):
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
                    if tag=="moonflower" and sprite is a.main:armor=1
                    resource,w,h,local = a.images[layer.resource]
                    if resource not in self.art.pics:
                        raise KeyError((tag,resource))
                    tile,tw,th = self.tile(resource,color)
                    x = t @ local
                    if abs(x[0,0]*x[1,1]-x[1,0]*x[0,1])<1e-8:
                        continue
                    yield tile,slots.setdefault(identity,len(slots)+1) if scene else armor,alpha,x,w,h,tw,th
        ref = (220,272,.64) if tag=="tutorial_gargantuar" else None  # Anchor at the soles, ignoring pole padding.
        if origin is not None:
            # NPCDataSheet offsets are in 600-high UI units. Keep the PAM
            # origin for every pose, including the offscreen entrance frames.
            ref = (int(origin["mX"]*1.28)/.64, int(origin["mY"]*1.28)/.64, .64)
        if tag.startswith("pinata_"):
            # Anchor all four clips to the idle art, including the pile and confetti.
            labels="idle explode idle_pile tap_pile"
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
            if tag in ("west_bull","west_bull_veteran","west_bullrider"):
                if label=="bull jump back":release=a.commands["launch"][0]-start
                label=label.split(" ",1)[1]
            payload = bytearray()
            lo,hi = np.full(2,np.inf),np.full(2,-np.inf)
            for i in range(start,end):
                ls = list(parts(a.main,i,matrix()))
                payload.extend(struct.pack("<I",len(ls)))
                for tile,arm,alpha,m,w,h,tw,th in ls:
                    if ref is None and (not arm or tag in TODAY_PLANTS or tag=="bowlingbulb" or (tag in ("lostTent","neonCab","pharaoh","camel_segment") and arm==1)):
                        corners = m[:2]@np.array([[0,w,0,w],[0,0,h,h],[1,1,1,1]])
                        lo = np.minimum(lo,corners.min(axis=1))
                        hi = np.maximum(hi,corners.max(axis=1))
                    payload.extend(struct.pack("<II7f",tile,arm,alpha,m[0,0]*w/tw,m[1,0]*w/tw,m[0,1]*h/th,m[1,1]*h/th,m[0,2],m[1,2]))
            if ref is None:
                if not np.isfinite(lo).all() or hi[1]<=lo[1]:
                    raise ValueError("No visible reference for "+tag)
                # The throwing arm extends well behind the base. Center
                # the plant on its authored pivot, even as the arm moves.
                center = 195 if tag in ("kernelpult","cabbagepult","melonpult","wintermelon","pepperpult") else (hi[0]+lo[0])/2
                ref = (center,hi[1],height/(hi[1]-lo[1]))
            if tag=="peapod":
                label=label.replace(" ","")
            # Frostbite and Lost City capitalize the same looping boss marker.
            if label=="Active" and key.startswith("POPANIM_WORLDMAP_ZOMBOSS_NODE_"):
                label="active"
            self.tracks.append(encode(tag+"/"+label)+struct.pack("<IIi3f",a.fps,end-start,release,*ref)+payload)
            self.detail.append((tag,label,a.fps,end-start,release))
        if ref is None or not labels:
            raise ValueError("No matching labels for "+key)

    def save(self):
        if len({(tag,label) for tag,label,*_ in self.detail})!=len(self.tracks):
            raise ValueError("Duplicate animation track in art pack")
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



def first_projectiles(res):
    """Follow the original seed roster into its actions and first Adventure tier."""
    plants, props = res.table("planttypes"), res.table("plantproperties")
    levels, shots = res.table("plantlevels"), res.table("projectiletypes")
    def ref(value):
        return value.removeprefix("RTID(").split("@")[0]
    seen = set()
    for plant in PLANTS[:28]:
        for action in props[ref(plants[plant]["Properties"])].get("Actions",[]):
            if not action.get("Projectile"):
                continue
            key = ref(action["Projectile"])
            if key in seen:
                continue
            seen.add(key)
            sheet = shots[key]
            tier = levels[plant]["PlantTier"][0]-1
            def clip(name):
                pam = sheet.get(name)
                if not pam:
                    return ""
                labels = sheet[name+"AnimationToPlay"]
                return pam+"/"+labels[min(tier,len(labels)-1)]
            yield key,sheet,clip("AttachedPAM"),clip("ImpactPAM")


def reward_keys(pack):
    for world in WORLDS[2:]:
        pack.image("rewardworldkey_"+world,"IMAGE_WORLDKEY_ICON_KEY_"+world.upper())
        pack.image("rewarddangerroom_"+world,"IMAGE_UI_HUD_WORLDMAP_WORLDKEY")


def universe_art(pack):
    # The opening screen reads only this prefix of the track table. Keep both
    # rigs on the same 390-unit canvas so opening or closing cannot shift them.
    pack.rig("ring","POPANIM_UI_UNIVERSE_UNIVERSE_PORTAL","open idle close unlock",0,centered=True)
    pack.rig("worldLock","POPANIM_UI_UNIVERSE_WORLD_LOCK","idle open",0,centered=True)
    if len(pack.tracks)!=6:
        raise ValueError("Missing World Select portal or lock animation")
    for name,src in dict(skyDust="SPACE_SPIRAL_SPACE_DUST",skySpiral="SPACE_SPIRAL_SPACE_SPIRAL",
                         skyRadial="SPACE_SPIRAL_RADIAL_SPACE_GRADIENT",
                         skySecondary="SPACE_SPIRAL_SECONDARY_SPACE_GRADIENT",
                         skyClock="CREDITS_SPACE_DEBRIS_CLOCK",skyHourglass="CREDITS_SPACE_DEBRIS_HOURGLASS",
                         skyPyramid="CREDITS_SPACE_DEBRIS_PYRAMID",
                         skyTwinkle="EFFECTS_PRIZE_TWINKLE_PRIZE_TWINKLE_18X18",
                         pepper="UI_GENERIC_JALAPENO_DIFFICULTY_ICON",
                         pepperBg="UI_GENERIC_JALAPENO_DIFFICULTY_ICON_BG").items():
        pack.image(name,"IMAGE_"+src)


def graphics(apk, obb, dest, campaign=None):
    dest.mkdir(exist_ok=True,parents=True)
    art = Assets(ResourceBundle(obb))
    # Windows may still have an identical font mapped after the game exits.
    for name,source in (("garden","FBUSV8C5EI"),("terror","HOUSE OF TERROR"),
                        ("brianne","BRIANNETOD"),("pico","PICO12__")):
        font=dest/(name+".ttf")
        font_data=art.bundle.file("LoadingFonts","PRIMEFONTS\\"+source+".TTF")
        if font.exists() and font.read_bytes()==font_data:
            font.touch()
        else:
            font.write_bytes(font_data)
    banner = art.crop("IMAGE_TITLEBACKGROUNDS_BACKDROP_C").convert("RGBA")
    banner.save(dest/"title.png")
    with zipfile.ZipFile(apk) as z:
        icon = Image.open(io.BytesIO(z.read("res/qC.webp"))).convert("RGBA")
        icon.save(dest/"pvz2.ico",sizes=[(16,16),(32,32),(48,48),(64,64),(128,128)])
    with (dest/"art.tmp").open("wb") as out:
        out.write(b"PVZ1363A")
        pack = Pack(art,out)
        universe_art(pack)
        clips = {}
        for _,_,flight,impact in first_projectiles(art):
            for path in (flight,impact):
                if path:
                    pam,label = path.split("/")
                    clips.setdefault(pam,set()).add(label)
        # The powered coconut switches pose through its own animation rig.
        clips["POPANIM_EFFECTS_T_COCONUT_PROJECTILE_EXPLOSION"].add("coconut_projectile_plantfood")
        for pam,labels in clips.items():
            pack.rig(pam,pam,sorted(labels),0,centered=True)
        # Use the PAM canvas origin for board effects and foot pivots for silhouettes.
        for tag,src,labels,height in [
            ("mowerSpawn","MOWER_SPAWN","animation",0),
            ("mowerHit","MOWER_ZOMBIE_HIT","animation",0),
            ("busterDirt","GRAVEBUSTER_DIRT","idle gravebuster_dirt_fade",0),
            ("boom","POTATOMINE_EXPLOSION","animation",0),
            ("breath","SNAPDRAGON_FIRE","animation animation2",0),
            ("uproot","PLANT_UNPLANTED","animation",55),
            ("scorch","PLANT_BURNT","animation",86),
            ("ash","ZOMBIE_ASH","animation",139),
            ("ashBig","ZOMBIE_BIG_ASH","animation",210),
            ("ashImp","ZOMBIE_IMP_ASH","animation",86),
            ("shock","ZOMBIE_SHOCK","animation",139),
            ("shockBig","ZOMBIE_BIG_SHOCK","animation",210),
            ("shockImp","ZOMBIE_IMP_SHOCK","animation",86),
            ("shockBird","ZOMBIE_CHICKEN_SHOCK","animation",53),
            ("ashGarg","ZOMBIE_GARGANTUAR_ASH","animation",0),
            ("shockGarg","ZOMBIE_GARGANTUAR_SHOCK","animation",0),
            ("ashBalloon","ZOMBIE_MODERN_BALLOON_ASH","animation",0),
            ("shockBalloon","ZOMBIE_MODERN_BALLOON_SHOCK","animation",0),
            ("ashBug","ZOMBIE_LOSTCITY_BUG_ASH","animation",0),
            ("shockBug","ZOMBIE_LOSTCITY_BUG_SHOCK","animation",0),
            ("ashJane","ZOMBIE_LOSTCITY_JANE_ASH","animation",0),
            ("shockJane","ZOMBIE_LOSTCITY_JANE_SHOCK","animation",0),
            ("ashGull","ZOMBIE_SEAGULL_ASH","animation",0),
            ("shockGull","ZOMBIE_SEAGULL_SHOCK","animation",0),
            ("shockDodo","ZOMBIE_DODO_SHOCK","animation",0),
            ("shockBull","ZOMBIE_BULL_SHOCK","animation",0),
            ("stunStars","ZOMBIE_STUN_EFFECT","stun_fx",0),
            ("sunCarrier","ZOMBIE_SUN_EFFECT","animation",0),
            ("beanFlash","SUNBEAN_PLANTFOOD_EFFECT_OVERLAY2","animation",0),
            ("tombBone","ZOMBIE_EGYPT_TOMBRAISER_BONE_HIT","animation",0),
            ("crown","ZOMBIE_HAT_SWITCH_EFFECT","animation animation2",0),
            ("blastOff","ZOMBIE_PROSPECTOR_BLAST_OFF","animation animation2",0),
            ("smokeArc","ZOMBIE_PROSPECTOR_SMOKE_ARC","animation animation2 animation3",0),
            ("breaker","WATER_BREAKER","water_breaker_right water_breaker_left",0),
            ("fanWind","ZOMBOSS_TURBINE_WIND","animation",0),
            ("fanPull","ZOMBOSS_PLANT_PULLED","animation animation2 animation3",0),
            ("jamChange","ZOMBOSS_TRANSFORM_EFFECT","zomboss_transform",0),
            ("bossDebris","ZOMBOSS_DAMAGE_CHUNKS","animation animation2 animation3",0),
            ("bossExit","ZOMBOSS_TELEPORT_BALL_EXIT","animation",0),
            ("bossOrb","ZOMBOSS_TELEPORTATION_BALL","start loop",0),
            ("riseDirt","DIRT_SPAWN_DIRT","tomb_dirt_anim",0),
            ("riseGrass","DIRT_SPAWN_GRASS","tomb_dirt_anim",0),
            ("risePlank","DIRT_SPAWN_PIRATE","tomb_dirt_anim",0),
            ("riseFuture","DIRT_SPAWN_FUTURE","tomb_dirt_anim",0),
            ("burnGround","SCORCHED_EARTH","animation animation2",0),
            ("burnEdge","SCORCHED_EARTH_EDGE","animation animation2",0),
            ("burnTile","SCORCHED_EARTH_TILE","animation animation2 animation3",0),
            ("snapFlare","SNAPDRAGON_PLANTFOOD_FIREBALLS","animation animation2",0),
            ("spikeFood","SPIKEWEED_PLANTFOOD_SPIKES","action",0),
            ("buzzSaw","SPIKEWEED_PLANTFOOD_BUZZSAW","BuzzSaw_Up BuzzSaw_Idle BuzzSaw_Down",0),
            ("pepperSmall","PEPPERPULT_PROJECTILE_SMALL","animation",0),
            ("pepperSmallHit","PEPPERPULT_PROJECTILE_SPLAT","animation",0),
            ("citrusCharge","CITRON_PLANTFOOD_LIGHTNING_CHARGE","Citron_Plantfood_Lightning_Charge",0),
            ("citrusShock","CITRON_PLANTFOOD_SHOCK","animation animation2 animation3",0),
            ("potatoSteam","HOTPOTATO_STEAMFX","animation",0),
            ("dustTomb","TOMBSTONE_EGYPT_HIEROGLYPH_DAMAGE","animation animation2 animation3 animation4",0),
            ("dustGrave","TOMBSTONE_TUTORIAL_DAMAGE","animation animation2 animation3 animation4",0),
            ("steam","HOTPOTATO_ICEBLOCK_STEAMFX","animation",0),
            ("puddle","HOTPOTATO_ICEBLOCK_PUDDLE","animation animation3",0),
            ("kaleBack","HURRIKALE_BACK_EFFECT","attack",0),
            ("fumeHit","FUMESHROOM_BUBBLES_HIT","animation",0),
            ("rotorFlash","T_ROTORUTABAGA_MUZZLE_BURST","animation animation2 animation3",0),
            ("expirePuff","MUSHROOM_EXPIRATION","animation",0),
            ("magFlash","MAGNIFYING_GRASS_PLANTFOOD_HIT","idle",0),
            ("magOrigin","MAGNIFYING_GRASS_PLANTFOOD_ORIGIN","start idle",0),
            ("magInput","MAGNIFYING_GRASS_PLANTFOOD_BEAM_IN","idle",0),
            ("magCap","MAGNIFYING_GRASS_PLANTFOOD_BEAM_CAP","animation",0),
            ("magEnd","MAGNIFYING_GRASS_PLANTFOOD_ENDCAP","idle",0),
            ("tongueJoint","TOADSTOOL_TONGUE_ROTATING_CONNECTOR","tongue_base",0),
            ("redSplash","POWER_POTION_SPLASH_EFFECT","animation",0),
            ("pinkSplash","SPEED_POTION_SPLASH_EFFECT","animation",0),
            ("packPop","LOSTCITY_PACK_BACKPACK","animation3",0),
        ]:
            pack.rig(tag,"POPANIM_EFFECTS_"+src,labels,height,centered=height==0)
        pack.image("leafBuy","IMAGE_UI_HUD_INGAME_PLANTFOOD_BUY_CONFIRMATION")
        pack.image("leafPlus","IMAGE_UI_HUD_INGAME_COIN_BUY")
        pack.image("powerTray","IMAGE_UI_POWERUPS_POWERUP_FRAME")
        puzzle=art.table("propertysheets")["LevelPowerupsBeghouled"]["Powerups"]
        icons={o["objdata"]["TypeName"]:o["objdata"].get("UIImageName") for o in art.objects("poweruptypes")}
        for tag,key in zip(("power4","power5","matchZap"),puzzle,strict=True):
            for state in ("","_DOWN"):pack.image(tag+state,icons[key]+state)
        pack.rig("crater","POPANIM_EFFECTS_CRATER","idle",0,centered=True)
        pack.image("powerPrice","IMAGE_UI_POWERUPS_POWERUP_COST")
        pack.rig("powerFire","POPANIM_EFFECTS_POWER_UP_FIRE","animation animation2",0,centered=True)
        pack.rig("fireCell","POPANIM_EFFECTS_POWER_UP_FIRE_IMPACT","animation animation2 animation3",0,centered=True)
        for i,suffix in enumerate(("ICE","SWEEP","SHOCK","FLAMETHROWER")):
            for state in ("","_DOWN"):
                pack.image("power"+str(i)+state,"IMAGE_UI_POWERUPS_POWER_"+suffix+state)
            if i<3:pack.image("snow"+str(i),"IMAGE_EFFECTS_POWER_UP_ICE_PROJECTILE"+str(i+1))
        for tag,key,labels in (("flickPower","POWER_UP_ZOMBIE_FLICK","animation"),
                               ("zapPower","POWER_UP_LIGHTNING","animation animation2 attack attack2"),
                               ("icePower","T_SPLAT_SNOW_PEA","animation animation2 animation3")):
            pack.rig(tag,"POPANIM_EFFECTS_"+key,labels,0,centered=True)
        talk="anim_idle anim_enter anim_smalltalk anim_mediumtalk anim_blahblah anim_leave"
        npcs=art.table("npcs")
        for tag,name,labels in (("narrDave","CrazyDave",talk+" anim_crazyblahblah"),("narrPenny","Winnie",talk)):
            actor=npcs[name]
            pack.rig(tag,actor["PopAnim"],labels,0,origin=actor["ArtCornerPosition"])
        pack.rig("narrZomboss","POPANIM_NPC_NARRATIONICONS_ZOMBOSS","anim_idle anim_enter anim_leave",215)
        pack.image("narrBubble","IMAGE_STORE_SPEECHBUBBLE2")
        pack.image("opening","opening",banner)
        for metal in ("silver","gold"):
            pack.rig(metal+"Coin","POPANIM_EFFECTS_COIN_"+metal.upper(),"animation",0,centered=True)
        pack.image("coinBank","IMAGE_UI_HUD_INGAME_COIN")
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
                            leafFilling="PLANTFOOD_BANK_FILLING_SLOT",leafCollect="PLANTFOOD_BANK_COLLECT",
                            leafBtn="PLANTFOOD_BUTTON",leafDown="PLANTFOOD_BUTTON_DOWN",
                            fill="PROGRESS_METER_FILL",flag="PROGRESS_METER_FLAG_DEFAULT",
                            pole="PROGRESS_METER_FLAG_POLE").items():
            pack.image(key,"IMAGE_UI_HUD_INGAME_"+src)
        # The white recharge mask is color-modulated by the original UI.
        pack.ids["recharging"] = pack.tile("IMAGE_UI_PACKETS_COOLDOWN",(15,24,46))[0]
        pack.rig("streetEye","POPANIM_UI_EYEBALL_ICON",[f"{label}{i}" for i in range(1,6) for label in ("idle","eyemove")],56)
        pack.image("star","IMAGE_WORLDMAP_COMMON_STAR")
        pack.image("return","IMAGE_UI_HUD_WORLDMAP_BUTTONS_HUD_BACK_NORMAL")
        pack.image("glow","IMAGE_UI_MAINMENU_RADIAL_GLOW_BLUE")
        pack.image("next","IMAGE_UI_MAINMENU_MM_ARROW_RIGHT")
        pack.image("prev","leftArrow",art.crop("IMAGE_UI_MAINMENU_MM_ARROW_RIGHT").transpose(Image.Transpose.FLIP_LEFT_RIGHT))
        for key,src in dict(
            ready="UI_PACKETS_READY",chosen="UI_PACKETS_SELECTED",selection="UI_PACKETS_SELECT",
            chosenPrice="UI_PACKETS_PRICE_TAB_SELECTED",chooserBack="UI_CHOOSER_SEEDPACKET9SLICE_BKGD",
            chooserTop="UI_CHOOSER_GRADIENT_TOP",chooserBottom="UI_CHOOSER_GRADIENT_BOTTOM",
            viewStreet="UI_HUD_INGAME_VIEWZOMBIES_BUTTON",viewStreetDown="UI_HUD_INGAME_VIEWZOMBIES_BUTTON_DOWN",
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
        pack.image("victoryBag","IMAGE_ENDLEVEL_MONEYBAG")
        pack.image("rewardmapgadget","IMAGE_ENDLEVEL_MAPGADGET")
        reward_keys(pack)
        pack.image("rewardnote_future","IMAGE_NOTES_ZOMBIENOTE_FUTURE")
        pack.image("rewardupgrade_manual_mowers_1","IMAGE_WORLDMAP_COMMON_UPGRADE_MANUAL_MOWERS")
        pack.rig("pinata_future","POPANIM_EFFECTS_PRIZE_PINATA_FUTURE","idle",145)
        pack.image("rewardnote_lostcity","IMAGE_NOTES_ZOMBIENOTE_LOSTCITY")
        pack.rig("pinata_lostcity","POPANIM_EFFECTS_PRIZE_PINATA_LOST","idle",145)
        pack.image("rewardnote_iceage","IMAGE_NOTES_ZOMBIENOTE_ICEAGE")
        pack.image("rewardnote_cowboy","IMAGE_NOTES_ZOMBIENOTE_COWBOY")
        pack.image("rewardupgrade_7_slots","IMAGE_WORLDMAP_COMMON_UPGRADE_SEEDBANK_SLOT")
        for tag,key in (("bossMeter","ZOMBOSS_PROGRESS_METER"),("bossFill","PROGRESS_METER_ZOMBOSS_FILL"),
                        ("bossHead","PROGRESS_METER_ZOMBOSS_HEAD"),("bossNotch","PROGRESS_METER_ZOMBOSS_NOTCH")):
            pack.image(tag,"IMAGE_UI_HUD_INGAME_"+key)
        for world in ("egypt","pirate","cowboy","iceage"):
            pack.rig("pinata_"+world,"POPANIM_EFFECTS_PRIZE_PINATA_"+world.upper(),"idle",145)
        for key,src,labels in [
            ("node","WORLDMAP_LEVEL_NODE","unlocked unlocked_animation locked_idle locked_animation finished"),
            ("mini","WORLDMAP_LEVEL_NODE_MINIGAME","unlocked unlocked_animation locked_idle locked_animation finished"),
            ("giant","WORLDMAP_LEVEL_NODE_GARGANTUAR","unlocked unlocked_animation locked_idle locked_animation finished"),
            ("gift","WORLDMAP_GIFTBOX_WORLD_MAP","idle open_idle"),
            ("hologram","WORLDMAP_ZOMBOSS_NODE_HOLOGRAM","open idle idle2 idle3 idle4 laugh"),
            ("iceFront","EFFECTS_FROSTBITE_ICE_BLOCK_PLANT","freeze_idle freeze_start"),
            ("iceBack","EFFECTS_FROSTBITE_ICE_BLOCK_PLANT_BEHIND","idle"),
            ("iceEnemy","EFFECTS_FROSTBITE_ICE_BLOCK_ZOMBIE","idle"),
            ("iceBehind","EFFECTS_FROSTBITE_ICE_BLOCK_ZOMBIE_BEHIND","idle"),
            ("frost","EFFECTS_FROSTBITE_CHILL_PLANT","chill_stage1 chill_stage2"),
            ("iceBreak","EFFECTS_FROSTBITE_ICE_BLOCK_PARTICLES","animation"),
            ("iceWall","EFFECTS_ZOMBOSS_GLACIER_BLOCK","idle"),
            ("glacier","EFFECTS_ZOMBOSS_GLACIER_MIDDLE","animation animation2 animation3"),
            ("glacierTop","EFFECTS_ZOMBOSS_GLACIER_TOP","animation"),
            ("glacierBottom","EFFECTS_ZOMBOSS_GLACIER_BOTTOM","animation"),
            ("glacierFog","EFFECTS_ZOMBOSS_GLACIER_FOGGING","animation"),
            ("water","BACKGROUNDS_WATER_SQUARE","Water"),
            ("foam","EFFECTS_WATER_FOAM","water_foam_right water_foam_left"),
            ("ripple","BACKGROUNDS_WATER_ZOMBIE_RIPPLE","ripple"),
            ("flameTop","BACKGROUNDS_BACKGROUND_DARK_BRAZIER_TOP","animation"),
            ("flameBase","BACKGROUNDS_BACKGROUND_DARK_BRAZIER_BOTTOM","animation")]:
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
            pack.rig("link"+k,f"POPANIM_BACKGROUNDS_LINKTILE_{i:02}","animation animation2 animation3 animation4 animation5",0,centered=True)
        pack.rig("connect","POPANIM_EFFECTS_LINKTILE_CONNECT","connect_on connectl_idle connect_off",0,centered=True)
        pack.rig("bombSun","POPANIM_EFFECTS_SUN_BOMB","animation animation2 animation3 transition attack normalSunIdle",0,centered=True)
        pack.rig("bombBeam","POPANIM_EFFECTS_SUN_BOMB_BEAM","animation animation2 animation3",0,centered=True)
        # HomeWorld is a property of the seed, independent of the lawn it is on.
        for world in WORLDS[1:]:
            tag="MODERNDAY" if world=="modern" else world.upper()
            pack.image("frame"+world,"IMAGE_UI_PACKETS_"+tag)
        pack.image("premium","IMAGE_UI_PACKETS_READY_PREMIUM")
        pack.image("chosenPremium","IMAGE_UI_PACKETS_SELECTED_PREMIUM")
        pack.image("premiumPrice","IMAGE_UI_PACKETS_PRICE_TAB_PREMIUM")
        for k in PLANTS:
            pack.image("seed"+k,"IMAGE_UI_PACKETS_"+k.upper().replace("TOOL_","TOOLS_"))
        for k in "applemortar bombegranate caulipower electriccurrant goldbloom jalapeno kiwibeast powerlily snowpea solartomato squash torchwood wasabiwhip".split():
            pack.image("seed"+k,"IMAGE_UI_PACKETS_"+k.upper())
        pack.image("prizeCard","IMAGE_UI_STORE_GACHA_PINATA_GENERAL_CARD")
        for tag,source in (("zoneFace","CARD_FACE"),("zoneBack","CARD_BACK"),("zoneSun","CARD_SUN"),
                           ("zoneMower","CARD_MOWER"),("zoneLeaf","CARD_PLANTFOOD"),("zoneActive","ACTIVE_STATE")):
            pack.image(tag,"IMAGE_DANGERROOM_"+source)
        for tag,source in (("zoneBg","DR_BG"),("zoneSmallMower","MOWER"),("zoneSmallLeaf","PLANTFOOD_ICON"),
                           ("zoneX","RED_X"),("zoneCoin","COIN_MIDSIZE")):
            pack.image(tag,"IMAGE_UI_DANGERROOM_"+source)
        pack.rig("prizeReveal","POPANIM_EFFECTS_PINATA_PRIZE_REVEAL","prize_reveal prize_idle",185)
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
            ("mold","EFFECTS_STAR_OBJECTIVE_MOLD",82,"idle fail win"),
            ("firetile","BACKGROUNDS_FIRETILE",94,"firetile_up firetile_down"),
            ("bouldertile","BACKGROUNDS_BOULDERTILE",94,"bouldertile_up bouldertile_down"),
            ("trapFire","EFFECTS_ZOMBOSS_LOSTCITY_FIRE",130,"idle idle2 idle3"),
            ("boulder","EFFECTS_ZOMBOSS_LOSTCITY_BOULDER",101,"animation"),
            ("planeShadow","EFFECTS_ZOMBOSS_LOSTCITY_AIR_STRIKE_SHADOW",180,"animation"),
            ("sandbag","EFFECTS_ZOMBOSS_LOSTCITY_SANDBAG",63,"idle hit"),
            ("goldtile","BACKGROUNDS_GOLDTILE",94,"inactive_unused active_idle active inactive_used"),
            ("portal","EFFECTS_MODERN_PORTAL",177,"loop spawn end"),
            ("slider_down","EFFECTS_TILESLIDER_ICEAGE_DOWN",92,"idle active_start active_idle active_end"),
            ("slider_up","EFFECTS_TILESLIDER_ICEAGE_UP",92,"idle active_start active_idle active_end"),
            ("tide","BACKGROUNDS_WATER_TIDE_LINE",488,"idle"),
            ("drop","EFFECTS_SUN",130,"animation transition_red red"),("food","EFFECTS_PLANTFOOD_PICKUP",0,"idle animation animation2"),
            ("splat","EFFECTS_SPLAT_PEA",38,"animation"),("soil","EFFECTS_PLANT_PLANTED",53,"animation"),
            ("flowers","EFFECTS_STAR_OBJECTIVE_FLOWER",24,"idle zombies_idle fail_idle win_idle"),
            ("snowBack","EFFECTS_SNOWSTORM_REAR",166,"loop intro outro"),
            ("snowFront","EFFECTS_SNOWSTORM_TOP",166,"loop intro outro"),
            ("frostWind","EFFECTS_FROSTBITE_CHILL_WIND",99,"animation"),
            ("stormBack","EFFECTS_SANDSTORM_REAR",166,"loop intro outro"),
            ("stormFront","EFFECTS_SANDSTORM_TOP",166,"loop intro outro"),
            ("darkStone","GRAVESTONES_DARK_NOOP",101,"undamaged damage1 damage2 damage3 damage4"),
            ("glow","EFFECTS_PLANTFOOD_FX",145,"plantfood plantfood_on plantfood_off"),
            ("grave","GRAVESTONES_TUTORIAL_GRAVESTONE",101,"undamaged damage1 damage2 damage3 damage4"),
            ("tomb","GRAVESTONES_EGYPT_HIEROGLYPH",101,"undamaged damage1 damage2 damage3 damage4")]:
            pack.rig(key,"POPANIM_"+src,labels,height,centered=key=="food")
        plants = art.table("planttypes")
        # Sun-shroom's first label is its small form. The other growth
        # stages share that reference and already include their scale.
        for k,h in zip(PLANTS[:18],[84,84,82,56,95,86,94,86,85,91,88,78,37,30,91,43,90,96],strict=True):
            extra = {"lilypad":" idle3 idle4 idle5 water","repeater":" plantfood2","gravebuster":" attack1",
                     "snapdragon":" idle3","bonkchoy":" idle3","wallnut":" damage3",
                     "sunshroom":" idle2_stage1 idle2_stage2 idle2_stage3"}.get(k,"")
            pack.rig(k,plants[k]["PopAnim"],"idle idle2 attack special plantfood damage damage2 plant_idle recover attack2 idle_stage1 special_stage1 idle_stage2 special_stage2 idle_stage3 special_stage3 plantfood_stage1 plantfood_stage2 plantfood_stage3 plantfood_on plantfood_off plantfoodON plantfoodOFF growth_stage1 growth_stage2 plant"+extra,h)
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
        ice_art(pack,plants)
        lost_art(pack,plants)
        future_art(pack,plants)
        dark_art(pack,plants)
        neon_art(pack,plants)
        jurassic_art(pack,plants)
        beach_art(pack,plants)
        today_art(pack,plants)
        pack.image("rewardnote_modern","IMAGE_NOTES_ZOMBIENOTE_MODERN")
        pack.image("rewardworldtrophy_modern","IMAGE_ENDLEVEL_MODERN_TROPHY")
        pack.rig("pinata_modern","POPANIM_EFFECTS_PRIZE_PINATA_MODERN","idle",145)
        for direction in ("down","up"):
            pack.rig("slider_"+direction+"_modern","POPANIM_EFFECTS_TILESLIDER_MODERN_"+direction.upper(),
                     "idle active_start active_idle active_end",92)
        for tag,src,labels in [
            ("chiliGas","CHILIBEAN_GAS_ATTACK","animation"),("chiliStun","CHILIBEAN_STUN_CLOUD","animation"),
            ("reedCloud","LIGHTNINGREED_PLANTFOOD_CLOUD","plant idle die"),
            ("reedHit","LIGHTNINGREED_HIT","idle idle2 idle3 idle4"),
            ("reedBolt","LIGHTNINGREED_BOLT","animation animation2 animation3"),
            ("reedDefault","LIGHTNINGREED_BOLT_DEFAULT","animation animation2 animation3"),
            ("cloudStrike","LIGHTNINGREED_PLANTFOOD_CLOUD_ATTACK","attack attack2"),
            ("cloudBolt","LIGHTNINGREED_PLANTFOOD_BOLT","animation animation2 animation3")]:
            pack.rig(tag,"POPANIM_EFFECTS_"+src,labels,0,centered=True)
        pack.rig("protected","POPANIM_BACKGROUNDS_PROTECT_TILE","animation",96)
        zt = art.table("zombietypes")
        for world,tag,launch in (("egypt","sphinx","rocket_launch"),
                                 ("future","tomorrow","rocket_launch linktile1_start linktile2_start linktile3_start linktile4_start linktile5_start stun_idle"),
                                 ("cowboy","warwagon","rocket_launch"),
                                 ("pirate","plank","rocket_launch_start rocket_launch_loop rocket_launch_fire")):
            pack.rig(tag,zt["zombossmech_"+world]["PopAnim"],
                     "idle intro walk_forward walk_backwards walk_down walk_up jump_start jump_mid jump_land stomp "
                     f"zombie_portal_start zombie_portal_loop zombie_portal_end missile_start {launch} "
                     "die die_idle die_talk die_exit stun_start stun_loop stun_end",298)
        pack.rig("gondola",zt["zombossmech_lostcity"]["PopAnim"],
                 "idle intro float_down float_up air_strike air_strike_loop air_strike_end zombie_drop zombie_drop_loop "
                 "zombie_drop_end sandbag_drop die_idle die_talk die_exit stun stun_loop stun_end",343)
        pack.rig("mammoth",zt["zombossmech_iceage"]["PopAnim"],
                 "idle intro wind_1 wind_2 wind_3 wind_4 slingshot reveal stun cover_up die die_talk die_exit "
                 "glacier_column_1 glacier_column_2 glacier_column_3 glacier_column_4 glacier_column_5 glacier_column_6",340)
        for label,height in (("missile_lock_reticle",87),("missile_explosion",169),("missile",115)):
            pack.rig("rocket","POPANIM_EFFECTS_ZOMBOSS_MISSILE_EXPLOSION_EGYPT",label,height)
            pack.rig("pirateRocket","POPANIM_EFFECTS_ZOMBOSS_MISSILE_EXPLOSION_PIRATE",label,height)
            pack.rig("futureRocket","POPANIM_EFFECTS_ZOMBOSS_MISSILE_EXPLOSION_FUTURE",label,height)
            pack.rig("iceRocket","POPANIM_EFFECTS_ZOMBOSS_MISSILE_EXPLOSION_ICEAGE",label,height)
            pack.rig("cowboyRocket","POPANIM_EFFECTS_ZOMBOSS_MISSILE_EXPLOSION_COWBOY",label,height)
        for k in WORLDS:
            print("Importing "+k+" animations",flush=True)
            base = BASE[WORLDS.index(k)]
            if k!="modern":
                for code in [base,base+"_flag"]:
                    labels = "walk eat die idle"
                    if code=="dino":labels+=" grab grab_idle drop"
                    if code=="lostcity":labels+=" tent"
                    if code=="cowboy":
                        labels = labels.split()+["dance start","dance loop","dance stop"]
                    pack.rig(code,zt[code]["PopAnim"],labels,160 if code.endswith("flag") else 135)
            pack.rig("mower"+k,"POPANIM_MOWERS_MOWER_"+("WILDWEST" if k=="cowboy" else k.upper()),"idle attack",62)
        ice_foes_art(pack,zt)
        lost_foes_art(pack,zt)
        future_foes_art(pack,zt)
        dark_foes_art(pack,zt)
        dark_board_art(pack,zt)
        neon_foes_art(pack,zt)
        neon_board_art(pack,zt)
        jurassic_foes_art(pack,zt)
        jurassic_board_art(pack,zt)
        today_foes_art(pack,zt)
        beach_foes_art(pack,zt)
        beach_board_art(pack,zt)
        for k in SPECIAL:
            if k in ICE_FOES or k in LOST_FOES or k in FUTURE_FOES or k in DARK_FOES or k in NEON_FOES or k in JURASSIC_FOES or k in BEACH_FOES or k in TODAY_FOES:continue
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
                pack.rig(k,zt[k]["PopAnim"],"walk idle fly land eat die",86)
                continue
            if k=="cannon":
                pack.rig(k,zt[k]["PopAnim"],"walk idle prep fire die final_die",162)
                continue
            if k=="pirate_imp":
                pack.rig(k,zt[k]["PopAnim"],"walk idle fly land eat die",99)
                continue
            if k=="barrelroller":
                pack.rig("barrelBreak",zt["pirate_barrel"]["PopAnim"],"roll die",92)
                pack.rig(k,zt[k]["PopAnim"],"walk eat die idle walk2 eat2 die2",137)
                continue
            pack.rig(k,zt[k]["PopAnim"],["walk","eat","die","idle","power_up","power","power_down","swing success",
                "fly","attack","fire","idle_norm","walk_norm","eat_norm","break_power","parrot_release","enter","parrot_land",
                "smash_left","cannon_fire","carry","fly back","swing failure"],{"pirate_gargantuar":222,"pharaoh":170,"egypt_gargantuar":222,"ra":158,"explorer":155,"pirate_captain_parrot":64}.get(k,137))
        pack.save()
        (dest/"tracks.tsv").write_text("\n".join("\t".join(map(str,r)) for r in pack.detail))
    (dest/"art.tmp").replace(dest/"art.pak")


if __name__ == "__main__":
    graphics(*map(Path,sys.argv[1:]))
