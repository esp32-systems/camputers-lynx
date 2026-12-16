#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      tap2wav.py
#       Purpose :   Make the sound a Lynx would SAVE a .tap as, as a .wav.
#       Date :      16th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 tap2wav.py [-s speed] [-r rate] <tap> <wav>
#
#       speed is TAPE's, 0 (the Lynx's own at start up) to 5 ; rate the .wav's samples a
#       second (44100). The .wav can be played into a real Lynx, or read back by wav2tap.py.
#
#       What the ROM does ($0B93 the leader, $0D67 a byte) : each block is a leader of zero
#       bytes and $A5, then its bytes. A byte is 8 bits, the top one first, and a bit is one
#       cycle of a sine wave written to the DAC from a table of 80 levels at $0D09 : a 1 steps
#       through it 'step' levels at a time, a 0 twice as fast, so a 0 is the shorter cycle.
#       Each level is held for 58 + 14 x delay T-states (4MHz, a wait in each opcode fetch).
#
import sys, struct, math, argparse

CLOCK = 4000000                                                                     # T-states a second
SPEEDS = { 0:(1,4,3),1:(1,1,4),2:(2,4,5),3:(2,2,6),4:(2,1,7),5:(3,2,8) }         # TAPE n : step, delay, leader x 256
TABLE = [round(32 - 30 * math.sin(2 * math.pi * (i + 1) / 80)) for i in range(80)]  # $0D09 : one cycle, 0 after it
BIT_OVERHEAD = 93                                                                   # T-states a bit outside its levels
BYTE_OVERHEAD = 230                                                                 # and a byte, calling $0D67
BLOCK_GAP = 0.05                                                                    # Seconds between a name and its body
FILE_GAP = 1.0                                                                      # and between files (the motor stops)

# *******************************************************************************************
#
#                       The blocks in a .tap (as lynx_tape.c finds them)
#
# *******************************************************************************************

def blocks(tap):
    """The blocks, each (bytes, True if a file ends after it)."""
    word = lambda at: tap[at] | (tap[at + 1] << 8) if at + 1 < len(tap) else 0
    found,p = [],0
    while p < len(tap):
        if tap[p] == 0xA5:                                                          # A leader's $A5 left in
            p += 1;continue
        if tap[p] == ord('"'):                                                      # A name
            q = p + 1
            while q < len(tap) and q < p + 80 and tap[q] != ord('"'):
                q += 1
            found.append((tap[p:q + 1],False))
            p = q + 1
            if p < len(tap) and tap[p] == 0xA5:
                p += 1
            continue
        kind,length = tap[p],word(p + 1)
        if kind == ord('B'):
            end = p + 3 + length + 3
        elif kind == ord('M'):
            end = p + 5 + length + 1
            if end < len(tap) and tap[end] == ord('N'):                             # Another M block follows
                found.append((tap[p:end + 1],False))
                p = end + 1;continue
            end += 3
        else:                                                                       # Not known (a program's own) : the rest
            end = len(tap)
        end = min(end,len(tap))
        found.append((tap[p:end],True))
        p = end
        while p < len(tap) and tap[p] != ord('"') and kind in (ord('B'),ord('M')):  # Bytes over
            p += 1
    return found

# *******************************************************************************************
#
#                                   The sound
#
# *******************************************************************************************

class Wave:
    def __init__(self,rate,speed):
        self.rate = rate
        self.step,self.delay,self.leader = SPEEDS[speed]
        self.delay = self.delay or 256
        self.level = 32                                                             # The DAC, at rest between bits
        self.t = 0.0                                                                # T-states made into samples
        self.samples = bytearray()
        self.total = 0.0                                                            # T-states so far
        self.bits = { b:self._bit(b) for b in (0,1) }

    def _bit(self,bit):
        """A bit's levels."""
        step = self.step if bit else self.step * 2
        return [TABLE[i] for i in range(0,80,step)]

    def hold(self,tStates,level = None):
        """The DAC at a level for a time."""
        if level is not None:
            self.level = level
        self.total += tStates
        n = int(self.total * self.rate / CLOCK) - len(self.samples) // 2
        if n > 0:
            v = struct.pack("<h",(self.level - 32) * 900)
            self.samples += v * n

    def byte(self,b):
        self.hold(BYTE_OVERHEAD)
        each = 58 + 14 * self.delay
        for i in range(7,-1,-1):
            self.hold(BIT_OVERHEAD)
            for level in self.bits[(b >> i) & 1]:
                self.hold(each,level)

    def block(self,data):
        for i in range(self.leader * 256):
            self.byte(0)
        self.byte(0xA5)
        for b in data:
            self.byte(b)

    def gap(self,seconds):
        self.hold(seconds * CLOCK,32)

    def write(self,name):
        with open(name,"wb") as f:
            f.write(b"RIFF" + struct.pack("<I",36 + len(self.samples)) + b"WAVE")
            f.write(b"fmt " + struct.pack("<IHHIIHH",16,1,1,self.rate,self.rate * 2,2,16))
            f.write(b"data" + struct.pack("<I",len(self.samples)))
            f.write(self.samples)

# *******************************************************************************************
#
#                                       Main
#
# *******************************************************************************************

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description = "Make the sound a Lynx would SAVE a .tap as.")
    parser.add_argument("-s","--speed",type = int,default = 0,choices = range(6),help = "TAPE's speed, 0-5 (0)")
    parser.add_argument("-r","--rate",type = int,default = 44100,help = "samples a second (44100)")
    parser.add_argument("tap")
    parser.add_argument("wav")
    args = parser.parse_args()
    found = blocks(open(args.tap,"rb").read())
    if not found:
        sys.exit("tap2wav.py : no blocks in " + args.tap)
    wave = Wave(args.rate,args.speed)
    wave.gap(0.5)
    for data,ends in found:
        wave.block(data)
        wave.gap(FILE_GAP if ends else BLOCK_GAP)
    wave.write(args.wav)
    print("{0} : {1} blocks, TAPE {2}, {3:.1f}s".format(args.wav,len(found),args.speed,wave.total / CLOCK))
