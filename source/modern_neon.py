"""Neon Mixtape Tour. Use the wave's notification and the stage's jam order."""
from animation import Animation

GENRES=("jam_punk","jam_pop","jam_rap","jam_8bit","jam_metal","jam_ballad")

def neon_board_mask(mask,j,s,tag):
    if tag in ("stageTop","stageBase") and s.startswith("_main_jam_"):
        mask[j]=GENRES.index(s[6:].rsplit("_",1)[0])+1+(8 if s.endswith("_outro") else 0)
    if tag=="speakers" and "damage" in s:mask[j]=1+int(s.split("damage")[1][0])
    if tag=="band" and s.startswith("damage_state_"):mask[j]=int(s[-1])

def neon_board_art(pack,zt):
    pack.rig("pinata_eighties","POPANIM_EFFECTS_PRIZE_PINATA_80S","idle",145)
    mech=zt["zombossmech_eighties"]["PopAnim"]
    for key,src,labels in (
        ("stageTop","BACKGROUNDS_BACKGROUND_EIGHTIES_ENVIRONMENTAL_EFFECTS_TOP","transition animation_loop"),
        ("stageBase","BACKGROUNDS_BACKGROUND_EIGHTIES_ENVIRONMENTAL_EFFECTS_BTM","transition animation_loop"),
        ("speakers","EFFECTS_80S_SPEAKER","idle idle2 drop flash blast death"),
        ("soundAim","EFFECTS_ZOMBOSS_MISSILE_EXPLOSION_EIGHTIES","missile_lock_reticle missile_explosion"),
        ("band",mech[8:]+"_BANDMEMBERS","intro idle_zombie_band die die_talk die_exit"),
        ("concert",mech[8:],"intro idle_punk idle_newwave idle_hiphop idle_8bit idle_metal die die_talk die_exit")):
        pack.rig(key,"POPANIM_"+src,labels,0,centered=True)

def neon_board(res,module,enemies,cpp,ref,clip_cues):
    def pam(key):return Animation(res.bundle.file(*res.pams[key]))
    speeds={p["Condition"]:p["Value"] for g in res.table("propertysheets")["ZombieSpeedConditionsMapDefault"]["Groups"] for p in g}
    speeds["none"]=1
    jams=res.table("levelmodules")["MusicalJams"]["JamsToZombieConditionApplied"]
    yield "constexpr JamRule jamRules[]="+cpp([[k,speeds[jams[k]]] for k in GENRES])+";"
    sp=res.table("griditemprops")[ref(res.table("griditemtypes")["speaker_zomboss"]["Properties"])]
    spk=pam(sp["PopAnim"])
    yield "constexpr double speakerHP={},sonicDamage={},speakerHit={},speakerFire={};".format(
        sp["Hitpoints"],sp["SonicDamageAmount"],spk.commands["hit_ground"][0]/spk.fps,(spk.commands["use_action"][0]-spk.main[1]["flash"])/spk.fps)
    yield "constexpr double speakerWear[]="+cpp([p["StartAtHealthPercent"] for p in sp["DamagePhases"]["Phases"]])+";"
    yield "constexpr BossCue speakerCues[]="+cpp(clip_cues(spk))+";"
    mech=res.table("zombietypes")[module["ZombossMechType"]]
    props=res.table("zombieproperties")[ref(mech["Properties"])]
    actions=res.table("zombieactions")
    start=module["ZombossSpawnGridPosition"]
    grid=[start["mX"],start["mY"],module["ReservedColumnCount"],module["ZombossDeathColumn"],module["ZombossDeathRow"],
          props["MinColumn"],props["MaxColumn"],props["GridExtents"]["mY"],0]
    phases,sets=[],[]
    for stage,jam,anim in zip(props["Stages"],props["StageJamOrder"],props["ZombossAnimOrder"],strict=True):
        moves=[]
        for name in stage["Actions"]:
            a=actions[ref(name)]
            ids=a.get("SpawnZombieTypes",[])
            assert set(ids)<=enemies.keys()
            points=a.get("SpawnZombieWavePointRange",{})
            moves.append([a["Weight"],a["RepeatMin"],a["RepeatMax"],a.get("DropDelay",0),a.get("ClearDelay",0),
                *[a.get(k,0) for k in ("FireMinColumn","FireMaxColumn","FireTargetPlantWeight","FireTargetEmptyWithDmgWeight","FireTargetEmptyWithNoDmgWeight")],
                points.get("Min",0),points.get("Max",0),a.get("SpawnStartTime",0),a.get("SpawnEndTime",0),
                a.get("SpawnWavesBetweenPlantFood",{}).get("Min",0),a.get("SpawnDistanceVariance",0),a.get("SpawnColumnOffset",0),ids])
        phases.append([stage["HitPoints"],stage["AnimRateModifier"],stage["IdleTime"]["Min"],stage["IdleTime"]["Max"],
            stage["StunTime"],stage["StunDamageScale"],stage["ChilledDurationFromFrozen"],stage["DamageIndexFull"]])
        sets.append([jam,anim,stage["DamageIndexHalf"],moves])
    yield "const ConcertSet concertSets[]="+cpp(sets)+";"
    yield "const BossScript eightiesBoss="+cpp([grid,phases,[],clip_cues(pam(mech["PopAnim"])),0])+";"
