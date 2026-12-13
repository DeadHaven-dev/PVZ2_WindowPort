"""Import Challenge Zone rules and interface assets from the 1.6.2 OBB."""
import json
import re
from almanac import plants


events = ["Play_UI_Map_Danger_Reveal_Egypt"]
events += ["Play_UI_MiniGame_Card_"+s for s in ("Select","Accept_Press","Accept_Release")]
events += ["Play_UI_Danger_"+s for s in ("CardFlip","CardFlip_Back","CardSlide","CardSlide_Back")]
events += ["Play_UI_Danger_"+action+"_Button_"+state
           for action in ("CashOut","Continue","SaveQuit","StartGame") for state in ("Press","Release")]


def identifier(name):
    return "".join(word.title() for word in name.split("_"))


def compile_pyramid(game, aliases, ref):
    level=game.objects(r"LEVELS\EGYPT_DANGERROOM")
    level_props=aliases(level)
    info=level[0]["objdata"]
    assert info["IsDangerRoom"] and info["ForceNextLevel"]=="egypt_dangerroom"
    assert level_props["SeedBank"]["AlwaysUseChooser"]
    sheets=aliases(game.objects("PROPERTYSHEETS"))
    rules=sheets["DefaultDangerRoomProps"]
    egypt=rules["EgyptData"]
    out=game.header
    for setup in (rules,egypt,egypt["GravestoneData"]):
        for k,v in setup.items():
            if type(v) in (float,int):
                out.append(f"constexpr auto doom{k}={v};")
    out.append("constexpr int doomCashOutRanks[]={"+",".join(map(str,rules["CashOutRanks"]))+"};")
    out.append("struct DoomRange {int level,low,high;};")
    out.append("struct DoomFlag {int level,count,low,high;};")
    game.rows("doomFlags","DoomFlag",[(o["MinLevel"],o["FlagCount"],int(o["MinWavesPerFlag"]),int(o["MaxWavesPerFlag"]))
                                       for o in rules["FlagWaveSetupList"]])
    game.rows("doomFood","DoomRange",[(o["MinLevel"],o["MinPlantfoodPerFlagWave"],o["MaxPlantfoodPerFlagWave"])
                                       for o in rules["PlantfoodSetupList"]])

    types=aliases(game.objects("ZOMBIETYPES"))
    order=["mummy"]+[ref(t) for t in level_props["DangerRoomModule"]["ZombiePool"]]
    assert set(order)=={ref(t["Type"]) for t in level_props["Waves"]["ZombiePool"]}
    codes={"mummy":0,"camel_onehump":4,"explorer":5,"mummy_armor1":1,"mummy_armor2":2,"pharaoh":8,"ra":0,"tomb_raiser":7}
    out.append("struct DoomType {int armor;bool ra;int cost,weight,width;bool carrier;};")
    rows=[]
    for kind in order:
        data=sheets[ref(types[kind]["Properties"])]
        rows.append((codes[kind],int(kind=="ra"),data["WavePointCost"],data["Weight"],
                     data["HitRect"]["mWidth"],int(data["CanSpawnPlantFood"])))
    game.rows("doomTypes","DoomType",rows)

    types=aliases(game.objects("PLANTTYPES"))
    default=sheets["PlantPropertySheetTemplate"]["DangerRoomWeight"]
    weights=[]
    for name in plants:
        plant=sheets[ref(types[name]["Properties"])]
        weights.append(0 if name in egypt["BlackList"] else plant.get("DangerRoomWeight",default))
    out.append("constexpr int doomPlantWeights[]={"+",".join(map(str,weights))+"};")

    for group in ("DangerRoom","UI_DangerRoom"):
        for k,image in game.sprites(group).items():
            game.embed("doom"+identifier(k.split("DANGERROOM_")[1]),".png",image)
    for k,v in game.lines.items():
        if (k.startswith(("DANGER_ROOM_BUTTON_","DANGER_ROOM_TITLE_","DANGER_ROOM_REWARD_")) or
                k in ("EGYPT_DANGER_ROOM_NAME","DANGER_ROOM_EGYPT_LEVEL_NAME","DANGER_ROOM_EGYPT_TITLE_WELCOME",
                      "DANGER_ROOM_CURRENT_LEVEL","DANGER_ROOM_HIGHEST","DANGER_ROOM_HIGHEST_LEVEL_REACHED",
                      "DANGER_ROOM_LIVES_LEFT","DANGER_ROOM_MILESTONE_REACHED","DANGER_ROOM_MILESTONES",
                      "DANGER_ROOM_MOWERS_LEFT","DANGER_ROOM_NEW_HIGHEST_LEVEL_REACHED","DANGER_ROOM_NEXT_MILESTONE",
                      "DANGER_ROOM_PLANTFOOD","DANGER_ROOM_YOU_HAVE_BEEN_REWARDED","DANGER_ROOM_YOUR_REWARD",
                      "EXIT_DANGER_ROOM_BODY","EXIT_DANGER_ROOM_HEADER","LEAVE_DANGER_ROOM_GAME",
                      "LEAVE_DANGER_ROOM_GAME_HEADER","ADVICE_DANGER_ROOM_EGYPT_UNLOCKED")):
            name=identifier(k.replace("DANGER_ROOM_",""))
            out.append(f"constexpr wchar_t doomText{name}[]=L"+json.dumps(v)+";")
    for key in ("INTRO_EGYPT","INTROWRAPUP","TUTORIAL","SUCCESS","POWER","FAILURE"):
        keys=[k for k in game.lines if re.fullmatch("NARRATIVE_DANGER_ROOM_"+key+r"_\d+",k)]
        game.strings("doomTalk"+identifier(key),[k for k in sorted(keys) if re.sub(r"\{[^}]*\}","",game.lines[k]).strip()])

