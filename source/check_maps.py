"""Read-only checks for local Adventure map references and atlas coverage."""
import argparse
from collections import Counter
import csv
from pathlib import Path
import re
import zipfile

import numpy as np

from modern_art import Assets, ManifestReader, ResourceBundle, WORLDS, island_pieces, scenery


def inventory(bundle):
    return ManifestReader(bundle.file("__MANIFESTGROUP__", r"PROPERTIES\RESOURCES.RTON")).read()["groups"]


def verify_sheets(bundle, groups):
    for g in groups:
        if not g["id"].startswith("WorldMap_") or g.get("res") not in ("768","1536"):
            continue
        for a in g.get("resources",[]):
            if not a.get("atlas"):
                continue
            packet=g["id"]
            path=a["path"].upper()+".PTX"
            off,n,i=bundle.entries(packet)[path]
            w,h,_,fmt=bundle.textures[bundle.packets[packet][-1]+i]
            data=np.frombuffer(bundle.section(packet,True)[off:off+n],dtype=np.uint8)
            if fmt not in (0,147):
                raise ValueError("Unknown alpha layout "+path)
            alpha=(data[3::4] if fmt==0 else data[w*h//2:]).reshape(h,w).copy()
            total=np.count_nonzero(alpha)
            counts=[]
            for border in (0,1):
                for it in g["resources"]:
                    if it.get("parent")!=a["id"]:
                        continue
                    x,y,u,v=(it[k] for k in ("ax","ay","aw","ah"))
                    alpha[max(0,y-border):y+v+border,max(0,x-border):x+u+border]=0
                counts.append(np.count_nonzero(alpha))
            yield packet,path,w,h,total,*counts


def audit(apk,obb,out,earlier):
    out.mkdir(parents=True,exist_ok=True)
    art=Assets(ResourceBundle(obb))
    groups=inventory(art.bundle)
    combined={obj["objdata"]["m_worldName"]:obj["objdata"] for obj in art.objects("worldmapdata")}
    rows=[]
    absent=Counter()
    positions=[]
    timed=set()
    unplaced=[]
    for w in WORLDS[1:]:
        data=art.maps[w]
        refs=scenery(data)
        old=scenery(combined[w])
        for p,q in zip(refs,old,strict=True):
            if p["m_imageID"]!=q.get("m_imageID",0):
                raise ValueError("World packet disagrees with combined scenery table: "+w)
        omitted=[]
        present=list(island_pieces(w,data,art,omitted))
        absent.update(k for _,k,_ in omitted)
        resources=art.worlds[w]["WorldResources"]
        timings={a["AnimNumber"]:a for a in resources["AnimationDetails"]}
        # Reverse only the unresolved keys returned by the real importer.
        missing={}
        for _,k,_ in omitted:
            image=k.startswith("IMAGE_")
            number=int(re.search(r"\d+$",k)[0])
            missing[number-1 if image else number+99]=k
            if not image and number in timings:
                timed.add(k)
        # Only regular Adventure days appear on the route. Expansion events
        # in these same files can have numeric display text such as 10010.
        last=int(re.search(r"\d+$",art.worlds[w]["LastLevel"][0])[0])
        days=[e for e in data["m_eventList"] if e["m_eventType"]=="level"
              and str(e.get("m_displayText","")).isdecimal() and 1<=int(e["m_displayText"])<=last]
        if len(days)!=last:
            raise ValueError("Unexpected day count: "+w)
        for p in refs:
            i=p["m_imageID"]
            if i not in missing:
                continue
            x,y=p["m_position"]["x"],p["m_position"]["y"]
            nearest=min(days,key=lambda e:abs(e["m_position"]["x"]-x))
            positions.append([w,missing[i],p["m_eventId"],x,y,p["m_parallaxLayer"],p["m_drawLayer"],
                              nearest["m_displayText"],missing[i] in timed])
        used={k for k,p in present}
        for inventory_map,prefix,suffix in ((art.pics,"ImagePrefix","_ISLAND"),(art.pams,"AnimationPrefix","_ANIM")):
            family=resources[prefix]+suffix
            unplaced.extend([w,k] for k in sorted(inventory_map.keys()-used)
                            if k.startswith(family) and k[len(family):].isdecimal())
        rows.append([w,len(refs),len(present),sum(k in art.pams for k,p in present),
                     sum(bool(p["m_rotationRate"]) for k,p in present),len(set(omitted)),len(omitted)])

    if Counter(r[1] for r in positions)!=absent:
        raise ValueError("Unresolved map coordinates disagree with importer")
    all_ids={it["id"].upper() for g in groups for it in g.get("resources",[])}
    all_pams={it["path"].upper() for g in groups for it in g.get("resources",[]) if it["type"]=="PopAnim"}
    files=[p for g in art.bundle.packets for p in art.bundle.entries(g)]
    unlisted=[p for p in files if "WORLDMAP" in p and p.endswith(".PAM") and p not in all_pams]
    earlier_ids=set()
    if earlier:
        earlier_ids={it["id"].upper() for g in inventory(ResourceBundle(earlier)) for it in g.get("resources",[])}

    # Search both IDs and physical path stems, including the alternate
    # resolution, non-PVR groups and resources outside the usual groups.
    stems=set()
    for g in groups:
        for it in g.get("resources",[]):
            stems.add(it.get("path","").replace("/","\\").upper())
    stems.update(files)
    matches={}
    for k in absent:
        _,_,world,leaf=k.split("_")
        needle="\\WORLDMAP\\"+world+"\\"+leaf
        matches[k]=sorted(p for p in stems if p.endswith(needle) or needle+"\\" in p or needle+"." in p)

    with zipfile.ZipFile(apk) as z:
        literals={k.encode() for k in absent}
        pattern=re.compile(rb"(?:IMAGE|POPANIM)_WORLDMAP_[A-Z]+_(?:ISLAND|ANIM)[0-9]+\b",re.I)
        apk_hits=set()
        for entry in z.infolist():
            apk_hits.update(m[0].upper() for m in pattern.finditer(z.read(entry)) if m[0].upper() in literals)

    sheets=list(verify_sheets(art.bundle,groups))
    def write(name,columns,data):
        with (out/name).open("w",encoding="utf-8",newline="") as f:
            writer=csv.writer(f,delimiter="\t")
            writer.writerow(columns.split())
            writer.writerows(data)
    write("map-sheets.tsv","group atlas width height visible_pixels outside_rect outside_1px_border",sheets)
    write("map-worlds.tsv","world placements bound animated rotating absent_ids absent_placements",rows)
    write("map-placements.tsv","world resource event_id map_x map_y parallax draw_layer nearest_day_by_x timing_metadata",positions)
    write("map-unplaced.tsv","world other_resource",unplaced)
    write("map-references.tsv","resource placements manifest_id matching_paths apk_literal earlier_manifest_id",
          ([k,absent[k],k in all_ids,len(matches[k]),k.encode() in apk_hits,k in earlier_ids if earlier else "unchecked"]
           for k in sorted(absent)))
    report=[
        f"{len(rows)} Adventure worlds checked against both map tables",
        f"{len(art.bundle.packets)} packets, {len(files)} files, {len(sheets)} map atlases at 768 and 1536",
        f"{sum(r[1] for r in rows)} placements including event scenery, {sum(r[2] for r in rows)} bound",
        f"{len(absent)} missing resource IDs across {sum(absent.values())} placements",
        f"{len(timed)} unresolved animations have timing metadata, {len(unplaced)} other numbered resources have no scenery placement",
        f"{len(all_ids & absent.keys())} exact manifest hits, {sum(bool(v) for v in matches.values())} matching world paths, {len(apk_hits)} exact ASCII IDs in APK",
        f"{len(unlisted)} world PAM paths outside the manifest",
        f"{sum(int(row[4]) for row in sheets)} nontransparent pixels, {sum(int(row[-1]) for row in sheets)} outside sprite bounds and one-pixel padding",
        "These checks cannot identify a renamed or repainted resource without a mapping.",
    ]
    if earlier:
        report+=["Separate earlier manifest matches (excluded from the 13.6.3 render)"]+sorted(earlier_ids & absent.keys())
    print(*report,sep="\n")
    (out/"map-audit.txt").write_text("\n".join(report)+"\n",encoding="utf-8")


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ("apk","obb","out","--earlier"):
        parser.add_argument(name,type=Path)
    audit(**vars(parser.parse_args()))
