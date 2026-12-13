"""Build local listening copies and an index from the supplied 1.6.2 soundbanks."""
import argparse
import csv
import struct
import subprocess
import tempfile
import wave
from pathlib import Path

from import_assets import ResourceBundle, u32
from soundbank import media


def music_sources(global_bank):
    """Read the source table of every Wwise MusicTrack in this bank revision."""
    pos = global_bank.index(b"HIRC") + 8
    count = u32(global_bank, pos)
    pos += 4
    for _ in range(count):
        kind, length, _ = struct.unpack_from("<BII", global_bank, pos)
        data = global_bank[pos+9:pos+5+length]
        pos += 5 + length
        if kind != 11:
            continue
        offset = 4
        for _ in range(u32(data, 0)):
            _, mode, identifier = struct.unpack_from("<III", data, offset)
            if mode not in (0, 1, 2):
                raise ValueError("Unsupported music source format")
            yield identifier
            offset += 17 if mode == 1 else 25


def collect(bundle):
    global_bank = bytes(bundle.file("WiseAlwaysLoaded", r"SOUNDBANKS\GLOBAL_DATA.BNK"))
    sources = set(music_sources(global_bank))
    # MainTheme uses a regular Sound node. Include short musical bank cues
    # even if they were dispatched outside a Wwise music segment.
    selected = sources | {1033108304}
    embedded, banks = {}, {}
    for group in bundle.packets:
        for key in bundle.entries(group):
            if not key.endswith(".BNK") or not ("MUSIC" in key or "UI_ALWAYS_LOADED" in key):
                continue
            blob = bytes(bundle.file(group, key))
            if b"DIDX" not in blob:
                continue
            for mid, content in media(blob).items():
                if "MUSIC" in key:
                    selected.add(mid)
                if mid in selected:
                    banks.setdefault(mid, []).append(key.split("\\")[-1][:-4])
                    if len(content) > len(embedded.get(mid, b"")):
                        embedded[mid] = content
    streams = bundle.entries("StreamingWave")
    for mid in sorted(selected):
        stream = f"STREAMINGWAVES\\{mid}.WEM"
        data = bundle.file("StreamingWave", stream) if stream in streams else embedded[mid]
        yield mid, banks.get(mid, []), mid in sources, data


SECTIONS = ("Opening and menu", "Tutorial", "Ancient Egypt", "Pirate Seas",
            "Wild West", "Future", "Map and other cues")
# Descriptive labels for known events. Keep bank and source IDs in the
# index because segments generally do not have song titles in the OBB.
LABELS = {
    1033108304: (0, "Main theme"), 138282741: (0, "Opening"),
    103090764: (1, "Tutorial lawn"), 630004059: (1, "Tutorial defeat"),
    1052378955: (1, "Tutorial prize"), 322150920: (1, "Reward screen"),
    80296404: (1, "Dave and Penny"), 50222692: (1, "Time tunnel"),
    731514467: (2, "Choose your plants"), 285768799: (2, "Egypt lawn"),
    136220636: (2, "Egypt huge wave"), 242100292: (2, "Egypt victory"),
    980233079: (2, "Egypt prize"), 571614163: (4, "Wild West prize"),
    1069598695: (6, "Space map"), 48184945: (6, "Shared ending cue"),
}


# Keep the numbering of existing local playlists when adding switch names.
SEGMENTS = {
    167426931: (2, "Egypt final wave - Part 1"), 561453432: (2, "Egypt final wave - Part 2"),
    994741144: (2, "Egypt huge wave - Part 2"), 245444516: (2, "Choose your plants - Intro"),
    275095742: (6, "Egypt defeat"),
}

def title(mid, banks):
    if mid in LABELS:
        return LABELS[mid]
    if mid in SEGMENTS:
        return SEGMENTS[mid]
    for prefix, section in (("EGYPT_", 2), ("PIRATE_", 3), ("WILDWEST_", 4), ("FUTURE_", 5)):
        if banks and all(b.startswith(prefix) for b in banks):
            name = SECTIONS[section]
            if all("MINIGAME" in b for b in banks):
                name += " - Minigame " + banks[0][-1]
            return section, name + f" - {mid}"
    return 6, f"Music - {mid}"


def export(bundle, decoder, target):
    target.mkdir(parents=True, exist_ok=True)
    rows = []
    with tempfile.TemporaryDirectory(dir=target) as temp:
        for mid, banks, track, data in collect(bundle):
            src, dest = (Path(temp)/f"{mid}.{ext}" for ext in ("wem", "wav"))
            src.write_bytes(data)
            subprocess.run([str(decoder), "-i", "-o", str(dest), str(src)],
                           check=True, stdout=subprocess.DEVNULL)
            with wave.open(str(dest), "rb") as wav:
                frames = wav.getnframes()
                if wav.getsampwidth() != 2 or not frames or len(wav.readframes(frames)) != 2*wav.getnchannels()*frames:
                    raise ValueError(f"Incomplete PCM recording {mid}")
                length = frames/wav.getframerate()
            section, label = title(mid, banks)
            rank = list(LABELS).index(mid) if mid in LABELS else 100
            rows.append((section, rank, -length, mid, label, "|".join(banks), track, dest))
        playlists = {"Soundtrack": ["#EXTM3U"], "Main themes": ["#EXTM3U"]}
        with (target/"Track index.csv").open("w", encoding="utf-8-sig", newline="") as file:
            index = csv.writer(file)
            index.writerow(["Number", "Title", "Seconds", "Media ID", "Banks", "MusicTrack", "File"])
            for n, (section, _, neg, mid, label, banks, track, dest) in enumerate(sorted(rows), 1):
                name = f"{section+1:02} {SECTIONS[section]}/{n:02} {label}.wav"
                (target/name).parent.mkdir(exist_ok=True)
                dest.replace(target/name)
                index.writerow([n, label, round(-neg, 3), mid, banks or "StreamingWave", track, name])
                for key, items in playlists.items():
                    if key == "Soundtrack" or -neg >= 12 or mid == 1033108304:
                        items.extend([f"#EXTINF:{round(-neg)},{label}", name])
        for key, items in playlists.items():
            (target/(key+".m3u8")).write_text("\n".join(items)+"\n", encoding="utf-8")
    print(f"{len(rows)} recordings, {sum(r[6] for r in rows)} unique MusicTrack sources, "
          f"{-sum(r[2] for r in rows):.1f} seconds")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("obb", "decoder", "output"):
        parser.add_argument(arg, type=Path)
    args = parser.parse_args()
    export(ResourceBundle(args.obb), args.decoder, args.output)
