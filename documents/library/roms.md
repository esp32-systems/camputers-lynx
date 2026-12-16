# The ROMs

In `roms/`. Named `<model>-<set>-<address>.rom` : the address is where the ROM is in the Z80's memory. They are MAME's `camplynx` set ; the original (chip) names are given.

| File | Size | Was | MD5 | What |
| --- | --- | --- | --- | --- |
| `lynx48k-set1-0000.rom` | 8K | `lynx48-1.ic46` | b0ad5bf3070aea27b637e1998c81fa8c | 48K BASIC, set 1, $0000-$1FFF. Bytes $0B-$0F : `L014` |
| `lynx48k-set1-2000.rom` | 8K | `lynx48-2.ic45` | b665e10211bbdbfaf2defb32d5580892 | 48K BASIC, set 1, $2000-$3FFF |
| `lynx48k-set2-0000.rom` | 8K | `lynx4811.ic46` | bc0760d8bf61c9683270266d259cd2ae | 48K BASIC, set 2, $0000-$1FFF. Bytes $0B-$0F : `Davis` |
| `lynx48k-set2-2000.rom` | 8K | `lynx4812.ic45` | dde90a794e5324002a9fd7f79cec3172 | 48K BASIC, set 2, $2000-$3FFF |
| `lynx96k-0000.rom` | 8K | `lynx9646.ic46` | 01a9770efdab17f089bbbbe53f5d69fa | 96K BASIC, $0000-$1FFF : set 1 with a few changes, and set 2's `Davis` marker |
| `lynx96k-2000.rom` | 8K | `lynx9645.ic45` | 3ccdb9dfe6018892383fcbb1a9167d76 | 96K BASIC, $2000-$3FFF : set 1's, but the last byte |
| `lynx96k-4000.rom` | 4K | `lynx9644.ic44` | 815afa653b61cbe70936b01aff700912 | 96K BASIC's extension, $4000-$4FFF : more keywords (CIRCLE, TRIANGLE ...). Its code jumps to $41xx, so it is at $4000 |
| `lynxdos-1.0-e000.rom` | 8K | `dosrom.rom` | fcb706b3ba2ba61f6f7af1c28f420f94 | Lynx DOS 1.0 ("Lynx DOS Vers. 1.0"), the disk system, at $E000 |

## What MAME says

Every file matches MAME's `camplynx` set (CRC32 and SHA1, checked 16th December 2026). MAME (`camplynx.cpp`, for information only) has :

- **lynx48k** : two BIOS sets, "Set1" (`lynx48-1.ic46`, `lynx48-2.ic45`) and "Set2" (`lynx4811.ic46`, `lynx4812.ic45`), each $0000-$3FFF. **Set 1 is its default.** It doesn't say which is the earlier.
- **lynx96k** : `lynx9646.ic46` at $0000, `lynx9645.ic45` at $2000, and a choice for IC44 at $4000 : "Original" (`lynx9644.ic44`, 4K, the default, the one here), "Scorpion" (`skorprom.ic44`, 8K, Scorpion ROM v2.1 03/86, from the Reading Lynx User Group) and "Danish" (`danish96k3.ic44`, 8K). Those two are extension ROMs with more commands ; we don't have them. `dosrom.rom` at $E000.
- The 96K's ROM space is 24K ($0000-$5FFF) : the original IC44 fills only 4K of its 8K.
- Disks : `XROM` first, to start the DOS ROM ; then `EXT DIR` on a Lynx disk ; then `EXT LOAD "name"` or `EXT MLOAD "name"`.
- The 48K and 96K are "basically the same machine" ; the 128K is different.

## The composite ROMs

Each machine's chips joined in address order, to be loaded at $0000 (and made into C by `bin2c.py`) :

| File | Size | Made from | MD5 |
| --- | --- | --- | --- |
| `lynx48k-set1.rom` | 16K | `lynx48k-set1-0000.rom` + `lynx48k-set1-2000.rom` | 6a14b198a02e9384b4dfbcdf3ab23418 |
| `lynx48k-set2.rom` | 16K | `lynx48k-set2-0000.rom` + `lynx48k-set2-2000.rom` | c6e7e46258236bd4605a3da5496567b9 |
| `lynx96k.rom` | 20K | `lynx96k-0000.rom` + `lynx96k-2000.rom` + `lynx96k-4000.rom` | 95545a67dc44f9ab9f26a23099968f5b |

Made with `cat`, e.g. `cat lynx96k-0000.rom lynx96k-2000.rom lynx96k-4000.rom > lynx96k.rom`. The DOS ROM is not in them.

## To find out

- **Set 1 is BASIC version 2.0, the later ; set 2 is the earlier.** The 96K User Manual (chapter 3, "Changes in version 2.0 Basic ROM") : `DISK` is replaced by `XROM` (set 1 has `XROM`, set 2 `DISK`) ; the power up tests whether $9FF8 and $BFF8 are distinct (set 1's test at $0DCB writes to $9FF8 and $BFF8) ; the underline character on SHIFT 0 (set 1's `_`, set 2's `0`). Also fixed in 2.0 : ESC during INPUT, ARCSIN / ARCCOS / ARCTAN, subtracting 0, `LEFT$` / `MID$` of 0 characters, the monitor's N and C flags. The 96K's ROM is set 1 (2.0) with the `Davis` marker.
- **Decided** (16th December 2026) : the emulator uses **set 1** by default (as MAME does), with set 2 switchable.

## The two 48K sets compared

35 places differ. The 96K's first 16K is set 1 but for 6 of them : the `Davis` marker, the key reading at $0089 / $09B4 / $0A12 as set 2 has it, a byte at $16AB and the last byte.

- **Keywords** : set 1 has `XROM` and an unused `@@@@@` slot ; set 2 has `DISK` and `PAINT` there.
- **Key reading** : set 1 reads the keyboard through a routine at $0089 that waits first (`LD BC,$0500 : CALL $0A70`) ; set 2 does `IN A,(C) : CPL` where it is used, with no wait, and has other code at $0089.
- **The shifted key characters** ($0AA8-$0B16) : set 1's `[ ] _ ^` are `( ) 0 (` in set 2.
- **Start up** : both size the RAM, differently. Set 1 jumps from $16A0 to a test at $0DCB (writing to $9FF8 and $BFF8) ; set 2 does it in place at $16A0 (the stack at $FFF8, testing $C000 against $6000) and its $0DCB-$0E03 is empty ($FF).
- **An address** at $1676 : $E000 in set 1 (where an extension ROM, such as the DOS, would be), $402D in set 2.
- **Code changed** : $2F58-$2FA4 (77 bytes), $3314, $355E, $0E1C-$0E3B : set 1 has 27 bytes of code at $3FE5 that set 2 doesn't need (empty there). Not yet worked out : probably the arithmetic.
- Small table differences at $0451-$04C7, not yet worked out.

- They are in the repository and built in (decided 16th December 2026).
