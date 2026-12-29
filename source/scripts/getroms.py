# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      getroms.py
#       Purpose :   Finds the Lynx's ROMs among your files, whatever they are called.
#       Date :      25th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 getroms.py <directory or .zip> [...]
#
#       They can't be downloaded from anywhere that is known to be allowed to give them away, so this looks
#       through what you have, and in zip files, for the right ones, by their SHA-256. They are put in
#       build/roms/camputers-lynx with their right names, where the PC's emulator looks as well as in /systems/roms/camputers-lynx
#       on its storage. "control.py roms" sends them from there to the SD card. See documents/roms.md.
#
import hashlib,os,sys,zipfile

TARGET = os.path.join(os.path.dirname(os.path.abspath(__file__)),"../../build/roms/camputers-lynx")
ROMS = {                                                                        # Bytes, and SHA-256
    "lynx48k-set1.rom":(16384,"d00c3eaafa93d180fac496b6335e5aff727e8835bfb408d1679fd33ef66f834d"),
    "lynx48k-set2.rom":(16384,"43d3e8004446ba2bf4e06efeaf17fe6c156247b34ca9a2e12aa798702a20919e"),
    "lynx96k.rom":(20480,"b6ffdf46769a613b365ea411166121c08b7b058107dc4e750a4a0da1c16f7ae2"),
}
CHIPS = {                                                                       # The chips each is made of, joined
    "lynx48k-set1.rom":[(8192,"4644d0fb5d86f5ac0a5616986e5452d6477173a8778d8550bc11d09eae89443d"),
                        (8192,"dfdc4e4eb76af15ce2472835348ca7a0fe3d667a12b2873d344c18df358f68bf")],
    "lynx48k-set2.rom":[(8192,"8854e67b6527e17bb138a930b7be0fbd3ffbd5a67e1375180c946f4394f36fc9"),
                        (8192,"8eb1688944df5788651ec70b1f3ac9e838fb0d7dc60c01392237eef6ea359c40")],
    "lynx96k.rom":[(8192,"229730e9e7a13c7937f5f975f3f98364127d2b5a4f259591ac341c38ae853828"),
                        (8192,"0cf233fe62ed6e6166d790750af894615931e06c69671cfbc737105f8780c680"),
                        (4096,"1211b64a06fe2cb97c39d09d56d138e883ae47d5234e9b9fe553b5978725644e")],
}

def Files(source):                                                              # (where, size, a function to read it) of each
    if os.path.isfile(source): paths = [source]
    else: paths = [os.path.join(base,name) for base,_,names in os.walk(source) for name in sorted(names)]
    for path in paths:
        if path.lower().endswith(".zip") and zipfile.is_zipfile(path):
            with zipfile.ZipFile(path) as z:
                for info in z.infolist(): yield path + " : " + info.filename,info.file_size,lambda: z.read(info)
        else: yield path,os.path.getsize(path),lambda: open(path,"rb").read()

def Main(sources):
    wanted = { (size,sha):name for name,(size,sha) in ROMS.items() }
    sizes = { size for size,_ in ROMS.values() }
    chips = { chip:None for name in CHIPS for chip in CHIPS[name] }
    sizes |= { size for size,_ in chips }
    found = set()
    for source in sources:
        for where,size,read in Files(source):
            if size not in sizes: continue
            data = read()
            key = (size,hashlib.sha256(data).hexdigest())
            if key in chips: chips[key] = data
            name = wanted.get(key)
            if name is None or name in found: continue
            os.makedirs(TARGET,exist_ok = True)
            with open(os.path.join(TARGET,name),"wb") as f: f.write(data)
            found.add(name);print("{0} : {1}".format(name,where))
    for name in ROMS:
        data = [chips[chip] for chip in CHIPS[name]]
        if name in found or None in data: continue
        os.makedirs(TARGET,exist_ok = True)
        with open(os.path.join(TARGET,name),"wb") as f: f.write(b"".join(data))
        found.add(name);print("{0} : joined from its chips".format(name))
    missing = [name for name in ROMS if name not in found]
    if missing: sys.exit("Not found : " + ", ".join(missing))
    print("{0} ROMs, in {1}".format(len(ROMS),os.path.normpath(TARGET)))

if __name__ == "__main__":
    if len(sys.argv) < 2: sys.exit("usage : getroms.py <directory or .zip> [...]")
    Main(sys.argv[1:])
