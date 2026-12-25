#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      compliance.py
#       Purpose :   Check the Lynx emulator (on the board, or the runtime) against the hardware.
#       Date :      16th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       compliance.py -r            the runtime (started with -control)
#       compliance.py               the board
#
#       What is checked is from documents/hardware.md. Much of it is also what the zx84
#       emulator's own tests (github.com/damieng-zx/zx84, tests/lynx) check ; the checks are
#       written from here, not copied. It restarts the Lynx, and leaves it as a 48K.
#

import sys,time,os
sys.dont_write_bytecode = True
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),"../../scripts"))
import control as K

passed = failed = 0

def Check(what,got,expected):
    global passed,failed
    ok = expected(got) if callable(expected) else got == expected
    passed,failed = passed + (1 if ok else 0),failed + (0 if ok else 1)
    if not ok:
        print("FAILED  {0} : got {1}{2}".format(what,got,"" if callable(expected) else ", not {0}".format(expected)))

class Lynx:
    def __init__(self,link):
        self.link,self.storage = link,K.Storage(link)
    def Do(self,*words):
        return self.link.Command(*words)
    def Out(self,port,value):
        self.Do("PORT","{0:X}".format(port),"{0:X}".format(value))
    def In(self,port):
        return int(self.Do("PORT","{0:X}".format(port)),16)
    def Read(self,address,count = 1,real = False):                              # real : whatever the banks
        data = bytes.fromhex(self.Do("MEMREAD" if real else "PEEK","{0:X}".format(address),"{0:X}".format(count)))
        return data[0] if count == 1 else data
    def Write(self,address,data,real = False):
        data = bytes([data]) if isinstance(data,int) else bytes(data)
        for i in range(0,len(data),4096):
            self.Do("MEMWRITE" if real else "POKE","{0:X}".format(address + i),K.Hex(data[i:i+4096]))
    def Start(self,model):
        self.Do("RESUME")
        self.Do("MACHINE",2 if model == 96 else 0)
        K.WaitReady(self.link)
        self.Do("PAUSE")
    def Type(self,text):
        self.Do("TYPE",K.Name(text));K.WaitReady(self.link)
    def Key(self,usb = None):                                                   # Hold one down, or none
        if usb is None: self.Do("KEYS","0")
        elif usb >= 0xE0: self.Do("KEYS","{0:X}".format(1 << (usb - 0xE0)))
        else: self.Do("KEYS","0","{0:02X}".format(usb))
    def Run(self,code,seconds,latch = 0x10):                                    # Code at $9000, with no ROM
        self.Out(0x80,0);self.Out(0x7F,latch)
        self.Write(0x9000,bytes.fromhex(code))
        self.Do("SETREG","PC","9000");self.Do("SETREG","SP","9FF0")
        self.Do("RESUME");time.sleep(seconds);self.Do("PAUSE")

USER,BLUE,RED,ALTGREEN,GREEN,ROM = 0x00000,0x10000,0x12000,0x20000,0x22000,0x30000
WRITE_ALL = 0x3E                                                                # Port $7F : write banks 1-3, read nothing
READ_USER,READ_VIDEO = 0x10,0x70

