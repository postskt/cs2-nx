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
    import json,struct,zlib
    sample=b"#MACRO\ng_TEMP 23\n#OBJECT FILE\nbutton a\n#START\n$g_TEMP = 9\nbutton getsize g_TEMP g_MISSING 1\n"
    blob=b"FES"+bytes(13)+zlib.compress(sample)
    (src/"forms.int").write_bytes(struct.pack("<4sI64sII",b"KIF",1,b"example.fes",80,len(blob))+blob)
    d=prepare(root,"second",src,"intro.cst",["patch.int","scene.int"],None)
    data=json.loads((d/"fes-audit.json").read_text())
    assert data["scripts"]==1 and data["lines"]==2
    assert data["findings"]=={"partial:getsize":1,"symbol:g_MISSING":1}
    assert data["files"]["forms.int/example.fes"]["issues"]["partial:getsize"]==[7]
    from fes_audit import audit
    (src/"bad.fes").write_bytes(b"FES")
    assert "bad.fes" in audit(src)["errors"]
    print("FES audit / archive / macros / line numbers / bad input OK")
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

indexed=r"""#MACRO
HOME 3
#DEFINE
IMAGE backdrop
BUTTON actor
BUTTON special
#OBJECT FILE ID.0 DISP PRI PL
backdrop board 7 1 0 pl
#OBJECT FILE ID.0 ID.1 PL PRI ENABLE DISP
actor icons 3 4 pl 10 0 1
special icons 7 8 pl 20 0 0
#START
call POSITIONS
call SHOW
#POSITIONS
\43 = 20
\83 = 30
if ($5==2)
if ($6>=1)
\0 = HOME
endif
endif
actor pos \(\0+40)+12 \(\0+80)
#SHOW
actor enable 1
if ($7>0)
special enable 1
endif
#actor.FOCUS
actor arc 8 0 180 4 0
#actor.PUSH_L
next OK
#special.PUSH_L
next BONUS
#OK
$9 = 0
exit 0
#BONUS
exit 8"""
choices,layout=compile_form("board",indexed)
assert choices==["board 0 actor","if((#7>0)) board 8 special"]
assert set(("if((#5==2)&&(#6>=1)) site 0 3","axis 0 3 20","axis 1 3 30",
            "shift 0 +12","pin 0 icons 3 4 8 0 180 4 0","store 0 9 0"))<=set(layout)
print("FES / indirect axes / nested guards / optional button OK")

