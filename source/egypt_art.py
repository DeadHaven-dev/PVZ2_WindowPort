"""Extract the Egyptian campaign art and bake its original PAM frames."""
from worlds import WorldImport, Path, sys
from animation import WALKER_CONTACT


class EgyptArt(WorldImport):
    base = 3000

    def embed(self, name, suffix, data):
        rid = self.base + len(self.rc)
        super().embed(name, suffix, data)
        self.rc[-1] = str(rid) + self.rc[-1][4:]
        self.header[-1] = f"constexpr int {name} = {rid};"
        return name

    def finish(self, prefix):
        for filename, content in ((prefix+"_data.h", self.header+["}"]), (prefix+".rc", self.rc)):
            (self.folder.parent / filename).write_text("\n".join(content)+"\n", encoding="utf8")

    def camel(self):
        anim=self.pam("ZombieEgyptCamelGroup","ZOMBIE_EGYPT_CAMEL")
        pieces=self.sprites("ZombieEgyptCamelGroup")
        # All three signs share the same leg track. Use the authored center of the
        # board so a missing corner in a damage frame never shifts a whole segment.
        parts=("head","hump","tail")
        states=("norm","damage1","damage2")
        registration=(.518,195,260)
        for part in parts:
            for state in states:
                hide={"ground_swatch","_zombie_egypt_camel_board_drop"}
                hide.update("_zombie_camel_board_"+key+"_states" for key in parts if key!=part)
                hide.update("_zombie_camel_board_"+part+"_"+key for key in states if key!=state)
                for label in ("walk","eat","idle"):
                    if state!="norm" and label=="idle":continue
                    name="camel"+part.title()+state.title()+label.title()
                    clip,n,_=anim.clip(label,pieces,117,hide,registration)
                    self.embed(name,".clip",clip)
                    if part=="head" and state=="norm":
                        self.header.append(f"constexpr int camel{label.title()}Frames={n};")
        table=[]
        for part in parts:
            table.append("{"+",".join("{camel"+part.title()+state.title()+"Walk,camel"+part.title()+state.title()+"Eat}" for state in states)+"}")
        self.header.append("constexpr int camelClips[3][3][2]={"+",".join(table)+"};")
        clip,n,_=anim.clip("die",pieces,117,{"ground_swatch"},registration)
        self.embed("signFalls",".clip",clip)
        self.header.append(f"constexpr int signFallsFrames={n};")

    def memory(self):
        walk=self.pam("ZombieEgyptCamelGroup","ZOMBIE_EGYPT_CAMEL")
        legs={"ground_swatch","_zombie_egypt_camel_boards","_zombie_egypt_camel_board_drop"}
        clip,n,_=walk.clip("walk",self.sprites("ZombieEgyptCamelGroup"),117,legs,(.518,195,260))
        self.embed("memoryLegs",".clip",clip)
        group="ZombieEgyptCamelTouchGroup"
        rig=self.pam(group,"ZOMBIE_EGYPT_CAMEL_BOARD_FLIP")
        images=self.sprites(group)
        panels=("head","hump","tail")
        symbols=("sun","skull","cone","bucket","clover")
        for action,label in (("Show","show_symbol"),("Hide","hide_symbol"),("Face","idle_symbol"),
                             ("Solve","symbol_matched"),("Break","die")):
            rows=[]
            for part in (panels if action in ("Show","Hide") else ("hump",)):
                row=[]
                for symbol in symbols:
                    hide={"challenge_"+s for s in symbols if s!=symbol}
                    hide.update("_zombie_camel_board_"+s+"_norm" for s in panels if s!=part)
                    clip,n,_=rig.clip(label,images,117,hide,(.518,197,325))
                    row.append(self.embed("card"+action+part.title()+symbol.title(),".clip",clip))
                rows.append("{"+",".join(row)+"}")
            table="{"+",".join(rows)+"}" if len(rows)>1 else rows[0]
            self.header.append(f'constexpr int card{action}Frames={n}, card{action}[]{("[5]" if len(rows)>1 else "")}={table};')

    def pharaoh(self):
        group="ZombieEgyptPharaohGroup"
        rig=self.pam(group,"ZOMBIE_EGYPT_SARCOPHAGUS")
        images=self.sprites(group)
        states=("norm","damage1","damage2")
        layers={"ground_swatch","ground_swatch_plane","_particles","butter"}
        registration=(.55,180,260)
        table=[]
        for i,state in enumerate(states+("unwrapped",)):
            hide=layers|{"zombie_egypt_sarcophagus_"+k for k in states if k!=state}
            entries=[]
            for action in ("walk","eat"):
                label=action+("_norm" if i==3 else "")
                name="pharaoh"+state.title()+action.title()
                contacts=[]
                data,n,_=rig.clip(label,images,145,hide,registration,contacts=(contacts, *WALKER_CONTACT))
                self.embed(name,".clip",data)
                self.header.append("constexpr signed char "+name+"Line[]={"+",".join(map(str,contacts))+"};")
                entries.append("{"+name+","+str(n)+","+name+"Line}")
            table.append("{"+",".join(entries)+"}")
        self.header.append("struct PharaPose { int clip,frames; const signed char* contacts; };")
        self.header.append("constexpr PharaPose pharaPoses[4][2]={"+",".join(table)+"};")
        for action,name in [("break_power","pharaohEmerge"),("idle","pharaohIdle"),("die","pharaohFall")]:
            hide=layers|{"zombie_egypt_sarcophagus_damage1","zombie_egypt_sarcophagus_damage2"}
            data,n,_=rig.clip(action,images,145,hide,registration)
            self.embed(name,".clip",data)
            self.header.append(f"constexpr int {name}Frames={n};")

    def art(self):
        ui = self.sprites("UIImages")
        for name in ("BANK","BANK_COLLECT","BANK_FILLED_SLOT","BANK_FILLING_SLOT","BUTTON","BUTTON_DOWN","BUY_CONFIRMATION","CURSOR"):
            self.embed("food"+name.title().replace("_",""), ".png", ui["IMAGE_UI_HUD_INGAME_PLANTFOOD_"+name])
        common=self.sprites("LevelCommon")
        self.embed("egyptKeyReward",".png",common["IMAGE_ENDLEVEL_KEY_EGYPT"])
        self.embed("moneyBag",".png",common["IMAGE_ENDLEVEL_MONEYBAG"])
        self.embed("powerJar",".png",common["IMAGE_ENDLEVEL_POWERUPGADGET"])
        self.embed("buyCoin",".png",ui["IMAGE_UI_HUD_INGAME_COIN_BUY"])
        self.embed("buyCoinDown",".png",ui["IMAGE_UI_HUD_INGAME_COIN_BUY_DOWN"])
        # ARM 4218ec..421ac0. Keep the original cap and drop whole
        # 48/1536-width strips from the bank before display scaling.
        bank=ui["IMAGE_UI_HUD_INGAME_PLANTFOOD_BANK"]
        assert bank.size==(206,88)
        for count in (3,4):
            skip=24*(5-count)
            tray=bank.crop((0,0,206-skip,88))
            tray.paste(bank.crop((183,0,206,88)),(183-skip,0))
            self.embed(f"foodTray{count}",".png",tray)
        for name in ("BANK","BORDER","COST","COST_COIN","FRAME","PINCH","PINCH_DOWN","SWEEP","SWEEP_DOWN","SHOCK","SHOCK_DOWN"):
            self.embed("power"+name.title().replace("_",""),".png",ui["IMAGE_UI_HUD_INGAME_POWERUP_"+name])
        self.embed("packetIce",".png",ui["IMAGE_UI_PACKETS_ICEBURG"])
        self.embed("packetCabbage",".png",ui["IMAGE_UI_PACKETS_CABBAGEPULT"])
        self.embed("cabbageBall",".png",self.sprites("PlantCabbagepult")["IMAGE_CABBAGEPULT_PROJECTILE"])

        def bake(group, filename, height, actions):
            anim = self.pam(group, filename)
            parts = self.sprites(group)
            hidden = {t[0] for t in anim.sprites if t[0].startswith(("custom_","ground_swatch","zombie_armor_"))}
            hidden.update(("_custom","butter","_particles","_wallnut_armor_states","_zombie_egypt_armor1_states","_zombie_egypt_armor2_states"))
            registration = (.595,191,260) if filename=="ZOMBIE_EXPLORER" else None
            if filename=="TUTORIAL_GLOVE":registration=(.45,191,260)
            for label, symbol in actions:
                hide = set(hidden)
                contacts = []
                spec = None
                if symbol.startswith("nutArmor"):
                    hide.discard("_wallnut_armor_states")
                    hide.update("wallnut_plantfood_armor_0"+d for d in "123" if d != symbol[-1])
                if symbol.startswith("bucketMummy"):  # Bucket armor on its shared mummy rig
                    hide.discard("_zombie_egypt_armor2_states")
                    hide.update(("zombie_egypt_armor2_damage_01","zombie_egypt_armor2_damage_02"))
                    spec = (contacts, *WALKER_CONTACT)
                if symbol in ("raiserWalk","raiserEat","raiserPower"):
                    spec=(contacts, *WALKER_CONTACT)
                if symbol.startswith("explorer"):
                    if symbol.startswith("explorerCold"):
                        hide.update(s[0] for s in anim.sprites if s[0].startswith("torch_fire"))
                    if label in ("walk","eat"):spec=(contacts, *WALKER_CONTACT)
                clip, count, registration = anim.clip(label, parts, height, hide, registration, contacts=spec)
                if not symbol:
                    continue
                self.embed(symbol, ".clip", clip)
                self.header.append(f"constexpr int {symbol}Frames={count};")
                if spec:
                    assert len(contacts)==count
                    self.header.append("constexpr signed char "+symbol+"Contacts[]={"+",".join(map(str,contacts))+"};")
        # Keep the exact idle anchor used by import_assets for the running clip.
        for group, name, symbol in (("EgyptMowerGroup","MOWER_EGYPT","egyptMowerStart"),
                                    ("FrontLawnMowerGroup","MOWER_TUTORIAL","mowerStart")):
            bake(group,name,62,[("idle",""),("transition",symbol)])
        bake("LevelCommon","SUN",128,[("animation",""),("transition_red","sunClaim"),("red","sunRed")])
        bake("LevelCommon","PLANTFOOD_PICKUP",202,[("idle","leafPickup"),("animation","leafLand"),("animation2","leafCollect")])
        bake("PlantSunflower","SUNFLOWER",84,[("idle",""),("plantfood_on","flowerOn"),("plantfood","flowerBoost"),("plantfood_off","flowerOff")])
        bake("PlantPotatomine","POTATOMINE",56,[("idle",""),("plantfood_on","mineOn"),("plantfood","mineBoost"),("plantfood_off","mineOff"),("plantfood2","mineLand"),("plantfood3","mineFly")])
        bake("PlantWallnut","WALLNUT",82,[("idle",""),("damage3","nutBroken"),("plantfood_on","nutOn"),("plantfood","nutArmor1"),("plantfood2","nutArmor2"),("plantfood3","nutArmor3"),("plantfood_off","nutOff")])
        bake("PlantCabbagepult","CABBAGEPULT",91,[("idle","cabbageIdle"),("idle2","cabbageIdle2"),("attack","cabbageAttack"),("plantfood","cabbageBoost")])
        bake("PlantCabbagepult","SPLAT_CABBAGEPULT",75,[("animation","cabbageSplat")])
        bake("PlantCabbagepult","CABBAGEPULT_PLANTFOOD_PROJECTILE",94,[("plantfood_cabbage","heavyCabbage"),("plantfood_cabbageExplode","heavySplat")])
        bake("ZombieEgyptBasicGroup","ZOMBIE_EGYPT_BASIC",134,[("walk",""),("eat","bucketMummyEat"),("idle","bucketMummyIdle")])
        for layer in ("Rear","Top"):
            bake("SandstormGroup","SANDSTORM_"+layer.upper(),152,[(part,"sand"+layer+part.title()) for part in ("intro","loop","outro")])
        bake("Egypt_Gravestone","EGYPT_HIEROGLYPH",99,[("undamaged","tomb0")]+[("damage"+str(i),"tomb"+str(i)) for i in range(1,5)])
        bake("Egypt_Gravestone","TOMBSTONE_EGYPT_HIEROGLYPH_DAMAGE",152,[("animation","tombChips"),("animation2","tombCracks"),("animation3","tombChunks"),("animation4","tombBreak")])
        bake("Keys","KEY_EGYPT",82,[("idle","keySpin")])
        glove=self.pam("PowerupTutorial","TUTORIAL_GLOVE")
        for key,frames in glove.commands.items():
            label="swipe" if key=="swipe2" else key
            self.header.append("constexpr int gesture"+key.title().replace("_","")+"="+str(frames[0]-glove.main[1][label])+";")
        # The moving hand has a single board origin across all six actions.
        bake("PowerupTutorial","TUTORIAL_GLOVE",142,[("pinch","glovePinch"),("swipe","gloveFlick"),
            ("tap_start","gloveZap"),("tap_move","gloveHold"),("tap_end","gloveEnd"),("idle","gloveIdle")])
        bake("LevelCommon","POWER_UP_HEAD_PINCH",88,[("animation","popHead"),("animation2","popHead2"),("animation3","popHead3")])
        bake("LevelCommon","POWER_UP_ZOMBIE_FLICK",100,[("animation","tossStroke")])
        bake("LevelCommon","POWER_UP_LIGHTNING",151,[("animation","powerArc"),("animation2","powerArc2")])
        # The attack is a horizontal 60-unit beam, stretched and rotated
        # to join the pointer to the hit rectangle. Bake both endpoints
        # separately from the free cursor animation.
        bake("LevelCommon","POWER_UP_LIGHTNING",50,[("attack","powerBolt")])
        bake("LevelCommon","POWER_UP_LIGHTNING",24,[("attack_top","powerTip")])
        bake("LevelCommon","ZOMBIE_SHOCK",148,[("animation","electrocute")])
        bake("LevelCommon","ZOMBIE_ASH",144,[("animation","ashFall")])
        bake("PlantIceburg","ICEBURG",65,[("idle","icePlantIdle"),("attack","icePlantAttack"),("plantfood","icePlantBoost")])
        bake("PlantIceburg","ICEBURG_SPARKLE",88,[("idle","frostSparkles")])
        bake("LevelCommon","PLANT_BURNT",146,[("animation","scorched")])
        bake("ZombieEgyptExplorerGroup","ZOMBIE_EXPLORER",140,[("walk","explorerTorchWalk"),("idle","explorerIdle"),
             ("walk","explorerColdWalk"),("eat","explorerColdEat"),("die","explorerFall")])
        tomb="ZombieEgyptTombRaiserGroup"
        bake(tomb,"ZOMBIE_EGYPT_TOMBRAISER",138,[("walk","raiserWalk"),("eat","raiserEat"),("idle","raiserIdle"),
             ("power","raiserPower"),("die","raiserFall")])
        rig=self.pam(tomb,"ZOMBIE_EGYPT_TOMBRAISER")
        self.header.append(f'constexpr int boneRelease={rig.commands["throw"][0]-rig.main[1]["power"]};')
        bake(tomb,"ZOMBIE_EGYPT_TOMBRAISER_BONE_HIT",164,[("animation","boneRise")])
        self.embed("boneShot",".png",self.sprites(tomb)["IMAGE_ZOMBIE_BONE_PROJECTILE"])
        self.embed("packetBonk",".png",ui["IMAGE_UI_PACKETS_BONKCHOY"])
        bake("PlantBonkchoy","BONKCHOY",85,[(label,"choy"+label.title().replace("_","")) for label in
            ("idle","idle2","idle3","attack","attack2","attack3","attack4","attack5","plantfood_on","plantfood","plantfood_off")])
        self.embed("packetRepeater",".png",ui["IMAGE_UI_PACKETS_REPEATER"])
        bake("PlantRepeater","REPEATER",85,[("idle","twinIdle"),("attack","twinAttack"),
                ("plantfood","twinBoost"),("plantfood2","twinFinish")])
        bake("LevelCommon","REPEATER_PLANTFOOD_GIANTPEA",74,[("animation","giantPea")])
        bake("LevelCommon","SPLAT_GIANTPEA",122,[("animation","giantSplat")])
        self.embed("packetBloom",".png",ui["IMAGE_UI_PACKETS_BLOOMERANG"])
        for suffix in ("BELT","SIDE","TOP"):
            self.embed("conveyor"+suffix.title(),".png",ui["IMAGE_UI_CONVEYOR_CONVEYOR_"+suffix])
        self.embed("pyramidActivator",".png",common["IMAGE_ENDLEVEL_EGYPT_ACTIVATOR"])
        bake("PlantBloomerang","BLOOMERANG",86,[("idle","boomerIdle"),("attack","boomerAttack"),("attack_02","boomerCatch"),
                ("plantfoodON","boomerOn"),("plantfood","boomerFood"),("plantfoodOFF","boomerOff"),("plantfood_idle","boomerHold")])
        bake("PlantBloomerang","BLOOMERANG_PROJECTILE",46,[("animation","boomerShot")])
        bake("PlantBloomerang","BLOOMERANG_PROJECTILE_HIT",68,[("animation"+(str(i) if i>1 else ""),"boomerHit"+str(i)) for i in range(1,5)])
        self.pharaoh()
        self.camel()
        self.memory()
        bake("Dirt_Spawn_Egypt","DIRT_SPAWN_EGYPT",100,[("tomb_dirt_anim","camelDirt")])
        self.finish("egypt_art")


if __name__ == "__main__":
    EgyptArt(Path(sys.argv[1]), Path(sys.argv[2]) / "egypt_art").art()