def Memory(x,model):
    name = "{0}K ".format(model)
    x.Out(0x80,0);x.Out(0x7F,0)
    Check(name + "ROM at $0000",x.Read(0,64),x.Read(ROM,64,True))
    Check(name + "$4000 is " + ("empty" if model == 48 else "ROM"),x.Read(0x4000,16),
                                        b"\xFF" * 16 if model == 48 else x.Read(ROM + 0x4000,16,True))
    x.Write(0x0100,0x5A)
    Check(name + "a write under the ROM goes to user RAM",x.Read(USER + (0x6100 if model == 48 else 0x0100),1,True) if model == 96 else 0x5A,0x5A)
    Check(name + "the ROM is still read",x.Read(0x0100),x.Read(ROM + 0x0100,1,True))
    x.Write(0x8123,0xC3)
    Check(name + "user RAM",(x.Read(0x8123),x.Read(USER + 0x8123,1,True)),(0xC3,0xC3))
    for plane in (BLUE,RED,ALTGREEN,GREEN):
        x.Write(plane,bytes(0x2000),True)
    x.Out(0x7F,WRITE_ALL);x.Write(0x8050,0x77)
    Check(name + "no video RAM without VSEL",(x.Read(BLUE + 0x50,1,True),x.Read(ALTGREEN + 0x50,1,True)),(0,0))
    x.Out(0x80,0x20)                                                       # One write, every bank
    x.Write(0x9234,0xA5);x.Write(0xD678,0x5A)
    Check(name + "A14 = 0 writes blue and the alternate green",(x.Read(BLUE + 0x1234,1,True),x.Read(ALTGREEN + 0x1234,1,True)),(0xA5,0xA5))
    Check(name + "A14 = 1 writes red and green",(x.Read(RED + 0x1678,1,True),x.Read(GREEN + 0x1678,1,True)),(0x5A,0x5A))
    Check(name + "and user RAM",x.Read(USER + 0x9234,1,True),0xA5)
    x.Write(0xA010,0x3C)
    Check(name + "A13 and A15 are not decoded for a plane",(x.Read(BLUE + 0x10,1,True),x.Read(RED + 0x10,1,True)),(0x3C,0))
    x.Out(0x80,0x24);x.Write(0x8020,0x11)
    Check(name + "port $80 bit 2 stops bank 2",(x.Read(BLUE + 0x20,1,True),x.Read(ALTGREEN + 0x20,1,True)),(0,0x11))
    x.Out(0x80,0x28);x.Write(0x8030,0x22)
    Check(name + "port $80 bit 3 stops bank 3",(x.Read(BLUE + 0x30,1,True),x.Read(ALTGREEN + 0x30,1,True)),(0x22,0))
    x.Write(BLUE + 0x40,0xB1,True);x.Write(RED + 0x40,0xB2,True);x.Write(ALTGREEN + 0x40,0xB3,True);x.Write(GREEN + 0x40,0xB4,True)
    x.Out(0x7F,READ_VIDEO)
    x.Out(0x80,0x28)
    Check(name + "reading bank 2",[x.Read(a) for a in (0x0040,0x4040,0x8040,0xC040)],[0xB1,0xB2,0xB1,0xB2])
    x.Out(0x80,0x24)
    Check(name + "reading bank 3",[x.Read(a) for a in (0x0040,0x4040)],[0xB3,0xB4])
    x.Out(0x80,0);x.Out(0x7F,READ_USER);x.Write(0x7000,0x66)
    Check(name + "user RAM alone",x.Read(0x7000),0x66)
    if model == 96:
        x.Write(0x0000,0x99);x.Write(0xC000,0x98)
        Check("96K user RAM at $0000 and $C000",(x.Read(0x0000),x.Read(0xC000)),(0x99,0x98))
    x.Out(0x7F,0)

KEYS = { 0x04:"a",0x05:"b",0x16:"s",0x14:"q",0x1D:"z",0x1E:"1",0x27:"0",0x2C:" ",0x28:"\r",0x36:",",0x37:".",0x38:"/",0x33:";" }

def Ports(x):
    rows = lambda: [x.In((row << 8) | 0x80) for row in range(10)]
    Check("no keys down",rows(),[0xFF] * 10)
    table = x.Read(ROM + 0x0A76,60,True)                                        # The ROM's own table of the keys
    for usb,char in KEYS.items():
        x.Key(usb);x.Do("RESUME");time.sleep(0.06);x.Do("PAUSE")
        down = [(r,b) for r,v in enumerate(rows()) for b in range(8) if not v & (1 << b)]
        x.Key()
        Check("key {0!r}".format(char),chr(table[down[0][0] * 6 + down[0][1]]).lower() if len(down) == 1 and down[0][1] < 6 else down,char)
    for usb in (0xE1,0xE5):
        x.Key(usb);x.Do("RESUME");time.sleep(0.06);x.Do("PAUSE")
        Check("SHIFT",rows(),[0x7F] + [0xFF] * 9)
        x.Key();x.Do("RESUME");time.sleep(0.06);x.Do("PAUSE")
    Check("rows 10-15 are empty",[x.In((r << 8) | 0x80) for r in range(10,16)],[0xFF] * 6)
    Check("port $86 is not driven",x.In(0x86),0xFF)
    old = []
    for register,value in ((14,0x12),(15,0x34)):
        x.Out(0x86,register);old.append(x.In(0x87));x.Out(0x87,value)
        Check("6845 R{0} reads back".format(register),x.In(0x87),value)
        x.Out(0x87,old[-1])
    Check("no disk ports",[x.In(p) for p in range(0x50,0x54)],[0xFF] * 4)
    for usb,value in ((0x60,0xFE),(0x5A,0xFD),(0x5C,0xFB),(0x5E,0xF7),(0x62,0xDF)):
        x.Key(usb);x.Do("RESUME");time.sleep(0.06);x.Do("PAUSE")
        Check("the keypad as the left joystick",(x.In(0x7A),x.In(0x7B)),(value,0xFF))
        x.Key()
    x.Do("RESUME");time.sleep(0.06);x.Do("PAUSE")

#
#       An IM 2 interrupt routine (the bus is $FF : the vector is at $91FF) keeps HL, which
#       counts times round a loop, at $9102, and counts interrupts at $9100. The loop is
#       mostly NOPs : CURSOR only holds /INT for a character, 5 T-states, and the Z80 looks at
#       it as each instruction ends, so one can be missed in a loop of longer ones.
#
LOOP = "F3 3E91 ED47 ED5E 210093 22FF91 210000 FB " + "00" * 60 + "23 18C1"
ISR = "220291 2A0091 23 220091 210000 FB C9"

