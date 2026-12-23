from profile_tool import prepare, demo, Path
import subprocess,tempfile
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    exe=root/"smoke.exe"
    subprocess.run(["gcc","smoke.c","-lz","-o",exe],check=True)
    d=prepare(root,"demo",None,"",[],None)
    subprocess.run([exe],cwd=d,check=True)
    src=root/"input"
    src.mkdir()
    (src/"patch.int").write_bytes(demo())
    (src/"scene.int").write_bytes(demo().replace(b"CatScene",b"invalid!"))
    d=prepare(root,"second",src,"intro.cst",["patch.int","scene.int"],None)
    assert not (d/"test.bin").exists()
    subprocess.run([exe],cwd=d,check=True)
    try:
        prepare(root,"second",None,"",[],None)
    except FileExistsError:
        pass
    else:
        raise AssertionError("Profile overwritten")
