"""Cards, labels and gameplay stats for the in-game Almanac."""
import json
import re
from PIL import Image

bookEvents=[
    "Play_UI_Menu_Almanac_Open_Press",
    "Play_UI_Menu_Almanac_Open_Release",
    "Play_UI_Menu_Almanac_Close_Press",
    "Play_UI_Menu_Almanac_Close_Release",
    "Play_UI_Menu_Almanac_Tab_Plant",
    "Play_UI_Menu_Almanac_Tab_Zombie",
    "Play_UI_Menu_Almanac_Tab_Upgrades",
    "Play_UI_Button_Almanac_Tab_Small"
]

plants="peashooter sunflower wallnut potatomine cabbagepult iceburg bonkchoy repeater bloomerang gravebuster twinsunflower threepeater kernelpult melonpult snapdragon spikeweed coconutcannon springbean".split()
zombies="tutorial tutorial_armor1 tutorial_armor2 tutorial_flag mummy mummy_armor1 mummy_armor2 mummy_flag ra camel_almanac explorer tomb_raiser pharaoh pirate pirate_armor1 pirate_armor2 pirate_flag swashbuckler seagull barrelroller pirate_imp cannon pirate_captain pirate_captain_parrot".split()


def extend(art,width):
    # Horizontal three-slice. The card has an authored header and rounded
    # corners. Stretch just its center column to the book width.
    border=art.width//2-1
    result=Image.new("RGBA",(width,art.height))
    result.paste(art.crop((0,0,border,art.height)))
    result.paste(art.crop((border,0,art.width-border,art.height)).resize(
        (width-2*border,art.height),Image.Resampling.NEAREST),(border,0))
    result.paste(art.crop((art.width-border,0,art.width,art.height)),(width-border,0))
    return result


def literal(text):
    # The original English text table contains replacement characters in
    # two descriptions where the quotation marks and ellipsis should be.
    text=text.replace("�Ra�","“Ra”").replace("step�","step…")
    text=re.sub(r"\{[^}]*\}","",text)
    return "L"+json.dumps(text.strip())


def book(w):
    sheets={name:o["objdata"] for o in w.objects("PROPERTYSHEETS") for name in o.get("aliases",[])}
    ui=w.sprites("UI_Almanac")
    hud=w.sprites("UI_WorldMap")
    cards=w.sprites("UIImages")
    def add(name,art):
        return w.embed("book"+name,".png",art)
    for ending,suffix in (("","Button"),("_DOWN","ButtonDown")):
        add(suffix,hud["IMAGE_UI_HUD_WORLDMAP_ALMANAC"+ending])
    for key in ("TABS_PLANTS_ACTIVE","TABS_PLANTS_DOWN","TABS_ZOMBIES_ACTIVE","TABS_ZOMBIES_DOWN",
                "TABS_UPGRADES_ACTIVE","TABS_UPGRADES_DOWN","TABS_CLOSE_TAB","PACKETS_ZOMBIES_READY",
                "PACKETS_ZOMBIES_SELECTED","PLANT_SELECT_PKT","PLANTS_DAMAGE_ICON","PLANTS_RANGE_ICON",
                "PLANTS_RECHARGE_ICON","PLANTS_TOUGHNESS_ICON","PLANTS_POWERAREA_ICON",
                "ZOMBIES_ZOMBIESPEED_ICON","ZOMBIES_ZOMBIETOUGHNESS_ICON"):
        add(key.title().replace("_",""),ui["IMAGE_UI_ALMANAC_"+key])
    add("Shelf",extend(ui["IMAGE_UI_ALMANAC_SELECTOR_BKGD"],948))
    for key in ("PLANT","ZOMBIE","UPGRADES"):
        add(key.title()+"Card",extend(cards["IMAGE_UI_CARDS_ALMANAC_"+key+"_CARD"],948))
    w.strings("bookLabels",["ALMANAC_PLANTS","ALMANAC_ZOMBIES","ALMANAC_UPGRADES","ALMANAC_PLANT_VIEW_ON_MAP","ALMANAC_CLOSE"])
    w.strings("bookBonuses",["UPGRADE_PLANTFOOD_EXTRA_SLOT_1","UPGRADE_PLANTFOOD_EXTRA_SLOT_1_INFO",
                            "UPGRADE_STARTING_SUN_1","UPGRADE_STARTING_SUN_1_INFO"])
    w.header.append("struct BookStat {int image; const wchar_t *name,*value;};")
    w.header.append("struct BookEntry {const wchar_t *name,*summary,*notes,*flavor,*food; int packet,cost,count; BookStat stats[3];};")
    icons=dict(damage="PlantsDamage",armor="PlantsToughness",range="PlantsRange",recharge="PlantsRecharge",
               area="PlantsPowerarea",toughness="ZombiesZombietoughness",speed="ZombiesZombiespeed")
    for roster,typ in ((plants,"Plant"),(zombies,"Zombie")):
        types={name:o["objdata"] for o in w.objects(typ.upper()+"TYPES") for name in o.get("aliases",[])}
        rows=[]
        for key in roster:
            spec=types[key]
            p=sheets[spec["Properties"].split("(")[1].split("@")[0]]
            name=("ZOMBIE_" if typ=="Zombie" else "")+key.upper()
            notes,_,flavor=w.lines[name+"_DESCRIPTION"].partition("{FLAVOR}")
            text=[w.lines[name],w.lines[name+"_DESCRIPTION_HEADER"],notes,flavor,w.lines.get(name+"_PLANTFOOD","")]
            names=[literal(s) for s in text]
            packet=add(key.title().replace("_","")+"Packet",ui["IMAGE_UI_ALMANAC_PACKETS_ZOMBIES_"+key.upper()]) if typ=="Zombie" else 0
            stats=[]
            for stat in p[typ+"Stats"]:
                part=stat["Type"]
                label="STAT_"+("TOUGHNESS" if part=="armor" else part.upper())
                value=label+"_"+stat["Value"].upper()
                stats.append("{book"+icons[part]+"Icon,"+literal(w.lines[label])+","+literal(w.lines[value])+"}")
            assert len(stats)<=3
            rows.append(names+[packet,p["Cost"],len(stats),"{"+",".join(stats)+"}"])
        w.rows("book"+typ+"s","BookEntry",rows)

