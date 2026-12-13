"""Bake selected Wwise media from the supplied expansion into native PCM."""
import struct
import subprocess
import wave


def media(bank):
    chunks = {}
    offset = 0
    while offset + 8 <= len(bank):
        tag, length = struct.unpack_from("<4sI", bank, offset)
        chunks[tag] = bank[offset+8:offset+8+length]
        offset += length+8
    return {identifier: chunks[b"DATA"][pos:pos+size] for identifier,pos,size
            in struct.iter_unpack("<III", chunks[b"DIDX"])}


def import_audio(bundle, decoder, target, embed, definitions):
    # A streamed WEM supersedes the short prefetch embedded under the same ID.
    # Event media references are from GLOBAL_DATA.BNK in the supplied version.
    banks = [
        ("StartupMusic","MUSIC_STARTUP",[("openingTheme",138282741)]),
        # The streamed songs are not necessarily prefetched in a DIDX table.
        # GLOBAL_DATA's Play_MainTheme, Play_Scream, Play_PrizePickup (Tutorial,
        # Egypt) and the Egypt ambient switch point directly at StreamingWave.
        ("WiseAlwaysLoaded","UI_ALWAYS_LOADED",[
            ("titleTheme",1033108304),("lossScream",836484023),
            ("prizeTheme",1052378955),("egyptPrize",980233079),("desertWind",190411033),
            ("tunnelMusic",50222692),("tunnelSound",875932178),
            ("chooserIn",409435461),("chooserOut",685022024)]),
        ("Music_MainPath_Tutorial","TUTORIAL_MUSIC",[("terminalSting",48184945),
            ("rewardTheme",630004059),("tutorialTheme",103090764)]),
        ("Music_MainPath_Egypt","EGYPT_MUSIC",[("egyptMain",285768799),("egyptVictory",242100292)]),
        ("ZombieEgyptRaAudio","ZOMBIE_EGYPT_RA",[("raSuck1",468971433),("raSuck2",919547925)]),
        ("AudioCrazyDave","CRAZY_DAVE",[("daveEnter",117907410),("tacoChomp",997022157)]),
        ("PlantPotatomineAudio","PLANT_POTATOMINE",[("mineSound",332891215)]),
        ("PlantTorchwoodAudio","PLANT_TORCHWOOD",[("fireSound",560360710)]),
        ("PlantIceburgAudio","PLANT_ICEBERGLETTUCE",[("iceSound",459723641)]),
        ("PlantBloomerangAudio","PLANT_BLOOMERANG",[("toss1",322057773),("toss2",245914874)]),
        ("PlantBonkchoyAudio","PLANT_BONKCHOY",[("punchSound",663185243)]),
        ("PlantPeashooterAudio","PLANT_PEASHOOTER",[("peaSound",99899680),("peaSound2",252041308)]),
        ("AudioCommon","GENERAL_ZOMBIE_INGAMESFX",[
            ("limbSound",691809934),
            ("splat1",10298189),("splat2",338354040),("splat3",732262794),
            ("chewSound",397423961),("chomp1",499719994),("chomp2",634196928),
            ("coneHit1",893814902),("coneHit2",312141877),
            ("bucketHit1",774843599),("bucketHit2",1018862050)]),
        ("AudioTutorial","TUTORIAL_ZOMBIE_AMB_WORLD",[
            ("gardenAmbience",119108232),("mowerSound",330678641)]),
        ("WiseAlwaysLoaded","UI_ALWAYS_LOADED",[
            ("logoSound",497098571),
            ("coinFalls",272585066),("coinReward",713264904),("newMower",119850769),
            ("panSound",143376756),("playPress",503805726),("playRelease",858372075),
            ("continuePress",131708705),("continueRelease",396744989),("cardTheme",322150920),
            ("digSoil1",363309460),("digSoil2",535184976),("digSoil3",311616132),
            ("plantSound2",758724168),
            ("readySound",493302793),("setSound",355424461),("startPlantSound",511444645),("mineRiseSound",1040217712),
            ("storyTheme",80296404),("prizePickup",983516434),("clickSound",133978223),("digSound",30585199),("plantSound",1023057834),
            ("seedSound",937487166),("coinSound",815590475),("waveSound",1031383799)])]
    # GLOBAL_DATA: Play_Zomb_Switch_Vox_Groan -> LevelStarted -> Tutorial
    # (528455123). The three voices in GENERAL_ZOMBIE_INGAMESFX are Yeti
    # only. The tutorial voices live in StreamingWave, with no DIDX entry.
    # Keep the order stable for the authored volume offsets in Sound.
    effects = {
        "tutorialGroans":("AudioTutorial","TUTORIAL_ZOMBIE_AMB_WORLD",
                          [59862474,71986481,773574381,841670389,314512694]),
        "egyptGroans":("EgyptGroansAudio","GROANS_EGYPT",
                       [129044923,11635746,51049071,48776609,93772591,285388476,94777356,125299455,347865613,559008549]),
        "sunTakes":("WiseAlwaysLoaded","UI_ALWAYS_LOADED",[926351081,161661594,536728158,224518217]),
    }
    for group, (packet, bank, ids) in effects.items():
        banks.append((packet,bank,[(group+str(i), identifier) for i,identifier in enumerate(ids)]))
    # Wwise random containers selected by the nine NARRATIVE_1000450..58 tags.
    # Within a group the game chooses a take each time that line is spoken.
    voice_groups = {
        "daveHello":[873346699], "daveAmazing":[981854830],
        "davePlayful":[174211770,379946761,449391446],
        "daveLong":[587652205,958272282,526063799,25631212,672627735,877985049,137057981,1071381411],
        "daveExcited":[547805272,726613510,769999944,1043683517,730882242,923409018,721034440,317215179,989864688,431952640],
        "daveGeneral":[551486760,110205565,923900510,338945950,1058881421,842174492,130217921],
        "pennyGeneral":[563763649,309305233,461220559,56848506,841676797,947866953,91487008,807408881,740382906],
        "pennyTired":[255974541,108371094,20272805,161186142,472000762],
    }
    for packet, bank, prefix in (("AudioCrazyDave","CRAZY_DAVE","dave"),("AudioTimeMachine","VO_TIMEMACHINE","penny")):
        tracks = [(group+str(i), identifier) for group, ids in voice_groups.items() if group.startswith(prefix)
                  for i, identifier in enumerate(ids)]
        banks.append((packet, bank, tracks))
    symbols = []
    for packet, bank, tracks in banks:
        clips = media(bundle.file(packet,"SOUNDBANKS\\"+bank+".BNK"))
        for name, identifier in tracks:
            if identifier is None:
                identifier, = clips
            streaming = f"STREAMINGWAVES\\{identifier}.WEM"
            data = bundle.file("StreamingWave",streaming) if streaming in bundle.entries("StreamingWave") else clips[identifier]
            source = target / f"{identifier}.wem"
            dest = target / (name+".wav")
            source.write_bytes(data)
            subprocess.run([str(decoder),"-i","-o",str(dest),str(source)],check=True,stdout=subprocess.DEVNULL)
            with wave.open(str(dest),"rb") as audio:
                if audio.getsampwidth()!=2 or audio.getnframes()==0:
                    raise ValueError(f"Invalid PCM for {name}")
                # Keep the complete recording. Scene changes stop playback.
                definitions.append(f"constexpr double {name}Seconds = {audio.getnframes()}.0/{audio.getframerate()};")
            embed(name,dest.name,dest.read_bytes())
            symbols.append(name)
    for group, ids in {**voice_groups, **{k:v[2] for k,v in effects.items()}}.items():
        takes = ", ".join(group+str(i) for i in range(len(ids)))
        definitions.append("constexpr int "+group+"[] = {"+takes+"};")
    definitions.append("constexpr int audioResources[] = {"+", ".join(symbols)+"};")

