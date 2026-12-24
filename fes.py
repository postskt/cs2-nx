"""Compile a bounded, static FES selection form to the runtime's profile tables."""
import re, zlib
from pathlib import Path

def read_source(path):
    return decode_source(path.read_bytes())

def decode_source(b):
    if b.startswith(b"FES"):
        d=zlib.decompressobj()
        b=d.decompress(b[16:],2097153)
        if not d.eof or len(b)>2097152:
            raise ValueError("Truncated or oversized FES")
    return b.decode("cp932")

def guarded(lines):
    """Lower nested numeric FES tests to the VM's guarded profile rows."""
    stack=[]
    for line in lines:
        if line.startswith("if "):
            expr=line[3:].strip()
            if not re.fullmatch(r"\([\d$()&|=!<> +\-]+\)",expr) or len(stack)>=10:
                raise ValueError("Unsupported layout condition")
            stack.append(expr.replace("$","#"))
        elif line=="endif":
            if not stack:
                raise ValueError("Unexpected endif")
            stack.pop()
        elif line=="else":
            raise ValueError("Unsupported layout else")
        else:
            prefix="if("+"&&".join(stack)+") " if stack else ""
            if len(prefix)>150:
                raise ValueError("Condition too long")
            yield prefix,line
    if stack:
        raise ValueError("Unclosed layout condition")

def indexed_layout(name,sections,images,buttons):
    r"""Handle arrays addressed as \(local+XBASE), \(local+YBASE)."""
    pos=re.compile(r"(\w+) pos \\\(\\(\d+)\+(\d+)\)([+-]\d+)? \\\(\\\2\+(\d+)\)")
    calls=[x.split()[1].lower() for x in sections.get("start",[]) if re.fullmatch(r"call \w+",x)]
    candidates=[sections[k] for k in calls if k in sections and any(pos.fullmatch(x) for x in sections[k])]
    if not candidates:
        return None
    if len(candidates)!=1:
        raise ValueError("Multiple coordinate tables")
    rows=list(guarded(candidates[0]))
    pins={}
    offsets=set()
    for _,line in rows:
        m=pos.fullmatch(line)
        if m:
            pins[m[1]]=int(m[2])
            offsets.add((int(m[3]),int(m[5])))
    if len(offsets)!=1 or sorted(pins.values())!=list(range(len(pins))) or len(pins)>16:
        raise ValueError("Unsupported pin slots")
    bases=offsets.pop()
    macros={x.split()[0]:int(x.split()[1]) for x in sections.get("macro",[]) if re.fullmatch(r"\w+ \d+",x)}
    objects={}
    for key,lines in sections.items():
        if key.startswith("object file id.0"):
            for line in lines:
                v=line.split()
                if len(v)>=4 and re.fullmatch(r"[\w-]{1,47}",v[1],re.ASCII):
                    objects[v[0]]=v
    bg,=[v for k,v in objects.items() if k in images and "[" not in k]
    layout=[f"[{name}]",f"base {bg[1]} {int(bg[2])}"]
    choices=[]
    enabled={}
    for call in calls:
        body=sections[call]
        if any(" enable 1" in l for l in body):
            for guard,line in guarded(body):
                if line.endswith(" enable 1"):
                    enabled[line.split()[0]]=guard
    for guard,line in rows:
        assign=re.fullmatch(r"\\(\d+) = (\w+)",line)
        if assign:
            slot=int(assign[1])
            val=int(assign[2]) if assign[2].isdigit() else macros[assign[2]]
            if slot<len(pins) and 0<=val<32:
                layout.append(guard+f"site {slot} {val}")
            else:
                axis,=[i for i,b in enumerate(bases) if b<=slot<b+32]
                layout.append(guard+f"axis {axis} {slot-bases[axis]} {val}")
        elif (m:=pos.fullmatch(line)):
            if m[4]:
                layout.append(guard+f"shift {pins[m[1]]} {m[4]}")
        elif " pri " in line:
            layout.append(guard+f"front {pins[line.split()[0]]}")
        elif not line.endswith(" lock 1"):
            raise ValueError("Unknown position operation")
    sounds={v[0]:v[1].lower() for line in sections.get("object file channel stype",[])
            if len(v:=line.split())>=2 and re.fullmatch(r"[a-zA-Z0-9_-]{1,47}",v[1])}
    tag_arrays=set()
    for obj,v in objects.items():
        if obj not in buttons or "[" in obj:
            continue
        push=sections[obj.lower()+".push_l"]
        target,=[l.split()[1].lower() for l in push if l.startswith("next ")]
        body=sections[target]
        result,=[int(l.split()[1]) for l in body if re.fullmatch(r"exit \d+",l)]
        if result>65535 or obj not in enabled:
            raise ValueError("Unresolved event")
        choices.append(enabled[obj]+f"{name} {result} {obj}")
        for l in body:
            if (m:=re.fullmatch(r"\$(\d{1,3}) = (-?\d+)",l)):
                layout.append(f"store {result} {m[1]} {m[2]}")
        kind="pin" if obj in pins else "button"
        record=f"{kind} {result} {v[1]} {int(v[2])} {int(v[3])}"
        if obj in pins:
            if result!=pins[obj]:
                raise ValueError("Pin code mismatch")
            for l in sections.get(obj.lower()+".focus",[]):
                if l.endswith(" play 1") and l.split()[0] in sounds:
                    cue="sound "+sounds[l.split()[0]]
                    if cue not in layout:
                        layout.append(cue)
                if l.startswith(obj+" arc "):
                    args=list(map(int,l.split()[2:]))
                    if len(args)!=5:
                        raise ValueError("Bad arc")
                    record+=" "+" ".join(map(str,args))
                if (m:=re.fullmatch(r"(\w+)\[\\\d+\] setid 1",l)):
                    tag_arrays.add(m[1])
        layout.append(record)
    for obj,v in objects.items():
        if (m:=re.fullmatch(r"(\w+)\[(\d+)\]",obj)) and m[1] in tag_arrays:
            layout.append(f"tag {int(m[2])} {v[1]} {int(v[2])} {int(v[3])}")
    if not len(pins)<=len(choices)<=16:
        raise ValueError("Missing pin events")
    return choices,layout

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
    indexed=indexed_layout(name,sections,images,buttons)
    if indexed:
        return indexed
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
