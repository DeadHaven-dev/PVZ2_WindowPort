"""Resolve Wwise 140 sound and music objects against the 13.6.3 banks."""
from collections import Counter
from pathlib import Path
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory
import wave
from types import SimpleNamespace

from animation import Animation
from egypt import routes
from import_assets import ManifestReader, ResourceBundle
from soundbank import media


# HIRC object IDs, not WEM file names. Music tracks (type 11) and sounds
# (type 2) have different source layouts in this release.
OBJECTS = {
    # The retired cannon combo event names are absent. Route the four tiers
    # to Dave's short excited line, two shouts, and a long excited line.
    "Play_CrazyDave_Short":664248171,"Play_CrazyDave_Scream":156235703,
    "Play_CrazyDave_Scream2":987385645,"Play_CrazyDave_Crazy":189289048,
    # Play_Music_Opening_Splash -> 896387763, the only segment in
    # MUSIC_STARTUP. Play_MainTheme has no actions in this bank.
    "title":476717690, "space":534689910, "tutorial":880342361, "egypt":134772966,
    # Play_Amb_WorldMap_Space_BG_LP plays the shared music above, a wind
    # loop, and six equal-weight accents. The last three reuse one quiet take.
    "spaceWind":101643199,"spaceAccent":[440156464,617603441,62915463,36254683],
    # All eleven Play_UI_Map_Select_<world>_Press routes use WEM 19742377.
    # Their Release events are empty. Select_World is a separate short cue.
    "worldPress":134580400,"worldPage":556201932,
    "worldMenuPress":523533685,"worldMenuRelease":400420450,
    "pirate":293726403,"iceage":543679105,
    # Play_PrizePickup routes a separate music cue by world (switch
    # 481931418). Play_Prize_Menu uses the loop in playlist 433385443.
    "tutorialPrize":160124079,"egyptPrize":785042760,"piratePrize":923120224,
    "cowboyPrize":594218846,"iceagePrize":105499897,"lostcityPrize":399886631,
    "futurePrize":73193476,"darkPrize":270727706,"eightiesPrize":626598519,
    "dinoPrize":594061644,"beachPrize":592427907,"modernPrize":3059851,
    "prizeMenu":828773794,
    # Music switch 0x15483d56 in each world's MainPath playlist. Egypt
    # plays three repeats of 335132105 before the loop. Eighties routes
    # plant selection to the same jam switch as gameplay.
    "egyptPreGameIntro":335132105,"egyptPreGame":1029435359,
    "piratePreGameIntro":788535764,"piratePreGame":907624641,
    "cowboyPreGameIntro":956239914,"cowboyPreGame":158733770,
    "iceagePreGameIntro":808807711,"iceagePreGame":276809328,
    "lostcityPreGameIntro":849659619,"lostcityPreGame":444988517,
    "futurePreGameIntro":595598081,"futurePreGame":779639429,
    "darkPreGameIntro":837952557,"darkPreGame":97063575,
    "dinoPreGameIntro":860626371,"dinoPreGame":839610875,
    "egyptLoss":607291922,"pirateLoss":430281859,"cowboyLoss":125531422,"iceageLoss":946143109,
    "egyptFlag":6654265,"egyptFlag2":708802107,"egyptFinal":505699271,"egyptFinal2":1031345717,
    "pirateFlagIntro":429728975,"pirateFlag2Intro":578989165,"pirateFlag2":456798476,
    "pirateFinalIntro":1060316964,
    "cowboyFlagIntro":949983050,"cowboyFlag2Intro":1026973001,"cowboyFlag2":678702075,
    "egyptWin":1023009354,"pirateWin":212546061,
    "pirateFinal":458025210,"pirateFlag":857540830,"loss":905654904,
    # Tutorial switch 721676136 routes LoseGame to 1066678008.
    # WinGame is an empty segment (424000359).
    "tutorialLoss":528337000,
    # WildWest switch 358965755 -> default, Music_MiniGame_A and Music_MiniGame_B.
    "cowboy":1043035694,"cowboyFlag":440759060,"cowboyFinalIntro":49874063,
    "cowboyFinal":1065696289,"cowboyWin":398096393,
    "cowboyMiniGame_A":821756299,"cowboyMiniGame_AWin":306229532,
    "cowboyMiniGame_B":633043971,"cowboyMiniGame_BWin":967050718,
    # IceAge switch 119484163 routes both minigame types to MainPath.
    # HugeWave playlist 235550892 has three intro/loop pairs. The last
    # reuses the final intro and the main theme.
    "iceageFlagIntro":1033066530,"iceageFlag":294691601,
    "iceageFlag2Intro":126270023,"iceageFlag2":46888245,
    "iceageFinalIntro":993096885,"iceageFinal":334227417,"iceageWin":537073772,
    # LostCity switch 206706455. Playlist 876862433 alternates two HugeWave
    # pairs. The two minigame targets in 438329628 are absent in this bank.
    "lostcity":279695828,"lostcityFlagIntro":974158341,"lostcityFlag":104699852,
    "lostcityFlag2Intro":696466597,"lostcityFlag2":523170706,
    "lostcityFinal":258481737,"lostcityWin":535170904,"lostcityLoss":542986858,
    # Far Future switch 191446208. MiniGame A/B targets are absent from
    # 13.6.3, so those days follow MainPath like Lost City.
    "future":864273438,"futureFlagIntro":21869586,"futureFlag":673423390,
    "futureFlag2Intro":87722657,"futureFlag2":228077238,
    "futureFinalIntro":714543190,"futureFinal":635736825,
    "futureWin":258844502,"futureLoss":796874455,
    # Dark Ages switch 393399966 selects 660087321 for MainPath.
    # The two minigames have their own victory segments and share LoseGame.
    "dark":519581340,"darkFlagIntro":72482786,"darkFlag":172010323,
    "darkFlag2Intro":269054919,"darkFlag2":368255057,
    "darkFinalIntro":852975750,"darkFinal":916194420,
    "darkWin":842329509,"darkLoss":889691770,
    "darkMiniGame_A":591317345,"darkMiniGame_AWin":329381402,
    "darkMiniGame_B":772837129,"darkMiniGame_BWin":117888218,
    # MusicalJams.JamsToMusicSwitches -> 350245687. The minigames and
    # all wave types stay on this same switch. Numbered clips are its
    # weighted playlist children, queued at the segment exit markers.
    "eightiesIntro":660457868,"eighties":576099186,"eightiesWin":500451230,"eightiesLoss":642456545,
    "jam_8bit":16946747,"jam_punkIntro":329901645,"jam_punk":507526020,
    "jam_balladIntro":455757017,"jam_ballad":444559277,
    "jam_pop":1020166296,"jam_pop1":698398435,"jam_pop2":494394762,"jam_pop3":329351008,
    "jam_rap":136397230,"jam_rap1":445131787,"jam_rap2":460830788,"jam_rap3":432383182,
    "jam_metalIntro":796333355,"jam_metal":727953445,"jam_metal1":968255979,"jam_metal2":71134641,
    "jam_metal3":946638715,"jam_metal4":918250877,"jam_metal5":168800057,
    "jamTransition":[136058255,291748370,472718894,603867944,796921202,936922424],
    "neonStunLoop":52512855,"cactusLoop":457121906,
    # Switch 638494137 routes Jurassic Marsh MainPath to 961053630.
    # HugeWave and HugeWave_2 have different entry lengths on the same media.
    "dinoIntro":1069550525,"dino":1013069352,"dinoFlagIntro":1055505181,"dinoFlag":708989171,
    "dinoFlag2Intro":629476114,"dinoFlag2":76578592,"dinoFinal":840220501,
    "dinoWin":695101788,"dinoLoss":626075933,
    "dinoMiniGame_A":257779406,"dinoMiniGame_AWin":24226520,
    "dinoMiniGame_B":771824675,"dinoMiniGame_BWin":394176416,
    "dinoGroan":[18277427,71947876,190782679,221063467,345438797,376012602,395043890,
                 564570029,604111202,699168686,703818902,710821482,719883247,730731065,
                 798068521,877150137,1004321758,1027019391,1050264577],
    # Beach switch 576144215 -> MainPath 443119290. MiniGameMusicEnableList
    # keeps Beach and Modern on MainPath. HugeWave and HugeWave_2 share
    # three pairs, the last returning to MainPath after its first bars.
    "beachPreGameIntro":485305023,"beachPreGame":525091427,"beach":571740028,
    "beachFlagIntro":818136615,"beachFlag":501014978,"beachFlag2Intro":732880138,
    "beachFlag2":617314034,"beachFlag3":28984595,"beachFinalIntro":43021276,
    "beachFinal":526982319,"beachWin":85978986,"beachLoss":919574353,
    "beachGroan":[17154039,90893259,184546321,221279796,223491253,233220531,265898128,277895069,
                  347734463,514694139,575578854,659534990,704642041,807966596,828634967,846922160,
                  847974532,868542144,893059529,957829108,1008203806,1045368126,1072956911],
    # Modern switch 424667443 -> MainPath 173098612. HugeWave and
    # HugeWave_2 use the same two pairs in opposite order. Modern's
    # groan switch selects the five shared tutorial recordings.
    "modernPreGameIntro":391189497,"modernPreGame":1019076431,"modern":827362771,
    "modernFlagIntro":279334154,"modernFlag":880613028,
    "modernFlag2Intro":498516224,"modernFlag2":150297818,
    "modernFinal":613254773,"modernWin":221714849,"modernLoss":598458611,
    # Play_Zomboss_Music -> Wave 1 switch 1050294713. The playlists
    # share a repeating recording but have different lead-ins. Beach
    # (0xf2e8a45a) and Egypt both select playlist 357175594.
    "bossMusicIntro":831063709, "bossMusic":30578499,
    "pirateBossMusicIntro":460229880, "pirateBossMusic":750371238,
    "cowboyBossMusicIntro":853037921, "cowboyBossMusic":372596898,
    "iceageBossMusicIntro":747146862, "iceageBossMusic":638103980,
    "lostcityBossMusicIntro":637474957, "lostcityBossMusic":929762833,
    "futureBossMusicIntro":697515876, "futureBossMusic":303377819,
    "darkBossMusicIntro":813316978, "darkBossMusic":296356968,
    "dinoBossMusicIntro":917602351, "dinoBossMusic":774307562,
    "modernBossMusicIntro":452953577, "modernBossMusic":213582373,
    "bossMusic2":1025479635, "bossMusic3Intro":2533731, "bossMusic3":355622970,
    "bossWin":171841312,  # Set_Switch_Zomboss_Win -> playlist 953832589
    "dinoBossLoss":316528368,  # Zomboss_Lose -> 923164207 -> 268923528
    "cannonFire":555691466,  # Pirate Imp Cannon, event 3726163843
    "Play_CherryBomb":426603550,  # Play_CherryBomb -> switch 560925308, default branch
    # Normal-pitch branches of switches 179826642 and 267079994. Both
    # CannonballDefault's Play_PVZ_CoconutCannon_PF_Impact and the Plant
    # Food impact use the latter switch in this bank.
    "Play_Coconut_Cannon_Fire":48679320,
    "warn":485026868,"siren":767908803,"wave":811492934,"ready":688783350,"set":421787497,"go":316920857,
    "viewPress":97453297,"viewRelease":401365093,
    "foodBuy":981696807,"Play_UI_Game_Give_Coins":756495111,"Play_VO_CrazyDave_Special_04":16510516,
    "flameTorch":[2647724,30721133,444010185],"powerFlameLoop":467273964,"powerFlameStop":847962181,
    "Play_MoneyFalls":498280533,"Play_UI_Game_Reward_Coin":392858236,
    "streetPan":979280842,"chooserUp":479407251,"chooserDown":190474241,"unseed":920632070,
    "letsRock":151330741,"rockVoice":[363389143,448296580,536298997,971331581],
    "click":498220930,"play":727550376,"dig":628656348,"seed":644935588,
    # Play_UI_Game_Button_Fast_Forward_On/Off and the Plant Food events.
    "fastOn":685830013,"fastOff":948577464,
    "foodDrop":815323910,"foodPickup":880827643,"foodArm":896287085,"foodDisarm":604753833,
    "food":864898782,"mower":844973005,"prize":237911230,"mine":499238858,
    "rise":265995230,"ice":726944947,"fire":132124181,"bonk":267374396,
    "twinFood":105924225,"melonFood":176013310,
    "plant":[281937403,948138712],"shoot":[258227501,262161770],
    "splat":[290671183,366464934,761569008],"cone":[29128532,829221642],
    "bucket":[425167103,924342129],
    "groan":[240299561,106520700,411528293,494351795,681704856],
    "egyptGroan":[681589206,247703026,408814436,458060249,888827950,151265294,380800710,65480637,913372134,356685058],
    "cowboyGroan":[344285094,422728068,422929482,508368994,643114928,715751809,798293036,815477513],
    "lostcityGroan":[46233570,110988035,114482708,126105997,199271946,216343939,258439878,468302208,
                     589897261,879386064,893710876,942502657,953976128,1012517073,1042939874],
    "futureGroan":[275287388,333782090,385614098,539349416,603375452,643300904,678477649,734098074,908234247,1009408265],
    "darkGroan":[12377998,234649281,301007275,831984279,946060019,955987610,992292138,1029685105,1033425685],
    # Second Play actions, stopped independently of the initial impacts.
    "boulderRoll":788467855,"boulderBounce":797839499,"flameLoop":796511206,"shieldLoop":1045651364,
    "jesterLoop":152048251,"dragonFireLoop":485415279,
}


