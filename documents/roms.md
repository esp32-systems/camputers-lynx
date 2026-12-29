# ROMs

The Lynx needs three : one for the 96K, and the 48K's two versions. None is in the repository, or built in.

## Where they go

**`/systems/roms/camputers-lynx/` on the SD card**, each as a file of its own, with the name it has below. Make the two directories, and put them there.

- If any is missing, or is the wrong size, the display lists it. It starts by itself when they are all there.
- Or send them from the PC to a board that is running, even one that is waiting for them : `python3 source/scripts/control.py roms`.
- **On the PC** the "SD card" is the `-storage` directory, so it is `systems/roms/camputers-lynx/` in that. If they aren't there, `build/roms/camputers-lynx/`, beside the program, is looked in. That is where `getroms.py` puts them.

## What is needed

| File | Bytes | What it is | The chips it is made of (MAME's `camplynx` names) | SHA-256 |
| --- | --- | --- | --- | --- |
| `lynx48k-set1.rom` | 16384 | The 48K, BASIC 2.0 | `lynx48-1.ic46`, `lynx48-2.ic45` | `d00c3eaafa93d180fac496b6335e5aff727e8835bfb408d1679fd33ef66f834d` |
| `lynx48k-set2.rom` | 16384 | The 48K, an earlier BASIC ("ROM set 2") | `lynx4811.ic46`, `lynx4812.ic45` | `43d3e8004446ba2bf4e06efeaf17fe6c156247b34ca9a2e12aa798702a20919e` |
| `lynx96k.rom` | 20480 | The 96K | `lynx9646.ic46`, `lynx9645.ic45`, `lynx9644.ic44` | `b6ffdf46769a613b365ea411166121c08b7b058107dc4e750a4a0da1c16f7ae2` |
| `lynxdos.rom` | 8192 | Lynx DOS 1.0, the 96K's disks. The others are needed, and this isn't : without it there are no disks | `dosrom.rom` | `d5d851971800d6573297dba3bba5e8ffe99abd8fccc098419e84e564b85fec3f` |

Each is its chips joined, in that order.

## Getting them

- **From your own Lynx.**
- No place was found that is known to be allowed to give them away.

If you have them under other names, as separate chips, or in a zip file, this finds them by their SHA-256, joins them, and puts them in `build/roms/camputers-lynx` with the right names :

```
python3 source/scripts/getroms.py <directory or .zip>
```

## May they be published?

Nothing was found that says so. They were Camputers', which closed in 1984. The same goes for the tapes.

**Older commits of this repository have them**, and the tapes and manuals. They were taken out on 25th December 2026.
