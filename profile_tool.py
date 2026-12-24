"""Prepare a clean CS2 NX profile. Standard library only."""
import argparse, re, shutil, struct, zlib
from pathlib import Path

def demo():
    data, offsets = bytearray(), bytearray()
    lines = ["Welcome to CS2 NX. This story runs from a plain KIF archive.",
             "Press L to save here. Advance with A, then use ZL to return.",
             "Each game keeps its own saves. Press minus for the menu.",
             "End of the demo. Press plus to exit."]
    for text in lines:
        for tag, value in ((33, "Guide"), (32, text), (2, "")):
            offsets.extend(struct.pack("<I", len(data)))
            data.extend(bytes((1, tag)) + value.encode() + b"\0")
    body = struct.pack("<4I", len(offsets)+len(data), 0, 0, len(offsets))+offsets+data
    blob = zlib.compress(body)
    scene = struct.pack("<8sII", b"CatScene", len(blob), len(body))+blob
    return struct.pack("<4sI64sII", b"KIF", 1, b"intro.cst", 80, len(scene))+scene

def prepare(sd, name, src, entry, scripts, font):
    if not re.fullmatch(r"[a-z0-9_-]{1,48}", name):
        raise ValueError("Use a lowercase ASCII profile ID")
    base = sd / "cs2-nx"
    dst = base / "games" / name
    if dst.exists():
        raise FileExistsError("Profile exists. Choose another ID to protect saves.")
    files = {}
    if src:
        for f in src.iterdir():
            if not f.is_file() or (f.name.lower() != "clear-flags.txt" and not re.fullmatch(r"[\w-]+\.(int|hg3|ogg|png|lpb|mpg|fes)", f.name, re.ASCII|re.I)):
                continue
            key = f.name.lower()
            if key in files:
                raise ValueError("Duplicate name: "+key)
            if key.endswith(".int"):
                if len(key)>94:
                    raise ValueError(key)
                with f.open("rb") as stream:
                    magic, count = struct.unpack("<4sI",stream.read(8))
                    if magic!=b"KIF\0" or not 0<count<=100000:
                        raise ValueError("Expected plain KIF: "+key)
                    size=f.stat().st_size
                    for _ in range(count):
                        n, pos, length = struct.unpack("<64sII", stream.read(72))
                        if n.lower().startswith(b"__key__") or pos+length>size:
                            raise ValueError("Protected or invalid archive: "+key)
            files[key]=f
        archives=sorted((x for x in files if x.endswith(".int")),reverse=True)
        scripts=[v.lower() for v in scripts] or [x for x in archives if x.startswith("update") or x=="scene.int"]
        if not scripts or any(x not in archives for x in scripts):
            raise ValueError("Supply --script patch.int --script scene.int in priority order")
        entry_bytes=entry.encode("ascii")
        if not re.fullmatch(rb"[\w-]{1,59}\.cst",entry_bytes,re.I):
            raise ValueError("Invalid entry")
        def has_entry(key):
            with files[key].open("rb") as stream:
                count=struct.unpack("<4sI",stream.read(8))[1]
                return any(stream.read(72)[:64].split(b"\0")[0].lower()==entry_bytes.lower() for _ in range(count))
        if not any(has_entry(k) for k in scripts):
            raise ValueError("Entry not found: "+entry)
    else:
        scripts=archives=["demo.int"]
        entry="intro.cst"
    dst.mkdir(parents=True)
    if not src:
        (dst/"demo.int").write_bytes(demo())
    for key,f in files.items():
        shutil.copyfile(f,dst/key)
    bundled=base/"games"/"demo"/"font.ttc"
    if src:
        from fes import import_forms
        import_forms(src,dst)
        from extra_index import build_extra
        mounts=list(dict.fromkeys(scripts+archives))
        build_extra(src,dst,mounts)
        from fes_audit import write_report
        write_report(dst,dst/"fes-audit.json",mounts)
    if font or bundled.is_file():
        shutil.copyfile(font or bundled,dst/"font.ttc")
    table=bytearray(131072)
    for i in range(65536):
        try:
            ch=i.to_bytes(1 if i<256 else 2,"big").decode("cp932")
        except UnicodeDecodeError:
            continue
        if len(ch)==1:
            struct.pack_into("<H",table,2*i,ord(ch))
    (dst/"932.bin").write_bytes(table)
    (dst/"map.bin").write_bytes(b"")
    (dst/"mode").write_bytes(b"G")
    for k,v in [("entry",[entry]),("scripts",scripts),("mounts",list(dict.fromkeys(scripts+archives)))]:
        (dst/(k+".txt")).write_text("\n".join(v)+"\n",encoding="ascii")
    (base/"active.txt").write_text(name+"\n",encoding="ascii")
    return dst

if __name__=="__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("sd",type=Path)
    cli.add_argument("id")
    cli.add_argument("--source",type=Path,help="Trusted plain files. Omit for synthetic demo.")
    cli.add_argument("--entry",default="start.cst")
    cli.add_argument("--script",action="append",default=[])
    cli.add_argument("--font",type=Path)
    args=cli.parse_args()
    print(prepare(args.sd,args.id,args.source,args.entry,args.script,args.font))
