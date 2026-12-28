"""Offline verifier for the exact supported ACC DLL. No executable loading or writes."""
import hashlib, json, pathlib, struct, sys
data = json.loads(pathlib.Path(__file__).with_name("acc249_map.json").read_text())
if len(sys.argv) != 2:
    raise SystemExit("Usage: python tools/verify_acc249.py path/to/AlternateConversationCamera.dll")
b = pathlib.Path(sys.argv[1]).read_bytes()
def need(v, msg):
    if not v:
        raise SystemExit(msg)
need(len(b) == 288256 and hashlib.sha256(b).hexdigest() == data["sha256"], "Unsupported file (SHA-256/size)")
pe = struct.unpack_from("<I", b, 0x3c)[0]
need(b[pe:pe+4] == b"PE\0\0", "Invalid PE")
machine, count = struct.unpack_from("<HH", b, pe+4)
optional = pe+24
opt_size = struct.unpack_from("<H", b, pe+20)[0]
need(machine == 0x8664 and struct.unpack_from("<H",b,optional)[0] == 0x20b, "Not PE64")
need(struct.unpack_from("<I",b,optional+56)[0] == data["imageSize"], "Image size mismatch")
sections = {}
for i in range(count):
    p = optional+opt_size+40*i
    name=b[p:p+8].rstrip(b"\0").decode()
    vs, va, rs, ra=struct.unpack_from("<IIII",b,p+8)
    sections[name]=[va,vs,ra,rs]
need(sections == data["sections"], "Section layout mismatch")
def image_bytes(rva, n):
    for va,vs,ra,rs in sections.values():
        if va<=rva and rva+n<=va+min(vs,rs):
            return b[ra+rva-va:ra+rva-va+n]
    raise SystemExit("RVA not backed by file data")
code = image_bytes(data["codeStart"],data["codeSize"])
need(hashlib.sha256(code).hexdigest()==data["signature"], "Loader hash mismatch")
# Loader window must contain no base-relocated addresses.
reloc_rva,reloc_size=struct.unpack_from("<II",b,optional+112+5*8)
reloc=image_bytes(reloc_rva,reloc_size)
pos=0
while pos+8<=len(reloc):
    page,size=struct.unpack_from("<II",reloc,pos)
    need(size>=8 and pos+size<=len(reloc),"Invalid relocation block")
    for off in range(pos+8,pos+size,2):
        item=struct.unpack_from("<H",reloc,off)[0]
        if item>>12:
            rva=page+(item&0xfff)
            need(not (rva<data["codeStart"]+data["codeSize"] and rva+8>data["codeStart"]), "Loader contains relocation")
    pos+=size
seen=set()
for e in data["mapping"]:
    prefix={"Bool8":b"\x0f\x95\x05","F32":b"\xf3\x0f\x11\x05","I32":b"\x89\x05"}[e["type"]]
    store=image_bytes(e["storeRva"],len(prefix)+4)
    need(store.startswith(prefix),f"Incorrect store instruction: {e['key']} ({store.hex()})")
    target=e["storeRva"]+len(store)+struct.unpack_from("<i",store,len(prefix))[0]
    need(target==e["rva"],f"Incorrect store target: {e['key']}")
    width=1 if e["type"]=="Bool8" else 4
    va,vs,_,_=sections[".data"]
    need(va<=target and target+width<=va+vs and target%width==0 and not (seen&set(range(target,target+width))),"Unsafe field range")
    seen.update(range(target,target+width))
    print(f"{e['key']}: {target:#x} {e['type']} OK")
print("PASS: exact DLL image, relocation-free loader signature, and all 26 settings stores verified.")