def battle_events(bundle, nodes, clips):
    """Resolve authored Play layers and one-shot random containers."""
    projectile_pools = (
        "Play_Splat","Play_Plant_MelonPult_Impact","Play_Plant_WinterMelon_Impact",
        "Play_impact_kernelpult","Play_CabbagePult_Impact","Play_Plant_Bloomerange_Impact",
        "Play_Plant_MelonPult_Attack","Play_Plant_WinterMelon_Attack","Play_Plant_Bloomerange_Attack",
        "Play_CabbagePult_Throw","Play_Plant_KernelPult_Attack")
    events = dict.fromkeys(projectile_pools)
    for world in ("Egypt","Pirate","Cowboy"):
        group = f"Zombie{world}ZombossGroup_Common"
        path = next(p for p in bundle.entries(group) if p.endswith(f"\\ZOMBIE_{world.upper()}_ZOMBOSS.PAM"))
        events.update(dict.fromkeys(name for _,name in Animation(bundle.file(group,path)).samples))
    zombies = "EgyptGargantuar PirateGargantuar CowboyGargantuar IceAgeZomboss IceageWeaselHoarder IceAgeHunter IceageTroglobite IceageGargantuar IceAgeDodo"
    zombies += " Excavator ImpPorter LostCityBug LostCityCrystalSkull LostCityGargantuar LostCityJane LostCityLostPilot LostCityRelicHunter LostCityZomboss"
    zombies += " FutureGargantuar FutureImp FutureJetpack FutureMechCone FutureMechDisco FutureMechFootball FutureProtector FutureZomboss"
    zombies += " DarkGargantuar DarkImpDragon DarkJester DarkKing DarkWizard DarkZomboss DarkZombossEffects"
    zombies += " Eighties8Bit EightiesArcade EightiesBoombox EightiesBreakDancer EightiesGargantuar EightiesGlitter EightiesImp EightiesMC EightiesPunk EightiesZomboss"
    zombies += " DinoBasic DinoGargantuar DinoImp DinoTrog DinoZomboss"
    zombies += " BeachFisherman BeachGargantuar BeachOctopus BeachSurfer BeachZomboss BeachZombossEffects"
    zombies += " ModernAllStar ModernBalloon ModernNewspaper ModernSuperfanImp"
    plants = "ChardGuard FirePeashooter HotPotato Pepperpult Stunion XShot Hurrikale Fumeshroom Spikerock Guacodile Citron MagnetShroom"
    plants += " Akee Endurian GoldLeaf LavaGuava MagnifyingGrass Puffshroom RedStinger Stallia SunBean SunBeanEffect Toadstool"
    plants += " Holonut PowerPlant Blover LaserBean EMPea StarFruit"
    plants += " HypnoShroom Peanut Sunshroom"
    plants += " PhatBeet CeleryStalker ThymeWarp Garlic GarlicEffects Sporeshroom IntensiveCarrot Cactus ElectricBlueberry"
    plants += " ColdSnapdragon ColdSnapdragonEffects Grapeshot PerfumeShroom PrimalPeashooter PrimalPotatomine PrimalPotatomineExplosion PrimalSunflower PrimalWallnut"
    plants += " Banana BowlingBulb Chomper HomingThistle LilyPad TangleKelp"
    plants += " MoonFlower MoonFlowerEffects Nightshade Shadowshroom Dusklobber Grimrose ShrinkingViolet EscapeRoot"
    groups = ["Zombie"+z+"Group_Common" for z in zombies.split()]
    groups.append("ModernPortalGroup_Common")
    groups.extend("Plant"+p+"_Common" for p in plants.split())
    groups.extend(("FrostbiteIceBlockPlantGroup_Common","IceAgeFrostWindGroup_Common","Slider_IceAge_Common","EMPeachEffects_Common"))
    groups.extend(("ZombieDarkKingKnightEffect_Common","GridItemZombiePotion_Common","Eighties_Speaker_Common"))
    groups.extend("CreatureDino"+d+"Group_Common" for d in ("Ankylosaurus","Pterodactyl","Raptor","Rex","Stegosaurus"))
    for group in groups:
        for path in bundle.entries(group):
            if path.endswith(".PAM"):
                events.update(dict.fromkeys(name for _,name in Animation(bundle.file(group,path)).samples
                                             if not name.startswith("Audio_Set_")))
    events.update(dict.fromkeys("Play_UI_PowerUp_"+cue for cue in (
        "Menu_Select","Menu_TimeUp","SnowBall_Start","SnowBall_Fire","SnowBall_Impact","Flick","Flick_Secondary","WizardFinger")))
    events.update(dict.fromkeys(("Play_CrazyDave_Enter","Play_CrazyDave_Leave","Play_VO_TimeMachine_Arrive",
                                  "Play_VO_TimeMachine_Away","Play_VO_CrazyDave_Special_06",
                                  "Play_VO_CrazyDave_Special_01","Play_VO_CrazyDave_Special_02","Play_VO_CrazyDave_Emote_Shout")))
    for actor,emotes in (("CrazyDave","General Playful Tired Excited"),("TimeMachine","General Playful Excited Tired"),
                         ("Zomboss_Scrawl","General")):
        events.update(dict.fromkeys(f"Play_VO_{actor}_Emote_{mood}_{span}"
                                    for mood in emotes.split() for span in ("Short","Med","Long")))
    events.update(dict.fromkeys("Play_UI_MiniGame_Beghouled_"+cue for cue in ("Match","Upgrade","Shuffle","CraterRemove","Click")))
    events.update(dict.fromkeys("Play_UI_Danger_Card"+cue for cue in ("Flip","Flip_Back","Slide","Slide_Back")))
    events.update(dict.fromkeys(f"Play_UI_Danger_{key}_Button_{phase}"
                                for key in ("CashOut","Continue","SaveQuit","StartGame") for phase in ("Press","Release")))
    events.update(dict.fromkeys("Play_UI_MiniGame_Card_"+cue for cue in ("Select","Accept_Press","Accept_Release")))
    events.update(dict.fromkeys(f"Play_UI_Map_{badge}_Node_{cue}"
                                for badge in ("Level","Minigame","Gargantuar") for cue in ("Complete","Reveal")))
    events.update(dict.fromkeys("Play_UI_Map_Danger_Reveal_"+suffix for suffix in
                  ("Egypt","Pirate","Cowboy","IceAge","LostCity_Cloud","LostCity_Lightning",
                   "Future","DarkAges","Eighties","Dino","Beach","Modern")))
    events.update(dict.fromkeys("Play_UI_Map_Zomboss_Hologram_"+suffix for suffix in
                  ("On","Off","Laughing","Idle_Indiv_Glitch_Short","Idle_Indiv_Glitch_Med","BrushTeeth")))
    events["Play_UI_Map_Screen_Dissolve"]=None
    events.update(dict.fromkeys(("Play_UI_Map_Minigame_Endless_Unlock","Play_UI_Map_Select_Level",
                                  "Play_UI_Game_Reward_Key_World_PickUp","Play_UI_Map_Key_World_Unlock",
                                  "Play_Amb_Tutorial_Garden_BG_LP","Play_PVZ_Pirate_BG_WaterBubble_LP_02","Play_WildWest_Wind")))
    events.update(dict.fromkeys(("Play_UI_Game_Reward_MysteryGiftBox_Open","Play_UI_Map_Reward_Current_Inventory",
            "Play_UI_Game_Mower_Appear_Single","Play_UI_Reward_Pinata_Collect_Press","Play_UI_Reward_Pinata_Collect_Release",
            "Play_UI_Reward_SeedPacket_Present","Play_UI_Reward_SeedPacket_Collect",
            "Play_UI_Reward_Coins_Present","Play_UI_Reward_Coins_Collect")))
    # Collectable actions are independent of the later prize presentation.
    # Starprize has no Play action. The retired bacon purchase target is absent.
    items = ManifestReader(bundle.file("Packages",r"PACKAGES\COLLECTABLETYPES.RTON")).read()
    for item in items["objects"]:
        for field in ("SpawnSound","GroundSound","CollectSound"):
            cue = item["objdata"].get(field)
            if cue and cue not in ("Play_UI_Game_Reward_StarprizePickUp","Play_UI_PowerUp_Purchase_Bacon"):
                events[cue]=None
    events.update(dict.fromkeys(("Play_Chomp","Play_Chomp_Soft","Play_CamelPanel_AttackPlant",
                                  "Play_Zomb_Future_Protector_Eat")))
    events.update(dict.fromkeys(("Play_RaZombie_WandActivate","Play_RaZombie_SunSuck","Play_RaZombie_Death",
                                 "Play_Zomb_Egypt_Pharaoh_Impact_Hit","Play_Zomb_Egypt_Pharaoh_Impact_Break",
                                 "Play_Zomb_Egypt_TombRaiser_Grave_Rise","Play_Zomb_Egypt_Explorer_Mvmt_Burn")))
    events["Play_Plant_NightShade_Impact"]=None
    events["Play_UI_Game_Mower_IceAge_TurnOn"]=None
    # Native zombie actions and the lowercase playsample cues on pirate
    # birds and the Beach Gargantuar are outside the main sample scan.
    events.update(dict.fromkeys((
        "Play_Zomb_Beach_Gargantuar_Mvmt_Walk","Play_Imp_Vox","Play_limbs_pop","Play_Zomb_Global_Nitro_Mvmt_Glow",
        "Play_TombRaiser_Puke","Play_TombRaiser_Throw","Play_CamelPanel_Break",
        "Play_BarrelHit","Play_BarrelBreak","Play_Swashbucklers_Swing","Play_Bird_Explo",
        "Play_Captain_Parrot","Play_Parrot_WingFlap","Play_Seagull_Wingflap",
        "Play_Seagull_DeathSquawk_VO","Play_Pelican_DeathSquawk_VO",
        "Play_Seagull_VO_Wingflap","Play_Pelican_VO_Wingflap")))
    for era in ("Egypt","Pirate"):
        # Early PAMs also use a lowercase playsample command for footsteps and swings.
        for cue in ("Idle","Walk","Attack_Swing"):
            events[f"Play_Zomb_{era}_Gargantuar_Mvmt_{cue}"]=None
    events.update(dict.fromkeys((
        "Play_UI_Game_Mower_Modern_TurnOn","Play_Plant_NightShade_Fire",
        "Play_Zomb_Modern_Newspaper_Paper_Impact","Play_Zomb_Modern_Newspaper_Speedup_Start","Play_Zomb_Tutorial_Gargantuar_Mvmt_Idle",
        "Play_Amb_Beach_Tide_Decrease","Play_Amb_Beach_Tide_Increase",
        "Play_UI_Game_Mower_Beach_TurnOn","Play_UI_Game_Shovel_Dig_Water","Play_Plant_Water","Play_Zombie_Splash",
        "Play_Zomb_Beach_Fisher_Hook_Impact","Play_Zomb_Beach_Snorkel_Change_Lanes",
        "Play_Plant_Banana_Attack_Activate","Play_Plant_Banana_Attack_Disarm","Play_Plant_BowlingBulb_Impact",
        "Play_Plant_BowlingBulb_Attack_Fire_Minigame","Play_Plant_BowlingBulb_Plantfood_Fire_Minigame",
        "Play_UI_Game_Mower_Dino_TurnOn","Play_Grapeshot","Play_Plant_GrapeShot_Riccochet",
        "Play_UI_Game_Mower_Eighties_TurnOn","Play_Zomb_Eighties_8Bit_Chomp","Play_Zomb_Eighties_8Bit_Spawn",
        "Play_Zomb_Eighties_Zomboss_Stun_Start","Play_Zomb_Eighties_Zomboss_Stun_End",
        "Play_Zomb_Egypt_Gargantuar_Mvmt_Idle","Play_Zomb_Global_Basic_Mvmt_Fall",
        "Play_Plant_ThymeWarp_Attack_End","Play_Plant_Cactus_Impact","Play_Plant_PhatBeet_Zombie_Impact",
        "Play_Plant_Garlic_Bite_Move_Zombie","Play_Plant_Garlic_Bite_Move_Zombie_Down","Play_Plant_Garlic_Bite_Move_Zombie_Up",
        "Play_Plant_Garlic_Breath_Move_Zombie","Play_Plant_Garlic_Breath_Move_Zombie_Down","Play_Plant_Garlic_Breath_Move_Zombie_Up",
        "Play_UI_Game_Mower_DarkAges_TurnOn","Play_GraveBusterChomp","Play_Plant_Potato_Nitro","Play_Gravestone_rumble","Play_UI_Grave_Spawn",
        "Play_Zomb_DarkAges_Zomboss_FS","Play_Zomb_DarkAges_Jester_Spinup","Play_Zomb_DarkAges_Jester_Spindown",
        "Play_Zomb_Global_Gargantuar_Mvmt_Shock","Play_Zomb_Global_Gargantuar_Mvmt_Death_Ash",
        "Play_Plant_EvilShroom_Speed","Play_Plant_EvilShroom_Toughness",
        "Play_Plant_Potion_Crushed_Glass_Any","Play_Plant_Potion_Crushed_Glass",
        "Play_Plant_DarkAges_HypnoShroom_Transform","Play_Plant_DarkAges_HypnoShroom_Transform_PlantFood",
        "Play_Plant_DarkAges_Peanut_PF_Attack","Play_Plant_DarkAges_MagnetShroom_Attract",
        "Play_Plant_DarkAges_MagnetShroom_Throw","Play_Plant_DarkAges_SunBean_Disintegrate","Play_Plant_DarkAges_SunBean_Transform",
        "Play_LaserBean_Fire","Play_LaserBean_Food","Play_Plant_Blover_Attack","Play_Plant_EMPeach_Attack",
        "Play_Plant_InfiNut_Spawn","Play_Plant_InfiNut_Nitro","Play_Plant_StarFruit_Attack",
        "Play_Plant_Power_Plant_Spawn","Play_Plant_Future_Citron_PF_Impact_Flick",
        "Play_UI_Game_Mower_Future_TurnOn","Play_Zomb_Future_SunBomb_Attack_Explo","Play_Zomb_Future_SunBomb_Defuse",
        "Play_Zomb_Future_Disco_Intro","Play_Zomb_Future_Football_Mvmt_Fling","Play_Zomb_Future_Gargantuar_Mvmt_Attack_DeathRay_End",
        "Play_Zomb_Future_Protector_Walk_Start","Play_Zomb_Future_Zomboss_Attack_Projectile_Impact","Play_Zomb_Future_Zomboss_Attack_Projectile_NoDamage",
        "Play_Zomb_Future_Cone_Mvmt_Activate","Play_Zomb_Future_Cone_Mvmt_Deactivate","Play_Zomb_Future_Cone_Mvmt_Death",
        "Play_Zomb_Future_Disco_Mvmt_Activate","Play_Zomb_Future_Disco_Mvmt_Chew","Play_Zomb_Future_Disco_Mvmt_Deactivate",
        "Play_Zomb_Future_Football_Mvmt_Activate","Play_Zomb_Future_Football_Mvmt_Attack","Play_Zomb_Future_Football_Mvmt_Deactivate","Play_Zomb_Future_Football_Mvmt_Death",
        "Play_Zomb_Future_Gargantuar_Mvmt_Death","Play_Zomb_Future_Jetpack_Mvmt_Death","Play_Zomb_Future_Mech_Impact_Cone",
        "Play_Zomb_Future_Protector_Activate","Play_Zomb_Future_Protector_Deactivate","Play_Zomb_Future_Protector_Die","Play_Zomb_Future_Protector_Shield_Start",
        "Play_UI_Game_Mower_LostCity_TurnOn","Play_LostCity_Trap_TriggerPlate",
        "Play_LostCity_Trap_Boulder_Start","Play_LostCity_Trap_Boulder_Rolling_Bounce",
        "Play_LostCity_Trap_Flame_Start","Play_LostCity_Trap_Flame_Stop",
        "Play_Zomb_LostCity_CrystalSkull_PowerSuck","Play_Zomb_LostCity_Jane_Impact_Bounce",
        "Play_Plant_RedStinger_Impact","Play_Plant_Akee_Impact","Play_Plant_LavaGuava_Attack_Stop",
        "Play_Plant_DarkAges_PuffShroom_Impact","Play_Splat","Play_Plant_MagGrass_Nitro","Play_Plant_CabbagePult_Nitro",
        "Play_Plant_KernelPult_Nitro","Play_Plant_Sunflower_Nitro","Play_Plant_CabbagePult_Impact_Nitro",
        "Play_Zomb_Egypt_Zomboss_Attack_Rush",
        "Play_Zomb_Pirate_Zomboss_Attack_Rush",
        "Play_Zomb_Future_Zomboss_Attack_Projectile_Impact_Whistle",
        "Play_Zomb_Egypt_Zomboss_Attack_Projectile_Impact_Whistle",
        "Play_Zomb_WildWest_Zomboss_Attack_Projectile_Impact_Whistle",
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
        "Play_PVZ_CoconutCannon_PF_Impact",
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
        "Play_UI_LOD_Zombie_Pinata_Break_Basic","Play_UI_LOD_Zombie_Pinata_Drop","Play_PrizePickup",
        "Play_IcebergLettuce_Freeze","Play_IcebergLettuce_Freeze_PF","Play_SnapDragon",
        "Play_Plant_SnapDragon_Nitro_Start","Play_Plant_SnapDragon_Nitro_Flap","Play_Plant_SnapDragon_Nitro_Fire",
        "Play_UI_Game_Conveyor_Arrive","Play_ConveyorBelt_LP",
        "Play_Plant_Bloomerang_Nitro","Play_Plant_Bloomerange_Nitro_LP_End","Play_Plant_Potato_Nitro_End",
        "Play_Plant_BonkChoy_Nitro","Play_Plant_BonkChoy_Impact_Nitro","Play_Plant_BonkChoy_Impact_Final",
        "Play_Peashooter_Food","Play_Repeater_Cannon_Fire",
        "Play_UI_Game_Sandstorm","Play_UI_Game_Icestorm",
        "Play_Zomb_Egypt_Sandstorm_Start","Play_Zomb_Egypt_Sandstorm_End",
        "Play_Zomb_IceAge_IceStorm_Start","Play_Zomb_IceAge_IceStorm_End",
        "Play_Zomb_IceAge_Zomboss_SlingShot_IceImpact",
        "Play_Zomb_Egypt_Grave_Crumble","Play_Zomb_IceAge_Hunter_Impact","Play_WeaselAction",
        "Play_Zomb_Tutorial_Gargantuar_Mvmt_Walk","Play_Zombie_Troglobite_Walk_VO",
        "Play_Plant_PepperPult_Impact","Play_Plant_Guacodile_Impact","Play_FirePeaShooter_Impact",
        "Play_Plant_Spikerock_Nitro","Play_SpikeWeed_PF","Play_Plant_StarFruit_Nitro",
        "Play_Plant_Future_Citron_Impact","Play_Plant_DarkAges_MagnetShroom_Impact_Helmet_Zombie",
    )))
    def number(data,offset):
        return struct.unpack_from("<I",data,offset)[0]
    # Wwise 140 stores a direct parent on sounds and random containers.
    # These containers have one weighted playlist entry per child.
    counts = Counter(number(d,23 if t==2 else 9) for t,d in nodes.values() if t in (2,5,9))
    # A few sources have new media IDs in their local banks. Check the
    # embedded byte count from GLOBAL_DATA before accepting each replacement.
    remap = {118821431:630709286,  # ZOMBIE_EGYPT_RA.BNK, delayed wand voice
             4439675:700444556,  # ZOMBIE_EGYPT_CAMEL.BNK, delayed panel break
             10957206:993878314,  # PLANT_BONKCHOY.BNK, rapid punch
             165023288:961138350,  # Wild West street crowd
             348590378:816463821,483725275:727885672,  # Pea Pod and Tall-nut
             28177536:636495318,761443282:806424275,  # Ice Age slingshot
             130233117:453995610,2936773:335402971,  # Shield arms and Disco activation
             482727569:779486915,833828293:999843973,  # Dragon fireball and Pea-nut Plant Food
             367322524:676483074,33767102:491812387,  # Primal Peashooter and Potato Mine
             37545061:562084461,39949510:424042542,177707913:684390785}  # Stegosaurus
    def layer_children(uid):
        data = nodes[uid][1]
        start = len(data)-5-4*counts[uid]
        if not counts[uid] or number(data,start-4)!=counts[uid]:
            raise ValueError(f"Unexpected layers in {uid}")
        return [number(data,off) for off in range(start,len(data)-5,4)]

    def sources(uid):
        kind,data = nodes[uid]
        if kind==2:
            mid = number(data,5)
            if mid not in clips and mid in remap:
                mid = remap[mid]
                if len(clips[mid])!=number(data,9):
                    raise ValueError(f"Unexpected WEM size for {mid}")
            yield mid
        elif kind==6:
            # The default pitch switch in these banks points to one playlist.
            # Zomboss trophy drop and pickup use identical media on the
            # Egypt and Future branches. Empty world branches stay silent.
            switch = {299582348:0x478f1bc6,209426280:0x478f1bc6,
                      832427775:0xde1edfdf,407752587:0x993302bf,51846572:0x993302bf,579457876:0x993302bf,
                      424729830:0x993302bf}.get(uid,0x9c0421e7)  # Troglobite, Grave Buster, Kernel-pult, Snapdragon
            if uid==590517504:
                return  # Primal Peashooter's secondary pitch switch has no default layer.
            branch = data.index(struct.pack("<II",switch,1))
            yield from sources(number(data,branch+8))
        elif kind==9:
            # Layer containers in the frost and projectile effects.
            for child in layer_children(uid):
                yield from sources(child)
        elif kind==5:
            if not counts[uid] and data.endswith(bytes(6)):
                return  # Empty take. Hypno-shroom has a second Play action.
            start = len(data)-8*counts[uid]
            if not counts[uid] or struct.unpack_from("<H",data,start-2)[0]!=counts[uid]:
                raise ValueError(f"Unexpected playlist in {uid}")
            for off in range(start,len(data),8):
                yield from sources(number(data,off))

    # The native zombie voice and wing loops also include nested playlists
    # and transitions. The game schedules each call, so take a single sample
    # per trigger and retain the bank's no-repeat count.
    zombie_pools = {741713266,976759783,166814514,768131024,579701520,
                    644184798,244947646,779443388,140539046}

    def variants(target, projectile=False):
        # CAkRanSeqCntr v140. Keep one-shot, equal-weight sound children
        # together. Sequences, transitions and switches have other timing.
        kind,data = nodes[target]
        count = counts[target]
        if kind!=5 or count<2:
            return
        start = len(data)-8*count
        config = start-6-4*count-6
        avoid,transition,shuffle,mode,flags = struct.unpack_from("<H4B",data,config)
        if target not in zombie_pools:
            if avoid>8 or transition or (shuffle and not projectile) or mode or flags not in (2,18):
                return
            playlist = list(struct.iter_unpack("<II",data[start:]))
            if len({weight for _,weight in playlist})!=1 or any(nodes[k][0]!=2 for k,_ in playlist):
                return
        takes = list(sources(target))
        if all(mid in clips for mid in takes):
            return min(avoid,len(takes)-1),takes

    # Play_UI_Game_Intro_Cam_Pan posts six delayed actions to this world
    # switch. Ice Age, Eighties, Modern and Beach's second layer use the
    # same five takes as the tutorial. Keep one pool for those recordings.
    street = nodes[314092591][1]
    for world,switch in (("basic",0xe04a24a3),("cowboy",0x82ec9fb4),("pirate",0xada3877a),
                         ("egypt",0x478f1bc6),("future",0xe38de978),("dark",0x093fb92d),
                         ("beach",0xf2e8a45a),("lostcity",0x3009eef6),("dino",0x8eded4ed)):
        off = street.index(struct.pack("<II",switch,2 if world=="beach" else 1))
        takes = list(sources(number(street,off+8)))
        if len(takes)<5:
            raise ValueError(f"Missing {world} street recordings")
        for i,mid in enumerate(takes):
            yield "street"+world+(f"@4_{i}" if i else ""),[mid]

    # Eighties trigger actions (0x1d02) fire MIDI notes, not recorded WEMs.
    # Follow the music tracks' MIDI targets to their sample containers.
    for name,uid in (("jamMC",701682762),("jamPunk",151714051),("jamSparkle",739300188)):
        yield name,list(sources(uid))
    for name in events:
        if name in ("Play_Plant_BowlingBulb_PlantFood_End",
                    "Play_Zomb_Eighties_Zombadu_Jam_Sparkle","Play_Zomb_Eighties_Zombadu_Jam_Sparkle_End",
                    "Play_Zomb_Eighties_Zombadu_Die","Play_Zomb_Eighties_MC_Idle_Jam_01","Play_Zomb_Eighties_MC_Idle_Jam_02",
                    "Play_Zomb_Eighties_MC_Walk_Jam","Play_Zomb_Eighties_Punk_Idle_Jam","Play_Plant_PhatBeet_Attack_Impact"):
            continue  # Trigger and stop events without a Play action.
        if name in ("Play_Zomb_Modern_Allstar_Die_VO","Play_Zomb_Modern_Superfan_Imp_Die_VO",
                    "Play_Plant_LilyPad_PlantFood","Play_Plant_Thistle_PlantFood_End",
                    "Play_Zomb_Future_Football_Mvmt_Foley_Servo_01","Play_Zomb_Future_Disco_Mvmt_Summon",
                    "Play_Zomb_DarkAges_Jester_Die_VO","Play_Zomb_DarkAges_King_Intro_Imp","Play_Zomb_DarkAges_Wizard_Die_VO",
                    "Play_Plant_DarkAges_SunBean_Disintegrate","Play_Zomb_Eighties_Breakdancer_Kick_Impact",
                    "Play_Plant_ElectricBlueberry_Attack_Thunder","Play_Plant_ElectricBlueberry_PlantFood_Thunder"):
            continue  # The only action points at an empty playlist.
        # The PAM's older Death_Exit_VO action has a dangling target. The
        # game posts this replacement, which names the same exit voice pool.
        if name in ("Play_Zomb_Modern_Allstar_Kick_Start",  # Missing target 416227636.
                    "Play_Zomb_Dino_Stegosaurus_Exit_Tail_Charmed","Play_Zomb_Dino_Stegosaurus_Tail_Flipped_Impact",
                    "Play_Zomb_Eighties_MC_Idle_Jam_VO",
                    "Zomb_Pirate_Zomboss_Intro_Lift","Play_Zomb_IceAge_Zomboss_Glacier_Trunk_Extend_06",
                    "Play_Plant_PepperPult_PlantFood_Start","Play_Plant_DarkAges_FumeShroom_Water",
                    "Play_Plant_DarkAges_MagnetShroom_Water","Play_Plant_DarkAges_PuffShroom_PF_Water",
                    "Play_Plant_DarkAges_HypnoShroom_Water","Play_Plant_DarkAges_Peanut_Water",
                    "Play_Plant_DarkAges_SunShroom_Water"):  # No event in 13.6.3.
            continue
        # ZOMBIEACTIONS names three projectile whistles. The West name is
        # stale. All three bank actions use container 295403185, WEM 296766919.
        # The PAM omits Jam_ from the Breakdancer death cue and Teeth_ from
        # both Sharktronic fin cues (distinct one-shots after Die_Teeth).
        event = {"Play_Zomb_Eighties_Breakdancer_Die":"Play_Zomb_Eighties_Breakdancer_Jam_Die",
                 "Play_Zomb_Beach_Zomboss_Die_Fin_Twang":"Play_Zomb_Beach_Zomboss_Die_Teeth_Fin_Twang",
                 "Play_Zomb_Beach_Zomboss_Die_Fin_Splash":"Play_Zomb_Beach_Zomboss_Die_Teeth_Fin_Splash",
                 "Play_Zomb_WildWest_Zomboss_Attack_Projectile_Impact_Whistle":
                 "Play_Zomb_Egypt_Zomboss_Attack_Projectile_Impact_Whistle",
                 "Play_Zomboss_Global_Death_Exit_VO":"Play_Zomboss_Global_Exit_VO",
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
        # Combine Play actions with their independent delays (property 15).
        # The mower's second action is the shared runtime speed switch.
        if name in ("Play_Zomb_Egypt_Sandstorm_Start","Play_Zomb_IceAge_IceStorm_Start"):
            # Both events use the same three-part sequence, with one unused child.
            # Queue the intro ahead of the wind. The End event stops it and plays the tail.
            sequence=nodes[number(actions[0],2)][1]
            intro,wind,tail=struct.unpack_from("<I4xI4xI4x",sequence,len(sequence)-24)
            assert (intro,wind,tail)==(612174216,1015887563,189449168)
            yield name+"Intro",[next(sources(intro))]
            yield name,[next(sources(wind))]
            continue
        if name=="Play_VO_TimeMachine_Arrive":
            actions=actions[:3]  # Arrival one-shots only. The last three actions loop until Away.
        if name=="Play_UI_Game_Mower_Beach_TurnOn":
            actions=actions[:2]
        if name not in ("Play_Zomb_Zomboss_Dino_Stun_Start","Play_Zomb_Zomboss_Dino_Stun_Stop",
                        "Play_Zomb_Future_Disco_Intro"):
            layers,children = [],[]
            for a in actions:
                if a[:2]!=b"\x03\x04":
                    continue
                target=number(a,2)
                # Looping actions are started and stopped by Sound::play.
                # 314092591 and 1003848755 depend on runtime switches.
                if target in (520898039,1041419235,571481099,188394040,203419891,485415279,
                              423089585,729024966,314092591,1003848755):
                    continue
                delay = number(a,8+a[7]) if a[7] and a[8]==15 else 0
                # Delay the Sharktronic Sub loop only on initial startup.
                if target==727339199:
                    delay=0
                # Type 9 children play together. Append siblings after the
                # top-level actions to preserve existing layer indices.
                parts = layer_children(target) if nodes[target][0]==9 else [target]
                for j,uid in enumerate(parts):
                    # Simultaneous Shadow-shroom sprays draw independent takes.
                    mid = next((m for m in sources(uid) if m in clips and
                                (uid!=137028456 or all(m!=other for other,_,_ in layers))),None)
                    if mid is not None:
                        (children if j else layers).append((mid,delay,uid))
            layers.extend(children)
            if not layers and name=="Play_Plant_PrimalPotatoMine_Attack_Explode":
                # Source 78473496 isn't packed. Use Play_Potato_Mine from this plant's bank.
                yield name,[125304402]
                continue
            if layers:
                for i,(mid,delay,uid) in enumerate(layers):
                    key=name+(f"+{i}" if i else "")
                    yield key,[(mid,delay)]
                    if len(layers)==1 and name in projectile_pools:
                        # The pitch switch wraps a single playlist, even when
                        # a second Play action points to an empty container.
                        switch = nodes[uid][1]
                        uid = number(switch,switch.index(struct.pack("<II",0x9c0421e7,1))+8)
                        if nodes[uid][0]==5 and counts[uid]==1:
                            uid = number(nodes[uid][1],len(nodes[uid][1])-8)
                    # The staff has three delayed vocal takes and a silent child.
                    if name=="Play_RaZombie_WandActivate" and i==1:
                        avoid,takes=2,list(sources(uid))
                    elif name=="Play_RaZombie_SunSuck" or name=="Play_Zomb_Egypt_Pharaoh_Impact_Hit" and i:
                        avoid,takes=0,list(sources(uid))
                    else:
                        pool=variants(uid,name in projectile_pools or name=="Play_Zomb_Egypt_Pharaoh_Impact_Hit")
                        if not pool or pool[1][0]!=mid or uid==137028456:
                            continue
                        avoid,takes=pool
                    for idx,mid in enumerate(takes[1:],1):
                        yield f"{key}@{avoid}_{idx}",[(mid,delay)]
                continue
        # Only Play actions. Intro_Burst_Out's first source is absent from
        # the release, so continue to the next authored action in that event.
        takes = (mid for a in actions if a[:2]==b"\x03\x04"
                 for mid in sources(number(a,2)) if mid in clips)
        mid = next(takes,None)
        if mid is None:
            raise ValueError(f"Missing audio for {event}")
        yield name,[mid]


def trim_segment(nodes, track, path):
    """Join the intro and loop on Wwise segment cues, excluding pre/post-roll."""
    kind,data = nodes[track]
    # A track with a gain override has five extra bytes after its parent.
    parent,segment = next(nodes[uid] for pos in (-28,-33)
                          if (uid:=struct.unpack_from("<I",data,pos)[0]) in nodes and nodes[uid][0]==10)
    if kind!=11 or parent!=10:
        raise ValueError(f"Unexpected music layout for {track}")
    sources = struct.unpack_from("<I",data,1)[0]
    origin = struct.unpack_from("<d",data,21+14*sources)[0]
    with wave.open(str(path),"rb") as src:
        def frame(marker):
            offset = segment.index(struct.pack("<I",marker))
            ms = struct.unpack_from("<d",segment,offset+4)[0]-origin
            return round(ms*src.getframerate()/1000)
        start,end = frame(0x0298df12),frame(0x5bbbd648)
        # These entries start after the warning.
        lead = max(0,-start)
        # Egypt's pregame clip ends one sample before its fractional exit.
        if end==src.getnframes()+1:
            end-=1
        if not 0<=start+lead<end<=src.getnframes():
            raise ValueError(f"Invalid music cues for {track}")
        params = src.getparams()
        src.setpos(start+lead)
        pcm = bytes(lead*params.nchannels*params.sampwidth)+src.readframes(end-start-lead)
        if track==279334154:
            # This entire segment consists of the nine warning taps.
            # modern_media.h mixes those on the same clock as the second intro.
            pcm = bytes(len(pcm))
    with wave.open(str(path),"wb") as dst:
        dst.setparams(params)
        dst.writeframes(pcm)


def minigame_music(bundle):
    # The level's MusicType alone does not opt in. Disabled worlds use
    # MainPath even if the Wwise switch table contains a MiniGame entry.
    raw = bundle.file("Packages", r"PACKAGES\PROPERTYSHEETS.RTON")
    props = next(o["objdata"] for o in ManifestReader(raw).read()["objects"]
                 if o.get("objclass")=="MiniGameMusicEnableList")
    keys = set()
    for world,suffix in zip(props["EnabledMiniGameWorlds"],props["EnabledMiniGameSuffixes"],strict=True):
        for mode in ("MiniGame_A","MiniGame_B"):
            key = world+mode
            if "Music_"+mode+"_"+suffix not in bundle.packets or key not in OBJECTS or key+"Win" not in OBJECTS:
                raise ValueError(f"Incomplete minigame music for {world} ({suffix})")
            keys.update((key,key+"Win"))
    return keys


def audio(obb, target, decoder):
    target.mkdir(parents=True,exist_ok=True)
    bundle = ResourceBundle(obb)
    nodes = routes(SimpleNamespace(bundle=bundle),raw=True)
    clips = {}
    # MAP_WORLD_SFX and several smaller banks have no Audio prefix.
    for group in bundle.packets:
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
    enabled = minigame_music(bundle)
    cues = {key:[resolve(x) for x in (v if isinstance(v,list) else [v])] for key,v in OBJECTS.items()
            if "MiniGame_" not in key or key in enabled}
    cues.update(battle_events(bundle,nodes,clips))
    cues.update(sun=[24457040,161661594,22603879,224518217],
                pirateGroan=[9764520,113006020,124849743,222545655,319934637])
    jobs = []
    for key,media_ids in cues.items():
        for idx,mid in enumerate(media_ids):
            mid,delay = mid if isinstance(mid,tuple) else (mid,0)
            name = f"{key}{idx}" if len(media_ids)>1 else key
            jobs.append((key,name,mid,delay))
    # The bundled decoder accepts multiple input paths. Batch short numeric
    # names to avoid Windows command-line limits and repeated process startup.
    manifest = []
    with TemporaryDirectory(dir=target) as tmp:
        for offset in range(0,len(jobs),64):
            batch = jobs[offset:offset+64]
            inputs = [str(i)+".wem" for i in range(len(batch))]
            for src,(_,_,mid,_) in zip(inputs,batch):
                (Path(tmp)/src).write_bytes(clips[mid])
            subprocess.run([str(decoder.resolve()),"-i",*inputs],cwd=tmp,check=True,stdout=subprocess.DEVNULL)
            for src,job in zip(inputs,batch):
                key,name,mid,delay=job
                dst = target/(name+".wav")
                (Path(tmp)/(src+".wav")).replace(dst)
                finish_cue(nodes,key,dst,delay)
                with wave.open(str(dst),"rb") as wav:
                    if wav.getsampwidth()!=2 or wav.getnframes()<=0:
                        raise ValueError(name+" has no PCM")
                    manifest.append(f"{name}\t{mid}\t{wav.getnframes()}\t{wav.getframerate()}")
    (target/"audio.tsv").write_text("\n".join(manifest)+"\n")
    print(f"Verified {len(manifest)} Wwise recordings.",flush=True)


def finish_cue(nodes,key,dst,delay):
    track = OBJECTS.get(key)
    # Trim loops and their intros to the paired markers. Preserve the
    # release tails of one-shot reward and defeat cues.
    if isinstance(track,int) and nodes[track][0]==11 and not key.endswith("Prize") and (
            key.startswith(("dino","beach","modern")) or
            not key.endswith(("Win","Loss"))):
        trim_segment(nodes,OBJECTS[key],dst)
    if delay:
        with wave.open(str(dst),"rb") as wav:
            params = wav.getparams()
            pcm = wav.readframes(params.nframes)
        with wave.open(str(dst),"wb") as wav:
            wav.setparams(params)
            wav.writeframes(bytes(round(delay*params.framerate/1000)*params.nchannels*params.sampwidth)+pcm)


if __name__ == "__main__":
    audio(*map(Path,sys.argv[1:]))
