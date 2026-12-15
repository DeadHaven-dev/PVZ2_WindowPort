"""Day 32 and first-clear artwork from the installed Jurassic Marsh package."""
from animation import Animation


def jurassic_board_art(pack,zt):
    pack.image("rewardnote_dino","IMAGE_NOTES_ZOMBIENOTE_DINO")
    pack.rig("pinata_dino","POPANIM_EFFECTS_PRIZE_PINATA_DINO","idle",145)
    mech=zt["zombossmech_dino"]["PopAnim"]
    a=Animation(pack.art.bundle.file(*pack.art.pams[mech]))
    pack.rig("rex",mech,list(a.main[1]),0,centered=True)
    for tag,key,clips in (("rexBeam","BEAM","laser_beam"),("rexHit","BEAM_HIT","laser_hit"),
                          ("rexFloor","LASERSQUARE","fall impact impact2")):
        pack.rig(tag,"POPANIM_EFFECTS_ZOMBOSS_DINO_"+key,clips,0,centered=True)
    pack.rig("rexRocket","POPANIM_EFFECTS_ZOMBOSS_MISSILE_EXPLOSION_DARK","missile_lock_reticle missile missile_explosion",0,centered=True)


def jurassic_board(res,module,enemies,cpp,ref,clip_cues):
    mech=res.table("zombietypes")[module["ZombossMechType"]]
    p=res.table("zombieproperties")[ref(mech["Properties"])]
    actions=res.table("zombieactions")
    start=module["ZombossSpawnGridPosition"]
    grid=[start["mX"],start["mY"],module["ReservedColumnCount"],module["ZombossDeathColumn"],module["ZombossDeathRow"],
          p["MinColumn"],p["MaxColumn"],p["GridExtents"]["mY"],0]
    phases,sets=[],[]
    for stage in p["Stages"]:
        moves=[]
        for name in stage["Actions"]:
            a=actions[ref(name)]
            ids=a.get("SpawnZombieTypes",[])
            assert set(ids)<=enemies.keys()
            pts=a.get("SpawnZombieWavePointRange",{})
            rockets=a.get("FireRocketCount",{})
            spawn=[pts.get("Min",0),pts.get("Max",0),a.get("SpawnStartTime",0),a.get("SpawnEndTime",0),
                a.get("SpawnWavesBetweenPlantFood",{}).get("Min",0),a.get("SpawnDistanceVariance",0),a.get("SpawnColumnOffset",0),ids]
            moves.append([a["Weight"],a["RepeatMax"],a.get("SpawnDinoType","").removeprefix("dino"),spawn,
                *[a.get("Fire"+k,0) for k in ("MinColumn","MaxColumn","RowRange","TargetPlantWeight","TargetEmptyWeight")],
                rockets.get("Min",0),rockets.get("Max",0),a.get("FireRocketHitTime",0),a.get("FireRocketSpeed",0),
                a.get("FlameDuration",0),a.get("FlameFillRowTime",0),a.get("PlantfoodDamageToInterrupt",0),a.get("FireRocketDropSound","")])
        phases.append([stage["HitPoints"],stage["AnimRateModifier"],stage["IdleTime"]["Min"],stage["IdleTime"]["Max"],
            stage["StunTime"],stage["StunDamageScale"],stage["ChilledDurationFromFrozen"],stage["DamageIndexFull"]])
        sets.append(moves)
    yield "const vector<RexAction> rexMoves[]="+cpp(sets)+";"
    yield "constexpr int rexHalf[]="+cpp([s["DamageIndexHalf"] for s in p["Stages"]])+";"
    yield "constexpr int rexFirst={},rexLast={};".format(p["LaserMinColumn"],p["LaserMaxColumn"])
    yield "constexpr double rexWarmup={},rexSweep={},rexEyeX={},rexEyeY={},rexStagger={},rexBack={};".format(
        p["EyeLaserWarmUpTime"],p["EyeLaserSweepTime"],p["LaserOffset"]["mX"],p["LaserOffset"]["mY"],
        stage["StunStaggerBackTime"],stage["StunStaggerBackMovement"])
    pam=Animation(res.bundle.file(*res.pams[mech["PopAnim"]]))
    # Use the eye's animated socket when it is visible. Before ignition the
    # charge frames have no socket and use LaserOffset in board coordinates.
    start,end=pam.main[1]["lazer_buildup"],pam.main[1]["lazer_end"]
    eye=[]
    for frame in pam.main[2][start:end]:
        socket=next((layer for layer in frame if layer.nested and pam.sprites[layer.resource][0]=="Laser_Beam_Connect"),None)
        eye.append([round(float(v)-195,2) for v in socket.transform[:2,2]] if socket else [0,0])
    yield "constexpr double rexEye[][2]="+cpp(eye)+";"
    yield "constexpr int rexLoopFrame="+str(pam.main[1]["lazer_loop"]-start)+";"
    cues=clip_cues(pam)
    yield "const BossScript dinoBoss="+cpp([grid,phases,[],cues,0])+";"
