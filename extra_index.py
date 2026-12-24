"""Build a deterministic Extra catalog from local, plain asset metadata."""
import re, struct, zlib
from pathlib import Path

def cg_entries(data):
    if len(data)<12: raise ValueError("short CG list")
    count=struct.unpack_from("<I",data,8)[0]
    if not 0<count<=2048: raise ValueError("CG count")
    pos=12
    for slot in range(count):
        if pos+72>len(data): raise ValueError("short CG group")
        step,items=struct.unpack_from("<I64xI",data,pos)
        size=72+items*64
        if items>2048 or pos+size>len(data) or (step!=size and not (step==0 and slot==count-1)):
            raise ValueError("CG record size")
        for i in range(items):
            k=pos+72+i*64
            key=data[k:k+64].split(b"\0")[0]
            if re.fullmatch(rb"[a-zA-Z0-9_-]{1,63}",key):
                yield "C",slot,key.decode().lower()
        pos+=size

def script_entries(data,kind):
    if data.startswith(b"FES"):
        dec=zlib.decompressobj()
        data=dec.decompress(data[16:],2097153)
        if not dec.eof or len(data)>2097152: raise ValueError("FES size")
    block=False
    slot=None
    for raw in data.decode("cp932").splitlines():
        line=raw.split(";")[0].strip()
        if line.startswith("#"):
            block=line.upper()=="#REPLAY_CST_SET"
            slot=None
        if kind=="M":
            m=re.fullmatch(r"bgm\s+sndtbl\s+(\d+)\s+([a-zA-Z0-9_-]{1,63})\s+\d+",line)
            if m and int(m[1])<20: yield kind,int(m[1]),m[2].lower()
        elif block:
            m=re.fullmatch(r"if\s+\(\$900==(\d+)\)",line)
            if m: slot=int(m[1])-1
            elif line=="endif": slot=None
            elif slot is not None and 0<=slot<2048:
                m=re.fullmatch(r"strvar\s+200\s+([a-zA-Z0-9_-]{1,59})(?:\.cst)?",line,re.I)
                if m: yield kind,slot,m[1].lower()+".cst"

def build_extra(src,dst,mounts=()):
    src,dst=Path(src),Path(dst)
    target=dst/"extra.index"
    if target.exists() or any(dst.glob("collection*.bin")): return 0
    if (src/"extra.index").is_file():
        target.write_bytes((src/"extra.index").read_bytes())
        return 0
    kinds={"ex_music.fes":"M","ex_replaymode.fes":"R","ex_aftermode.fes":"A"}
    wanted=set(kinds)|{"cglist_n.dat","cglist_i.dat","cglist.dat"}
    files={}
    for folder in (src,src/"config.int",src/"fes,int",src/"fes.int"):
        if not folder.is_dir(): continue
        for f in folder.iterdir():
            name=f.name.lower()
            if name in wanted and name not in files and f.is_file() and f.stat().st_size<=2097152:
                files[name]=f.read_bytes()
    # Only mounts already validated as plain KIF by profile_tool.
    for archive in mounts:
        with (dst/archive).open("rb") as f:
            magic,n=struct.unpack("<4sI",f.read(8))
            if magic!=b"KIF\0" or n>100000: continue
            for i in range(n):
                name,off,size=struct.unpack("<64sII",f.read(72))
                name=name.split(b"\0")[0].lower()
                if not name.isascii() or size>2097152:continue
                key=name.decode()
                if key not in wanted or key in files:continue
                here=f.tell();f.seek(off);files[key]=f.read(size);f.seek(here)
    rows=[]
    for name in ("cglist_n.dat","cglist_i.dat","cglist.dat",*kinds):
        if name not in files or (name not in kinds and rows):continue
        try:
            part=list(script_entries(files[name],kinds[name]) if name in kinds else cg_entries(files[name]))
        except (ValueError,zlib.error,struct.error) as err:
            print("Skipped",name,err);continue
        rows.extend(part)
    rows=list(dict.fromkeys(rows))
    if not rows or len(rows)>2048:return 0
    with target.open("xb") as out:
        out.write("".join(f"{k} {i} {s}\n" for k,i,s in rows).encode("ascii"))
    return len(rows)

if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser(description="Create a new Extra catalog from local files")
    parser.add_argument("source", type=Path)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    if not args.source.is_dir() or not args.destination.is_dir():
        parser.error("Both directories must exist")
    target = args.destination / "extra.index"
    if target.exists() or any(args.destination.glob("collection*.bin")):
        parser.error("Existing catalog or collection, leaving directory unchanged")
    build_extra(args.source, args.destination)
    if not target.is_file():
        parser.error("No compatible catalog data")
    print(target)
