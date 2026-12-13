"""Damage poses and loose Egypt accessories from the supplied zombie PAMs."""
from egypt_art import EgyptArt, Path, sys
import numpy as np
from animation import WALKER_CONTACT, WALKER_ZOOM


class MummyArt(EgyptArt):
    base=5000

    def bite_track(self,rig,name):
        # Measure the front of the jaw relative to the moving skull. Reject
        # the approach and sub-pixel jitter unless the mouth opens at least
        # three source units on both sides of the closure within 0.3 s.
        _,labels,frames=rig.main
        first=labels["eat_norm" if name=="Pharaoh" else "eat"]
        last=min((f for f in labels.values() if f>first),default=len(frames))
        y=[]
        for frame in frames[first:last]:
            parts={rig.sprites[l.resource][0].rsplit("_",1)[-1]:l.transform
                   for l in frame if l.nested}
            relative=np.linalg.solve(parts["skull"],parts["jaw"])
            y.append(relative[1,2]-30*relative[1,0])
        hits=[i for i in range(2,len(y)-2) if y[i]==min(y[i-2:i+3]) and y[i+1]>y[i]+.02
              and min(max(y[max(0,i-9):i]),max(y[i+1:i+10]))-y[i]>=3]
        assert hits and len(y)<65536
        self.header.append(f"constexpr int jaw{name}Frames={len(y)};")
        self.header.append(f"constexpr int jaw{name}[]={{"+",".join(map(str,hits))+"};")

    def damaged(self):
        group="ZombieEgyptBasicGroup"
        a=self.pam(group,"ZOMBIE_EGYPT_BASIC")
        parts=self.sprites(group)
        hidden={"ground_swatch","_custom","butter","_particles",
                "_zombie_egypt_armor1_states","_zombie_egypt_armor2_states"}
        hidden.update(s[0] for s in a.sprites if s[0].startswith(("custom_","zombie_armor_")))
        _,_,origin=a.clip("walk",parts,134,hidden)
        fall=[t-a.main[1]["die"] for t in a.commands["playsample"] if a.main[1]["die"]<=t<a.main[1]["particles"]]
        assert len(fall)==1
        self.header.append(f"constexpr int mummyFallAt={fall[0]};")
        rows=[]
        for style,armor,damage in (("worn",0,0),("coneDent",1,1),("coneCrush",1,2),
                                   ("bucketDent",2,1),("bucketCrush",2,2)):
            hide=hidden.copy()
            if armor:
                stem="zombie_egypt_armor"+str(armor)
                hide.remove("_"+stem+"_states")
                hide.update({stem+"_norm",stem+"_damage_0"+str(3-damage)})
            else:
                hide.update({"zombie_egypt_arm_outer_upper","zombie_egypt_arm_outer_lower"})
                hide.update(s[0] for s in a.sprites if "hand_outer" in s[0])
            poses=[]
            for label in ("walk","eat"):
                name="egypt"+style[0].upper()+style[1:]+label.title()
                offsets=[]
                clip,count,_=a.clip(label,parts,134,hide,origin,contacts=(offsets, *WALKER_CONTACT))
                assert len(offsets)==count
                self.embed(name,".clip",clip)
                self.header.append(f"constexpr signed char {name}Edge[]={{"+",".join(map(str,offsets))+"};")
                poses.append("{"+name+","+str(count)+","+name+"Edge}")
            rows.append("{"+",".join(poses)+"}")
        self.header.append("struct DamagedMummy { int clip, frames; const signed char* edge; };")
        self.header.append("constexpr DamagedMummy damagedMummies[][2]={"+",".join(rows)+"};")
        for armor in (1,2):
            stem="zombie_egypt_armor"+str(armor)
            hide={"particle_head","particle_arm","_zombie_egypt_armor"+str(3-armor)+"_states",
                  stem+"_norm",stem+"_damage_01"}
            self.embed("lost"+("Cone" if armor==1 else "Bucket"),".png",
                       a.clip("particles",parts,49,hide,still=True))

    def head_track(self,rig,label,origin,parts):
        # The top-level skull layer includes the jaw's parent motion but
        # has its origin on the corner of the artwork. Use the center of
        # the largest skull image, avoiding animated eyes and pupils.
        scale,cx,foot=origin
        _,labels,frames=rig.main
        first=labels[label]
        last=min((n for n in labels.values() if n>first),default=len(frames))
        result=[]
        for frame,pose in enumerate(frames[first:last],first):
            face=butter=None
            for layer in pose:
                if not layer.nested:continue
                child=rig.sprites[layer.resource]
                if not child[0].endswith(("_skull","_skull_power")) and child[0]!="butter":continue
                index=int((frame-layer.start)*layer.speed)+layer.subframe
                for image,width,height,tr,alpha in rig.parts(child,index,layer.transform):
                    if child[0]=="butter":
                        if image not in self.pats:
                            self.pats[image]=self.embed("butterPat"+str(len(self.pats)),".png",parts[image])
                        x,y,_=tr @ (width*.5,height*.5,1.)
                        size=scale*WALKER_ZOOM
                        angle=np.arctan2(tr[1,0],tr[0,0])
                        butter=(self.pats[image],round((x-cx)*size),round((y-foot)*size),
                                round(np.hypot(*tr[:2,0])*width*size),round(np.hypot(*tr[:2,1])*height*size),round(angle*1000))
                        continue
                    area=width*height*alpha
                    if face is None or area>face[0]:
                        x,y,_=tr @ (width*.5,height*.5,1.)
                        face=(area,round((x-cx)*scale*WALKER_ZOOM),round((y-foot)*scale*WALKER_ZOOM))
            center=face[1:] if face is not None else result[-1][:2] if result else (-12,-101)
            result.append(center+(butter or (0,0,0,0,0,0)))
        return result

    def injury_frames(self):
        # Match the original foot registration of the intact walk, even
        # when the remaining layers occupy only half of the old canvas.
        rigs=[
            ("Basic","EGYPT_BASIC",134,None,[("walk","mummyWalk")]),
            ("Basic","EGYPT_FLAG",160,None,[("walk","egyptFlagWalk"),("eat","egyptFlagEat")]),
            ("Ra","EGYPT_RA",158,None,[("walk","raWalk"),("eat","raEat"),
                 ("power_up","raUp"),("power","raPower"),("power_down","raDown")]),
            ("Explorer","EXPLORER",140,(.595,191,260),[("walk","explorerTorchWalk"),
                 ("walk","explorerColdWalk"),("eat","explorerColdEat")]),
            ("TombRaiser","EGYPT_TOMBRAISER",138,None,[("walk","raiserWalk"),
                 ("eat","raiserEat"),("power","raiserPower")]),
            ("Pharaoh","EGYPT_SARCOPHAGUS",145,(.55,180,260),
                 [("walk_norm","pharaohUnwrappedWalk"),("eat_norm","pharaohUnwrappedEat")])]
        rows=[]
        tracks={}
        self.pats={}
        for group,anim,height,origin,actions in rigs:
            group="ZombieEgypt"+group+"Group"
            a=self.pam(group,"ZOMBIE_"+anim)
            parts=self.sprites(group)
            hidden={"ground_swatch","ground_swatch_plane","_custom","butter","_particles",
                    "_zombie_egypt_armor1_states","_zombie_egypt_armor2_states"}
            hidden.update(s[0] for s in a.sprites if s[0].startswith(("custom_","zombie_armor_","zombie_egypt_sarcophagus_")))
            if not origin:
                _,_,origin=a.clip("walk",parts,height,hidden)
            if anim=="EGYPT_BASIC":
                tracks["mummyIdle"]=self.head_track(a,"idle",origin,parts)
                tracks["mummyEat"]=self.head_track(a,"eat",origin,parts)
            for label,key in actions:
                tracks[key]=self.head_track(a,label,origin,parts)
                hide=hidden.copy()
                hide.update(s[0] for s in a.sprites if "hand_outer" in s[0] or s[0].endswith(("arm_outer_lower","arm_outer_upper")))
                if key.startswith("explorerCold"):
                    hide.update(s[0] for s in a.sprites if s[0].startswith("torch_fire"))
                for head in (False,True):
                    if head and not label.startswith("walk"):continue
                    if not head and key=="mummyWalk":continue
                    if head:
                        hide.update(s[0] for s in a.sprites if s[0].endswith(("_skull","_jaw","_hat")))
                    name=key+("NoHead" if head else "NoArm")
                    offsets=[]
                    clip,count,_=a.clip(label,parts,height,hide,origin,contacts=(offsets, *WALKER_CONTACT))
                    assert len(offsets)==count
                    self.embed(name,".clip",clip)
                    self.header.append(f"constexpr signed char {name}Edge[]={{"+",".join(map(str,offsets))+"};")
                    rows.append((int(head),key,"{"+name+","+str(count)+","+name+"Edge}"))
        self.header.append("inline const DamagedMummy* injuryFrame(int original,bool headless){")
        for head in (0,1):
            self.header.append("if(headless=="+str(head)+")switch(original){")
            for mode,key,value in rows:
                if mode==head:
                    self.header.append("case "+key+":{ static constexpr DamagedMummy pose="+value+";return &pose; }")
            self.header.append("}")
        self.header.append("return nullptr;}")
        self.header.append("struct HeadPoint { short x,y,pat,dx,dy,w,h,angle; };")
        self.header.append("inline HeadPoint headAt(int clip,unsigned frame){switch(clip){")
        for key,points in tracks.items():
            if key=="mummyWalk":self.header.append("case mummyCone:case mummyBucket:")
            if key=="mummyEat":self.header.append("case mummyConeEat:case bucketMummyEat:")
            values=",".join("{"+",".join(map(str,p))+"}" for p in points)
            self.header.append("case "+key+":{static constexpr HeadPoint points[]={"+values+"};"
                               "return points[frame%"+str(len(points))+"];}")
        self.header.append("default:return {-12,-101};}}")

    def loose(self):
        rows=[]
        for name,group,anim in (("Basic","Basic","EGYPT_BASIC"),("Flag","Basic","EGYPT_FLAG"),
                                ("Ra","Ra","EGYPT_RA"),("Explorer","Explorer","EXPLORER"),
                                ("Raiser","TombRaiser","EGYPT_TOMBRAISER"),
                                ("Pharaoh","Pharaoh","EGYPT_SARCOPHAGUS")):
            group="ZombieEgypt"+group+"Group"
            a=self.pam(group,"ZOMBIE_"+anim)
            parts=self.sprites(group)
            self.bite_track(a,name)
            names=[]
            for label,omit,height in (("Arm","particle_head",41),("Head","particle_arm",63)):
                hidden={omit,"_zombie_egypt_armor1_states","_zombie_egypt_armor2_states","butter","ground_swatch"}
                part=a.clip("particles",parts,height,hidden,still=True)
                assert part.width<150 and part.height<=height+1
                names.append(self.embed("loose"+name+label,".png",part))
            rows.append("{"+",".join(names)+"}")
        self.header.append("constexpr int looseEgypt[][2]={"+",".join(rows)+"};")


if __name__=="__main__":
    art=MummyArt(Path(sys.argv[1]),Path(sys.argv[2])/"mummy_art")
    art.loose()
    art.damaged()
    art.injury_frames()
    art.finish("mummy_art")
