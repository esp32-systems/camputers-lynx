#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      machine.py
#       Purpose :   What belongs to the Lynx in control.py.
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       control.py is the same in every emulator. The settings, and what they do, are at its start.
#
# *******************************************************************************************
# *******************************************************************************************

import time
from control import *

NAME = "the Lynx"
GREETING = "LYNXCONTROL"
ROMS = "camputers-lynx"
HAS = "try sound regs load type joy screen menu"
FRAME_RATE = 50
PARTS = [("Z80","the Z80"),("Video","making the picture"),("Others","the 6845, sound and keyboard")]
REGISTERS = ["AF","BC","DE","HL","IX","IY","SP","PC","AF'","BC'","DE'","HL'","I","R","IM","IFF"]
FLAGS = ("AF","SZ5H3PNC")
JOYSTICK = { "up":0x01,"down":0x02,"left":0x04,"right":0x08,"fire":0x10 }
JOYSTICK_WORD = "JOY"
DRIVES = { "0":"0","1":"1" }
START_DIRECTORY = "/software/camputers-lynx"
BARE_NONE = True
LOAD_AT = None
TYPING = None
MEMORIES = { "real":("MEMREAD","MEMWRITE","whatever is paged : 0xxxx the 64K, 1xxxx blue and red, 2xxxx the greens, 3xxxx the ROM") }

ALIASES.update({ "in":"tape","memory":"peek real" }) # Old words for them

MACHINES = ["48k","48k2","96k"]                                                # MACHINE's
def ScreenText(reply):                                                          # SCREEN's rows
    columns,rows,text = reply.split()
    columns,text = int(columns,16),bytes.fromhex(text)
    return ["".join(chr(c) if 32 <= c < 127 else "~" for c in text[r * columns:(r + 1) * columns]).rstrip() for r in range(int(rows,16))]

def WaitReady(link,timeout = 60):                                               # Until all is typed, and BASIC waits for a line
    end = time.time() + timeout
    while link.Command("STATUS").split()[4:] != ["1"]:                          # (It has fewer while it waits for its ROMs.)
        if time.time() > end:
            raise ControlError("BASIC isn't ready")
        time.sleep(0.05)

def ScreenLines(link):
    return ScreenText(link.Command("SCREEN"))

@Command("tape [name | -]","what tape is in, or change it","media",(0,1))
def Tape(link,storage,words,args):
    if words: link.Command("PUT",*([] if words[0] == "-" else [ Name(words[0]) ]))
    print(Text(link.Command("IN")) or "nothing")

@Command("start <file>","put in a tape that is on the storage, and load it","media",(1,1))
def Start(link,storage,words,args):
    link.Command("TAPE",Name(words[0]),1,timeout = 60)

@Command("machine [48k|48k2|96k]","show the machine, or change it (48k2 has ROM set 2)",words = (0,1))
def MachineCommand(link,storage,words,args):
    Need(words,0,1,"machine [" + "|".join(MACHINES) + "]")
    if words and words[0] not in MACHINES: raise ControlError("It can be " + " or ".join(MACHINES))
    print(MACHINES[int(link.Command("MACHINE",*([MACHINES.index(words[0])] if words else [])),16)])

@Command("port <port> [value]","read a port, or write to it","memory",words = (1,2))
def PortCommand(link,storage,words,args):
    reply = link.Command("PORT",*("{0:X}".format(Number(w)) for w in words))
    if reply: print(reply)

@Command("ready","wait until all is typed, and BASIC is at its prompt")
def ReadyCommand(link,storage,words,args):
    WaitReady(link,args.timeout)

@Command("reset [cold]","reset the Lynx ; cold clears the memory",words = (0,1))
def ResetCommand(link,storage,words,args):
    link.Command("RESET",*(["1"] if words else []))

@Command("pages","the bank latch (port 7F) and the video latch (80)","memory")
def PagesCommand(link,storage,words,args):
    banks,video = link.Command("PAGES").split()
    print("Port 7F : {0}, port 80 : {1}".format(banks,video))
