"""Compile the main path from the 1.6.2 OBB. Challenge overrides are separate."""
import json
import re
import struct
import subprocess
import sys
import wave
from pathlib import Path
from egypt_art import EgyptArt
from soundbank import media


def routes(w, *, raw=False):
    d=bytes(w.bundle.file("WiseAlwaysLoaded",r"SOUNDBANKS\GLOBAL_DATA.BNK"))
    pos=d.index(b'HIRC')+8
    count,=struct.unpack_from('<I',d,pos)
    pos+=4
    nodes={}
    for _ in range(count):
        kind,size,i=struct.unpack_from('<BII',d,pos)
        nodes[i]=(kind,d[pos+9:pos+5+size])
        pos+=size+5
    if raw:return nodes
    def get(event):
        h=2166136261
        for c in event.lower().encode():h=((h*16777619)&0xffffffff)^c
        def visit(uid,path):
            if uid in path or uid not in nodes:return
            kind,obj=nodes[uid]
            if kind==2:
                yield struct.unpack_from("<I",obj,8)[0],path+[uid]
            elif kind==3:
                if obj[:2]==b"\x03\x04":yield from visit(struct.unpack_from("<I",obj,2)[0],path+[uid])
            elif kind in (4,5,6,9):
                for off in range(0 if kind==4 else 11,len(obj)-3):
                    child,=struct.unpack_from("<I",obj,off)
                    if child in nodes and nodes[child][0] in ((3,) if kind==4 else (2,5,6,9)):
                        yield from visit(child,path+[uid])
        return dict(visit(h,[]))
    return get


def ref(s):
    return s.removeprefix("RTID(").split("@")[0]


def aliases(objects):
    return {name:o["objdata"] for o in objects for name in o.get("aliases",[])}


