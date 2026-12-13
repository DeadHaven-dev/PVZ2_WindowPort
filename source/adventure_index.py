"""Index the verified 13.6.3 NA expansion before any build dependencies are installed."""
import mmap
import re
import struct
import zipfile


DISPLAY_NAMES = {
    "INTRO": "Intro", "TUTORIAL": "Tutorial", "EGYPT": "Ancient Egypt",
    "PIRATE": "Pirate Seas", "COWBOY": "Wild West", "FUTURE": "Far Future",
    "DARK": "Dark Ages", "BEACH": "Big Wave Beach", "ICEAGE": "Frostbite Caves",
    "LOSTCITY": "Lost City", "EIGHTIES": "Neon Mixtape Tour", "DINO": "Jurassic Marsh",
    "MODERN": "Modern Day",
}


def packages(packet):
    """Read the prefix-compressed RSG directory. No textures or audio are unpacked."""
    length, start = struct.unpack_from("<II", packet, 72)
    if length % 4 or start + length > len(packet):
        raise ValueError("Invalid Packages directory")
    words = struct.unpack_from(f"<{length//4}I", packet, start)
    pending = {}
    i = 0
    while i < len(words):
        name = pending.pop(i, "")
        while True:
            word = words[i]
            i += 1
            if word >> 8:
                pending[word >> 8] = name
            if not word & 255:
                break
            name += chr(word & 255)
        kind, offset, size = words[i:i+3]
        if kind != 0:
            raise ValueError(f"Unexpected texture in Packages at {name}")
        i += 3
        yield name, offset, size


def catalog(apk, obb):
    """Only called after both inputs match the pinned SHA-256 pair."""
    with zipfile.ZipFile(apk) as archive:
        files = set(archive.namelist())
        if "AndroidManifest.xml" not in files or archive.testzip() is not None:
            raise ValueError("APK failed its archive check")
        engines = sorted(p.split("/")[1] for p in files if p.endswith("/libPVZ2.so"))
    groups = {}
    worlds = {}
    with obb.open("rb") as stream, mmap.mmap(stream.fileno(), 0, access=mmap.ACCESS_READ) as data:
        if data[:8] != b"1bsr\x04\0\0\0":
            raise ValueError("Expected a version 4 resource bundle")
        count, start, stride = struct.unpack_from("<3I", data, 40)
        if stride != 204 or start+count*stride > len(data):
            raise ValueError("Invalid resource table")
        for i in range(start, start+count*stride, stride):
            name = data[i:i+128].split(b"\0", 1)[0].decode("ascii")
            offset, size = struct.unpack_from("<2I", data, i+128)
            if name in groups or offset+size > len(data) or data[offset:offset+4] != b"pgsr":
                raise ValueError(f"Invalid packet {name}")
            groups[name] = (offset, size)
        offset, size = groups["Packages"]
        # RTON locations are relative to the inflated Packages section.
        entries = packages(data[offset:offset+size])
        for path, address, length in entries:
            match = re.fullmatch(r"PACKAGES\\LEVELS\\([A-Z]+)([0-9]+)\.RTON", path)
            if match:
                world, day = match.groups()
                worlds.setdefault(world, []).append(dict(day=int(day), path=path, offset=address, size=length))
    for levels in worlds.values():
        levels.sort(key=lambda row: row["day"])
    print(f"APK engine architectures: {', '.join(engines)}", flush=True)
    print(f"Verified {len(groups)} resource packets and {sum(map(len, worlds.values()))} numbered level files.", flush=True)
    for key in [*DISPLAY_NAMES, *sorted(worlds.keys() - DISPLAY_NAMES.keys())]:
        if key in worlds:
            n = len(worlds[key])
            print(f"  {DISPLAY_NAMES.get(key, key)}: {n} level file{'s' if n != 1 else ''}", flush=True)
    return dict(version="13.6.3", expansion=1072, architectures=engines, levels=worlds, packets=groups)
