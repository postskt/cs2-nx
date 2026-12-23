"""Compile a bounded, static FES selection form to the runtime's profile tables."""
import re, zlib
from pathlib import Path

def read_source(path):
    b=path.read_bytes()
    if b.startswith(b"FES"):
        d=zlib.decompressobj()
        b=d.decompress(b[16:],2097153)
        if not d.eof or len(b)>2097152:
            raise ValueError("Truncated or oversized FES")
    return b.decode("cp932")

def compile_form(name,source):
    if not re.fullmatch(r"[\w-]{1,60}",name,re.ASCII):
        raise ValueError("Invalid form name")
    sections={}
    section=None
    for line in source.splitlines():
        line=line.split(';')[0].strip()
        if not line:
            continue
        if line.startswith('#'):
            section=line[1:].lower()
            sections.setdefault(section,[])
        elif section:
            sections[section].append(line)
    images=set()
    buttons=set()
    for decl in sections.get("define",[]):
        m=re.fullmatch(r"(IMAGE|BUTTON)\s+(\w+)(?:\[(\d+)\])?",decl,re.I)
        if not m:
            continue
        keys=images if m[1].lower()=="image" else buttons
        if m[3] and int(m[3])>256:
            raise ValueError("Too many objects")
        keys.update([m[2]] if not m[3] else [f"{m[2]}[{i}]" for i in range(int(m[3]))])
    parts={}
    for key,lines in sections.items():
        if not key.startswith("object file id.0"):
            continue
        for line in lines:
            fields=line.split()
            if len(fields)<3 or fields[0] not in images|buttons:
                continue
            obj,file,frame=fields[:3]
            if not re.fullmatch(r"[A-Za-z0-9_-]{1,47}",file):
                raise ValueError("Dynamic file")
            hot=int(fields[3]) if obj in buttons else 0
            if obj in images and re.fullmatch(r"\$\d{1,3}([+-]\d{1,4})?",frame):
                parts[obj]=[file.lower(),frame,0,0,0]
            else:
                parts[obj]=[file.lower(),int(frame),hot,0,0]
    stores={}
    enter=[]
    def handler(lines,depth=0):
        if depth>12:
            raise ValueError("Recursive handler")
        writes=[]
        for line in lines:
            if re.fullmatch(r"(exit|next) \w+",line,re.I):
                code=resolve(line,depth+1)
                if writes:
                    stores.setdefault(code,[]).extend(writes)
                return code
            assign=re.fullmatch(r"\$(\d{1,3}) = (-?\d{1,6})",line)
            if assign:
                writes.append(assign.groups())
            elif not decoration(line):
                raise ValueError("Dynamic handler")
        raise ValueError("No exit")
    def decoration(line):
        if line.lower().startswith("call "):
            sub=sections.get(line.split()[1].lower(),[])
            return bool(sub) and all(re.fullmatch(r"\S+ (enable|setid) [01]",v) for v in sub)
        return re.fullmatch(r"(?:\S+ (?:disp 1|draw \d+|fade \d+ \d+ \d+|setid [01])|wait(?: \d+)?|keyskip off|baseimg \w+)",line,re.I)
    def resolve(action,depth=0):
        if depth>12:
            raise ValueError("Cyclic event")
        if re.fullmatch(r"exit \d+",action,re.I):
            return int(action.split()[1])
        if re.fullmatch(r"next \w+",action,re.I):
            lines=sections[action.split()[1].lower()]
            return handler(lines,depth+1)
        raise ValueError("Dynamic event")
    events={}
    for obj in parts:
        if obj in buttons and obj.lower()+".push_l" in sections:
            events[obj]=handler(sections[obj.lower()+".push_l"])
    cancel=None
    state="start"
    visited=set()
    while state not in visited:
        visited.add(state)
        lines=sections[state]
        i=0
        while i<len(lines):
            line=lines[i]
            i+=1
            if re.fullmatch(r"next \w+",line,re.I):
                state=line.split()[1].lower()
                break
            click=re.fullmatch(r"if\s*\(\s*_CLICK_L_\s*==\s*([\w\[\]]+)\s*\)",line,re.I)
            right=re.fullmatch(r"if\s*\(\s*_CLICK_R_\s*\)",line,re.I)
            if click or right:
                if i+1>=len(lines) or lines[i+1].lower()!="endif":
                    raise ValueError("Nested events")
                code=resolve(lines[i])
                if click:
                    if click[1] not in buttons or click[1] not in parts:
                        raise ValueError("Undefined button")
                    events[click[1]]=code
                else:
                    cancel=code
                i+=2
                continue
            pos=re.fullmatch(r"(\S+)\s+(?:pos|base)\s+(-?\d+)[,\s]+(-?\d+)",line,re.I)
            if pos and pos[1] in parts:
                parts[pos[1]][3:]=[int(pos[2]),int(pos[3])]
                continue
            assign=re.fullmatch(r"\$(\d{1,3}) = (-?\d{1,6})",line)
            if assign:
                enter.append(assign.groups())
                continue
            if not decoration(line):
                raise ValueError("Unsupported control flow")
        else:
            break
    bases=[v for k,v in parts.items() if k in images]
    if len(bases)!=1 or not 1<=len(events)<=16 or len(set(events.values()))!=len(events):
        raise ValueError("Expected one base and 1-16 distinct events")
    if cancel is not None and cancel not in events.values():
        raise ValueError("Cancel needs a matching button")
    layout=[f"[{name}]",f"base {bases[0][0]} {bases[0][1]}"]
    if isinstance(bases[0][1],str):
        match=re.fullmatch(r"\$(\d+)([+-]\d+)?",bases[0][1])
        layout[1]=f"basevar {bases[0][0]} {match[1]} {match[2] or 0}"
    layout.extend(f"enter {i} {v}" for i,v in enter)
    for code,items in stores.items():
        layout.extend(f"store {code} {i} {v}" for i,v in dict.fromkeys(items))
    if cancel is not None:
        layout.append(f"cancel {cancel}")
    choices=[]
    for obj,code in events.items():
        file,normal,hot,x,y=parts[obj]
        if not 0<=code<=65535 or not all(-32768<=v<=32767 for v in (normal,hot,x,y)):
            raise ValueError("Bad frame or coordinate")
        choices.append(f"{name} {code} {obj}")
        layout.append(f"button {code} {file} {normal} {hot} 0 0 0 {x} {y}")
    return choices,layout

def import_forms(src,dst):
    output=[[],[]]
    for path in sorted(src.iterdir()):
        if path.suffix.lower()!=".fes":
            continue
        try:
            rows=compile_form(path.stem,read_source(path))
            for group,data in zip(output,rows):
                group.extend(data)
        except (ValueError,KeyError,IndexError,zlib.error) as ex:
            print("Skipped",path.name,ex)
    for file,lines in zip(("choices.txt","forms.txt"),output):
        if lines:
            (dst/file).write_text("\n".join(lines)+"\n",encoding="cp932")
