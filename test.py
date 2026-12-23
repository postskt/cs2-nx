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

from fes import compile_form
form="""#DEFINE
IMAGE layer
BUTTON item[2]
#OBJECT FILE ID.0 DISP
layer art $100-1 1
#OBJECT FILE ID.0 ID.1
item[0] art 10 20
item[1] art 11 21
#START
item[1] pos 24,32
next WAIT
#WAIT
if (_CLICK_R_)
next NO
endif
if (_CLICK_L_==item[1])
next NO
endif
#item[0].PUSH_L
@ setid 1
next YES
#YES
$101 = 1
exit 1
#NO
exit 0
"""
choices,layout=compile_form("test",form)
assert choices==["test 1 item[0]","test 0 item[1]"]
assert "cancel 0" in layout and "store 1 101 1" in layout
assert "button 0 art 11 21 0 0 0 24 32" in layout
print("FES / click / cancel / variable / layout OK")
