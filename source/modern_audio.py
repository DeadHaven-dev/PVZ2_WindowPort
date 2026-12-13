"""Resolve Wwise 140 sound and music objects against the 13.6.3 banks."""
from collections import Counter
from pathlib import Path
import struct
import subprocess
import sys
import wave
from types import SimpleNamespace

from animation import Animation
from egypt import routes
from import_assets import ResourceBundle
from soundbank import media


# HIRC object IDs, not WEM file names. Music tracks (type 11) and sounds
# (type 2) have different source layouts in this release.
OBJECTS = {
    "title":476717690, "space":534689910, "tutorial":880342361, "egypt":134772966,
    "pirate":293726403,"iceage":938152462,"lostcity":258481737,
    "future":635736825,"dark":591317345,"eighties":16946747,"dino":771824675,
    "beach":571740028,"modern":827362771,"egyptWin":1023009354,"pirateWin":212546061,
    "pirateFinal":458025210,"pirateFlag":857540830,"win":528337000,"loss":905654904,
    # WildWest switch 358965755 -> default, Music_MiniGame_A and Music_MiniGame_B.
    "cowboy":1043035694,"cowboyFlag":440759060,"cowboyFinalIntro":49874063,
    "cowboyFinal":1065696289,"cowboyWin":398096393,
    "cowboyMiniGame_A":821756299,"cowboyMiniGame_AWin":306229532,
    "cowboyMiniGame_B":633043971,"cowboyMiniGame_BWin":967050718,
    # Play_Zomboss_Music -> Wave 1 switch 1050294713. The playlists
    # share a repeating recording but have different lead-ins.
    "bossMusicIntro":831063709, "bossMusic":30578499,
    "pirateBossMusicIntro":460229880, "pirateBossMusic":750371238,
    "cowboyBossMusicIntro":853037921, "cowboyBossMusic":372596898,
    "bossMusic2":1025479635, "bossMusic3Intro":2533731, "bossMusic3":355622970,
    "bossWin":171841312,  # Set_Switch_Zomboss_Win -> playlist 953832589
    "cannonFire":555691466,  # Pirate Imp Cannon, event 3726163843
    "Play_CherryBomb":426603550,  # Play_CherryBomb -> switch 560925308, default branch
    # Normal-pitch branches of switches 179826642 and 267079994. Both
    # CannonballDefault's Play_PVZ_CoconutCannon_PF_Impact and the Plant
    # Food impact use the latter switch in this bank.
    "Play_Coconut_Cannon_Fire":48679320, "coconutImpact":624365078,
    "warn":485026868,"wave":811492934,"ready":688783350,"set":421787497,"go":316920857,
    "click":498220930,"play":727550376,"dig":628656348,"seed":644935588,
    # Play_UI_Game_Button_Fast_Forward_On/Off and the Plant Food events.
    "fastOn":685830013,"fastOff":948577464,
    "foodDrop":815323910,"foodPickup":880827643,"foodArm":896287085,"foodDisarm":604753833,
    "food":864898782,"mower":844973005,"prize":237911230,"mine":499238858,
    "rise":265995230,"ice":726944947,"fire":132124181,"bonk":267374396,
    "bloom":530507298,"kernel":202646051,"ra":212352235,
    "melon":[265451074,462051051,457486462],"melonHit":[74137298,850784655],
    "twinFood":105924225,"melonFood":176013310,
    "plant":[281937403,948138712],"shoot":[258227501,262161770],
    "splat":[290671183,366464934,761569008],"cone":[29128532,829221642],
    "bucket":[425167103,924342129],"bite":[18208267,705389841,788502072],
    "groan":[240299561,106520700,411528293,494351795,681704856],
    "egyptGroan":[681589206,247703026,408814436,458060249,888827950,151265294,380800710,65480637,913372134,356685058],
    "cowboyGroan":[344285094,422728068,422929482,508368994,643114928,715751809,798293036,815477513],
}