import struct,zlib
sample=r"""#OBJECT FILE ID.0 DISP PRI PL
bg board 0 1 0 pl
#OBJECT FILE ID.0 ID.1 PL PRI ENABLE DISP
go button 0 1 pl 10 0 1
#START
call CHECK
next WAIT
#CHECK
if ($44==7)
go enable 1
else
go enable 0
endif
#WAIT
if (_CLICK_R_)
exit 0
endif
if (_CLICK_L_==go)
$44 = 42
exit $44
endif
#go.FOCUS
@ setid 1
"""
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    data=b"FES"+bytes(13)+zlib.compress(sample.encode())
    (root/"ui.int").write_bytes(struct.pack("<4sI64sII",b"KIF",1,b"sample.fes",80,len(data))+data)
    (root/"mounts.txt").write_text("ui.int\n")
    (root/"cycle.fes").write_text(sample.replace("call CHECK","call START"))
    (root/"group.fes").write_text("""#OBJECT FILE ID.0 ID.1 PL PRI ENABLE DISP
"""+"".join(f"item[{i}] a 0 1 p 1 1 1\n" for i in range(4))+"""#START
next WAIT
#WAIT
#item.FOCUS
@ setid 1
#item.UNFOCUS
@ setid 0
#item.PUSH_L
"""+ "".join(f"if (@=={i})\n{action}\nendif\n" for i,action in enumerate(
        ["call _SYS_SAVE_FORCE","call _SYS_LOAD_FORCE","call _SYS_SYSTEM_FORCE","execfes graph"])))
    (root/"skin.fes").write_text(r"""#OBJECT ID.1 ID.0
tabs[1] 72 31
#OBJECT PRI FILE PL
tabs 100 atlas plane
#OBJECT FILE ID.3 ID.0
bg another 48 11
#OBJECT FILE
slots bank
#OBJECT ID.0 ID.3
slots[0] 10 13
#OBJECT ID.10 ID.13
slots[0] 20 23
#OBJECT ID.19
slots[0] 39
#OBJECT POS2 PRI
slots[0] other:1100 90
slots[1] ../bad:12 91
#START
thumbnail[0] settbl 1 \5*100+1000+\12*\14
data ptype NUM_O2 100 digits DATE_Y:1000
data ptype NUM_O2 151 digits DATE_S:1
""")
    (root/"events.fes").write_text(r"""#OBJECT FILE ID.0 ID.1 PL PRI ENABLE DISP
part[0] a 0 1 pl 1 1 1
part[1] a 0 1 pl 1 1 1
#START
\5 = 1
next WAIT
#WAIT
if (_CLICK_L_==part[\5]&&\8==2)
exit 71
elseif (_CLICK_L_==part[0]||_CLICK_R_!=0)
exit 70
else
\8 = 0
endif
#part.PUSH_L
if (@!=\5)
\8 = 1
else if (@==1&&\5==1)
\8 = 3
endif
#part.RELEASE_L
if (\8==3)
\8 = 2
endif
#part.PUSH_R
exit 99
""")
    (root/"geometry.fes").write_text(r"""#MACRO
g_X 39
g_Y 41
#OBJECT FILE ID.0 ID.1 PL PRI ENABLE DISP
btn pic 13 14 plane 1 1 1
#START
btn getsize g_X g_Y 43
btn keypos 1 $g_X/2 $g_Y/2
next WAIT
#WAIT
#btn.PUSH_L
exit 1
""")
    (root/"strings.fes").write_text(r"""#MACRO
g_FILE 608
g_TYPE 601
#DEFINE
SOUND cue
#OBJECT FILE ID.0 ID.1 PL PRI ENABLE DISP
btn[0] $str600 0 1 pl 1 1 1
#START
strvar 600 image
$g_TYPE = 12
next WAIT
#WAIT
#btn.PUSH_L
strvar g_FILE clip_%03d $g_TYPE
strvar get 610 608+@
cue load $str610
cue play 1 0
strvar 611 next_image
btn[0] load $str611
strvar 620 done
next $str620
#done
exit 2
#btn.PUSH_R
strvar 610 ../unsafe
cue load $str610
exit 3
""")
    (root/"parent.fes").write_text(r"""#MACRO
g_BASE 500
g_INDEX 77
VALUE 19
#OBJECT FILE ID.0 ID.1 PL PRI ENABLE DISP
btn a 0 1 pl 1 1 1
#START
$g_INDEX = 2
$(g_BASE+$g_INDEX) = VALUE
next WAIT
#WAIT
#btn.PUSH_L
btn enable 0
execfes child
next RESUME
#RESUME
if (_EXITCODE_!=-1)
\20 = _EXITCODE_
endfes
wait 1
btn enable 1
next WAIT
endif
""")
    (root/"compute.fes").write_text(r"""#OBJECT FILE ID.0 ID.1 PL PRI ENABLE DISP
part[0] ex_cgmode_thumbnail 1000 1000 pl 1 1 1
part[1] ex_cgmode_thumbnail 1000 1000 pl 2 1 1
#START
\5 = 1
next WAIT
#WAIT
#part.PUSH_L
if (@==0)
exit 1
else
call compute
exit \8
endif
#compute
\51 = 3
$902 = 9
if (\(50+@)==1+2 && $(901+\5)>2*4 && (_FRAME_>=0 || 1/0))
call calculate
else
exit 88
endif
#calculate
\8 = (8 * \5 * 60 / 100)
\8 += 3 + _FRAME_
""")
    (root/"chart.fes").write_text("""#DEFINE
BUTTON marks[2]
#OBJECT FILE PL PRI DISP ENABLE ID.0
marks face plane 1 1 1 0
#START
plane fade 17 0 255
marks[0] settbl 0 100+(3*$44)
marks[1] settbl 1 200+20+$44
next WAIT
#WAIT
#EXIT
plane fade 23 255 0
exit 0
""")
    exe=root/"fes.exe"
    subprocess.run(["gcc","-O2","fes_test.c","source/assets.c","-lz","-o",exe],check=True)
    subprocess.run([exe],cwd=root,check=True)

# Generated menu with deliberately different assets, frame IDs and durations.
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    exe=root/"title.exe"
    subprocess.run(["gcc","-O2","title_test.c","source/assets.c","-lz","-lm","-o",exe],check=True)
    data=["bg cover 7 pl[0] 0 2 255","#IN2","pl[0] fade 12 0 255","wait 12","bg disp 1"]
    for group,actions in [("NORMAL",["GO_STORY","GO_LOAD","CONFIG","OMAKE","CHECK_QUIT"]),
                          ("EX",["GO_EX_CG","GO_EX_SCENE","GO_EX_MUSIC",None,"GO_EX_AFTER","RET_EX"])]:
        buttons=[f"{group}[{i}]" for i in range(len(actions))]
        data.append("#OBJECT")
        data.extend(f"{key} sample 71 72 73 74 100" for key in buttons)
        data.append("#SETBTN_"+group)
        for key in buttons:
            data.extend([key+" pos @+15 0",key+" move 6 @-15 0",key+" fade 6 0 255","wait 3"])
        data.append("#WAIT_"+group)
        for key,action in zip(buttons,actions):
            data.extend(["if (_CLICK_L_=="+key+")","next "+action if action else "opensite disabled","endif"])
    (root/"title.fes").write_text("\n".join(data))
    result=subprocess.check_output([exe],cwd=root,text=True)
    assert "intro=12 frames=18,21 bg=cover:7" in result and "start=3 dx=-15 action=1" in result
    print("Title tracks / timing / action dispatch OK")

