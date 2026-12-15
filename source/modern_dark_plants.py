"""Dark Ages plants, authored trigger points, and growth stages."""
from animation import Animation, matrix

DARK_PLANTS = ["hypnoshroom","peanut"]


def dark_art(pack,plants):
    for k,height in zip(DARK_PLANTS,(73,106),strict=True):
        key=plants[k]["PopAnim"]
        a=Animation(pack.art.bundle.file(*pack.art.pams[key]))
        pack.rig(k,key,[label for label in a.main[1] if label!="water"],height)
    pack.rig("hypno","POPANIM_EFFECTS_HYPNO_ZOMBIE_EFFECT","animation",0,centered=True)
    zombie=Animation(pack.art.bundle.file(*pack.art.pams["POPANIM_ZOMBIE_ZOMBIE_DARK_BASIC"]))
    for kind in ("bucket","crown"):
        helmet=next(s for s in zombie.sprites if s[0]=="zombie_armor_"+kind+"_norm")
        main=max(zombie.parts(helmet,0,matrix()),key=lambda p:p[1]*p[2])
        pack.image("dark"+kind,main[0])


def dark_data(res,types,props,shots,cpp,ref):
    def sheet(k):
        return props[ref(types[k]["Properties"])]
    hypno,nut=map(sheet,DARK_PLANTS)
    magnet=sheet("magnetshroom")
    growth=sheet("sunshroom")["Powers"]["List"][1]["Props"]
    stages=next(z["objdata"]["GrowthStages"] for z in res.objects("powers") if z["objdata"].get("TypeName")==growth)
    yield "constexpr struct {double duration;int sun;} sunGrowth[]="+cpp([[s["TimeToGrowInSeconds"],s["Amount"]] for s in stages])+";"
    cues=[]
    for i,key in ((13,"sunshroom"),(58,"hypnoshroom"),(59,"peanut")):
        a=Animation(res.bundle.file(*res.pams[types[key]["PopAnim"]]))
        for at,sound in a.samples:
            clip=max((k for k,n in a.main[1].items() if at>=n),key=a.main[1].get)
            if clip!="water":
                cues.append([i,clip,(at-a.main[1][clip])/a.fps,sound])
    yield "constexpr struct {int k;const char* clip;double at;const char* sound;} darkPlantCues[]="+cpp(cues)+";"
    a=Animation(res.bundle.file(*res.pams[types["magnetshroom"]["PopAnim"]]))
    vals=dict(peaNutShield=nut["PlantFoodShieldHitpoints"],peaNutTime=nut["PlantFoodDurationSeconds"],
              hypnoHeal=hypno["HypnotismHealPercentage"],magnetH=magnet["GridSquareRangeHeight"],
              magnetW=magnet["GridSquareRangeWidth"],magnetCollect=magnet["PlantFoodCollectTime"],
              magnetLimit=magnet["MaxPlantFoodObjects"],magnetAccel=magnet["PulledObjectAcceleration"],
              magnetThrow=(a.commands["throw_object"][0]-a.main[1]["plantfood"])/a.fps)
    yield "constexpr double "+",".join(k+"="+cpp(v) for k,v in vals.items())+";"