def Timing(x):
    word = lambda a: int.from_bytes(x.Read(a,2),"little")
    def Go(seconds,latch = 0x10):
        x.Out(0x80,0);x.Out(0x7F,latch)
        x.Write(0x9100,bytes(4));x.Write(0x9300,bytes.fromhex(ISR))
        x.Run(LOOP.replace(" ",""),seconds,latch)
    for latch,loop,what in ((0x10,258,"a frame is 314 lines of 256 T-states"),(0x00,258 + 62,"each opcode fetch waits once with the ROMs on")):
        Go(0.2,latch)
        counts = []
        for i in range(8):
            counts.append(word(0x9102));x.Do("RESUME");time.sleep(0.05);x.Do("PAUSE")
        counts = [c for c in counts if c > 0]                                   # (0 : before any)
        expected = (314 * 256 - 100) / loop
        Check("{0} ({1:.1f} loops)".format(what,expected),min(counts),lambda v: abs(v - expected) < 1.2)
    Go(0.4);a = word(0x9100)
    Check("an interrupt each frame",a,lambda v: 10 <= v <= 30)
    x.Key(0x48)
    Go(0.2);a = word(0x9100)
    Check("BREAK holds /INT",a,lambda v: v > 4000)
    x.Key();x.Do("RESUME");time.sleep(0.1);x.Do("PAUSE");a = word(0x9100)
    x.Do("RESUME");time.sleep(0.4);x.Do("PAUSE")
    Check("until it is let go",(word(0x9100) - a) & 0xFFFF,lambda v: 10 <= v <= 30)

def Picture(x):
    for plane in (BLUE,RED,ALTGREEN,GREEN):
        x.Write(plane,bytes(0x2000),True)
    x.Write(RED,[0x8F,0xFF],True);x.Write(GREEN,[0x4F,0xFF],True);x.Write(BLUE,[0x20,0xFF],True)
    x.Write(GREEN + 100 * 32 + 31,0x01,True);x.Write(ALTGREEN + 50 * 32,0xFF,True)
    def Shot():
        x.Do("RESUME");time.sleep(0.15);x.Do("PAUSE")
        rows = K.Picture(x.link)
        def At(px,line):
            o = (128 + px * 4 + 2) * 3
            return tuple(1 if v > 140 else 0 for v in rows[(line * 720 + 360) // 252][o:o+3])
        return At
    x.Run("18FE",0.05)
    at = Shot()
    Check("the planes' colours",[at(i,0) for i in (0,1,2,3,4,8)],[(1,0,0),(0,1,0),(0,0,1),(0,0,0),(1,1,0),(1,1,1)])
    Check("32 bytes a line, 256 across",(at(255,100),at(254,100),at(255,99),at(255,101)),((0,1,0),(0,0,0),(0,0,0),(0,0,0)))
    Check("black outside",(at(-1,0),at(256,100)),((0,0,0),(0,0,0)))
    Check("the alternate green is not shown",at(3,50),(0,0,0))
    x.Out(0x80,0x10)
    at = Shot()
    Check("until port $80 bit 4",(at(3,50),at(255,100)),((0,1,0),(0,0,0)))
    x.Run("3E20 D380 18FE".replace(" ",""),0.05)
    at = Shot()
    Check("VSEL blanks the picture",(at(8,0) != (1,1,1)),True)
    x.Out(0x80,0)

def Basic(x,model):
    x.Start(model);x.Do("RESUME")
    name = "ZZTEST{0}".format(model)
    for line in ('10 FOR I=1 TO 3','20 PRINT I*I;" ";','30 NEXT I','SAVE "'+name+'"','NEW','LOAD "'+name+'"','LIST','RUN'):
        x.Type(line + "\n")
    text = K.ScreenText(x.Do("SCREEN"))
    Check("{0}K BASIC saves, loads and runs".format(model),"20 PRINT" in " ".join(text) and any(l.split()[:3] == ["1","4","9"] for l in text),True)
    x.Do("PUT")
    x.storage.Delete("saved/" + name.lower() + ".tap")

def Main():
    port = next((a for a in sys.argv[1:] if a.startswith("tcp:")),K.RUNTIME_PORT if "-r" in sys.argv else K.DEFAULT_PORT)
    x = Lynx(K.Link(port))
    try:
        for model in (48,96):
            x.Start(model);Memory(x,model)
        x.Start(48);Ports(x);Timing(x)
        x.Start(48);Picture(x)
        for model in (48,96):
            Basic(x,model)
        x.Do("MACHINE",0)
    finally:
        x.Do("RESUME")
        x.link.Close()
    print("{0} passed, {1} failed".format(passed,failed))
    return 1 if failed else 0

if __name__ == "__main__":
    sys.exit(Main())