class Egypt(EgyptArt):
    def seed_chooser(self,ui):
        # UI_ANDROID uses a bottom-left screen anchor and a separate
        # vertical SeedBankNew. Reuse the Android pieces at 768 resolution.
        from PIL import Image
        layout=aliases(self.objects("UI_ANDROID"))
        assert layout["UISeedChooser"]["Anchor"]=="BottomLeft"
        assert layout["UISeedBank"]["Class"]=="SeedBankNew"
        assert layout["UIStartGameButton"]["HeightFromImage"]=="IMAGE_UI_GENERIC_PURPLEBUTTON"
        assert ui[layout["UISeedBankPacket"]["SizeFromImage"]].size==(120,76)
        chooser=self.sprites("UI_SeedChooser")
        dialog=self.sprites("UI_Dialog")
        def sliced(art,w,h):
            out=Image.new("RGBA",(w,h))
            for i,x in enumerate((0,art.width//3,art.width-art.width//3)):
                for j,y in enumerate((0,art.height//3,art.height-art.height//3)):
                    l,t=art.width//3,art.height//3
                    a,b=(0,l,w-l,w),(0,t,h-t,h)
                    r=(l,art.width-l,art.width)[i]
                    bottom=(t,art.height-t,art.height)[j]
                    out.paste(art.crop((x,y,r,bottom)).resize((a[i+1]-a[i],b[j+1]-b[j])),(a[i],b[j]))
            return out
        panel=Image.new("RGBA",(557,585))
        texture=dialog["IMAGE_UI_DIALOG_ASSET_DIALOGTEXTURE"]
        # 4b63e0 insets the tiled texture by fractions of the border slice.
        border=dialog["IMAGE_UI_DIALOG_ASSET_DIALOGBORDER"]
        edge=border.width//3
        x,y,z=int(.43*edge),int(.35*edge),int(.40*edge)
        for i in range(x,panel.width-x,texture.width):
            for j in range(y,panel.height-z,texture.height):
                panel.paste(texture.crop((0,0,min(panel.width-i-x,texture.width),min(panel.height-j-z,texture.height))),(i,j))
        panel.alpha_composite(sliced(border,*panel.size))
        inset=sliced(chooser["IMAGE_UI_CHOOSER_SEEDPACKET9SLICE_BKGD"],517,330)
        for end,dy in (("TOP",0),("BOTTOM",312)):
            grad=chooser["IMAGE_UI_CHOOSER_GRADIENT_"+end].resize((517,18))
            inset.alpha_composite(grad,(0,dy))
        panel.alpha_composite(inset,(20,84))
        self.embed("choicePanel",".png",panel)
        card=ui["IMAGE_UI_CARDS_CHOOSER_CHOOSER_PLANT_CARD"]
        self.embed("choiceCard",".png",card)
        self.embed("emptyPacket",".png",ui["IMAGE_UI_PACKETS_EMPTY_PACKET"])

    base = 4000

    def objects(self,name):
        return self.read("Packages","PACKAGES\\" + name + ".RTON")["objects"]

    def rows(self,name,kind,rows):
        self.header.append("constexpr "+kind+" "+name+"[]={"+",".join("{"+",".join(map(str,r))+"}" for r in rows)+"};")

    def dialogue(self,name,keys,values):
        # Android 1fdf0c chooses the animation, 1fe580 posts the event.
        # Preserve the speaker across lines without an explicit name. An
        # NPC_ENTER also switches the speaker, unless a later tag overrides it.
        moods={"SAY":"General","TIRED":"Tired","PLAYFUL":"Playful","EXCITED":"Excited"}
        actors={"crazydave":1,"winnie":2,"crazydaveicon":1,"winnieicon":2}
        poses={3:2,4:3,6:3,7:2,8:3,9:2,10:2}
        rows=[]
        for i,(key,value) in enumerate(zip(keys,values)):
            if i==0 or key.endswith("_1") or key in ("NARRATIVE_3800","NARRATIVE_3900"):
                visible=0
                speaker=1
                underscore=False
            # The first entry in this script is a command-only card highlight.
            if name=="doomTalkTutorial" and i==0:
                assert self.lines["NARRATIVE_DANGER_ROOM_TUTORIAL_1"]=="{NPC_ENTER:winnie}{tutorial}"
                visible=speaker=2
            entering=0
            length=1 if len(value)<9 else 2 if len(value)<52 else 3
            emote="SAY"
            for tag in re.findall(r"\{([^}]+)\}",self.lines[key]):
                cmd,_,target=tag.partition(":")
                # 2067c4/206b88 are the script command and Wwise post.
                # Conversations before gameplay usually keep the seed music.
                if cmd=="START_DIALOG_MUSIC":underscore=True
                if cmd=="STOP_DIALOG_MUSIC":underscore=False
                if target in actors:speaker=actors[target]
                if cmd=="NPC_ENTER":
                    visible|=speaker
                    entering|=speaker
                elif cmd in moods or cmd.startswith("SPECIAL") or cmd=="SHOUT":emote=cmd
                elif cmd in ("SHORT","MED","LONG"):length=("","SHORT","MED","LONG").index(cmd)
            assert speaker & visible,(key,value)
            pose=length
            event="Play_VO_"+("CrazyDave" if speaker==1 else "TimeMachine")+"_"
            if emote.startswith("SPECIAL"):
                n=int(emote[7:])
                event+=f"Special_{n:02}"
                pose=poses[n]
            elif emote=="SHOUT":
                event+="Emote_Shout"
                pose=4
            else:event+="Emote_"+moods[emote]+"_"+("","Short","Med","Long")[length]
            self.speechEvents.append(event)
            pool="sfx"+event[5:].replace("_","")
            rows.append((f"{name}[{i}]",visible,entering,speaker,pose,pool,f"int(sizeof({pool})/sizeof(int))",int(underscore)))
        self.speechTables.append((name+"Speech",rows))

    def strings(self,name,keys):
        values = [re.sub(r"\{[^}]*\}", "", self.lines[key]).strip() for key in keys]
        self.header.append("constexpr const wchar_t* "+name+"[]={"+",".join("L"+json.dumps(v) for v in values)+"};")

        if name.startswith("doomTalk") or name in (
                    "firstMapIntro","starIntro","starGateLines","almanacDialog","branchIntro","noteLines",
                    "foodDialog","buyDialog","jarDialog","powerSales","lastDayIntro","lastDayOutro",
                    "deliveryIntro","deliveryOutro","standLines","matchLines","presetLines","protectLines","arrivalScript"):
            self.dialogue(name,keys,values)

    def protect(self):
        self.header.append("struct ProtectSetup {int count,firstColumn,lastColumn,plants,offset;};")
        self.rows("protectSetup","ProtectSetup",self.protectSetup)
        self.header.append("constexpr int savePlants[]={"+",".join(map(str,self.savePlants))+"};")
        self.strings("protectLines",self.protectLines)
        self.strings("protectNames",self.protectNames)
        self.strings("protectText",["STARCHALLENGE_PROTECT_THE_PLANT","STARCHALLENGE_RETAIN_MOWERS","STARCHALLENGE_LAWN_MOWER_WARNING",
                                    "AWARD_SCREEN_LAWN_MOWER_TRIGGERED","FAILED_PROTECT_THE_PLANT","CHALLENGE_PROTECT_NAME"])
        self.strings("busterInfo",["GRAVEBUSTER","GRAVEBUSTER_TOOLTIP","GRAVEBUSTER_DESCRIPTION_HEADER","ADVICE_GRAVEBUSTERS_ON_GRAVES"])
        self.embed("packetBuster",".png",self.sprites("UIImages")["IMAGE_UI_PACKETS_GRAVEBUSTER"])
        for group,filename,height,actions in (
            ("PlantGraveBuster","GRAVEBUSTER",88,[("attack","busterStart"),("attack1","busterChomp")]),
            ("PlantGraveBuster","GRAVEBUSTER_DIRT",52,[("gravebuster_dirt_anim","busterSoil"),("idle","busterSoilStill"),("gravebuster_dirt_fade","busterFade")]),
            ("ProtectThePlantChallengeModule","PROTECT_TILE",111,[("animation","protectTile")])):
            p=self.pam(group,filename)
            parts=self.sprites(group)
            reg=None
            hidden={s[0] for s in p.sprites if s[0].startswith(("custom_","ground_swatch","_custom"))}
            for label,name in actions:
                clip,n,reg=p.clip(label,parts,height,hidden,registration=reg)
                self.embed(name,".clip",clip)
                self.header.append(f"constexpr double {name}Duration={n/p.fps};")

    def star_goals(self):
        # Keep the authored order (including SaveMowers), limits and wording.
        # A numbered replay has its own challenge list for each successive star.
        world=next(s for s in self.objects("WORLDMAPLIST")[0]["objdata"]["MapList"] if s["MapName"]=="egypt")
        assert world["LastLevel"]=="egypt11" and world["TotalStars"]==40
        self.header.append("enum class Goal { none,flowers,capacity,mold,lost,spent,hold,produced,combo,mowers,beat };")
        self.header.append("struct GoalSpec {Goal type; int amount,seconds; const wchar_t* text;};")
        self.header.append("struct StarTier {int begin,count;};")
        self.header.append("struct StarDay {int first,stars;bool always;};")
        settings={
            "ZombieDistance":("flowers","TargetDistance","ZOMBIE_DISTANCE"),
            "SimultaneousPlants":("capacity","MaximumPlants","PLANTS_AT_ONCE"),
            "PlantBeforeLine":("mold","CannotPlantBeforeColumn","PLANT_BEFORE_LINE"),
            "PlantsLost":("lost","MaximumPlantsLost","PLANTS_LOST"),
            "SunUsed":("spent","MaximumSun","SUN_USED"),
            "SpendSunHoldout":("hold","HoldoutSeconds","SPEND_SUN_HOLDOUT"),
            "SunProduced":("produced","TargetSun","SUN_PRODUCED"),
            "KillZombiesInTime":("combo","ZombiesToKill","KILL_ZOMBIES_IN_TIME")
        }
        days,tiers,specs=[],[],[]
        for day in range(1,12):
            objs=self.objects("LEVELS\\EGYPT"+str(day))
            named={k:o for o in objs for k in o.get("aliases",[])}
            mod=named["ChallengeModule"]["objdata"]
            always=mod.get("ChallengesAlwaysAvailable",False)
            days.append((len(tiers),len(mod["Challenges"]),int(always)))
            for goals in mod["Challenges"]:
                tiers.append((len(specs),len(goals)))
                for entry in goals:
                    seconds=amount=0
                    if ref(entry)=="SaveMowers":
                        tag,key="mowers","STARCHALLENGE_RETAIN_MOWERS"
                    elif ref(entry)=="BeatTheLevel":
                        tag="beat"
                        key=named["BeatTheLevel"]["objdata"]["Description"].strip("[]")
                    else:
                        obj=named[ref(entry)]
                        v=obj["objdata"]
                        tag,field,word=settings[obj["objclass"][13:-5]]
                        amount=v[field]
                        seconds=v.get("Time",0)
                        key="STARCHALLENGE_"+word+("_SINGLE" if tag=="lost" and amount==1 else "")
                    line=self.lines[key].replace("{COUNT}",str(amount)).replace("{TIME}",str(seconds)).replace("{ZOMBIES}",str(amount))
                    specs.append(("Goal::"+tag,amount,seconds,"L"+json.dumps(line)))
        assert len(tiers)==27 and max(n for _,n in tiers)==3
        self.rows("goalDefs","GoalSpec",specs)
        self.rows("starTiers","StarTier",tiers)
        self.rows("starDays","StarDay",days)
        self.strings("starAdvice",["ADVICE_EARNED_STAR","ADVICE_EARNED_SECOND_STAR","ADVICE_STAR_CHALLENGES_UNLOCKED","STARCHALLENGE_CHALLENGE_HEADER_MULTIPLE","STARCHALLENGE_LAWN_MOWER_WARNING","AWARD_SCREEN_NO_STAR"])
        self.strings("starGateLines",["NARRATIVE_STARGATE_INTRO_"+str(i) for i in range(1,8)])
        images=self.sprites("UIImages")
        for key,name in zip(("BACKGROUND","FAILED","PLANT_COUNT_ICON","PLANT_LOST_ICON","SUCCESS","SUN_PRODUCED_ICON","SUN_SPENT_ICON","SUN_TIMER_ICON","ZOMBIE_HEAD","ZOMBIE_TICK"),
                            ("Back","Fail","Plant","Loss","Success","Made","Spent","Hold","Zombie","Tick")):
            self.embed("goal"+name,".png",images["IMAGE_UI_HUD_INGAME_CHALLENGE_"+key])
        art=self.sprites("LevelCommon")
        for pam,name,h in (("FLOWER","Flowers",101),("MOLD","Mold",85),("MOLD_ALT","MoldAlt",55)):
            p=self.pam("LevelCommon","STAR_OBJECTIVE_"+pam)
            reg=None
            for label in p.main[1]:
                clip,n,reg=p.clip(label,art,h,registration=reg)
                key="goal"+name+"".join(s.title() for s in label.split("_"))
                self.embed(key,".clip",clip)
                self.header.append(f"constexpr double {key}Duration={n/p.fps};")

    def levels(self):
        self.speechTables,self.speechEvents=[],[]
        self.strings("firstMapIntro",["NARRATIVE_EGYPT_WORLDMAP_INTRO_"+str(i) for i in range(1,7)])
        self.strings("arrivalScript",["NARRATIVE_EGYPT_INTRO_FIRSTLEVEL_"+str(i) for i in range(1,6)])
        enemies,waves,stages,features,graves = [],[],[],[],[]
        types=aliases(self.objects("ZOMBIETYPES"))
        modules=aliases(self.objects("LEVELMODULES"))
        egyptStage=modules["EgyptStage"]
        blocked=[0]*10
        for cell in egyptStage["DisabledStreetCells"]:
            blocked[cell["mY"]]|=1<<cell["mX"]
        self.header.append("constexpr int egyptStreet[]={"+",".join(map(str,blocked))+"};")
        intro=modules["StandardIntro"]
        for k in ("PanStartOffset","PanEndOffset","PanRightDuration","PanLeftDuration"):
            self.header.append(f"constexpr double intro{k}={intro[k]};")
        sheets=aliases(self.objects("PROPERTYSHEETS"))
        spawns=[]
        intervals=[]
        loot_enabled=[int(ref(self.objects("LEVELS\\EGYPT1")[0]["objdata"]["Loot"])=="DefaultLoot")]
        self.protectSetup,self.savePlants,self.protectLines,self.protectNames=[],[],[],[]
        presetBanks,presetLines,presetNames=[],[],[]
        standRules,standNames,standLines=[],[],[]
        packetTypes=("peashooter","sunflower","wallnut","potatomine","cabbagepult","iceburg","bonkchoy","repeater","bloomerang","gravebuster","twinsunflower","threepeater","kernelpult","melonpult")
        matchRules,matchLines,matchNames=[],[],[]
        sides=["CHALLENGE0-1"]+["_CHALLENGE_"+group+"_"+s for group in ("PROTECT","PRESET","MINIGAME","LASTSTAND") for s in "ABC"]
        for day in range(2,12+len(sides)):
            objects = self.objects("LEVELS\\EGYPT"+(sides[day-12] if day>=12 else str(day)))
            definition = next(o["objdata"] for o in objects if o["objclass"]=="LevelDefinition")
            names = aliases(objects)
            manager = names["WaveManagerProps"]
            # Save Our Seeds III has four extra wave definitions beyond the
            # 12-wave limit in both WaveManagerProps and the legacy Waves.
            count=manager.get("WaveCount",len(manager["Waves"]))
            if count!=len(manager["Waves"]):
                assert count==names["Waves"]["WaveCount"]
                assert (day,count,len(manager["Waves"])) in ((15,12,16),(19,10,12))
            loot_enabled.append(int(ref(definition["Loot"])=="DefaultLoot"))
            intervals.append(manager["FlagWaveInterval"])
            assert definition["LevelNumber"] == (1+(day-13)%3 if day>=13 else 1 if day==12 else day) and count==manager.get("WaveCount",count)
            assert definition.get("FirstRewardType") == ["seed_packet","firstkey","powerupgadget","seed_packet",None,None,"seed_packet","seed_packet","note","worldtrophy",*[None]*len(sides)][day-2]
            assert day!=2 or definition["FirstRewardParam"]=="cabbagepult"
            if day==5:assert definition["FirstRewardParam"]=="iceburg" and definition["MusicType"]=="MiniGame_B"
            if day==9:assert definition["FirstRewardParam"]=="repeater"
            if day==10:assert definition["FirstRewardParam"]=="note_egypt"
            if 22<=day<=24:
                assert definition["MusicType"]=="MiniGame_A"
                assert [ref(t) for t in names["ChallengeModule"]["Challenges"][0]]==["BeatTheLevel","SaveMowers"]
                bank=names["LastStandSeedBank"]
                assert bank["SelectionMethod"]=="chooser"
                mask=sum(1<<i for i,key in enumerate(packetTypes) if key in bank["PlantBlackList"])
                config=names["LastStand"]
                standRules.append((config["StartingSun"],config["StartingPlantfood"],mask))
                stones=names["Gravestones"]
                self.protectSetup.append((stones["GravestoneCount"],stones["SpawnColumnStart"],stones["SpawnColumnEnd"],0,0))
                standNames.append(definition["Name"].strip("[]"))
                ident=definition["FirstOutroNarrative" if day==24 else "FirstIntroNarrative"]
                standLines.extend("NARRATIVE_"+ident+"_"+str(n+1) for n in range((1,4,2)[day-22]))
            if 19<=day<=21:
                assert definition["MusicType"]=="MiniGame_B"
                assert [ref(t) for t in names["ChallengeModule"]["Challenges"][0]]==["BeatTheLevel"]
                assert manager.get("SuppressFlagZombie") and not names["CamelMinigame"].get("ShowTutorial",False)
                settings=names["CamelMinigame"]
                assert settings["MinSpawnXStart"]==500 and settings["MaxSpawnX"]==600
                matchRules.append((settings["CardTypesUsed"],settings["MinSpawnXEnd"]))
                matchNames.append(definition["Name"].strip("[]"))
                matchLines.extend("NARRATIVE_"+definition["FirstIntroNarrative"]+"_"+str(i) for i in range(1,4 if day==20 else 3))
            if 16<=day<=18:
                assert definition["MusicType"]=="MiniGame_A"
                assert [ref(t) for t in names["ChallengeModule"]["Challenges"][0]]==["BeatTheLevel","SaveMowers"]
                assert names["SeedBank"]["SelectionMethod"]=="preset"
                packets=names["SeedBank"]["PresetPlantList"]
                assert len(packets)==6
                presetBanks.extend(packetTypes.index(p) for p in packets)
                stones=names["Gravestones"]
                self.protectSetup.append((stones["GravestoneCount"],stones["SpawnColumnStart"],stones["SpawnColumnEnd"],0,0))
                presetLines.extend("NARRATIVE_"+definition["FirstIntroNarrative"]+"_"+str(i) for i in range(1,5 if day==16 else 3))
                presetNames.append(definition["Name"].strip("[]"))
            if 13<=day<=15:
                assert definition["MusicType"]=="MiniGame_B"
                assert [ref(t) for t in names["ChallengeModule"]["Challenges"][0]]==["BeatTheLevel","SaveMowers"]
                props=names["ProtectThePlant"]
                stones=names["Gravestones"]
                assert props["MustProtectCount"]==len(props["Plants"]) and all(p["PlantType"]=="sunflower" for p in props["Plants"])
                self.protectSetup.append((stones["GravestoneCount"],stones["SpawnColumnStart"],stones["SpawnColumnEnd"],props["MustProtectCount"],len(self.savePlants)))
                self.savePlants.extend(p["GridX"]+p["GridY"]*9 for p in props["Plants"])
                self.protectLines.extend("NARRATIVE_"+definition["FirstIntroNarrative"]+"_"+str(i) for i in (1,2))
                self.protectNames.append(definition["Name"].strip("[]"))
            if day==12:
                assert definition["MusicType"]=="MiniGame_A"
                assert belt["DropDelayConditions"]==names["ConveyorBelt"]["DropDelayConditions"]
                assert belt["SpeedConditions"]==names["ConveyorBelt"]["SpeedConditions"]
                order["potatomine"]=3
                self.rows("deliverySeeds","BeltSeed",[(order[p["PlantType"]],p.get("MinCount",0),p.get("MaxCount",-1),p["Weight"]) for p in names["ConveyorBelt"]["InitialPlantList"]])
                self.strings("deliveryText",["EGYPT_CHALLENGE_ZERO_NAME","STARCHALLENGE_MASTER_THE_CONVEYOR","AWARD_SCREEN_STAR","EGYPT_KEYGATE_HEADER","ADVICE_OPEN_KEYGATE","ADVICE_NEW_PLANT","AWARD_SCREEN_NEW_PLANT"])
                self.strings("deliveryIntro",["NARRATIVE_"+definition["FirstIntroNarrative"]+"_1"])
                self.strings("deliveryOutro",["NARRATIVE_"+definition["FirstOutroNarrative"]+"_"+str(i) for i in range(1,4)])
                self.strings("starIntro",["NARRATIVE_EGYPT_STAR_INTRO_"+str(i) for i in range(1,6)])
                self.strings("branchIntro",["NARRATIVE_CHALLENGE_BRANCH_INTRO_"+str(i) for i in range(1,5)])
            if day==11:
                assert definition["FirstRewardParam"]=="worldtrophy_egypt" and definition["MusicType"]=="MiniGame_A"
                belt=names["ConveyorBelt"]
                self.header.extend(["struct BeltSeed {int id,minCount,maxCount,weight;};","struct BeltDelay {int threshold;double seconds;};"])
                order={"wallnut":2,"cabbagepult":4,"iceburg":5,"bonkchoy":6,"repeater":7,"bloomerang":8}
                self.rows("beltSeeds","BeltSeed",[(order[p["PlantType"]],p.get("MinCount",0),p.get("MaxCount",-1),p["Weight"]) for p in belt["InitialPlantList"]])
                self.rows("beltDelay","BeltDelay",[(p["MaxPackets"],p["Delay"]) for p in belt["DropDelayConditions"]])
                self.header.append("constexpr double beltSpeed="+str(belt["SpeedConditions"][0]["Speed"])+";")
                self.strings("lastDayIntro",["NARRATIVE_"+definition["FirstIntroNarrative"]+"_1"])
                self.strings("lastDayOutro",["NARRATIVE_"+definition["FirstOutroNarrative"]+"_"+str(i) for i in range(1,6)])
                self.strings("trophyText",["AWARD_SCREEN_FINALDAY_COMPLETE","AWARD_SCREEN_WORLDTROPHY_EGYPT"])
                self.strings("bloomInfo",["BLOOMERANG","BLOOMERANG_TOOLTIP","BLOOMERANG_DESCRIPTION_HEADER"])
            if day==8:
                assert definition["FirstRewardParam"]=="bonkchoy" and definition["MusicType"]=="MiniGame_B"
                rules=names["CamelMinigame"]
                for key,value in rules.items():
                    if not key.startswith("#") and type(value) in (int,float):
                        self.header.append(f"constexpr auto memory{key}={value};")
                assert rules["CardTypesUsed"]==3 and rules["ShowTutorial"]
            stages.append((len(waves),count,5,4 if day==2 else 0 if day in (5,8,11,12,19,20,21) else 6 if day>=6 else 5,0 if day in (5,8,11,12,19,20,21) else definition.get("StartingSun",50)))
            for tile in names.get("Gravestones",{}).get("ForceSpawnData",[]):
                graves.append((day+3,tile["GridX"]+9*tile["GridY"]))
            for i,refs in enumerate(manager["Waves"][:count],1):
                start=len(enemies)
                food=storm=low=high=interval=0
                group=1
                if i%manager["FlagWaveInterval"]==0 and not manager.get("IgnoreFlagCarriers") and not manager.get("SuppressFlagZombie"):
                    enemies.append((-1,3,0))
                    spawns.append((0,0))
                for action in refs:
                    spec=names[ref(action)]
                    if "TimeBetweenGroups" in spec:
                        group=spec["GroupSize"]
                        assert group>0 and all(ref(z["Type"])=="mummy" for z in spec["Zombies"])
                        storm,low,high,interval=len(spec["Zombies"]),spec["ColumnStart"],spec["ColumnEnd"],spec["TimeBetweenGroups"]
                        continue
                    if "Add" in spec:
                        assert day==5 and not any("Conveyor" in m for m in definition["Modules"])
                        continue
                    # ARM 0x557cf0 walks the instruction list in order. Decrement
                    # the allowance once per eligible type, before expanding camels.
                    remaining=spec.get("AdditionalPlantfood",0)
                    last_row=None
                    for z in spec["Zombies"]:
                        row=str(z.get("Row","?"))
                        # SpawnZombiesJitteredWaveAction preserves its lane register
                        # at 557dbc. The four 'prev' entries in Locked and Loaded II
                        # follow an explicit fourth-row Explorer. Resolve that chain
                        # here without consuming a random lane draw in the game.
                        if row=="prev":
                            assert last_row in ("1","2","3","4","5"), (day,i,last_row)
                            row=last_row
                        assert row in ("?","1","2","3","4","5"), (day,i,row)
                        last_row=row
                        kind=ref(z["Type"])
                        armor={"mummy":0,"mummy_armor1":1,"mummy_armor2":2,"ra":0,"camel_onehump":4,"explorer":5,"camel_twohump":6,"tomb_raiser":7,"pharaoh":8,"camel_manyhump":9,"camel_onehump_touch":4,"camel_twohump_touch":6,"camel_manyhump_touch":9}[kind]
                        enemies.append((int(row)-1 if row.isdigit() else -1,armor,int(kind=="ra")))
                        props=sheets[ref(types[kind]["Properties"])]
                        carries=int(remaining>0 and props["CanSpawnPlantFood"])
                        spawns.append((props["HitRect"]["mWidth"],carries))
                        food+=carries
                        remaining-=carries
                waves.append((start,len(enemies)-start))
                features.append((food,storm,low,high,interval,group))
        self.header.extend(["struct WaveExtras { int food, storm, low, high; double interval; int group; };","struct Tomb { int stage,tile; };"])
        self.rows("moreEgypt","Stage",stages)
        self.header.append("constexpr int flagIntervals[]={"+",".join(map(str,intervals))+"};")
        self.rows("egyptWaves","Wave",waves)
        self.rows("egyptEnemies","Enemy",enemies)
        assert len(spawns)==len(enemies)
        self.header.append("struct EgyptSpawn { int width; bool carriesFood; };")
        self.rows("egyptSpawns","EgyptSpawn",spawns)
        self.rows("egyptEvents","WaveExtras",features)
        self.rows("placedGraves","Tomb",graves)
        self.protect()
        self.header.append("struct MatchRule { int symbols,endX; };")
        self.rows("matchRules","MatchRule",matchRules)
        self.strings("matchNames",matchNames)
        self.strings("matchLines",matchLines)
        self.strings("matchText",["STARCHALLENGE_CAMEL_MINIGAME","STARCHALLENGE_CAMEL_MINIGAME_NAME","AWARD_SCREEN_NEW_UPGRADE"])
        upgrades=self.sprites("GameUpgrades")
        for symbol,icon,label,info in (("extraFood","PLANTFOOD_SLOT","extra plant food slot","UPGRADE_PLANTFOOD_EXTRA_SLOT_1"),
                                       ("bonusSun","STARTING_SUN","starting sun boost","UPGRADE_STARTING_SUN_1")):
            self.embed(symbol+"Icon",".png",upgrades["IMAGE_WORLDMAP_COMMON_UPGRADE_"+icon])
            self.strings(symbol+"Text",[info,info+"_INFO"])
            p=self.pam("GameUpgrades","GAME_UPGRADE_ICONS")
            clip,n,_=p.clip(label,upgrades,94)
            self.embed(symbol+"Flag",".clip",clip)
        p=self.pam("GameUpgrades","COLLECTED_UPGRADE_EFFECT")
        clip,n,_=p.clip("idle",upgrades,119)
        self.embed("claimUpgrade",".clip",clip)
        self.header.append(f"constexpr double claimUpgradeDuration={n/p.fps};")
        self.header.append("constexpr int presetBank[]={"+",".join(map(str,presetBanks))+"};")
        self.strings("presetLines",presetLines)
        self.strings("presetNames",presetNames)
        self.strings("presetText",["STARCHALLENGE_PRESET_PLANTS","CHALLENGE_PRESET_NAME"])
        ui=self.sprites("UIImages")
        self.seed_chooser(ui)
        demo=aliases(self.objects("UI_ANDROID"))["UITutorialDemoBar"]
        self.embed("tutorialDemoBar",".png",ui[demo["SizeFromImage"]])
        self.header.append("struct StandRule {int sun,food,blacklist;};")
        self.rows("standRules","StandRule",standRules)
        self.strings("standNames",standNames)
        self.strings("standLines",standLines)
        self.strings("standText",["STARCHALLENGE_LASTSTAND_MINIGAME","STARCHALLENGE_LASTSTAND_MINIGAME_NAME","LETS_ROCK_BUTTON"])
        for key,name in (("STARTGAME","standPlay"),("VIEWZOMBIES_BUTTON","standView")):
            for suffix,label in (("",""),("_DOWN","Down")):
                self.embed(name+label,".png",ui["IMAGE_UI_HUD_INGAME_"+key+suffix])
        for symbol,key,sheet in (("DoubleSun","SUNFLOWER_TWIN","TWINSUNFLOWER"),("Three","THREEPEATER","THREEPEATER"),
                                 ("Kernel","KERNALPULT","KERNELPULT"),("Melon","MELONPULT","MELONPULT")):
            self.strings("info"+symbol,[sheet,sheet+"_TOOLTIP",sheet+"_DESCRIPTION_HEADER"])
            self.embed("packet"+symbol,".png",ui["IMAGE_UI_PACKETS_"+key])
        for group,name,image in (("PlantMelonpult","melonMissile","MELONPULT_PROJECTILE"),
                                  ("PlantKernelpult","kernelMissile","KERNELPULT_PROJECTILE"),
                                  ("PlantKernelpult","butterMissile","KERNELPULT_PROJECTILE_BUTTER")):
            self.embed(name,".png",self.sprites(group)["IMAGE_"+image])
        for group,filename,height,actions in (
            ("PlantTwinSunflower","SUNFLOWER_TWIN",86,[("idle","doubleSunIdle"),("special","doubleSunBloom"),("plantfood_on","doubleSunStart"),("plantfood","doubleSunFood"),("plantfood_off","doubleSunEnd")]),
            ("PlantThreepeater","THREEPEATER",99,[("idle","threeIdle"),("attack","threeAttack"),("plantfood","threeFood")]),
            ("PlantKernelpult","KERNALPULT",91,[("idle","kernelIdle"),("attack","kernelAttack"),("attack2","butterAttack"),("plantfood","kernelFood")]),
            ("PlantMelonpult","MELONPULT",95,[("idle","melonIdle"),("attack","melonAttack"),("plantfood","melonFood")]),
            ("PlantKernelpult","SPLAT_KERNALPULT_BUTTER",55,[("animation","butterSplat")]),
            ("PlantKernelpult","SPLAT_KERNALPULT_KERNAL",48,[("animation","kernelSplat")]),
            ("PlantMelonpult","SPLAT_MELONPULT",112,[("animation","melonSplat")]),
            ("PlantMelonpult","MELON_EXPLODE",232,[("plantfood_MelonExplode","melonExplode")])):
            p=self.pam(group,filename)
            parts=self.sprites(group)
            reg=None
            hidden={s[0] for s in p.sprites if s[0].startswith(("custom_","ground_swatch","_custom"))}
            for label,name in actions:
                clip,n,reg=p.clip(label,parts,height,hidden,registration=reg)
                self.embed(name,".clip",clip)
                self.header.append(f"constexpr double {name}Duration={n/p.fps};")
        modules=aliases(self.objects("LEVELMODULES"))
        assert modules["DefaultLoot"]["LevelLength"]==-1 and modules["NoLoot"]["Disable"]
        kinds=("SilverCoin","GoldCoin","Diamond","EgyptKey")
        rows=[]
        for item in modules["DefaultLootTable"]["Entries"]:
            if item.get("World","egypt")!="egypt":continue
            kind=kinds.index(item["Type"])
            assert item["EnabledAfter"]==("egypt3" if kind==3 else "tutorial4")
            rows.append((kind+1,item["Min"],item["Max"],item["Period"]))
        self.header.append("struct LootRule {int kind,least,most,period;};")
        self.rows("lootRules","LootRule",rows)
        self.header.append("constexpr bool hasEgyptLoot[]={"+",".join(map(str,loot_enabled))+"};")
        self.embed("diamondSpin",".clip",self.pam("LevelCommon","COIN_DIAMOND").clip("idle",self.sprites("LevelCommon"),53)[0])
        self.strings("noteLines",["NARRATIVE_EGYPT_ZOMBIENOTE_1","NARRATIVE_EGYPT_ZOMBIENOTE_2"])
        self.embed("noteGround",".png",self.sprites("LevelCommon")["IMAGE_NOTES_ZOMBIENOTE_EGYPT"])
        self.embed("noteEgypt",".png",self.sprites("EgyptNoteGroup")["IMAGE_NOTES_ZNOTE_EGYPTBG"])
        self.strings("twinInfo",["REPEATER","REPEATER_TOOLTIP","REPEATER_DESCRIPTION_HEADER"])
        self.strings("bonkInfo",["BONKCHOY","BONKCHOY_TOOLTIP","BONKCHOY_DESCRIPTION_HEADER"])
        self.strings("memoryAdvice",["CAMEL_MINIGAME_TUTORIAL_"+str(i) for i in range(1,4)]+["STARCHALLENGE_CAMEL_MINIGAME","STARCHALLENGE_CAMEL_MINIGAME_NAME"])
        self.strings("matchWarning",["WARNING_CAMELMINIGAME_"+str(i) for i in range(1,4)])
        self.strings("iceInfo",["ICEBURG","ICEBURG_TOOLTIP","ICEBURG_DESCRIPTION_HEADER"])
        self.strings("powerSales",["NARRATIVE_BUY_POWERUPS_1","NARRATIVE_BUY_POWERUPS_2"])
        self.strings("jarDialog",["NARRATIVE_POWERUPS_TUTORIAL_INITIAL_1","NARRATIVE_POWERUPS_TUTORIAL_INITIAL_2","NARRATIVE_POWERUPS_TUTORIAL_REPEAT_1"])
        powers={o["objdata"]["UIBorderShortName"]:o["objdata"] for o in self.objects("POWERUPTYPES")}
        ordered=[powers[key] for key in ("PINCH","SWEEP","SHOCK")]
        self.strings("powerTitle",[p["StringID"] for p in ordered])
        self.strings("powerAdvice",["TUTORIAL_"+key+"_HELP" for key in ("PINCH","FLICK","WIZARDFINGER")]+["TUTORIAL_POWERUPS_"+key for key in ("HAVE_FUN","KILL_ALL_ZOMBIES","USE_POWERUP","ZOMBIE_WAVE")])
        self.header.append("struct PowerRule { int price; double duration,use; int red,green,blue; };")
        self.rows("powerRule","PowerRule",[(p["Cost"],p["TotalTime"],p["TimePerUse"],*[p["BoardTimerColor"]["m"+color] for color in ("Red","Green","Blue")]) for p in ordered])
        self.strings("foodDialog",["NARRATIVE_"+str(i) for i in (3700,3701,3702,3703,3800,3900)])
        self.strings("foodAdvice",["PLANT_FOOD_TUTORIAL_"+str(i) for i in range(1,6)]+["ADVICE_PLANT_FOOD_BANK_FULL"])
        self.strings("almanacDialog",["NARRATIVE_ALMANAC_INTRO_"+str(i) for i in range(1,5)])
        self.strings("buyDialog",["NARRATIVE_BUY_PLANTFOOD_"+str(i) for i in range(1,4)])
        self.strings("cabbageInfo",["CABBAGEPULT_TOOLTIP","CABBAGEPULT_DESCRIPTION_HEADER"])
        self.strings("buyAdvice",["ADVICE_BUY_PLANTFOOD","ADVICE_BOUGHT_PLANTFOOD"])
        self.strings("powerInfo",["AWARD_SCREEN_POWERUP_TITLE","AWARD_SCREEN_POWERUPGADGET_DESCRIPTION"])
        self.strings("keyInfo",["AWARD_SCREEN_FIRSTKEY_TITLE","AWARD_SCREEN_FIRSTKEY_DESCRIPTION"])
        self.header.append("constexpr auto egyptDayPrefix=L"+json.dumps(self.lines["EGYPT_LEVEL_NAME"].split("{")[0])+";")

    def walk_tracks(self,sheets):
        # ZombiePropertySheet constructor (0x12c378) supplies the same spread
        # as ZombieNameDefault when SpeedVariance was left out of an RTON.
        # 12c2a4..12c2c0, overridden for each camel formation.
        layouts=[]
        types=aliases(self.objects("ZOMBIETYPES"))
        fallback=sheets["ZombieNameDefault"]
        for name in ("mummy","mummy_armor1","mummy_armor2","ra","camel_onehump","explorer",
                     "camel_twohump","tomb_raiser","pharaoh","camel_manyhump"):
            stats=sheets[ref(types[name]["Properties"])]
            layouts.append(tuple(int(stats.get(prop,fallback[prop])[axis])
                for prop in ("StreetSize","StreetCriticalSize","StreetOffset") for axis in ("x","y")))
        self.header.append("struct StreetLayout { int w,h,cw,ch,x,y; };")
        self.rows("streetLayout","StreetLayout",layouts)
        default=sheets["ZombieNameDefault"]["SpeedVariance"]
        assert default==.1 and sheets["ZombieCamelTouchDefault"]["SpeedVariance"]==0
        rigs=[
            ("mummy","Mummy","Basic","EGYPT_BASIC","walk"),
            ("mummyFlag","MummyFlag","Basic","EGYPT_FLAG","walk"),
            ("camel","Camel","Camel","EGYPT_CAMEL","walk"),
            ("ra","Ra","Ra","EGYPT_RA","walk"),
            ("pharaoh","Pharaoh","Pharaoh","EGYPT_SARCOPHAGUS","walk"),
            ("unsealed","Pharaoh","Pharaoh","EGYPT_SARCOPHAGUS","walk_norm"),
            ("explorer","Explorer","Explorer","EXPLORER","walk"),
            ("raiser","TombRaiser","TombRaiser","EGYPT_TOMBRAISER","walk")]
        self.header.append("struct WalkTrack { double speed,variance; int frames,groundSpeed; };")
        for name,key,group,animation,label in rigs:
            sheet=sheets["Zombie"+key+"Default"]
            a=self.pam("ZombieEgypt"+group+"Group","ZOMBIE_"+animation)
            track=sheet["GroundTrackName"]
            first=a.main[1][label]
            end=min([i for i in a.main[1].values() if i>first]+[len(a.main[2])])
            xs=[l.transform[0,2] for frame in a.main[2][first:end] for l in frame
                if l.nested and a.sprites[l.resource][0]==track]
            # 0x454688 samples the first and last markers in logical lawn
            # units. The PAM coordinates in this bundle are authored at 2x.
            assert len(xs)==end-first and a.fps==30
            ground=int((xs[-1]-xs[0])*.5*a.fps/(end-first))
            speed=sheet["RunSpeed" if name=="unsealed" else "Speed"]
            variance=0 if name=="unsealed" else sheet.get("SpeedVariance",default)
            assert ground>0 and 0<=variance<1
            self.header.append(f"constexpr WalkTrack {name}Track={{{speed},{variance},{len(xs)},{ground}}};")

    def plants(self):
        sheets=aliases(self.objects("PROPERTYSHEETS"))
        self.walk_tracks(sheets)
        # The mower effect is a transform for the actual victim, not a sprite
        # sheet. Its last two frames have no visible layers.
        pam=self.pam("LevelCommon","MOWER_ZOMBIE_HIT")
        poses=[]
        for layers in pam.main[2]:
            for layer in layers:
                if layer.nested and pam.sprites[layer.resource][0]=="zombie_transform":
                    poses.append([*map(float,layer.transform[:2,:].flat),round(256*layer.alpha)])
        assert pam.fps==30 and len(poses)==8
        self.header.append("struct Knockover {double a,b,x,c,d,y;int alpha;};")
        self.rows("mowerPoses","Knockover",poses)
        projectiles=aliases(self.objects("PROJECTILETYPES"))
        pea_scale=projectiles["PeaDefault"]["InitialScale"]
        pickups={o["objdata"]["TypeName"]:o["objdata"] for o in self.objects("COLLECTABLETYPES") if "TypeName" in o["objdata"]}
        pea,flower,nut,mine,cabbage=[sheets[n+"Default"] for n in ("Peashooter","Sunflower","Wallnut","Potatomine","Cabbagepult")]
        expanded=[sheets[k+"Default"] for k in ("TwinSunflower","Threepeater","Kernelpult","Melonpult")]
        self.rows("newSeeds","Seed",[(p["Cost"],int(p["Hitpoints"]),p["PacketCooldown"],p.get("StartingCooldown",0)) for p in (cabbage,sheets["IceburgDefault"],sheets["BonkchoyDefault"],sheets["RepeaterDefault"],sheets["BloomerangDefault"],sheets["GraveBusterDefault"],*expanded)])
        stone=sheets["GridItemGravestoneDefault"]
        action=cabbage["Actions"][0]
        lob=projectiles["CabbageDefault"]
        mega=projectiles["MegaCabbageDefault"]
        mega_spawn=cabbage["Actions"][1]["SpawnOffset"]
        ice=sheets["IceburgDefault"]
        explorer=sheets["ZombieExplorerDefault"]
        raiser=sheets["ZombieTombRaiserDefault"]
        pharaoh=sheets["ZombiePharaohDefault"]
        assert pharaoh["HelmAbsorbsOverflowDamage"] and pharaoh["Helm"]=="sarcophagus"
        bonk=sheets["BonkchoyDefault"]
        fist,flurry=bonk["Actions"]
        bloom=sheets["BloomerangDefault"]
        toss=bloom["Actions"][0]
        disc=projectiles[ref(toss["Projectile"])]
        repeat=sheets["RepeaterDefault"]
        twin,cannon=repeat["Actions"]
        giant=projectiles[ref(cannon["Projectile"])]
        bone=projectiles[ref(raiser["Projectile"])]
        bag=pickups["moneybag"]
        self.strings("bagText",[k.strip("[]") for k in [bag["RewardDialogTitle"]]+bag["RewardDialogDescriptions"]])
        assert bag["ContentsType"]=="coin_silver"
        for name,rect in [("pharaohBody",pharaoh["HitRect"]),("pharaohBite",pharaoh["AttackRect"]),
                          ("fistRange",fist["RectTriggerRange"]),("flurryRange",flurry["RectTriggerRange"]),
                          ("boomerBox",disc["CollisionRect"]),("giantBox",giant["CollisionRect"]),("raiserBody",raiser["HitRect"]),("raiserBite",raiser["AttackRect"]),("iceTrigger",ice["Actions"][0]["RectTriggerRange"]),("explorerBody",explorer["HitRect"]),("explorerBite",explorer["AttackRect"])]:
            self.header.append("constexpr Box "+name+"={"+",".join(str(rect["m"+k]) for k in ("X","Y","Width","Height"))+"};")
        # SpawnZombiesJitteredWaveAction reads HitRect.mWidth at sheet offset 0x48.
        widths={sheets["Zombie"+name+"Default"]["HitRect"]["mWidth"] for name in
                ("Mummy","MummyArmor1","MummyArmor2","Pharaoh","Ra","Explorer","TombRaiser")}
        assert len(widths)==1
        self.header.append(f"constexpr int mummyWidth={widths.pop()};")
        touch=sheets["ZombieCamelTouchDefault"]
        for key in ("Speed","Hitpoints","CamelSegmentOffset","WalkCycleOffset","PostMatchStunChance","PostMatchStunDuration"):
            self.header.append(f"constexpr auto memory{key}={touch[key]};")
        camel=sheets["ZombieCamelDefault"]
        for field,name in [("AttackRect","camelBite"),("HitRect","camelBody")]:
            vals=[camel[field]["m"+k] for k in ("X","Y","Width","Height")]
            self.header.append("constexpr Box "+name+"={"+",".join(map(str,vals))+"};")
        def markers(group,cmd,label):
            a=self.pam("Plant"+group,group.upper())
            assert a.fps==30
            return [(n-a.main[1][label]) for n in a.commands[cmd] if n>=a.main[1][label]]
        punches=self.pam("PlantBonkchoy","BONKCHOY")
        timing=[]
        for i in range(5):
            label="attack"+(str(i+1) if i else "")
            first=punches.main[1][label]
            end=min(t for t in punches.main[1].values() if t>first)
            hit=[x-first for x in punches.commands["use_special"] if first<=x<end]
            assert 1<=len(hit)<=2
            timing.append(("choy"+label.title(),end-first,hit[0],hit[1] if len(hit)>1 else -1))
        self.header.append("struct Punch { int clip,frames,first,second; };")
        self.rows("punches","Punch",timing)
        doubleSun,three,kernel,melon=expanded
        def markersFor(group,file,cmd,label):
            a=self.pam("Plant"+group,file)
            start=a.main[1][label]
            end=min([n for n in a.main[1].values() if n>start]+[len(a.main[2])])
            return [n-start for n in a.commands[cmd] if start<=n<end]
        def marks(name,plant,file,label,cmd="use_action"):
            values=markersFor(plant,file,cmd,label)
            assert values
            self.header.append("constexpr int "+name+"[]={"+",".join(map(str,values))+"};")
        marks("doubleSunMarkers","TwinSunflower","SUNFLOWER_TWIN","plantfood","use_special")
        marks("melonMarkers","Melonpult","MELONPULT","plantfood")
        butter=projectiles["ButterDefault"]
        assert kernel["Actions"][0]["CooldownTimeMin"]==melon["Actions"][0]["CooldownTimeMin"]
        for name,value in {
            "maxSun":sheets["DefaultBoardProps"]["MaxSunCurrency"],
            "firstHeadX":doubleSun["Actions"][0]["SpawnOffset"]["x"],"firstHeadY":doubleSun["Actions"][0]["SpawnOffset"]["y"],
            "secondHeadX":doubleSun["Actions"][1]["SpawnOffset"]["x"],"secondHeadY":doubleSun["Actions"][1]["SpawnOffset"]["y"],
            "doubleSunMarker":markersFor("TwinSunflower","SUNFLOWER_TWIN","use_action","special")[0],
            "doubleSunCount":doubleSun["PlantFoodSunCount"],"doubleSunMin":doubleSun["Actions"][0]["CooldownTimeMin"],
            "doubleSunMax":doubleSun["Actions"][0]["CooldownTimeMax"],"doubleSunSeconds":doubleSun["PlantFoodDurationSeconds"],
            "threeFire":markers("Threepeater","use_action","attack")[0],"threeSpeed":projectiles["ThreepeaterPeaDefault"]["InitialVelocity"][0]["Max"],
            "threeTime":three["PlantFoodDurationSeconds"],"threeMin":three["Actions"][0]["CooldownTimeMin"],"threeMax":three["Actions"][0]["CooldownTimeMax"],
            "kernelRelease":markersFor("Kernelpult","KERNALPULT","use_action","attack")[0],
            "kernelDamage":projectiles["KernelDefault"]["BaseDamage"],"kernelHeight":kernel["ProjectileLobHeight"],"kernelFlight":kernel["ProjectileTimeOfFlight"],
            "butterChance":kernel["ButterChance"],
            "butterDamage":butter["BaseDamage"],"butterStun":butter["Conditions"][0]["Duration"]["Min"],
            "butterPowerStun":kernel["Actions"][2]["StunDuration"],"butterStart":markersFor("Kernelpult","KERNALPULT","use_action","plantfood")[0],
            "melonHeight":melon["NormalProjectileLobHeight"],"melonFlight":melon["NormalProjectileTimeOfFlight"],
            "megaHeight":melon["PlantfoodProjectileLobHeight"],"megaFlight":melon["PlantfoodProjectileTimeOfFlight"],
            "melonMin":melon["Actions"][0]["CooldownTimeMin"],"melonMax":melon["Actions"][0]["CooldownTimeMax"],
            "melonFirst":melon["Actions"][0]["InitialMinCooldownTime"],"melonRelease":markers("Melonpult","use_action","attack")[0],
            "melonDamage":projectiles["MelonDefault"]["BaseDamage"],"melonSplash":projectiles["MelonDefault"]["SplashDamage"],
            "megaDamage":projectiles["MegaMelonDefault"]["BaseDamage"],"megaSplash":projectiles["MegaMelonDefault"]["SplashDamage"],
            "pharaohHp":pharaoh["Hitpoints"],"pharaohHelm":pharaoh["HelmHitpoints"],
            "pharaohSpeed":pharaoh["Speed"],"pharaohSprint":pharaoh["RunSpeed"],
            "fistDamage":fist["Damage"],"flurryDamage":flurry["Damage"],
            "busterTime":sheets["GraveBusterDefault"]["EatTime"],"busterDirt":sheets["GraveBusterDefault"]["DirtFadeTime"],"busterOffset":sheets["GraveBusterDefault"]["PlantingOffsetY"],
            "flurryRepeat":bonk["PlantFoodPlayCount"],"flurryPeriod":flurry["CooldownTimeMin"],
            "boomerInitial":toss["InitialMinCooldownTime"],"boomerMin":toss["CooldownTimeMin"],"boomerMax":toss["CooldownTimeMax"],
            "boomerX":toss["SpawnOffset"]["x"],"boomerY":toss["SpawnOffset"]["y"],
            "boomerLimit":bloom["BoomerangHitCount"],"boomerRadius":bloom["BoomerangSlowdownRadius"],
            "boomerSlow":bloom["BoomerangMinSpeedPercentage"],"boomerWait":bloom["BoomerangPauseDuration"],
            "boomerDamage":disc["BaseDamage"],"boomerBurst":bloom["PlantFoodProjectileCount"],
            "boomerLo":disc["InitialVelocity"][0]["Min"],"boomerHi":disc["InitialVelocity"][0]["Max"],
            "boomerRelease":markers("Bloomerang","use_action","attack")[0],
            "boomerRapid":markers("Bloomerang","use_action","plantfood")[0],
            "twinMin":twin["CooldownTimeMin"],"twinMax":twin["CooldownTimeMax"],"twinX":twin["SpawnOffset"]["x"],
            "twinRapid":repeat["PlantFoodProjectileCount"],"twinSeconds":repeat["PlantFoodDurationSeconds"],
            "twinFire":markers("Repeater","use_action","attack")[0],
            "twinRapidStart":markers("Repeater","use_action","plantfood")[0],
            "twinFinal":markers("Repeater","use_action","plantfood2")[0],
            "giantX":cannon["SpawnOffset"]["x"],"giantDamage":giant["BaseDamage"],"giantSpeed":giant["InitialVelocity"][0]["Min"],
            "raiserHp":raiser["Hitpoints"],"raiserSpeed":raiser["Speed"],"raiserAmmo":raiser["Ammo"],
            "raiserRest":raiser["TimeBetweenRaisings"],"raiserBatch":raiser["NumberOfTombsToSpawn"],
            "boneMinSpin":bone["InitialAngularVelocity"]["Min"],"boneMaxSpin":bone["InitialAngularVelocity"]["Max"],
            "diamondValue":pickups["coin_diamond"]["CoinValue"],"coinLifetime":pickups["coin_gold"]["ExpireDuration"],
            "coinFade":pickups["coin_silver"]["FadeOutDuration"],"coinRadius":pickups["coin_gold"]["Dimensions"]["x"]*.5,
            "keyWidth":pickups["key_egypt"]["Dimensions"]["x"],"keyHeight":pickups["key_egypt"]["Dimensions"]["y"],
            "bagCoins":bag["ContentsCount"],"explorerHp":explorer["Hitpoints"],"explorerSpeed":explorer["Speed"],
            "torchRange":explorer["MaxTorchReach"],"freezeTime":ice["Actions"][0]["FreezeDuration"],
            "iceBoostTime":ice["Actions"][1]["FreezeDuration"],"iceActionFrame":markers("Iceburg","freeze","attack")[0],
            "iceBoostFrame":markers("Iceburg","freeze","plantfood")[0],
            "camelHp":camel["Hitpoints"],"camelSpeed":camel["Speed"],"camelGap":camel["CamelSegmentOffset"],
            "camelSurprise":camel["SurprisedTime"],"camelPhase":camel["WalkCycleOffset"]/30.,
            "camelFrontHp":camel["InitialFrontSignHealth"],"camelSignHp":camel["InitialBodySignHealth"],
            "camelMaxGap":camel["CamelSegmentTooFarBuffer"],"camelMinGap":camel["CamelSegmentTooCloseBuffer"],
            "peaScaleMin":pea_scale["Min"],"peaScaleMax":pea_scale["Max"],
            "foodPeas":pea["PlantFoodProjectileCount"],"foodSeconds":pea["PlantFoodDurationSeconds"],
            "foodSuns":flower["PlantFoodSunCount"],"flowerSeconds":flower["PlantFoodDurationSeconds"],
            "armorHp":nut["PlantFoodShieldHitpoints"],"leafLifetime":pickups["plantfood"]["ExpireDuration"],
            "leafBlink":pickups["plantfood"]["BlinkOutDuration"],"leafFade":pickups["plantfood"]["FadeOutDuration"],
            "leafRadius":pickups["plantfood"]["Dimensions"]["x"]*.5,"originalSun":pickups["sun"]["SunValue"],
            "cabbageDamage":lob["BaseDamage"],"heavyDamage":mega["BaseDamage"],
            "heavySoundGap":mega["ImpactSoundThrottleTimer"],
            "lobAngleMin":lob["InitialRotation"]["Min"],"lobAngleMax":lob["InitialRotation"]["Max"],
            "lobSpinMin":lob["InitialAngularVelocity"]["Min"],"lobSpinMax":lob["InitialAngularVelocity"]["Max"],
            "heavyX":mega_spawn["x"],"heavyY":mega_spawn["y"],
            "lobFirst":action["InitialMinCooldownTime"],
            "graveHealth":stone["Hitpoints"],"graveOffset":stone["HitRectOffsetX"],"graveWidth":stone["HitRectOffsetWidth"],
            "lobTime":cabbage["ProjectileTimeOfFlight"],"lobHeight":cabbage["ProjectileLobHeight"],
            "lobMin":action["CooldownTimeMin"],"lobMax":action["CooldownTimeMax"],
            "lobX":action["SpawnOffset"]["x"],"lobY":action["SpawnOffset"]["y"],
            "lobFrame":markers("Cabbagepult","use_action","attack")[0],
            "heavyFrame":markers("Cabbagepult","use_action","plantfood")[0],
            "mineFrame":markers("Potatomine","use_action","plantfood")[0],
            "rapidFrame":markers("Peashooter","use_action","plantfood")[0]
        }.items():
            self.header.append(f"constexpr auto {name}={value};")
        self.header.append("constexpr int bloomFrames[]={"+",".join(map(str,markers("Sunflower","use_special","plantfood")))+"};")
        return [aliases(self.objects("LEVELMODULES"))["EgyptMowers"]["MowerActivatedAudioEvent"],
                "Play_RaZombie_WandActivate","Play_RaZombie_Death","Play_Gulp",
                "Play_Zomb_Global_Basic_Mvmt_Fall",pickups["plantfood"]["SpawnSound"],pickups["plantfood"]["CollectSound"],
                *[pickups[k][s] for k in ("coin_diamond","key_egypt") for s in ("SpawnSound","GroundSound","CollectSound") if pickups[k][s]!="Play_Coin"],
                "Play_UI_Game_Objective_Fail","Play_UI_Game_Objective_Flash","Play_UI_Game_Objective_Success_Flower","Play_UI_Game_Objective_Success_Mold_LP","Play_UI_Map_Stargate_Buy_WithStars_Press","Play_UI_Map_Stargate_Buy_WithStars_Release","Play_UI_Menu_Stargate_Release",
                "Play_Plant_TwinSunflower_Nitro","Play_Plant_KernelPult_Attack","Play_Plant_KernelPult_Nitro","Play_Plant_MelonPult_Attack","Play_Plant_MelonPult_Nitro","Play_Plant_MelonPult_Impact","Play_impact_kernelpult",
                "Play_GraveBusterChomp","Play_VO_CrazyDave_Special_09","Play_VO_CrazyDave_Special_10","Play_VO_TimeMachine_Emote_Excited_Short","Play_VO_CrazyDave_Emote_Shout",
                bag["GroundSound"],bag["CollectSound"],"Play_IcebergLettuce_Freeze","Play_IcebergLettuce_Freeze_PF",
                "Play_LightningReed_Electrocute_PF","Play_Zomb_Egypt_Explorer_Mvmt_Burn","Play_TombRaiser_Puke","Play_TombRaiser_Throw","Play_Tomb_Rise",
                *["Play_UI_PowerUp_"+s for s in ("Menu_Select","Menu_TimeUp","Flick","Pincher","WizardFinger")],
                "Play_Zomb_Egypt_Pharaoh_Impact_Hit","Play_Zomb_Egypt_Pharaoh_Impact_Break",
                "Play_Plant_BonkChoy_Nitro","Play_Plant_BonkChoy_Impact_Nitro","Play_Plant_BonkChoy_Impact_Final","Play_Bonk",
                "Play_VO_TimeMachine_Emote_Playful_Short","Play_UI_StarAchieve_Success","Play_UI_Map_SpinStar_Whoosh","Play_UI_Menu_Unlock_Gate_Press","Play_UI_Menu_Unlock_Gate_Release","Play_UI_Map_Keygate_Egypt",
                "Play_UI_Game_Conveyor_Arrive","Play_ConveyorBelt_LP","Play_Plant_Bloomerange_Attack","Play_Plant_Bloomerange_Impact",
                "Play_Plant_Bloomerange_Nitro_LP_End",bloom["PlantFoodActivationSound"],"Play_UI_Game_Reward_Pyramid",
                "Play_VO_CrazyDave_Special_07","Play_VO_CrazyDave_Special_08",
                "Play_UI_Prize_Drop_General","Play_UI_Game_Reward_Map","Play_VO_CrazyDave_Emote_Tired_Short","Play_VO_CrazyDave_Emote_Tired_Long","Play_VO_CrazyDave_Special_04",
                "Play_Repeater_Cannon_Fire",giant["ImpactSoundEvent"],
                "Play_Zomb_Egypt_Match_Flip","Play_Zomb_Egypt_Match_Success","Play_UI_Game_Wave_Match",
                "Play_CamelPanel_Hit","Play_CamelPanel_Break","Play_UI_Game_Nitro_Fail","Play_FoodApply","Play_FoodArm","Play_UI_Game_PlantFood_Disarm","Play_UI_Game_Plant_Food_Buy",
                "Play_CabbagePult_Throw","Play_CabbagePult_Impact","Play_Plant_CabbagePult_Impact_Nitro",
                *[p["PlantFoodActivationSound"] for p in (pea,flower,nut,mine,cabbage)],
                "Play_Awooga","Play_Siren","Play_Gravestone_rumble","Play_UI_Game_Sandstorm","Play_Zomb_Egypt_Sandstorm_Start","Play_Zomb_Egypt_Sandstorm_End",stone["BreakEffectSound"]]

    def mummy_mix(self):
        # 1.6.2 Wwise INIT, BasicZombieCount RTPC -> Egypt switch under
        # Play_Zomb_Switch_Vox_Groan. In contrast, Play_FinalWave uses all ten.
        init=bytes(self.bundle.file("WiseInit",r"SOUNDBANKS\INIT.BNK"))
        pos=init.index(struct.pack("<II",0x065a94fd,0x0bbd1fd4))+8
        nodes=routes(self,raw=True)
        switch=nodes[761541723][1]
        bank=media(self.bundle.file("EgyptGroansAudio",r"SOUNDBANKS\GROANS_EGYPT.BNK"))
        # Stable resource order from soundbank.py, with the two silences omitted.
        media_ids=[129044923,11635746,51049071,48776609,93772591,285388476,94777356,125299455,347865613,559008549]
        assert set(media_ids)==set(bank)-{15236188,7446158}
        def number(data,off):return struct.unpack_from('<I',data,off)[0]
        # Do not collapse repeated plays into a set of WEM IDs. The first
        # huge wave deliberately posts two voices at the same timestamp.
        def crowd(name, event, expected):
            key=2166136261
            for c in event.lower().encode():key=((key*16777619)&0xffffffff)^c
            obj=nodes[key][1]
            delays=[]
            for i in range(number(obj,0)):
                action=nodes[number(obj,4+4*i)][1]
                if number(action,2)!=314092591:continue
                n=action[7]
                props={action[8+j]:number(action,8+n+4*j) for j in range(n)}
                delays.append(props[14]/1000.)
                assert props.get(15,0)==(500 if name=="finalCalls" else 0)
            assert len(delays)==expected
            self.header.append("constexpr double "+name+"[]={"+",".join(map(str,sorted(delays)))+"};")
        crowd("hugeCalls","Set_Switch_Music_HugeWave",8)
        crowd("secondHugeCalls","Set_Switch_Music_HugeWave_2",6)
        crowd("finalCalls","Play_FinalWave",6)
        assert number(nodes[811492934][1],8)==1031383799 and number(nodes[304304789][1],8)==497098571 and number(nodes[767908803][1],8)==444304310
        self.header.append("constexpr int crowdAvoid="+str(nodes[517652352][1][56])+";")
        def playlist(node):
            # Use playlist order rather than the ID-sorted Children table.
            data=nodes[node][1]
            count=number(data,66)
            start=72+4*count
            return [number(data,start+i*8) for i in range(count)]
        def source(node):return number(nodes[node][1],8)
        def duration(mid):
            data=bank[mid]
            return number(data,44)/number(data,24)
        # Wwise action properties use a byte list followed by 32-bit values.
        # DelayTime (0x0e) is in ms. Probability (0x10) is a float percentage.
        for name,action,prop in [("groanLead",181538643,14),("panelLead",1069306368,14),
                                 ("panelChance",1069306368,16),("pharaohChance",101008419,16),
                                 ("powerVoiceLead",943716533,14),("spinFirst",735724764,14),
                                 ("spinSecond",453174694,14),("boomerSoundLead",268204404,14),
                                 ("stormSoundLead",653601130,14),("wandLead",813348283,14),
                                 ("wandChance",813348283,16)]:
            obj=nodes[action][1]
            assert obj[:2]==bytes([3,4])
            keys=list(obj[8:8+obj[7]])
            offset=8+len(keys)+4*keys.index(prop)
            value=number(obj,offset)/1000 if prop==14 else struct.unpack_from("<f",obj,offset)[0]/100
            self.header.append(f"constexpr double {name}={value};")
        # PlantFramework::Chomp uses a random container with volume and
        # pitch offsets. Wall-nut and the final gulp have separate mixes.
        bite=nodes[319866013][1]
        assert bite[12:14]==bytes([1,0]) and bite[18:21]==bytes([2,0,2])
        db=struct.unpack_from("<f",bite,14)[0]
        low,high,flat,sharp=struct.unpack_from("<ffff",bite,21)
        for name,value in (("chompMin",100*(db+low)),("chompMax",100*(db+high)),
                           ("chompFlat",flat),("chompSharp",sharp)):
            self.header.append(f"constexpr int {name}={round(value)};")
        for name,key in (("softLevel",18208267),("gulpLevel",555263227)):
            clip=nodes[key][1]
            assert clip[37:39]==bytes([1,0])
            self.header.append(f"constexpr int {name}={round(100*struct.unpack_from('<f',clip,39)[0])};")
        # One of the four equally weighted wand entries is silence. Use the
        # action probability and skip that entry when choosing an audible take.
        wand=nodes[634741259][1]
        assert wand[12:17]==bytes([4,0,2,3,13]) and wand[33:35]==bytes([1,2])
        weights=dict(struct.iter_unpack("<II",wand[117:]))
        assert nodes[164961071][0]==5 and len(weights)==4
        db,cents=struct.unpack_from("<ff",wand,17)
        lo,hi=struct.unpack_from("<ff",wand,35)
        suck=nodes[374014529][1]
        assert suck[12:15]==bytes([2,0,5]) and suck[23:26]==bytes([2,0,2])
        suckDb=struct.unpack_from("<f",suck,15)[0]
        lowVol,highVol,lowPitch,highPitch=struct.unpack_from("<ffff",suck,26)
        for name,value in [("wandLevel",int(db*100)),("wandPitchMin",int(cents+lo)),
                           ("wandPitchMax",int(cents+hi)),("wandAudible",1-weights[164961071]/sum(weights.values())),
                           ("suckLevelMin",int((suckDb+lowVol)*100)),("suckLevelMax",int((suckDb+highVol)*100)),
                           ("suckPitchMin",int(lowPitch)),("suckPitchMax",int(highPitch))]:
            self.header.append(f"constexpr auto {name}={value};")
        # The same container is triggered continuously by pharaoh presence and,
        # rarely, by Play_Zomb_Egypt_Pharaoh_Impact_Hit.
        sarco=nodes[239562810][1]
        assert number(nodes[101008419][1],2)==number(nodes[147570843][1],2)==239562810
        assert sarco[12:17]==bytes([4,0,2,3,13]) and sarco[33:35]==bytes([1,2])
        db,cents=struct.unpack_from("<ff",sarco,17)
        lo,hi=struct.unpack_from("<ff",sarco,35)
        base,early,late=struct.unpack_from("<fff",sarco,73)
        for name,value in [("sarcoLevel",int(db*100)),("sarcoPitchMin",int(cents+lo)),
                           ("sarcoPitchMax",int(cents+hi)),("sarcoEarly",(base+early)/1000),
                           ("sarcoLate",(base+late)/1000)]:
            self.header.append(f"constexpr auto {name}={value};")
        rows=[]
        seen=set()
        for idx in range(number(init,pos)):
            value,choice,mode=struct.unpack_from("<fII",init,pos+4+12*idx)
            if not choice or not value or choice in seen:continue
            seen.add(choice)
            selected=number(switch,switch.index(struct.pack('<II',choice,1))+8)
            kind,data=nodes[selected]
            layers=[selected] if kind==5 else [number(data,42+i*4) for i in range(number(data,38))]
            for layer in layers:
                delay=0
                if nodes[playlist(layer)[0]][0]==5:
                    sequence=playlist(layer)
                    layer=sequence[-1]
                    for lead in sequence[:-1]:
                        mid=source(playlist(lead)[0])
                        assert mid in (15236188,7446158)
                        delay+=duration(mid)*struct.unpack_from("<H",nodes[lead][1],38)[0]
                data=nodes[layer][1]
                base,low,high=struct.unpack_from('<fff',data,44)
                takes=[media_ids.index(source(s)) for s in playlist(layer)]
                assert mode==9 and low==0 and data[58]==3 and 1<=len(takes)<=10
                rows.append([int(value),delay,base/1000,high/1000,data[56],len(takes),"{"+",".join(map(str,takes))+"}"])
        assert [r[0] for r in rows]==[1,3,3,5,5,5,7,7,7]
        self.header.append("struct MummyLayer { int count; double lead, delay, spread; int avoid, size, takes[10]; };")
        self.rows("mummyLayers","MummyLayer",rows)
        self.header.append("constexpr double mummyLength[]={"+",".join(str(duration(mid)) for mid in media_ids)+"};")

    def plant_mix(self,lookup,events,decoded):
        # Wwise 1.6.2 HIRC. The same recording may be referenced by several
        # events. Check that they agree on its routing before merging.
        nodes=routes(self,raw=True)
        variants={}
        for event in events:
            if not any(s in event for s in ("Food","Nitro","Freeze","Bonk","Cabbage","Cannon","Kernel","Melon","Bloomerang","impact_kernel","GraveBuster")):
                continue
            for wem,path in lookup(event).items():
                action=nodes[path[1]][1]
                assert action[:2]==bytes([3,4])
                keys=list(action[8:8+action[7]])
                delay=struct.unpack_from("<I",action,8+len(keys)+4*keys.index(14))[0] if 14 in keys else 0
                gain=pitch=0
                ranges=[]
                # Walk through the source, random containers and actor mixers.
                uid=path[-1]
                while uid:
                    typ,d=nodes[uid]
                    assert typ in (2,5,7)
                    pos=37 if typ==2 else 12
                    for is_range in (False,True):
                        keys=d[pos+1:pos+1+d[pos]]
                        pos+=len(keys)+1
                        for key in keys:
                            if key in (0,2):
                                if is_range:
                                    low,high=struct.unpack_from("<ff",d,pos)
                                    scale=100 if key==0 else 1
                                    ranges.append((key,round(low*scale),round(high*scale)))
                                elif key==0:gain+=round(struct.unpack_from("<f",d,pos)[0]*100)
                                else:pitch+=round(struct.unpack_from("<f",d,pos)[0])
                            pos+=8 if is_range else 4
                    uid=struct.unpack_from("<I",d,31 if typ==2 else 6)[0]
                value=(delay,gain,pitch,ranges)
                if event=="Play_Plant_BonkChoy_Nitro":
                    # The flurry and plain punch share PCM with different settings.
                    variants["flurry"]=value
                else:
                    assert variants.setdefault(wem,value)==value
        self.header.append("struct PlantRange { int key,lo,hi; };")
        self.header.append("struct PlantMix { double delay; int gain,pitch; PlantRange random[3]; };")
        delay,gain,pitch,ranges=variants.pop("flurry")
        args=",".join("{%d,%d,%d}"%r for r in ranges)
        self.header.append("constexpr PlantMix flurryMix={%s,%d,%d,{%s}};"%(delay/1000,gain,pitch,args))
        self.header.append("constexpr PlantMix plantMix(int id){ switch(id){")
        for wem,(delay,gain,pitch,ranges) in variants.items():
            assert len(ranges)<=3
            args=",".join("{%d,%d,%d}"%r for r in ranges)
            self.header.append("case %s:return {%s,%d,%d,{%s}};"%(decoded[wem],delay/1000,gain,pitch,args))
        self.header.append("default:return {}; }}")

    def sounds(self,events,decoder):
        lookup=routes(self)
        clips={}
        for group in ("AudioCommon","PlantPeashooterAudio","PlantBonkchoyAudio","PlantRepeaterAudio","PlantBloomerangAudio","PlantGraveBusterAudio","PlantKernelpultAudio","PlantMelonpultAudio","AudioTimeMachine","AudioCrazyDave","PlantWallnutAudio","PlantPotatomineAudio","PlantCabbagepultAudio","WiseAlwaysLoaded","AudioEgypt","EgyptEventSandstormAudio","ZombieEgyptPharaohAudio","ZombieEgyptCamelAudio","ZombieEgyptExplorerAudio","ZombieEgyptTombRaiserAudio","ZombieEgyptRaAudio","PlantIceburgAudio"):
            for file in self.bundle.entries(group):
                if file.endswith(".BNK") and "GLOBAL" not in file:
                    clips.update(media(self.bundle.file(group,file)))
        decoded={}
        minigames={"Play_MinigameEgyptB":151198574,"Play_MinigameEgyptA":617100485}
        for event in dict.fromkeys(events+list(minigames)+self.speechEvents):
            ids={minigames[event]:[]} if event in minigames else lookup(event)
            if not ids:
                raise ValueError(event)
            if event=="Play_Awooga":
                # The first action is the spoken warning. Its other Play action
                # addresses the delayed world-dependent crowd, handled in Sound.
                assert ids[946690717][-1]==485026868
                ids={946690717:ids[946690717]}
                self.header.append("constexpr int incomingMedia=946690717;")
            if event=="Play_Zomb_Egypt_Sandstorm_Start":
                # Container 361912291 has four children but only three appear
                # in the ordered playlist: opening, sustained wind, ending.
                data=routes(self,raw=True)[361912291][1]
                order=[struct.unpack_from("<I",data,len(data)-24+8*i)[0] for i in range(3)]
                assert order==[612174216,1015887563,189449168]
                ids={k:v for k,v in ids.items() if v[3] in order[:2]}
            names=[]
            for wem in ids:
                if event=="Play_RaZombie_WandActivate" and wem==7446158:continue
                name="levelWem"+str(wem)
                if wem not in decoded:
                    src,dest=self.folder/(name+".wem"),self.folder/(name+".wav")
                    source=rf"STREAMINGWAVES\{wem}.WEM"
                    src.write_bytes(self.bundle.file("StreamingWave",source) if source in self.bundle.entries("StreamingWave") else clips[wem])
                    subprocess.run([decoder,"-i","-o",str(dest),str(src)],check=True,stdout=subprocess.DEVNULL)
                    with wave.open(str(dest),"rb") as pcm:
                        assert pcm.getsampwidth()==2 and pcm.getnframes()
                    decoded[wem]=self.embed(name,".wav",dest.read_bytes())
                names.append(decoded[wem])
            if event=="Play_Zomb_Egypt_Sandstorm_Start":
                for suffix,container in zip(("Start","Wind"),order[:2]):
                    group=[decoded[k] for k,path in ids.items() if path[3]==container]
                    assert len(group)==3
                    seconds=[]
                    for name in group:
                        with wave.open(str(self.folder/(name+".wav")),"rb") as pcm:
                            seconds.append(pcm.getnframes()/pcm.getframerate())
                    self.header.append("constexpr int sand"+suffix+"[]={"+",".join(group)+"};")
                    self.header.append("constexpr double sand"+suffix+"Time[]={"+",".join(map(str,seconds))+"};")
                continue
            if event=="Play_UI_PowerUp_Menu_Select":
                self.header.append("constexpr int powerClick="+decoded[870444836]+";")
                names=[decoded[k] for k,path in ids.items() if path[1]==943716533]
            if event=="Play_Zomb_Egypt_Pharaoh_Impact_Hit":
                for symbol,action in (("Shell",814999374),("Chip",101008419)):
                    takes=[decoded[k] for k,path in ids.items() if path[1]==action]
                    assert takes
                    self.header.append("constexpr int sfxPharaoh"+symbol+"[]={"+",".join(takes)+"};")
                    if symbol=="Chip":
                        lengths=[]
                        for k,path in ids.items():
                            if path[1]==action:
                                with wave.open(str(self.folder/(decoded[k]+".wav")),"rb") as pcm:
                                    lengths.append(pcm.getnframes()/pcm.getframerate())
                        self.header.append("constexpr double sarcoLengths[]={"+",".join(map(str,lengths))+"};")
                continue
            if event=="Play_CamelPanel_Break":
                # This event fires two actions, each with its own random container.
                for symbol,action in (("Panel",857482878),("Fall",1069306368)):
                    takes=[decoded[k] for k,path in ids.items() if path[1]==action]
                    assert takes
                    self.header.append("constexpr int sfxCamel"+symbol+"[]={"+",".join(takes)+"};")
                continue
            self.header.append("constexpr int sfx"+event[5:].replace("_","")+"[]={"+",".join(names)+"};")
        self.header.append("struct EgyptSpeech { const wchar_t* text; int visible,entering,speaker,pose; const int* takes; int count; bool underscore; };")
        for name,rows in self.speechTables:self.rows(name,"EgyptSpeech",rows)
        self.plant_mix(lookup,events,decoded)
        from egypt_music import compile_score
        cues=compile_score(self,routes(self,raw=True),decoder)
        self.header.append("constexpr int egyptAudio[]={"+",".join([*decoded.values(),*cues])+"};")

if __name__=="__main__":
    game=Egypt(Path(sys.argv[1]),Path(sys.argv[2])/"egypt")
    game.levels()
    game.star_goals()
    game.mummy_mix()
    from almanac import book, bookEvents
    book(game)
    import pyramid
    pyramid.compile_pyramid(game,aliases,ref)
    game.sounds(game.plants()+bookEvents+pyramid.events,sys.argv[3])
    game.finish("egypt")
