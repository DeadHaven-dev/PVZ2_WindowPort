"""Read adventure routing, Pirate Seas, Cannons Away and Wwise playback markers from 1.6.2."""
import io, json, re, struct, subprocess, sys, wave
import numpy as np
from pathlib import Path
from egypt import Egypt, aliases, ref, routes, media

class Pirate(Egypt):
    base=7000

    def adventure(self):
        # Use the level's music switch for loading and playback, including all side paths.
        sides=["CHALLENGE0-1"]+["_CHALLENGE_"+g+"_"+s for g in ("PROTECT","PRESET","MINIGAME","LASTSTAND") for s in "ABC"]
        levels=[self.objects("LEVELS\\EGYPT"+day) for day in list(map(str,range(1,12)))+sides]
        score=[]
        for records in levels:
            level=next(o["objdata"] for o in records if o["objclass"]=="LevelDefinition")
            score.append({"MainPath":0,"MiniGame_A":1,"MiniGame_B":2}[level.get("MusicType","MainPath")])
        self.header.append("constexpr int egyptMusicMode[]={"+",".join(map(str,score))+"};")
        self.wave_table("arrival",levels[0])
        pirate=self.objects("LEVELS\\PIRATE1")
        self.header.append("struct DeckDay {Stage level; const Wave* waves; const Enemy* enemies; const EgyptSpawn* spawns; const WaveExtras* events; int interval,mask,reward,music; const wchar_t* name;};")
        days=[]
        self.header.append("struct Raid {int island,wave,group,count;double gap;};")
        self.raids=[]
        seeds={"threepeater":11,"kernelpult":12,"snapdragon":14,"spikeweed":15,"coconutcannon":16,"springbean":17}
        courses=[]
        for i in range(1,14):
            name="pirate"+(str(i) if i>1 else "")
            records=self.objects("LEVELS\\PIRATE"+(str(i) if i<=10 else "_CHALLENGE_MINIGAME_"+"ABC"[i-11]))
            self.wave_table(name,records)
            data=records[0]["objdata"]
            reward=seeds.get(data.get("FirstRewardParam"),-1)
            local=aliases(records)
            assert i>=10 or i==5 or local["PirateSeedBank"]["SelectionMethod"]=="chooser"
            assert data["StageModule"]==pirate[0]["objdata"]["StageModule"]
            mode={"MainPath":0,"MiniGame_A":1,"MiniGame_B":2}[data.get("MusicType","MainPath")]
            mask=sum(1<<r for r in local.get("PiratePlanks",{}).get("PlankRows",[]))
            if "CannonMinigame" in local:
                mini=local["CannonMinigame"]
                assert local["PirateCannonTutorial"]["ShowTutorial"]==(i==5) and mode==2
                if i==5:
                    self.target_game(mini)
                    standard=mini
                assert all(mini[k]==standard[k] for k in ("ComboBrackets","RowHasCannon","BufferDistance","BaseZombieKillScore"))
                assert len(mini["Lanes"])==5 and all(mini["RowHasCannon"])
                for j,lane in enumerate(mini["Lanes"]):
                    points=lane["SplinePoints"]
                    self.rows(f"swoop{i}_{j}","FlightPoint",[(p["x"],p["y"]) for p in points])
                self.rows(name+"Flights","Flock",[(len(lane["SplinePoints"]),f"swoop{i}_{j}") for j,lane in enumerate(mini["Lanes"])])
                courses.append((name+"Flights",mini["MinScore"],mini["BaseMovementRate"],mini["SlowdownMovementRate"]))
            if i==10:
                belt=local["ConveyorBelt"]
                self.rows("seaSeeds","BeltSeed",[(seeds[p["PlantType"]],p.get("MinCount",0),p.get("MaxCount",-1),p["Weight"]) for p in belt["InitialPlantList"]])
                self.rows("seaDelay","BeltDelay",[(p["MaxPackets"],p["Delay"]) for p in belt["DropDelayConditions"]])
                self.header.append("constexpr double seaSpeed="+str(belt["SpeedConditions"][0]["Speed"])+";")
            title=self.lines[data["Name"].strip("[]")].replace("{LEVEL_NUMBER}",str(data["LevelNumber"]))
            days.append([name+s for s in ("StageData","Waves","Enemies","Spawns","Events","Interval")]+[mask,reward,mode,"L"+json.dumps(title)])
        self.rows("raids","Raid",self.raids)
        self.rows("deckDays","DeckDay",days)
        self.rows("courses","Course",courses)
        self.reinforcements()
        key=self.pam("Keys","KEY_PIRATE")
        self.embed("deckKeySpin",".clip",key.clip("idle",self.sprites("Keys"),82)[0])
        level=pirate[0]["objdata"]
        assert level["FirstRewardParam"]=="kernelpult" and aliases(pirate)["PirateSeedBank"]["SelectionMethod"]=="chooser"
        stage=aliases(self.objects("LEVELMODULES"))[ref(level["StageModule"])]
        self.ambient="Play_"+stage["AmbientAudioSuffix"]
        cells=[0]*10
        for cell in stage["DisabledStreetCells"]:cells[cell["mY"]]|=1<<cell["mX"]
        self.header.append("constexpr int pirateStreet[]={"+",".join(map(str,cells))+"};")
        self.header.append("constexpr int plankMask="+str(sum(1<<i for i in aliases(pirate)["PiratePlanks"]["PlankRows"]))+";")
        swash=aliases(self.objects("PROPERTYSHEETS"))["ZombieSwashbucklerDefault"]
        self.header.extend([f'constexpr int landingColumn={swash["LandingColumn"]};',
            f'constexpr double drinkChance={swash["FallIntoDrinkChance"]},breakerInterval={stage["BreakerInterval"]};'])
        self.header.append('constexpr const wchar_t* deckTitle=L'+json.dumps(self.lines[level["Name"].strip("[]")].replace("{LEVEL_NUMBER}","1"))+';')
        self.strings("kernelAward",["KERNELPULT","KERNELPULT_DESCRIPTION_HEADER"])
        keys=["NARRATIVE_"+level["FirstIntroNarrative"]+"_"+i for i in "12"]
        self.speechTables,self.speechEvents=[],[]
        self.strings("deckIntro",keys)
        self.dialogue("deckIntro",keys,[re.sub(r"\{[^}]+\}","",self.lines[k]).strip() for k in keys])
        for tag,key in [("seaOutro","OUTRO_LASTTLEVEL"),("seaNote","ZOMBIENOTE")]:
            keys=["NARRATIVE_PIRATE_"+key+"_"+str(i) for i in range(1,5)]
            self.strings(tag,keys)
            self.dialogue(tag,keys,[re.sub(r"\{[^}]+\}","",self.lines[k]).strip() for k in keys])
        self.strings("seaTrophy",["AWARD_SCREEN_WORLDTROPHY_PIRATE"])
        keys=["NARRATIVE_PIRATE_CHALLENGE_MINIGAME_"+part+"_"+n for part in "ABC" for n in ("123" if part=="C" else "12")]
        for k in keys:self.lines[k]=self.lines[k].replace("\ufffd","\u2026")
        self.strings("cannonTalk",keys)
        self.dialogue("cannonTalk",keys,[re.sub(r"\{[^}]+\}","",self.lines[k]).strip() for k in keys])
        for name,key in [("seaActivator","ENDLEVEL_PIRATE_ACTIVATOR"),("seaPaper","NOTES_ZOMBIENOTE_PIRATE")]:
            self.embed(name,".png",self.sprites("LevelCommon")["IMAGE_"+key])
        for name,rows in self.speechTables:self.rows(name,"EgyptSpeech",rows)

    def target_game(self,mini):
        self.header.append("struct FlightPoint {double x,y;}; struct Flock {int count;const FlightPoint* path;};")
        self.header.append("struct Course {const Flock* lanes;int target,speed,slow;};")
        self.header.append("struct Streak {int count,multiplier,r,g,b,voice,first,choices;};")
        voices=["Play_CrazyDave_"+key for key in ("Short","Scream","Scream2","Crazy")]
        tiers=[]
        first=0
        for p in mini["ComboBrackets"]:
            color=p["MessageColor"]
            n=len(p["Exclamations"])
            assert color["mAlpha"]==255 and n>0
            tiers.append((p["ZombiesKilled"],p["ScoreMultiplier"],color["mRed"],color["mGreen"],color["mBlue"],
                          voices.index(p["AudioCue"]),first,n))
            first+=n
        self.rows("combos","Streak",tiers)
        self.strings("comboCheers",[s.strip("[]") for p in mini["ComboBrackets"] for s in p["Exclamations"]])
        self.strings("cannonText",["CANNON_TUTORIAL_1","CANNON_TUTORIAL_2","FAILED_CANNON_MINIGAME","WARNING_CANNONMINIGAME_3"])
        for key in ("BufferDistance","BaseZombieKillScore","MinRewardGold","MaxRewardGold"):
            self.header.append(f"constexpr int flock{key}={mini[key]};")

    def reinforcements(self):
        sheets=aliases(self.objects("PROPERTYSHEETS"))
        gull=sheets["ZombiePirateSeagullDefault"]
        assert sheets["ZombiePirateArmor2Default"]["HelmHitpoints"]==1100
        self.header.append("constexpr WalkTrack gullTrack={%s,%s,60,1};"%(gull["Speed"],gull.get("SpeedVariance",sheets["ZombieNameDefault"]["SpeedVariance"])))
        for key,rect in (("gullHit","HitRect"),("gullAttack","AttackRect")):
            self.header.append("constexpr int "+key+"[]={"+",".join(str(gull[rect]["m"+n]) for n in ("X","Y","Width","Height"))+"};")
        snap,spike=[sheets[k+"Default"] for k in ("Snapdragon","Spikeweed")]
        self.rows("deckSeeds","Seed",[(p["Cost"],int(p["Hitpoints"]),p["PacketCooldown"],p.get("StartingCooldown",0)) for p in (snap,spike,sheets["CoconutCannonDefault"],sheets["SpringbeanDefault"])])
        for tag,key in (("Snap","SNAPDRAGON"),("Spike","SPIKEWEED"),("Coco","COCONUTCANNON"),("Bean","SPRINGBEAN")):
            self.strings("info"+tag,[key,key+"_TOOLTIP",key+"_DESCRIPTION_HEADER"])
        for tag,prop in [("barrel","PirateBarrel"),("boat","PirateCannon"),("skipper","PirateCaptain"),("bird","PirateCaptainParrot"),("imp","PirateImp"),("bean","Springbean"),("coco","CoconutCannon")]:
            for k,v in sheets[("Zombie" if prop.startswith("Pirate") else "")+prop+"Default"].items():
                if not k.isidentifier():continue
                if type(v) in (float,int):self.header.append(f"constexpr double {tag}{k}={v};")
                if k in ("HitRect","AttackRect"):self.header.append("constexpr Box "+tag+k+"={"+",".join(str(v["m"+s]) for s in ("X","Y","Width","Height"))+"};")
        for tag,key in [("nut","CannonballDefault"),("bigNut","PlantfoodCannonballDefault")]:
            props=aliases(self.objects("PROJECTILETYPES"))[key]
            vel=props["InitialVelocity"][0]
            self.header.append(f'constexpr double {tag}Min={vel["Min"]},{tag}Max={vel["Max"]},{tag}Direct={props["BaseDamage"]},{tag}Splash={props["SplashDamage"]};')
        self.header.append(f'constexpr double cocoWait={sheets["CoconutCannonDefault"]["Actions"][0]["CooldownTimeMin"]};')
        a,power=snap["Actions"]
        s=spike["Actions"][0]
        for key,value in {
            "snapFirst":a["InitialMinCooldownTime"],"snapMin":a["CooldownTimeMin"],"snapMax":a["CooldownTimeMax"],
            "snapDamage":a["Damage"],"snapRange":a["RectTriggerRange"]["mWidth"],
            "snapFoodDamage":power["Damage"],"snapFoodRange":power["RectTriggerRange"]["mWidth"],
            "spikeDamage":s["Damage"],"spikeInterval":s["CooldownTimeMin"],"spikeReach":-s["RectTriggerRange"]["mX"],
            "spikeBoost":spike["PlantFoodDurationSeconds"],"spikeSpeed":spike["PFConveyorSpeed"],
            "spikeFoodDamage":spike["PFSpikeDamage"],"spikeTick":spike["PFSpikeCooldown"]
        }.items():self.header.append(f"constexpr double {key}={value};")

    def wave_table(self,name,records):
        types=aliases(self.objects("ZOMBIETYPES"))
        sheets=aliases(self.objects("PROPERTYSHEETS"))
        names=aliases(records)
        manager=names[ref(names["NewWaves"]["WaveManagerProps"])]
        flags=manager["FlagWaveInterval"]
        waves,enemies,spawns,extras=[],[],[],[]
        for i,refs in enumerate(manager["Waves"][:manager["WaveCount"]],1):
            start=len(enemies)
            if i%flags==0 and not manager.get("IgnoreFlagCarriers") and not manager.get("SuppressFlagZombie"):
                enemies.append((-1,3,0));spawns.append((0,0))
            food=0
            for action in refs:
                spec=names[ref(action)]
                if "SwashbucklerCount" in spec:
                    self.raids.append((int(name[6:]),i,spec["GroupSize"],spec["SwashbucklerCount"],spec["TimeBetweenGroups"]))
                    for n in range(spec["SwashbucklerCount"]):
                        enemies.append((-1,15,0));spawns.append((sheets["ZombieSwashbucklerDefault"]["HitRect"]["mWidth"],0))
                    continue
                remaining=spec.get("AdditionalPlantfood",0)
                for z in spec["Zombies"]:
                    kind=ref(z["Type"])
                    props=sheets[ref(types[kind]["Properties"])]
                    armor={"mummy":0,"mummy_armor1":1,"ra":0,"pirate":0,"pirate_armor1":1,"swashbuckler":2,"pirate_armor2":10,"seagull":11,"barrelroller":12,"cannon":13,"pirate_captain":14}[kind]
                    enemies.append((-2 if z.get("Row")=="prev" else int(z.get("Row",0))-1,armor,int(kind=="ra")))
                    carries=int(remaining>0 and props["CanSpawnPlantFood"])
                    spawns.append((props["HitRect"]["mWidth"],carries))
                    food+=carries
                    remaining-=carries
            waves.append((start,len(enemies)-start))
            extras.append((food,0,0,0,0,1))
        for suffix,kind,rows in [("Waves","Wave",waves),("Enemies","Enemy",enemies),
                                  ("Spawns","EgyptSpawn",spawns),("Events","WaveExtras",extras)]:
            self.rows(name+suffix,kind,rows)
        self.header.append(f"constexpr int {name}Interval={flags};")
        packets=0 if "CannonMinigame" in names or "ConveyorBelt" in names else 6 if name.startswith("pirate") else 4
        self.header.append("constexpr Stage "+name+"StageData={0,%d,5,%d,%d};"%(len(waves),packets,records[0]["objdata"].get("StartingSun",50)))
        print(name,len(waves),"waves",len(enemies),"entries",sum(s[1] for s in spawns),"drops")

    def score(self,decoder):
        nodes=routes(self,raw=True)
        lookup=routes(self)
        clips={}
        for group in ("AudioPirate","PirateGroansAudio","ZombiePirateSwashbucklerAudio","Music_MainPath_Pirate","ZombiePirateSeagullAudio","PlantSnapdragonAudio","PlantSpikeweedAudio","PlantCoconutCannonAudio","PlantSpringbeanAudio","ZombiePirateCannonAudio","ZombiePirateCaptainAudio","ZombiePirateImpAudio","ZombiePirateParrotAudio","AudioCommon","Music_MiniGame_A_Pirate","Music_MiniGame_B_Pirate"):
            for file in self.bundle.entries(group):
                if file.endswith(".BNK"):
                    bank=self.bundle.file(group,file)
                    if b"DIDX" in bytes(bank):clips.update(media(bank))
        def pcm(wem):
            src=self.folder/f"{wem}.wem"
            stream=rf"STREAMINGWAVES\{wem}.WEM"
            src.write_bytes(self.bundle.file("StreamingWave",stream) if stream in self.bundle.entries("StreamingWave") else clips[wem])
            dest=src.with_suffix(".wav")
            subprocess.run([decoder,"-i","-o",str(dest),str(src)],check=True,stdout=subprocess.DEVNULL)
            return dest.read_bytes()
        for key,evt,parent in (("deckSwing","Play_Swashbucklers_Swing",644184798),
                                  ("gullCalls","Play_Seagull",244947646),("gullWings","Play_Seagull",768131024),
                                  ("gullDeath","Play_Seagull_DeathSquawk",0),("snapBreath","Play_SnapDragon",0),
                                  ("snapRoar","Play_SnapDragon_PF",0),("spikeLoop","Play_PVZ_SpikeWeed_LP",0),
                                  ("spikeWhirl","Play_SpikeWeed_PF",0),("deckEngine","Play_Pirate_Lawnmower",0),("deckSea",self.ambient,0)):
            ids=[mid for mid,path in lookup(evt).items() if not parent or parent in path]
            assert len(ids)=={"deckSwing":3,"gullCalls":4,"gullWings":8,"gullDeath":2,"snapBreath":3}.get(key,1)
            self.header.append("constexpr int "+key+"[]={"+",".join(self.embed("deckWem"+str(mid),".wav",pcm(mid)) for mid in ids)+"};")
        effects={"barrelHit":"BarrelHit","barrelBreak":"BarrelBreak","parrotVoice":"Captain_Parrot","parrotWings":"Parrot_WingFlap","impVoices":"Imp_Vox","boatShoot":"PVZ_IMPCannon_PF","boatBreak":"Zomb_Pirate_Imp_Mvmt_Cannon_Death","boatEnd":"Zomb_Pirate_Imp_Mvmt_Cannon_Final","boatRoll":"Zomb_Pirate_Imp_Mvmt_Cannon_Roll","cocoFire":"Coconut_Cannon_Fire","cocoBoom":"PVZ_CoconutCannon_PF_Impact","cocoPower":"CoconutCannon_PF_Fire","beanKick":"SpringBean_Activate","beanPower":"SpringBean_PF","beanPick":"SpringBean_Select"}
        mapped={}
        for tag,event in effects.items():
            ids=list(lookup("Play_"+event))
            assert ids,event
            for mid in ids:
                if mid not in mapped:mapped[mid]=self.embed("crewWem"+str(mid),".wav",pcm(mid))
            self.header.append("constexpr int fx"+tag+"[]={"+",".join(mapped[i] for i in ids)+"};")
        self.header.append("constexpr int crewSoundIds[]={"+",".join(mapped.values())+"};")
        def raw(i):return nodes[i][1]
        def u(d,i):return struct.unpack_from("<I",d,i)[0]
        # Resolve by the world switch. Some recordings appear on several paths,
        # so searching by the WEM alone can select the wrong voice container.
        def child(parent,key):
            obj=raw(parent)
            return u(obj,obj.index(struct.pack("<II",key,1))+8)
        def playlist(k):
            data=raw(k)
            n=u(data,66)
            return [u(data,72+4*n+8*i) for i in range(n)]
        pirate=2166136261
        for c in b"pirate":pirate=((pirate*16777619)&0xffffffff)^c
        world=child(138797373,pirate)
        crowd=child(314092591,pirate)
        assert (world,crowd)==(67686382,388812292) and raw(crowd)[56]==4
        silent=7446158
        pause=u(clips[silent],44)/u(clips[silent],24)
        ids,levels,times=[],[],[]
        def voice(k):
            if nodes[k][0]==5:
                assert u(raw(playlist(k)[0]),8)==silent
                mid,gain=silent,0
            else:
                data=raw(k)
                mid=u(data,8)
                off=29 if data[4] else 37
                gain=round(100*struct.unpack_from("<f",data,off+2)[0]) if data[off:off+2]==b"\1\0" else 0
            if mid not in ids:
                ids.append(mid)
                levels.append(gain)
                if mid==silent:
                    times.append(pause*struct.unpack_from("<H",raw(k),38)[0])
                else:
                    wav=pcm(mid)
                    self.embed("deckWem"+str(mid),".wav",wav)
                    with wave.open(io.BytesIO(wav),"rb") as f:times.append(f.getnframes()/f.getframerate())
            return ids.index(mid)
        warn=[voice(k) for k in playlist(crowd)]
        init=bytes(self.bundle.file("WiseInit",r"SOUNDBANKS\INIT.BNK"))
        pos=init.index(struct.pack("<II",0x065a94fd,0x0bbd1fd4))+8
        rows,seen=[],set()
        for i in range(u(init,pos)):
            value,choice,mode=struct.unpack_from("<fII",init,pos+4+12*i)
            if not value or not choice or choice in seen:continue
            seen.add(choice)
            key=child(world,choice)
            layers=[key] if nodes[key][0]==5 else [u(raw(key),42+4*j) for j in range(u(raw(key),38))]
            for k in layers:
                lead=0
                if nodes[playlist(k)[0]][0]==5:
                    for wait in playlist(k)[:-1]:
                        assert u(raw(playlist(wait)[0]),8)==silent
                        lead+=pause*struct.unpack_from("<H",raw(wait),38)[0]
                    k=playlist(k)[-1]
                base,low,high=struct.unpack_from("<fff",raw(k),44)
                takes=[voice(s) for s in playlist(k)]
                assert mode==9 and low==0 and raw(k)[58]==3 and 1<=len(takes)<=12
                rows.append([int(value),lead,base/1000,high/1000,raw(k)[56],len(takes),"{"+",".join(map(str,takes))+"}"])
        assert [r[0] for r in rows]==[1,3,3,5,5,5,7,7,7] and warn==list(range(7)) and len(ids)==17
        self.header.append("struct PirateLayer {int count;double lead,delay,spread;int avoid,size,takes[12];};")
        self.rows("pirateLayers","PirateLayer",rows)
        names=["deckWem"+str(v) if v!=silent else "0" for v in ids]
        for ty,key,vals in (("int","deckGroans",names[:7]),("int","deckVoices",names),("int","deckGain",levels),("double","deckLength",times)):
            self.header.append("constexpr "+ty+" "+key+"[]={"+",".join(map(str,vals))+"};")
        # Delay and random offsets on the call action, followed by the
        # continuous containers' transition times in milliseconds.
        assert raw(618101422)[7:10]==bytes([1,14,172])
        initial=struct.unpack_from("<I",raw(618101422),9)[0]
        lo,hi=struct.unpack_from("<ii",raw(618101422),15)
        assert (initial,lo,hi)==(3500,-1000,5000)
        for group,key,delay in ((244947646,"callGap",2500),(768131024,"flapGap",167)):
            assert struct.pack("<f",delay) in raw(group)
            self.header.append(f"constexpr double {key}={delay/1000};")
        self.header.append(f"constexpr double callEarly={(initial+lo)/1000},callLate={(initial+hi)/1000};")
        swing=raw(644184798)
        assert swing[18:22]==bytes([3,0,2,3])
        gain=struct.unpack_from("<f",swing,14)[0]
        lo,hi,early,late=struct.unpack_from("<ffff",swing,22)
        self.header.append(f"constexpr int ropeLow={round((gain+lo)*100)},ropeHigh={round((gain+hi)*100)},ropePitchMin={round(early)},ropePitchMax={round(late)};")
        def mark(k,marker):
            d=raw(k)
            return struct.unpack_from("<d",d,d.index(struct.pack("<I",marker))+4)[0]
        def tracks(k):return [d for i,(t,d) in nodes.items() if t==11 and struct.pack("<I",i) in raw(k)]
        def span(k):return (mark(k,0x5bbbd648)-mark(k,0x0298df12))/1000
        for code,branch in (("563d4815",224180852),("a3411304",681329839),("8d257550",426640066),("b41dab40",107709667),("67beb83a",761490009),("98a99787",652695808)):
            assert bytes.fromhex(code)+struct.pack("<I",branch) in raw(1008106175)
        # The parent tree has a default 4/4 meter. Each playlist supplies
        # its own 6/8 tempo, grid and relative bus level.
        for label,k in (("deckChoose",224180852),("deckBattle",426640066),("deckHuge",681329839),("deckFinal",107709667),
                        ("deckWin",761490009),("deckLoss",652695808)):
            d=raw(k)
            assert d[12:14]==b"\x01\0"
            self.header.append(f"constexpr int {label}Gain={round(100*struct.unpack_from('<f',d,14)[0])};")
            if label in ("deckWin","deckLoss"):continue
            off=47+4*u(d,43)
            grid,_,bpm,num,den,override=struct.unpack_from("<ddfBBB",d,off)
            assert (num,den,override)==((4,4,255) if label=="deckHuge" else (6,8,255))
            self.header.append(f"constexpr double {label}Grid={grid/1000:.12g},{label}Bar={240*num/(den*bpm):.12g};")
        tree=raw(1008106175)
        at=42+4*u(tree,38)+27
        rules={}
        for i in range(u(tree,at)):
            ns,source,nt,target,fade,curve,offset,sync=struct.unpack_from("<8I",tree,at+4+62*i)
            assert ns==nt==1 and source==0xffffffff
            rules[target]=(fade,curve,sync)
        for name,k in (("deckStart",0xffffffff),("deckHuge",681329839),("deckFinal",107709667),("deckWin",761490009),("deckLoss",652695808)):
            fade,curve,sync=rules[k]
            assert sync==(1 if k==0xffffffff else 2)
            self.header.append(f"constexpr double {name}Fade={fade/1000};constexpr int {name}Curve={curve};")
        def read(mid):
            with wave.open(io.BytesIO(pcm(mid)),"rb") as wav:
                assert wav.getsampwidth()==2 and wav.getnchannels()==2
                return wav.getframerate(),np.frombuffer(wav.readframes(wav.getnframes()),"<i2").reshape(-1,2)
        def write(name,rate,samples):
            buf=io.BytesIO()
            with wave.open(buf,"wb") as wav:
                wav.setframerate(rate);wav.setnchannels(2);wav.setsampwidth(2)
                wav.writeframes(np.clip(samples,-32768,32767).astype("<i2").tobytes())
            self.embed(name,".wav",buf.getvalue())
        # Both minigames have separate PreGame, GameStart and WinGame
        # branches. The preview and full song share a recording but loop
        # at different exit markers. The loss branch has no wave accent.
        for label,root,preview,game,win,loss in (
                ("seaA",526978534,700535370,678643983,165039856,757484112),
                ("seaB",775914711,779473974,483098317,508980952,27435839)):
            tree=raw(root)
            for code,branch in (("563d4815",u(raw(preview),6)),("8d257550",u(raw(game),6)),("67beb83a",win),("98a99787",loss)):
                assert bytes.fromhex(code)+struct.pack("<I",branch) in tree
            at=tree.index(b"\xff\0\0\0\0")
            grid=struct.unpack_from("<d",tree,at-22)[0]/1000
            bpm=struct.unpack_from("<f",tree,at-6)[0]
            ns,source,nt,target,fade,curve,offset,sync=struct.unpack_from("<8I",tree,at+9)
            assert ns==nt==sync==1 and source==target==0xffffffff and offset==fade and curve==3
            self.header.append(f"constexpr double {label}Grid={grid:.12g},{label}Beat={60/bpm:.12g},{label}Fade={fade/1000};")
            short,=tracks(preview)
            full,=tracks(game)
            assert u(short,12)==u(full,12) and mark(preview,0x0298df12)==mark(game,0x0298df12)==0
            rate,samples=read(u(full,12))
            assert 0<span(preview)<span(game)<=len(samples)/rate
            write(label+"Select",rate,samples[:round(rate*span(preview))])
            write(label,rate,samples[:round(rate*span(game))])
            end,=tracks(win)
            self.embed(label+"Win",".wav",pcm(u(end,12)))
            lost,=tracks(loss)
            assert u(lost,12)==285883544 and abs(struct.unpack_from("<d",lost,41)[0]-mark(loss,0x0298df12))<.01
        self.embed("seaMiniLoss",".wav",pcm(285883544))
        for label,segments in (("deckChoose",[784151656,1018403097]),("deckBattle",[1034068410]),("deckFinal",[726023268])):
            chunks=[]
            for k in segments:
                track,=tracks(k)
                rate,samples=read(u(track,12))
                start=round(mark(k,0x0298df12)*rate/1000)
                chunks.append(samples[start:start+round(span(k)*rate)])
            write(label,rate,np.concatenate(chunks))
        # The first huge wave has its own nine hits and two pairs of
        # continuous music segments. Enter at each segment's cue, not file zero.
        def resample(data,source,target):
            if source==target:return data
            time=np.arange(round(len(data)*target/source))*source/target
            return np.column_stack([np.interp(time,np.arange(len(data)),ch) for ch in data.T])
        def segment(k,hz):
            track,=tracks(k)
            rate,pcm=read(u(track,12))
            first=round((mark(k,0x0298df12)-struct.unpack_from("<d",track,41)[0])*rate/1000)
            assert first>=0
            return resample(pcm[first:first+round(span(k)*rate)],rate,hz)
        rate,hit=read(48184945)
        sting=232574164
        melody=segment(308541968,rate)
        start=round(span(sting)*rate)
        intro=np.zeros((start+len(melody),2))
        intro[start:]=melody
        for d in tracks(sting):
            assert u(d,12)==48184945
            offset,trim,tail,dur=struct.unpack_from("<4d",d,41)
            block=hit[round(trim*rate/1000):round((dur+tail)*rate/1000)]
            i=round((offset+trim-mark(sting,0x0298df12))*rate/1000)
            if i<0:block=block[-i:];i=0
            intro[i:i+len(block)]+=block[:len(intro)-i]
        write("deckHugeIntro",rate,intro)
        self.header.append(f"constexpr double hugeLead={len(intro)/rate};")
        sections=(806532459,628455001,121793625,380208548)
        assert all(struct.pack("<I",k) in raw(681329839) for k in sections)
        # Preserve the high-rate movements even when the opening is 6 kHz.
        hz=48000
        write("deckHuge",hz,np.concatenate([segment(k,hz) for k in sections]))
        # Nine delayed Wwise clips ring out over the final-wave introduction.
        sting=956176559
        rate,hit=read(48184945)
        result=np.zeros((round((span(sting)+span(671365597))*rate),2))
        for d in tracks(sting):
            assert u(d,12)==48184945
            start,trim,tail,dur=struct.unpack_from("<4d",d,41)
            block=hit[round(rate*trim/1000):round(rate*(dur+tail)/1000)]
            i=round((start+trim-mark(sting,0x0298df12))*rate/1000)
            result[i:i+len(block)]+=block
        track,=tracks(671365597)
        rate2,intro=read(u(track,12))
        if rate2!=rate:
            t=np.arange(round(len(intro)*rate/rate2))*rate2/rate
            intro=np.column_stack([np.interp(t,np.arange(len(intro)),ch) for ch in intro.T])
        i=round(span(sting)*rate)
        j=round(rate*struct.unpack_from("<d",track,49)[0]/1000)
        result[i:]+=intro[j:j+len(result)-i]
        write("deckFinalIntro",rate,result)
        self.header.append(f"constexpr double deckLead={len(result)/rate};")
        for label,k in (("deckWin",761490009),("deckLoss",652695808),("deckPrize",959350697)):
            track,=[t for t in tracks(k) if u(t,12)!=48184945]
            hz,samples=read(u(track,12))
            start,trim=struct.unpack_from("<2d",track,41)
            offset=round((mark(k,0x0298df12)-start)*hz/1000)
            assert offset>=0 and offset>=round(trim*hz/1000)
            mix=samples[offset:].astype(float)
            if label=="deckLoss":
                # Wwise plays a second track above the melody at the entry cue.
                extra,=[t for t in tracks(k) if u(t,12)==48184945]
                start,trim,tail,dur=struct.unpack_from("<4d",extra,41)
                assert abs(start+trim-mark(k,0x0298df12))<.01
                block=hit[round(rate*trim/1000):round(rate*(dur+tail)/1000)]
                t=np.arange(round(len(block)*hz/rate))*rate/hz
                block=np.column_stack([np.interp(t,np.arange(len(block)),ch) for ch in block.T])
                mix[:len(block)]+=block
            write(label,hz,mix)

if __name__=="__main__":
    d=Pirate(Path(sys.argv[1]),Path(sys.argv[2])/"pirate")
    d.adventure()
    d.score(sys.argv[3])
    d.finish("pirate")