# 1x1 strip with four padded planes. Only the last plane sets the first pixel.
import struct,zlib
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    exe=root/"strip.exe"
    subprocess.run(["gcc","-I.","-x","c","-","-lz","-o",exe],input=r"""
#include "source/assets.c"
int main(void){
 B buf[2100],out[4]={0};
 int n=fread(buf,1,sizeof buf,stdin);
 return !unpack(buf,n,out,4,1,4)||out[0]!=1||out[1]||out[2]||out[3];
}
""",text=True,check=True)
    for size in (4,1024,512):
        raw=bytearray(size)
        raw[size*3//4]=2
        bits="1"+("0"*(size.bit_length()-1)+bin(size)[2:])*2
        ctrl=int(bits[::-1],2).to_bytes((len(bits)+7)//8,"little")
        a,b=zlib.compress(raw),zlib.compress(ctrl)
        payload=struct.pack("<6I",0,1,len(a),size,len(b),len(ctrl))+a+b
        assert subprocess.run([exe],input=payload).returncode==(size==512)
    print("HG-3 compact / padded / invalid strip OK")

with tempfile.TemporaryDirectory() as tmp:
    exe=Path(tmp)/"slot.exe"
    subprocess.run(["gcc","slot_test.c","-o",exe],check=True)
    subprocess.run([exe],cwd=tmp,check=True)

def replay_fixture(dst):
    import struct,zlib
    data, offsets = bytearray(), bytearray()
    for tag,value in [(48,b"fex sel pick 42"),(32,b"Selected"),(2,b""),(48,b"end_of_kaisou")]:
        offsets.extend(struct.pack("<I",len(data)))
        data.extend(bytes((1,tag))+value+b"\0")
    body=struct.pack("<4I",len(offsets)+len(data),0,0,len(offsets))+offsets+data
    blob=zlib.compress(body)
    scene=struct.pack("<8sII",b"CatScene",len(blob),len(body))+blob
    (dst/"qa.int").write_bytes(struct.pack("<4sI64sII",b"KIF",1,b"qa_pick.cst",80,len(scene))+scene)
    (dst/"scripts.txt").write_text("demo.int\nqa.int\n")
    (dst/"choices.txt").write_text("pick 1 First\npick 7 Second\n")

with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    replay_fixture(root)
    exe=root/"collection.exe"
    (root/"extra.index").write_text("C 0 scene0\nC 1 scene1\nM 0 track0\n")
    subprocess.run(["gcc","-I.","-x","c","-","-lz","-o",exe],input=r"""
#include "source/runtime.h"
#include <assert.h>
static void initNames(void){}
#include "source/recollection.h"
int main(void){
 static Page pages[64];
 nums[42]=91;pages[63].text[0]=77;
 assert(!beginCollectionScene(pages,"missing.cst"));
 assert(beginCollectionScene(pages,"qa_pick.cst"));
 assert(advance(pages)==2&&pendingVar==42);
 answerForm(7);assert(advance(pages)==1&&nums[42]==7);
 assert(advance(pages)==0);endCollectionScene(pages);
 assert(nums[42]==91&&pages[63].text[0]==77&&!galleryPlayback);
 assert(beginCollectionScene(pages,"qa_pick.cst")&&advance(pages)==2);
 endCollectionScene(pages);assert(pendingVar==-1&&!pendingForm[0]&&nums[42]==91);
 assert(galleryInit("./")&&!galleryKey('C',0));
 galleryMark('C',"scene0");assert(galleryFlush());
 galleryPlayback=1;galleryMark('C',"scene1");galleryPlayback=0;
 assert(!galleryKey('C',1)&&!collectionDirty);
 galleryMark('M',"track0");assert(galleryFlush());
 assert(galleryInit("./")&&galleryKey('C',0)&&galleryKey('M',0)&&!galleryKey('C',1));
 FILE *f=fopen("collection0.bin","wb");assert(f);fclose(f);
 assert(galleryInit("./")&&galleryKey('C',0)&&!galleryKey('M',0));
 puts("Gallery unlock / replay isolation / backup recovery OK");
}
""",text=True,check=True)
    subprocess.run([exe],cwd=root,check=True)

from extra_index import build_extra, cg_entries
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    src=root/"assets";src.mkdir()
    data=struct.pack("<III",0,0,1)+struct.pack("<I64sI64s64s",0,b"group",2,b"view_a",b"view_b")
    (src/"cglist_n.dat").write_bytes(data)
    (src/"ex_music.fes").write_text("bgm sndtbl 03 sample 1\n")
    (src/"ex_replaymode.fes").write_text("#REPLAY_CST_SET\nif ($900==2)\nstrvar 200 clip\nendif\n")
    assert build_extra(src,root)==4
    original=(root/"extra.index").read_bytes()
    assert original==b"C 0 view_a\nC 0 view_b\nM 3 sample\nR 1 clip.cst\n"
    assert not build_extra(src,root) and original==(root/"extra.index").read_bytes()
    (root/"extra.index").unlink()
    (root/"collection0.bin").touch()
    assert not build_extra(src,root) and not (root/"extra.index").exists()
    try:
        list(cg_entries(data[:-1]))
    except ValueError:
        pass
    else:
        raise AssertionError("accepted incomplete group")
    print("Extra index / manual preservation / malformed group OK")
