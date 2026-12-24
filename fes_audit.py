"""Static FES inventory. This does not run scripts or certify playability."""
import argparse, json, re, struct, zlib
from collections import Counter, defaultdict
from pathlib import Path
from fes import decode_source

DATA = set("OBJECT DEFINE MACRO SUBCOMMAND PRELOAD KEYBLOCK".split())
KNOWN = set("if elseif else endif assign wait exit next call endfes enable disp pri setid pos settbl scale move mrot mcrot mscale fade arc wipe".split())
PARTIAL = set("getconf setconf m2_getconf m2_setconf getsize keypos strvar sysvoice load stop channel blend execfes keyskip baseimg draw lock play deletebgbutton".split())
SYSTEM = {"_FRAME_", "_EXITCODE_", "_CLICK_L_", "_CLICK_R_"}
LIMIT = 2097152

def sources(root, mounts):
    for folder in (root,root/"fes.int",root/"fes,int"):
        if folder.is_dir():
            for f in sorted(folder.iterdir()):
                if f.suffix.lower()==".fes" and f.is_file():
                    yield f.relative_to(root).as_posix(), f.read_bytes() if f.stat().st_size<=LIMIT else None
    # Only archives already validated by profile_tool, in mount order.
    for archive in mounts:
        with (root/archive).open("rb") as f:
            magic,n=struct.unpack("<4sI",f.read(8))
            if magic!=b"KIF\0" or not 0<n<=100000:
                raise ValueError("Invalid archive")
            for _ in range(n):
                name,pos,length=struct.unpack("<64sII",f.read(72))
                name=name.split(b"\0")[0]
                if not name.lower().endswith(b".fes"):
                    continue
                here=f.tell()
                f.seek(pos)
                data=f.read(length) if length<=LIMIT else None
                f.seek(here)
                yield archive+"/"+name.decode("cp932","replace"),data

def analyze(text):
    block=""
    macros={}
    objects=set()
    rows=[]
    for no,raw in enumerate(text.splitlines(),1):
        line=raw.partition(";")[0].strip()
        if not line:continue
        if line.startswith("#"):
            block=line[1:].split()[0] if line[1:].strip() else ""
        elif block=="OBJECT":
            objects.add(line.split()[0].split("[")[0])
        elif block=="DEFINE":
            if len(line.split())>=2:objects.add(line.split()[1].split("[")[0])
        elif block=="MACRO":
            m=re.fullmatch(r"(\w+)\s+(-?\d{1,10})",line,re.ASCII)
            if m:macros.setdefault(m[1],int(m[2]))
        elif block and block not in DATA:
            rows.append((no,line))
    counts=Counter()
    issues=defaultdict(list)
    symbols=Counter()
    for no,line in rows:
        parts=line.split()
        op=parts[0]
        if op.startswith(("$","\\")):
            op="assign"
        elif op not in KNOWN|PARTIAL and len(parts)>1 and re.fullmatch(r"[A-Za-z_]\w*",parts[1]) and (
            op.split("[")[0] in objects or parts[1] in KNOWN|PARTIAL or parts[1] in ("load","blend","stop","ptype","set","volume","loop","pause","resume","reset") or "[" in op or op=="@"):
            op=parts[1]
        counts[op]+=1
        if op not in KNOWN:issues[("partial:" if op in PARTIAL else "review:")+op].append(no)
        for sym in re.findall(r"\b_[A-Z0-9_]+_\b|(?<!\w)g_\w+",line,re.ASCII):
            symbols[sym]+=1
            if sym not in SYSTEM and sym not in macros:
                issues["symbol:"+sym].append(no)
    return dict(lines=len(rows),commands=dict(counts),symbols=dict(symbols),issues=dict(issues))

def audit(root,mounts=()):
    files={};errors={};seen=set();totals=Counter();gaps=Counter()
    for key,data in sources(root,mounts):
        name=key.split("/")[-1].lower()
        if name in seen:continue
        seen.add(name)
        try:
            if not data:raise ValueError("Empty or oversized script")
            report=analyze(decode_source(data))
        except (ValueError,zlib.error) as exc:
            errors[key]=str(exc);continue
        files[key]=report
        totals.update(report["commands"])
        gaps.update({k:len(v) for k,v in report["issues"].items()})
    affected=Counter(k for report in files.values() for k in report["issues"])
    return dict(affected_scripts=dict(affected.most_common()),scripts=len(files),lines=sum(totals.values()),commands=dict(totals.most_common()),
                findings=dict(gaps.most_common()),errors=errors,files=files)

def write_report(root,out,mounts=()):
    data=audit(root,mounts)
    if not data["files"] and not data["errors"]:return False
    with out.open("x",encoding="utf8") as f:
        json.dump(data,f,ensure_ascii=False,indent=2)
    print("FES:",data["scripts"],"scripts,",data["lines"],"instruction lines,",len(data["errors"]),"errors")
    return True

if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root",type=Path)
    parser.add_argument("output",type=Path)
    args=parser.parse_args()
    if not write_report(args.root,args.output):parser.error("No loose FES files found")