def battle_events(bundle, nodes, clips):
    """Choose one available take per animation or gameplay cue."""
    events = {}
    for world in ("Egypt","Pirate","Cowboy"):
        group = f"Zombie{world}ZombossGroup_Common"
        path = next(p for p in bundle.entries(group) if p.endswith(f"\\ZOMBIE_{world.upper()}_ZOMBOSS.PAM"))
        events.update(dict.fromkeys(name for _,name in Animation(bundle.file(group,path)).samples))
    group = "ZombieCowboyGargantuarGroup_Common"
    path = next(p for p in bundle.entries(group) if p.endswith("\\COWBOY_GARGANTUAR.PAM"))
    events.update(dict.fromkeys(name for _,name in Animation(bundle.file(group,path)).samples))
    events.update(dict.fromkeys((
        "Play_Zomb_Egypt_Zomboss_Attack_Rush",
        "Play_Zomb_Egypt_Zomboss_Attack_Projectile_Impact_Whistle",
        "Play_Zomb_Egypt_Zomboss_Attack_Projectile_Impact",
        "Play_Zomb_WildWest_Zomboss_Attack_Rush",
        "Play_Zomb_WildWest_Zomboss_Attack_Projectile_Impact",
        "Play_Zomb_WildWest_Zomboss_Enter",
        "Play_Zomb_WildWest_Zomboss_Exit",
        "Play_Zomb_Global_Zomboss_Attack_Reticle_Start_Appear",
        "Play_Zomb_Global_Zomboss_Wave_Change",
        "Play_Zomb_Pirate_Imp_Mvmt_Cannon_Roll",
        "Play_Zomb_Pirate_Imp_Mvmt_Cannon_Final",
        "Play_Zomb_Pirate_Imp_Mvmt_Cannon_Death",
        "Play_Zomb_Piano_Music_Loop_Start",
        "Play_Zomb_Piano_Music_Destroy",
        "Play_PonchoZombie_ImpactPoncho",
        "Play_Zomb_WildWest_Poncho_Impact_Metal",
        "Play_ChiliBean_Fart",
        "Play_ChiliBean_PF",
        "Play_Plant_ChiliBean_Nitro_End",
        "Play_PeaPod_Emerge_PF",
        "Play_PeaPod_Fire_PF",
        "Play_PeaPod_Descend_PF",
        "Play_Plant_Peapod_Impact_Nitro",
        "Play_LightningReed_Fire",
        "Play_LightningReed_Fire_PF",
        "Play_LightningReed_Electrocute_PF",
        "Play_Plant_LightningReed_Nitro_Storm",
        "Play_ChickenAction",
        "Play_Zomb_WildWest_Bull_Death",
        "Play_Zomb_WildWest_Bull_FS_Scuff",
        "Play_Zomb_WildWest_Bull_FS_Front",
        "Play_Zomb_WildWest_Bull_FS_Rear",
        "Play_Zomb_WildWest_Bull_Snort",
        "Play_Zomb_WildWest_Bull_Yell_Throw",
        "Play_Zomb_WildWest_Imp_VO_Giggle",
        "Play_Zomb_WildWest_Imp_VO_Throw",
        "Play_Zomb_WildWest_Pancho_Vox",
        "Play_Zomb_WildWest_Gargantuar_Mvmt_Idle",
        "Play_Zomb_WildWest_Gargantuar_Mvmt_Walk",
        "Play_Plant_WinterMelon_Impact",
        "Play_Plant_WinterMelon_Attack",
        "Play_Plant_WinterMelon_Nitro",
        "Play_Plant_WallNut_Nitro",
        "Play_UI_Game_RailRoadTrack_Move",
        "Play_Prospector_TakeOff",
        "Play_Prospector_Land",
        "Play_Prospector_Sizzle",
        "Play_SpringBean_Activate",
        "Play_SpringBean_Select",
        "Play_SpringBean_PF",
        "Play_CoconutCannon_PF_Fire",
        "Play_Peashooter_Food",  # ThreepeaterDefault's Plant Food event
    )))
    def number(data,offset):
        return struct.unpack_from("<I",data,offset)[0]
    # Wwise 140 stores a direct parent on sounds and random containers.
    # These containers have one weighted playlist entry per child.
    counts = Counter(number(d,23 if t==2 else 9) for t,d in nodes.values() if t in (2,5))
    def sources(uid):
        kind,data = nodes[uid]
        if kind==2:
            # The 13.6.3 Peapod and Tallnut banks store these two takes
            # under new IDs. Check the byte counts from GLOBAL_DATA.
            mid = number(data,5)
            if mid not in clips and mid in (348590378,483725275):
                mid = 816463821 if mid==348590378 else 727885672
                if len(clips[mid])!=number(data,9):
                    raise ValueError(f"Unexpected WEM size for {mid}")
            yield mid
        elif kind==6:
            # The default pitch switch in these banks points to one playlist.
            branch = data.index(struct.pack("<II",0x9c0421e7,1))
            yield from sources(number(data,branch+8))
        elif kind==5:
            start = len(data)-8*counts[uid]
            if not counts[uid] or struct.unpack_from("<H",data,start-2)[0]!=counts[uid]:
                raise ValueError(f"Unexpected playlist in {uid}")
            for off in range(start,len(data),8):
                yield from sources(number(data,off))

    for name in events:
        # The PAM's older Death_Exit_VO action has a dangling target. The
        # game posts this replacement, which names the same exit voice pool.
        if name=="Zomb_Pirate_Zomboss_Intro_Lift":  # No event in 13.6.3.
            continue
        event = {"Play_Zomboss_Global_Death_Exit_VO":"Play_Zomboss_Global_Exit_VO",
                 "Zomb_Pirate_Zomboss_Mvmt_Stun_End":"Play_Zomb_Pirate_Zomboss_Mvmt_Stun_End"}.get(name,name)
        uid = 2166136261
        for byte in event.lower().encode():
            uid = (uid*16777619 & 0xffffffff)^byte
        kind,data = nodes[uid]
        if kind!=4 or len(data)!=1+4*data[0]:
            raise ValueError(f"Unexpected Wwise event {event}")
        if not data[0]:  # Projectile_Start and Mvmt_Death_Exit are empty.
            continue
        actions = [nodes[number(data,off)][1] for off in range(1,len(data),4)]
        if name=="Play_Zomb_WildWest_Gargantuar_Mvmt_Attack_Throw":
            # First action is the same swing as a smash. Use the throw layer.
            actions = actions[2:]
        # Only Play actions. Intro_Burst_Out's first source is absent from
        # the release, so continue to the next authored action in that event.
        takes = (mid for a in actions if a[:2]==b"\x03\x04"
                 for mid in sources(number(a,2)) if mid in clips)
        mid = next(takes,None)
        if mid is None:
            raise ValueError(f"Missing audio for {event}")
        yield name,[mid]


