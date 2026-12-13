"""Bake the later island rigs at their native frame rates and shared registration points."""
from pirate_art import Deck,Path,sys,aliases

class Crew(Deck):
    base=9000
    def actors(self):
        self.poses=[]
        sheets=aliases(self.read("Packages",r"PACKAGES\PROPERTYSHEETS.RTON")["objects"])
        for group,anim,tag,h,labels in (
            ("Imp","IMP","imp",88,"idle walk eat die land fly"),
            ("Captain","CAPTAIN","skipper",152,"idle walk eat die parrot_release parrot_land"),
            ("Captain","CAPTAIN_PARROT","bird",72,"fly die fly_back carry feather_burst"),
            ("Cannon","CANNON","boat",102,"idle walk prep fire die final_die"),
            ("BarrelPusher","BARREL_PUSHER","roller",138,"walk2 walk idle eat2 die2"),
            ("BarrelPusher","BARREL_PUSHER_BARREL","keg",91,"roll die")):
            print("Preparing",tag,flush=True)
            g="ZombiePirate"+group+"Group"
            parts=self.sprites(g)
            a=self.pam(g,"ZOMBIE_PIRATE_"+anim)
            hide=self.hidden(a)|{"barrel_front_damage_01","barrel_front_damage_02"}
            if tag in ("imp","roller","skipper"):
                if tag=="imp":
                    a.sprites=[(n.replace("_head_top","_skull"),l,f) for n,l,f in a.sprites]
                self.bite_track(a,tag)
            if tag not in ("keg","bird"):
                s=sheets["ZombiePirate"+group+"Default"]
                frame="walk2" if tag=="roller" else "walk"
                start=a.main[1][frame]
                end=min(i for i in a.main[1].values() if i>start)
                tr=[l.transform[0,2] for frame in a.main[2][start:end] for l in frame if l.nested and a.sprites[l.resource][0]==s["GroundTrackName"]]
                speed=abs(int((tr[-1]-tr[0])*15/len(tr))) if tr else 0
                self.header.append("constexpr WalkTrack "+tag+"Track={%s,%s,%d,%d};"%(s["Speed"],s.get("SpeedVariance",sheets["ZombieNameDefault"]["SpeedVariance"]),end-start,speed or round(s["Speed"]*64)))
            pivot=None
            for key in labels.split():
                label=key.replace("_"," ") if key=="fly_back" else key
                symbol=tag+key.title().replace("_","")
                pivot=self.bake(a,parts,symbol,label,h,hide,pivot)
                if tag=="skipper" and key in ("walk","eat","die"):
                    self.bake(a,parts,symbol+"Solo",label,h,hide|{s[0] for s in a.sprites if s[0].startswith("parrot_")},pivot)
            if tag=="roller":
                self.bake(a,parts,"rollerPush","walk",h,hide|{s[0] for s in a.sprites if s[0].startswith("barrel_")},pivot)
        ui=self.sprites("UIImages")
        for g,key,tag,height in [("PlantCoconutCannon","COCONUTCANNON","coco",88),("PlantSpringbean","SPRINGBEAN","bean",69)]:
            self.embed("packet"+tag.title(),".png",ui["IMAGE_UI_PACKETS_"+key])
            a=self.pam(g,key)
            parts=self.sprites(g)
            pivot=None
            for label in a.main[1]:
                symbol=tag+("Food" if label=="plantfood" else label.title())
                pivot=self.bake(a,parts,symbol,label,height,self.hidden(a),pivot)
            for ev,label,cmd,i in ([("cocoShot","attack","use_action",0),("cocoBig","plantfood","use_action",1)] if tag=="coco" else [("beanJump","plantfood","plantfood_impact",0)]):
                self.header.append(f"constexpr double {ev}={(a.commands[cmd][i]-a.main[1][label])/a.fps};")
        g="PlantCoconutCannon"
        a=self.pam(g,"COCONUT_PROJECTILE_EXPLOSION")
        for label,tag,h in zip(a.main[1],("nutBall","nutPower","nutFuse","nutBlast"),(46,80,78,294)):
            self.bake(a,self.sprites(g),tag,label,h,set())
        self.embed("pirateLetter",".png",self.sprites("PirateNoteGroup")["IMAGE_NOTES_ZNOTE_PIRATEBG"])

if __name__=="__main__":
    c=Crew(Path(sys.argv[1]),Path(sys.argv[2])/"crew_art")
    c.actors()
    c.finish("crew_art")
