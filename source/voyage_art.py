"""Additional Pirate Seas actors, with one registration per skeleton."""
from pirate_art import Deck, Path, sys, aliases

class Voyage(Deck):
    base=8000
    def actors(self):
        self.poses=[]
        group="ZombiePirateBasicGroup"
        rig=self.pam(group,"ZOMBIE_PIRATE_BASIC")
        parts=self.sprites(group)
        hidden=self.hidden(rig)
        origin=rig.clip("walk",parts,134,hidden)[2]
        for suffix,state in (("Bucket","norm"),("TinDent","damage_01"),("TinCrush","damage_02")):
            hide=hidden-{"zombie_pirate_armor_bucket_"+state}
            for label in (["idle"] if state=="norm" else [])+["walk","eat"]:
                self.bake(rig,parts,"deck"+suffix+label.title(),label,134,hide,origin,label!="idle")

        group="ZombiePirateSeagullGroup"
        parts=self.sprites(group)
        rig=self.pam(group,"ZOMBIE_PIRATE_SEAGULL")
        hidden=self.hidden(rig)|{"_ground"}|{s[0] for s in rig.sprites if "butter" in s[0]}
        # Share the deckhand's ground line and scale. Wing tips are well above it.
        pivot=origin[0],200,origin[2]
        self.bite_track(rig,"gull")
        for label in ("idle","walk","eat","die"):
            self.bake(rig,parts,"gull"+label.title(),label,134,hidden,pivot,label in ("walk","eat"))
        for key,cmd in (("gullLand","hit_ground"),("birdLand","bird_hit_ground")):
            self.header.append(f'constexpr double {key}={(rig.commands[cmd][0]-rig.main[1]["die"])/rig.fps};')
        for name,drop in (("Arm",{"particle_head","particle_arm2"}),("Head",{"particle_arm1","particle_arm2"})):
            hide=(hidden-{"_particles"})|drop|{"particle_feather","particle_rope"}
            self.embed("gull"+name,".png",rig.clip("particles",parts,41 if name=="Arm" else 63,hide,still=True))
        for name in ("walk","eat"):
            self.bake(rig,parts,"gullHurt"+name.title(),name,134,hidden|{"zombie_pirate_gull_hand_outer"},pivot,True)
        self.header.extend(["inline const DamagedMummy* voyagePose(int id){switch(id){"]+self.poses+["default:return nullptr;}}"])

    def plants(self):
        ui=self.sprites("UIImages")
        for tag,name,height in (("Snap","Snapdragon",94),("Spike","Spikeweed",39)):
            key=name.upper()
            group="Plant"+name
            rig=self.pam(group,key)
            parts=self.sprites(group)
            self.embed("packet"+tag,".png",ui["IMAGE_UI_PACKETS_"+key])
            hidden=self.hidden(rig)
            pivot=None
            for label in rig.main[1]:
                suffix="Food" if label=="plantfood" else label.title()
                pivot=self.bake(rig,parts,tag.lower()+suffix,label,height,hidden,pivot)
            if tag=="Snap":
                for event,cmd,num,lab in (("snapHit","use_action",0,"attack"),("snapLaunch","use_action",1,"plantfood"),("snapBlast","deal_damage",0,"plantfood")):
                    self.header.append(f'constexpr double {event}={(rig.commands[cmd][num]-rig.main[1][lab])/rig.fps};')
                effects=[("FIRE",["snapFire","snapFire2","snapBurst"]),("PLANTFOOD_FIREBALLS",["snapBall","snapBall2"])]
            else:
                effects=[("PLANTFOOD_BUZZSAW",["spikeUp","spikeSaw","spikeDown"]),("PLANTFOOD_SPIKES",["spikeTrail"])]
            for anim,names in effects:
                effect=self.pam(group,key+"_"+anim)
                for label,symbol in zip(effect.main[1],names,strict=True):
                    self.bake(effect,parts,symbol,label,height,set(),pivot)

if __name__=="__main__":
    v=Voyage(Path(sys.argv[1]),Path(sys.argv[2])/"voyage_art")
    v.plants()
    v.actors()
    v.finish("voyage_art")