def audio(obb, target, decoder):
    target.mkdir(parents=True,exist_ok=True)
    bundle = ResourceBundle(obb)
    nodes = routes(SimpleNamespace(bundle=bundle),raw=True)
    clips = {}
    for group in bundle.packets:
        if not ("Audio" in group or group.startswith(("Wise","StartupMusic","Music_"))):
            continue
        for path in bundle.entries(group):
            if path.endswith(".BNK"):
                data = bundle.file(group,path)
                if bytes(data[:64]).find(b"DIDX")>=0:
                    clips.update(media(data))
    packet = bundle.packet("StreamingWave")
    flags,_,start,stored,length = struct.unpack_from("<5I",packet,16)
    if flags&2 or stored!=length or start+stored>len(packet):
        raise ValueError("Unexpected streaming wave section")
    for name,(off,size,_) in bundle.entries("StreamingWave").items():
        if off+size>length:
            raise ValueError("Bad WEM length")
        clips[int(name.split("\\")[-1].split(".")[0])] = packet[start+off:start+off+size]
    def resolve(uid):
        kind,d = nodes[uid]
        if kind not in (2,11):
            raise ValueError("Expected sound or music track")
        return struct.unpack_from("<I",d,5 if kind==2 else 10)[0]
    cues = {key:[resolve(x) for x in (v if isinstance(v,list) else [v])] for key,v in OBJECTS.items()}
    cues.update(battle_events(bundle,nodes,clips))
    cues.update(sun=[24457040,161661594,22603879,224518217],
                pirateGroan=[9764520,113006020,124849743,222545655,319934637],
                cabbage=[76741747,611827534,678496104])
    manifest = []
    for key,media_ids in cues.items():
        for idx,mid in enumerate(media_ids):
            name = f"{key}{idx}" if len(media_ids)>1 else key
            src = target/"decode.wem"
            dst = target/(name+".wav")
            src.write_bytes(clips[mid])
            subprocess.run([str(decoder),"-i","-o",str(dst),str(src)],check=True,stdout=subprocess.DEVNULL)
            with wave.open(str(dst),"rb") as wav:
                if wav.getsampwidth()!=2 or wav.getnframes()<=0:
                    raise ValueError(name+" has no PCM")
                manifest.append(f"{name}\t{mid}\t{wav.getnframes()}\t{wav.getframerate()}")
    src.unlink()
    (target/"audio.tsv").write_text("\n".join(manifest)+"\n")
    print(f"Verified {len(manifest)} Wwise recordings.",flush=True)


if __name__ == "__main__":
    audio(*map(Path,sys.argv[1:]))
