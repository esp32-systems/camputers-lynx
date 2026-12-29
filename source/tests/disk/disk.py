#!/usr/bin/env python3
#
#       The 96K's disks : Lynx DOS formats a 200K and an 800K disk, saves a program, and in another run loads it from
#       one drive and saves it on the other. The files are then looked at.
#
#       python3 source/tests/disk/disk.py <directory with lynx96k.rom, the 48K's two, and lynxdos.rom>
#
import os,shutil,subprocess,sys,tempfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__),"../../.."))
ROMS = ["lynx48k-set1.rom","lynx48k-set2.rom","lynx96k.rom","lynxdos.rom"]

def Run(storage,text,frames,*disks):
    command = [ROOT + "/build/lynx","-storage",storage,"-headless","-96k","-speed","0","-type",text,"-frames",str(frames)]
    for i,name in enumerate(disks): command += ["-disk" + str(i),"/" + name]
    environment = dict(os.environ,SDL_VIDEODRIVER = "dummy",SDL_AUDIODRIVER = "dummy")
    subprocess.run(command,env = environment,check = True,capture_output = True,timeout = 300)

def Check(what,ok):
    global failed
    print(("ok      " if ok else "FAILED  ") + what)
    failed += not ok

if len(sys.argv) != 2: sys.exit("disk.py <directory of ROMs>")
failed = 0
with tempfile.TemporaryDirectory() as storage:
    os.makedirs(storage + "/systems/roms/camputers-lynx")
    for name in ROMS: shutil.copy(os.path.join(sys.argv[1],name),storage + "/systems/roms/camputers-lynx/" + name)
    def Data(name): return open(os.path.join(storage,name),"rb").read()
    for name,size,frames in (("small.ldf",204800,9000),("large.ldf",819200,20000)):
        with open(os.path.join(storage,name),"wb") as f: f.write(bytes(size))
        marker = name[:5].upper() + " PROGRAM"
        Run(storage,'XROM\\nEXT FORMAT\\nY\\n10 PRINT "' + marker + '"\\nEXT SAVE "FIRST"\\n',frames,name)
        data = Data(name)
        Check(name + " : its size is the same",len(data) == size)
        Check(name + " : every track is formatted",all(any(data[i:i + 5120]) for i in range(0,size,5120)))
        Check(name + " : the program is on it",marker.encode() in data and b"FIRST" in data)
    Run(storage,'XROM\\nEXT LOAD "A:FIRST"\\nEXT SAVE "B:SECOND"\\n',5000,"small.ldf","large.ldf")
    data = Data("large.ldf")
    Check("Loaded from A, and saved on B",b"SMALL PROGRAM" in data and b"SECOND" in data and b"LARGE PROGRAM" in data)
sys.exit(1 if failed else 0)
