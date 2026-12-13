"""Native, registered frames for Pirate Seas and the two opening flag carriers."""
from mummy_art import MummyArt, WALKER_CONTACT, Path, sys
from egypt import aliases

class Deck(MummyArt):
    base=6000

    def bake(self,rig,parts,name,label,height,hide,origin=None,contact=False):
        edge=[]
        clip,n,pivot=rig.clip(label,parts,height,hide,origin,contacts=(edge,*WALKER_CONTACT) if contact else None)
        self.embed(name,".clip",clip)
        self.header.append(f"constexpr int {name}Frames={n}; constexpr double {name}Duration={n}./{rig.fps};")
        if contact:
            assert len(edge)==n and max(map(abs,edge))<128
            self.header.append(f"constexpr signed char {name}Edge[]={{"+",".join(map(str,edge))+"};")
            self.poses.append("case "+name+":{static constexpr DamagedMummy pose={"+name+","+str(n)+","+name+"Edge};return &pose;}")
        return pivot

    def hidden(self,a):
        return {"butter","_custom","_particles","ground_swatch","ground_swatch_plane"}|{s[0] for s in a.sprites if s[0].startswith(("custom_","zombie_armor_","zombie_pirate_armor_"))}

    def flags(self):
        for group,walk,name,key,h in [
                ("ZombieEgyptBasicGroup","EGYPT_FLAG","EGYPT_FLAG","egyptFlagIdle",160),
                ("ZombieTutorialGroup","TUTORIAL","TUTORIAL_FLAG","tutorialFlagIdle",136)]:
            rig=self.pam(group,"ZOMBIE_"+walk)
            parts=self.sprites(group)
            origin=rig.clip("walk",parts,h,self.hidden(rig))[2]
            flag=self.pam(group,"ZOMBIE_"+name)
            self.bake(flag,parts,key,"idle",h,self.hidden(flag),origin)

    def actors(self):
        self.poses=[]
        sheets=aliases(self.read("Packages",r"PACKAGES\PROPERTYSHEETS.RTON")["objects"])
        for group,anim,key,prop,height in [
            ("Basic","PIRATE_BASIC","deck","Pirate",134),
            ("Basic","PIRATE_BASIC_FLAG","deckFlag","PirateFlag",160),
            ("Swashbuckler","SWASHBUCKLER","swash","Swashbuckler",134)]:
            print("Preparing",anim,flush=True)
            group="ZombiePirate"+group+"Group"
            rig=self.pam(group,"ZOMBIE_"+anim)
            parts=self.sprites(group)
            hidden=self.hidden(rig)
            self.bite_track(rig,key)
            st=sheets["Zombie"+prop+"Default"]
            start,end=map(rig.main[1].get,("walk","eat"))
            x=[l.transform[0,2] for frame in rig.main[2][start:end] for l in frame if l.nested and rig.sprites[l.resource][0]==st["GroundTrackName"]]
            assert len(x)==end-start and rig.fps==30
            self.header.append("constexpr WalkTrack "+key+"Track={"+str(st["Speed"])+","+str(st.get("SpeedVariance",sheets["ZombieNameDefault"]["SpeedVariance"]))+",%d,%d};"%(len(x),int((x[-1]-x[0])*15/len(x))))
            origin=self.bake(rig,parts,key+"Walk","walk",height,hidden,contact=True)
            for label in ["idle","eat","die"]:
                self.bake(rig,parts,key+label.title(),label,height,hidden,origin,label=="eat")
            for tag,exclude,h in (("Arm","particle_head",41),("Head","particle_arm",63)):
                art=rig.clip("particles",parts,h,(hidden-{"_particles"})|{exclude,"particle_flag"},still=True)
                self.embed(key+tag,".png",art)
            if key=="swash":
                for k,label in [("Swing","swing success"),("Fall","swing failure")]:
                    self.bake(rig,parts,key+k,label,height,hidden,origin)
            if key=="deck":
                for suffix,state in (("Cone","norm"),("Dent","damage_01"),("Crush","damage_02")):
                    hide=hidden-{"zombie_pirate_armor_cone_"+state}
                    for label in (["idle"] if state=="norm" else [])+["walk","eat"]:
                        self.bake(rig,parts,key+suffix+label.title(),label,height,hide,origin,label!="idle")
            hide=hidden|{n for n,_,_ in rig.sprites if "hand_outer" in n or n.endswith(("arm_outer_lower","arm_outer_upper"))}
            for lab in ("walk","eat"):
                self.bake(rig,parts,key+"Hurt"+lab.title(),lab,height,hide,origin,True)
            hide.update(n for n,_,_ in rig.sprites if n.endswith(("_skull","_jaw","_hat")))
            self.bake(rig,parts,key+"Headless","walk",height,hide,origin,True)
        self.header.extend(["inline const DamagedMummy* deckPose(int id){switch(id){"]+self.poses+["default:return nullptr;}}"])

    def background(self):
        for name,art in self.sprites("DelayLoad_Background_Pirate_Compressed").items():
            symbol="deck"+name.removeprefix("IMAGE_BACKGROUNDS_PIRATE_").title().replace("_","")
            self.embed(symbol,".png",art)
        g="PirateMowerGroup"
        mower=self.pam(g,"MOWER_PIRATE")
        pivot=None
        for tag in ("idle","transition","attack"):
            pivot=self.bake(mower,self.sprites(g),"deckMower"+tag.title(),tag,62,set(),pivot)
        g="DelayLoad_Background_Pirate"
        for key,anim,label,h in (("foam","WATER_FOAM","water_foam_right",108),("breaker","WATER_BREAKER","water_breaker_right",166),("swashSplash","WATER_SPLASH","water_splash_01",149)):
            self.bake(self.pam(g,anim),self.sprites(g),key,label,h,set())

if __name__=="__main__":
    d=Deck(Path(sys.argv[1]),Path(sys.argv[2])/"pirate_art")
    d.flags()
    d.background()
    d.actors()
    d.finish("pirate_art")
