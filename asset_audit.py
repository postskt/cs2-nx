"""Inventory direct CST references against an installed profile, without extracting data."""
from collections import Counter
from pathlib import Path
import argparse,json,re,struct
from route_audit import scan

def inventory(root):
    keys = {p.name.lower() for p in root.iterdir() if p.is_file() and p.stat().st_size}
    for folder in "image00 image01 bgm se pcm_a pcm_b pcm_c pcm_y pcm_z".split():
        ext = ".hg3" if folder.startswith("image") else ".ogg"
        keys.update(p.name.lower() for p in (root/folder).glob("*"+ext) if p.is_file() and p.stat().st_size)
    mounts = root/"mounts.txt"
    for entry in mounts.read_text("ascii").split() if mounts.exists() else []:
        if any(x in entry for x in (":","/","\\","..")):
            raise ValueError(entry)
        path=root/entry
        size=path.stat().st_size
        with path.open("rb") as f:
            sig,n=struct.unpack("<4sI",f.read(8))
            if sig!=b"KIF\0" or n>100000:
                raise ValueError(entry)
            for i in range(n):
                raw,start,length=struct.unpack("<64sII",f.read(72))
                name=raw.split(b"\0")[0].decode("ascii","replace").lower()
                if name.startswith("__key__") or start+length>size:
                    raise ValueError(entry)
                if length and not name.endswith(".mpg"):
                    keys.add(name)
    return keys

def audit(root,pages=None):
    keys=inventory(root)
    def rows(file):
        p=root/file
        return [x.split() for x in p.read_text("ascii").splitlines() if x.strip()] if p.exists() else []
    parts={k:(body,int(depth),face,cheek) for k,body,depth,face,cheek in rows("portraits.txt")}
    aliases=rows("portrait-aliases.txt")
    counts=Counter()
    refs={}
    samples={}
    def visit(scene,pc,line):
        words=re.sub(rb"^if\s*\(.*\)\s*",b"",line.strip()).lower().decode("ascii","replace").split()
        if not words:return
        op,*args=words
        if op.startswith("#"):op="#"
        counts[op]+=1
        where=[scene.decode("ascii","replace"),pc]
        samples.setdefault(op,where)
        if op not in "bg fg cg rwipe pcm se bgm movie mov mpl".split() or not args:return
        if args[0].isdigit() or args[0]=="play":args=args[1:]
        if not args:return
        if op=="se" and args[0]=="loop":
            args=args[1:]
            if not args:return
        key=args[0].split(",")[0]
        if key in "stop end pos arc fade attr_def blur tone vol move scale rotate alpha m2move m2fade amove1 amove2 amove3 quake mcarc mcscalecos mcspline mode blend m2enable_lip rot mrot m2arc call e".split() or key.isdigit():return
        if key.startswith("[") or re.fullmatch(r"\$[a-f0-9]{8}",key):return
        def add(asset,status=None):
            if op=="rwipe" and not status and asset not in keys:
                match=re.fullmatch(r"(.*_)(0\d+)\.hg3",asset)
                if match:
                    digits=match[2]
                    while digits.startswith("0") and len(digits)>1:
                        digits=digits[1:]
                        alias=match[1]+digits+".hg3"
                        if alias in keys:
                            status="fallback:"+alias
                            break
            name=op+" "+asset
            if name not in refs:
                refs[name]=dict(status=status or ("ok" if asset in keys else "missing"),first=where,count=0)
            refs[name]["count"]+=1
        if op=="mpl":
            v=args[0].split(",")+[""]*5
            if key not in parts:return add(key,"review-model")
            bodies,d,faces,cheeks=parts[key]
            b,c,f=v[1][:1],v[3][:1],v[4][:1]
            if v[1].startswith("$str"):return add(key+","+v[1],"dynamic")
            if not b or b not in bodies:
                b=next((to for pre,fr,to in aliases if key.startswith(pre) and b==fr and to in bodies),None)
                if not b:return add(key+","+v[1],"review-variant")
            add(key+"_"+b+".hg3")
            if c and c!="0" and c in cheeks:add(key+"_"+"0"*(d-1)+c+".hg3")
            if not f or f not in faces:f="a"
            add(key+"_"+"0"*d+f+".hg3")
        elif op=="cg" and key in parts:add(key,"portrait-reference")
        elif op in ("movie","mov"):add(key.split(".")[0]+".mpg")
        elif not re.fullmatch(r"[\w-]+",key,re.ASCII):add(key,"dynamic")
        elif op=="fg" and key.endswith("maikon"):add(key,"expression")
        else:add(key+(".ogg" if op in ("se","pcm","bgm") else ".hg3"))
    if not scan(root,visit):raise ValueError("CST errors")
    report=dict(commands=counts,first=samples,references=refs)
    if pages:
        # Page values are a subset of commands, not evidence of rendering.
        observed={}
        total=0
        with pages.open(encoding="ascii",errors="replace") as stream:
            for line in stream:
                scene,pc,fields=line.rstrip("\r\n").split(" ",2)
                total+=1
                for op,key,ext in zip(("bg","pcm","rwipe","se"),fields.lower().split("|"),(".hg3",".ogg",".hg3",".ogg")):
                    if not key or key+ext in keys:continue
                    name=op+" "+key+ext
                    status=refs.get(name,{}).get("status","missing")
                    item=observed.setdefault(name,dict(status=status,first=[scene,int(pc)],count=0))
                    item["count"]+=1
        report.update(pages=total,page_findings=observed)
    return report

if __name__=="__main__":
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("profile",type=Path)
    ap.add_argument("report",type=Path)
    ap.add_argument("--pages",type=Path)
    a=ap.parse_args()
    report=audit(a.profile,a.pages)
    with a.report.open("x",encoding="utf8") as out:json.dump(report,out,ensure_ascii=False,indent=1)
    print(Counter(r["status"] for r in report["references"].values()))
