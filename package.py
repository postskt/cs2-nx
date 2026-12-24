"""Build a release archive without collecting files from any real game."""
import hashlib, sys, tempfile, zipfile
from pathlib import Path
from profile_tool import prepare

font,mpg=map(Path,sys.argv[1:])
version=Path("VERSION").read_text(encoding="ascii").strip()
out=Path(f"CS2-NX-v{version}.zip")
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    demo=prepare(root,"demo",None,"",[],font)
    files={p.relative_to(root).as_posix():p for p in demo.parent.parent.rglob("*") if p.is_file()}
    files["switch/cs2-nx/cs2.nro"]=Path("cs2.nro")
    files["third-party/mpg123-1.31.3.tar.bz2"]=mpg
    for p in [Path("VERSION"),Path("RELEASE.md"),Path("route_audit.py"),Path("asset_audit.py"),Path("README.md"),Path("profile_tool.py"),Path("fes.py"),Path("fes_audit.py"),Path("extra_index.py"),Path("movies.py"),*Path("notices").glob("*.txt")]:
        files[p.as_posix()]=p
    for p in Path("source").glob("*-LICENSE.txt"):
        files["notices/"+p.name]=p
    with zipfile.ZipFile(out,"w",zipfile.ZIP_DEFLATED) as z:
        for name,p in sorted(files.items()):
            z.write(p,name)
    with zipfile.ZipFile(out) as z:
        if z.testzip() or set(z.namelist()) != set(files) or any(z.read(k)!=v.read_bytes() for k,v in files.items()):
            raise SystemExit("Archive verification failed")
digest=hashlib.sha256(out.read_bytes()).hexdigest()
Path("SHA256SUMS").write_bytes((digest+"  "+out.name+"\n").encode())
print(out,out.stat().st_size,digest)
