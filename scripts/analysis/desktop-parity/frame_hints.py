"""Match recorded CDB return addresses to nearby build-time strings in our symbol_level=0 CEF."""
from pathlib import Path
import hashlib
import re
import struct
import subprocess

dll=Path("libcef.dll")
data=dll.read_bytes()
print("Our CEF DLL",hashlib.sha256(data).hexdigest())
def fields(fmt,offset):
    return struct.unpack_from("<"+fmt,data,offset)
pe,=fields("I",60)
assert data[pe:pe+4]==b"PE\0\0"
count,=fields("H",pe+6)
size,=fields("H",pe+20)
opt=pe+24
assert fields("H",opt)==(0x20b,)
base,=fields("Q",opt+24)
sections=[fields("IIII",opt+size+40*i+8) for i in range(count)]
def raw(rva):
    for _,start,length,pos in sections:
        if start<=rva<start+length:
            return pos+rva-start
    raise ValueError(rva)
def name_at(rva):
    off=raw(rva)
    return data[off:off+200].split(b"\0")[0]
exp=raw(fields("I",opt+112)[0])
n,functions,names,ordinals=fields("IIII",exp+24)
exports={}
for i in range(n):
    key=name_at(fields("I",raw(names)+4*i)[0])
    index,=fields("H",raw(ordinals)+2*i)
    exports[key]=fields("I",raw(functions)+4*index)[0]

# Use the Windows x64 runtime function table so we start on instruction boundaries.
table,length=fields("II",opt+112+3*8)
start=raw(table)
spans=list(struct.iter_unpack("<III",data[start:start+length]))
def hints(symbol,offset):
    target=exports[symbol]+offset
    low,high,_=next(item for item in spans if item[0]<=target<item[1])
    begin=next(a for a,b,_ in spans if b>low-6000)
    text=subprocess.check_output(["objdump","-d","--start-address="+hex(base+begin),
                                  "--stop-address="+hex(base+high+6000),dll],text=True)
    print(symbol,hex(offset),"frame RVA",hex(target),"function",hex(low),hex(high))
    seen=set()
    for line in text.splitlines():
        found=re.search(r"^\s*([0-9a-f]+):.*#\s*(?:0x)?([0-9a-f]{8,})",line)
        if not found:continue
        pc,addr=[int(s,16)-base for s in found.groups()]
        try:value=name_at(addr)
        except ValueError:continue
        if not re.fullmatch(rb"[ -~]{5,199}",value) or value in seen:continue
        seen.add(value)
        print("inside" if low<=pc<high else "near",pc-target,ascii(value))
for offset in (0x2622a19,0x279f590,0x279f30a):
    hints(b"RelaunchChromeBrowserWithNewCommandLineIfNeeded",offset)
for offset in (0x130dd,0x102f4):
    hints(b"cef_zip_reader_create",offset)
