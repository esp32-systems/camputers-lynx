# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      Makefile
#       Purpose :   The Camputers Lynx
#       Date :      16th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************

include ../../environment/system.make
APPNAME = lynx
CPU_DEBUGGER = 1
ROMDIR = $(ROOTDIR)../roms/
ROMSOURCES = $(CURDIR)/rom48set1.c $(CURDIR)/rom48set2.c $(CURDIR)/rom96.c
RUNDEPS = $(ROMSOURCES)
include $(BUILDENVDIR)board.make

$(CURDIR)/rom48set1.c: $(ROMDIR)lynx48k-set1.rom $(ROOTDIR)scripts/bin2c.py
	$(PYTHON) $(ROOTDIR)scripts/bin2c.py $< $@ lynxRom48Set1
$(CURDIR)/rom48set2.c: $(ROMDIR)lynx48k-set2.rom $(ROOTDIR)scripts/bin2c.py
	$(PYTHON) $(ROOTDIR)scripts/bin2c.py $< $@ lynxRom48Set2
$(CURDIR)/rom96.c: $(ROMDIR)lynx96k.rom $(ROOTDIR)scripts/bin2c.py
	$(PYTHON) $(ROOTDIR)scripts/bin2c.py $< $@ lynxRom96

prepare: $(ROMSOURCES)
