#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      maketap.py
#       Purpose :   Make a Lynx .tap file from a machine code program.
#       Date :      16th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 maketap.py -m <name> <address> <binary> <tap> [run address]
#
#       Addresses are hex. MLOAD "name" loads it and calls the run address (the load address
#       if it isn't given ; 0 to only load it).
#
#       The file is what the tape holds, without the leaders : the name in quotes, M, the
#       length, the address, the code, its bytes added up, E, the run address.
#
import sys

if len(sys.argv) not in (6,7) or sys.argv[1] != "-m":
    sys.exit("usage : maketap.py -m <name> <address> <binary> <tap> [run address]")
name,load = sys.argv[2],int(sys.argv[3],16)
code = open(sys.argv[4],"rb").read()
run = int(sys.argv[6],16) if len(sys.argv) == 7 else load
if len(code) == 0 or load + len(code) > 0x10000 or '"' in name:
    sys.exit("maketap.py : it doesn't fit, or a bad name")
word = lambda n: bytes([n & 0xFF,n >> 8])
tap = b'"' + name.encode("ascii") + b'"M' + word(len(code)) + word(load) + code
tap += bytes([sum(code) & 0xFF]) + b"E" + word(run)
open(sys.argv[5],"wb").write(tap)
print("{0} : \"{1}\", ${2:04X}-${3:04X}, run ${4:04X}".format(sys.argv[5],name,load,load + len(code) - 1,run))
