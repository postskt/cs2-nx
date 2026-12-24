"""Check effective CST archives and compare host and Switch route logs."""
import argparse
import re
import struct
import zlib
from pathlib import Path
from collections import Counter

def scan(root, visit=None):
    order = root / "scripts.txt"
    archives = order.read_text("ascii").split() if order.exists() else ["UPDATE01.int", "scene.int"]
    names, refs, errors = set(), [], []
    dynamic = Counter()
    assignments = set()
    for filename in archives:
        if any(c in filename for c in ":/\\") or ".." in filename:
            raise ValueError(filename)
        path = root / filename
        if not path.exists() and not order.exists() and filename == "UPDATE01.int":
            continue
        with path.open("rb") as stream:
            magic, count = struct.unpack("<4sI", stream.read(8))
            if magic != b"KIF\0" or count > 100000:
                raise ValueError(filename)
            directory = list(struct.iter_unpack("<64sII", stream.read(count * 72)))
            if len(directory) != count:
                raise ValueError("short KIF directory")
            for raw, pos, length in directory:
                name = raw.split(b"\0")[0].lower()
                if name == b"__key__":
                    raise ValueError("requires plain KIF")
                if not name.endswith(b".cst") or name in names:
                    continue
                names.add(name)
                try:
                    stream.seek(pos)
                    sig, c, u = struct.unpack("<8sII", stream.read(16))
                    if sig != b"CatScene" or length != c+16 or c > 16000000 or not 16 <= u <= 32000000:
                        raise ValueError("CST header")
                    dec = zlib.decompressobj()
                    b = dec.decompress(stream.read(c), u+1)
                    if len(b) != u or not dec.eof:
                        raise ValueError("size")
                    size, blocks, a, j = struct.unpack_from("<4I", b)
                    if size != u-16 or a != blocks*8 or not a <= j <= size or (j-a)%4:
                        raise ValueError("offsets")
                    for pc, (off,) in enumerate(struct.iter_unpack("<I", b[16+a:16+j])):
                        at = 16+j+off
                        if at+3 > u:
                            raise ValueError("line offset")
                        end = b.index(0, at+2)
                        if b[at+1] != 48:
                            continue
                        if visit:
                            visit(name,pc,b[at+2:end])
                        assignment = re.fullmatch(rb"\s*(?:if\s*\(.*\)\s*)?str\s+(\d+)\s+(\S+).*", b[at+2:end])
                        if assignment:
                            assignments.add((b"$str"+assignment[1],assignment[2].lower()))
                        m = re.fullmatch(rb"\s*(?:if\s*\(.*\)\s*)?next\s+(\S+).*", b[at+2:end])
                        if not m:
                            continue
                        key = m[1].lower()
                        if key.startswith(b"$"):
                            dynamic[key] += 1
                        else:
                            refs.append((name, pc, key if key.endswith(b".cst") else key+b".cst"))
                except (ValueError, struct.error, zlib.error) as exc:
                    errors.append((name,str(exc)))
    errors.extend(r for r in refs if r[2] not in names)
    candidates = {(k,v if v.endswith(b".cst") else v+b".cst") for k,v in assignments
                  if k in dynamic and re.fullmatch(rb"[a-z0-9_-]+(?:\.cst)?",v)}
    missing = sorted((k,v) for k,v in candidates if v not in names)
    print("candidate targets",len(candidates),"unresolved candidates",missing)
    print("scripts",len(names),"literal",len(refs),"indirect",dict(dynamic),"errors",len(errors))
    for error in errors:
        print(error)
    return bool(names) and not errors

def summary(path):
    lines = path.read_text(encoding="utf8",errors="replace").splitlines()
    rows = [x.strip() for x in lines if x.startswith(("movie ","trace ","run="))]
    runs = [x for x in rows if x.startswith("run=")]
    if not runs or sum(x.startswith("trace ") for x in rows) != len(runs) or any(" result=0 " not in x or (x.split("pc=")[-1].split("/")[0] != x.split("/")[-1]) for x in runs):
        raise ValueError("failed or incomplete runs in "+str(path))
    return rows

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("profile",type=Path)
    parser.add_argument("--compare",nargs=2,type=Path)
    args = parser.parse_args()
    if not scan(args.profile):
        raise SystemExit(1)
    if args.compare:
        a,b = map(summary,args.compare)
        paths = args.profile / "routes.probe"
        if paths.exists() and len(paths.read_bytes().splitlines()) != sum(x.startswith("run=") for x in a):
            raise SystemExit("incomplete suite")
        if a != b:
            raise SystemExit("route or movie mismatch")
        print("matched runs",sum(x.startswith("run=") for x in a))
