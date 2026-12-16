#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      wav2tap.py
#       Purpose :   Read a recording of a Lynx tape (.wav) into a .tap.
#       Date :      16th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 wav2tap.py [-v] <wav> <tap>
#
#       Any TAPE speed, found from each leader ; 8 or 16 bit, mono or stereo (the channels
#       mixed), any rate. Every file found goes into the .tap, one after another, as the
#       emulator reads them.
#
#       How it reads (the ROM's tape format, tap2wav.py) : a bit is one cycle of a wave, a 0
#       half as long as a 1. A bit starts at the wave's middle going down : each is timed
#       from its falling zero crossing to the next bit's (a block's last bit, to its rising
#       one, as the ROM times the first half) ; a recording the other way up the other way
#       round, whichever reads better. A leader gives a 0's
#       length ; then the bits are read to the $A5 after it, and the block's bytes after that,
#       as many as its kind says : a name ("NAME"), B (a BASIC program), M (machine code).
#
import sys, struct, argparse

LEADER_BITS = 256                                                                   # Zero bits in a row, at least : a leader

# *******************************************************************************************
#
#                                       The recording
#
# *******************************************************************************************

def readWav(name):
    """The samples, mixed to one channel and from -1 to 1, and the rate."""
    data = open(name,"rb").read()
    if data[:4] != b"RIFF" or data[8:12] != b"WAVE":
        sys.exit("wav2tap.py : {0} is not a .wav".format(name))
    p,fmt,samples = 12,None,None
    while p + 8 <= len(data):
        chunk,size = data[p:p + 4],struct.unpack("<I",data[p + 4:p + 8])[0]
        body = data[p + 8:p + 8 + size]
        if chunk == b"fmt ":
            fmt = struct.unpack("<HHIIHH",body[:16])
        elif chunk == b"data":
            samples = body
        p += 8 + size + (size & 1)
    if fmt is None or samples is None or fmt[0] not in (1,0xFFFE) or fmt[5] not in (8,16):
        sys.exit("wav2tap.py : {0} is not 8 or 16 bit PCM".format(name))
    channels,rate,bits = fmt[1],fmt[2],fmt[5]
    if bits == 16:
        values = struct.unpack("<{0}h".format(len(samples) // 2),samples[:len(samples) // 2 * 2])
        scale = 32768.0
    else:
        values = [v - 128 for v in samples]
        scale = 128.0
    n = len(values) // channels
    mono = [sum(values[i * channels:(i + 1) * channels]) / (channels * scale) for i in range(n)]
    return mono,rate

def cycles(samples,rate,rising):
    """Each bit's length in seconds, halved, and where its first half ends. A bit starts at
       the wave's middle going down (falling, or rising if the recording is the other way
       up), and its first half ends when it comes back up through the middle, inside the
       bit, as the ROM times it. The whole bit, to where the next one starts, is used where
       there is a next one, so that what stretches one half and shrinks the other (the
       recording's filtering) cancels out ; a block's last bit has only its first half.

       The recording is smoothed a little (noise), its DC taken out (a running average), and
       a crossing is where it passes the middle, found between two samples, once it has gone
       far enough the other way (hysteresis, from its usual level, so noise is not one)."""
    taps = max(1,rate // 15000)                                                     # Smoothing : up to ~7kHz is kept
    smooth,total = [],0.0
    for i,v in enumerate(samples):
        total += v - (samples[i - taps] if i >= taps else 0.0)
        smooth.append(total / taps)
    level = sorted(abs(v) for v in smooth[::7])
    level = level[len(level) * 9 // 10] if level else 1.0                           # Most of it is below this
    hysteresis = (level or 1.0) * 0.25
    average,previous = 0.0,0.0
    halves,start,high = [],None,False
    for i,v in enumerate(smooth):
        average += (v - average) / (rate * 0.01)                                    # About 16Hz down : the DC
        v -= average
        if high and v < -hysteresis:
            high = False
            begins = not rising
        elif not high and v > hysteresis:
            high = True
            begins = rising
        else:
            previous = v
            continue
        at = i - 1 + (abs(previous) / (abs(previous) + abs(v)) if previous * v < 0 else 0.5)
        at = _middle(smooth,i,average,high) if previous * v >= 0 else at
        previous = v
        if begins:
            start = at
        elif start is not None:
            halves.append((start,at))
            start = None
    found = []                                                                      # Each bit, as long as half of it :
    for i,(begin,end) in enumerate(halves):                                         # the whole bit, to the next one's
        half = end - begin                                                          # start, if it follows on ; else the
        if i + 1 < len(halves) and halves[i + 1][0] - begin < half * 6:              # first half (a block's last bit).
            half = (halves[i + 1][0] - begin) / 2
        found.append((half / rate,end / rate))
    return found

def _middle(smooth,i,average,high):
    """Where the wave last passed the middle before sample i (it went past the hysteresis)."""
    j = i
    while j > 0 and j > i - 200 and ((smooth[j - 1] - average) > 0) == high:
        j -= 1
    a,b = smooth[j - 1] - average,smooth[j] - average
    return j - 1 + (abs(a) / (abs(a) + abs(b)) if a != b else 0.5)

# *******************************************************************************************
#
#                                       The bits
#
# *******************************************************************************************

class Reader:
    def __init__(self,lengths,verbose):
        self.lengths = lengths                                                      # (length, at) of each cycle
        self.p = 0
        self.verbose = verbose

    def findLeader(self):
        """Move past a leader, returning a 0's length, or None at the end."""
        while self.p < len(self.lengths):
            start = self.p
            mean,n = self.lengths[start][0],0
            while start + n < len(self.lengths) and abs(self.lengths[start + n][0] - mean) < mean * 0.3:
                n += 1
                mean += (self.lengths[start + n - 1][0] - mean) / min(n,32)         # The run's average so far
            if n >= LEADER_BITS:
                run = sorted(l for l,_ in self.lengths[start:start + n])
                self.zero = run[len(run) // 2]                                      # The median
                self.p = start + n
                if self.verbose:
                    print("  leader at {0:.2f}s, a 0 is {1:.0f}us ({2:.0f} baud)".format(
                            self.lengths[start][1],self.zero * 2e6,1 / (self.zero * 3)))
                return self.zero
            self.p = start + max(n,1)
        return None

    def bit(self):
        """The next bit, or None : the end, or a cycle that is neither a 0 nor a 1."""
        if self.p >= len(self.lengths):
            return None
        length = self.lengths[self.p][0]
        self.p += 1
        if length < self.zero * 0.6 or length > self.zero * 2.8:                    # A gap, or noise
            return None
        bit = 1 if length > self.zero * 1.5 else 0
        self.zero += ((length / 2 if bit else length) - self.zero) / 64            # Following the tape's speed
        return bit

    def sync(self):
        """To the $A5 after a leader."""
        value = 0
        for _ in range(LEADER_BITS * 64):
            b = self.bit()
            if b is None:
                return False
            value = ((value << 1) | b) & 0xFF
            if value == 0xA5:
                return True
        return False

    def byte(self):
        value = 0
        for _ in range(8):
            b = self.bit()
            if b is None:
                return None
            value = (value << 1) | b
        return value

    def block(self):
        """A block's bytes, as many as its kind says, and whether they were all there (a
           block cut short is kept : the emulator loads what there is)."""
        out = bytearray()
        def take(n):
            for _ in range(n):
                b = self.byte()
                if b is None:
                    return False
                out.append(b)
            return True
        word = lambda at: out[at] | (out[at + 1] << 8)
        if not take(1):
            return None,False
        if out[0] == ord('"'):                                                      # "NAME"
            while len(out) < 80:
                if not take(1):
                    return out,False
                if out[-1] == ord('"'):
                    return out,True
            return out,False
        if out[0] == ord('B'):                                                      # B length program run (2) byte
            return out,take(2) and take(word(1) + 3)
        if out[0] == ord('M'):                                                      # M length address code sum E run
            if not (take(4) and take(word(1) + 1) and take(1)):
                return out,False
            if out[-1] == ord('N'):                                                 # Another M block follows
                return out,True
            return out,take(2)
        while True:                                                                 # Not known : to where it stops
            b = self.byte()
            if b is None:
                return out,True
            out.append(b)

def decode(lengths,verbose):
    """The blocks found : (the .tap, its names, how many were cut short, the cycles, how many
       were names, B or M)."""
    reader = Reader(lengths,verbose)
    tap,names,bad,known = bytearray(),[],0,0
    while reader.findLeader() is not None:
        if not reader.sync():
            continue
        data,complete = reader.block()
        if data is None:
            continue
        if not complete:
            bad += 1
            if verbose:
                print("  a block cut short at {0:.2f}s".format(reader.lengths[min(reader.p,len(reader.lengths) - 1)][1]))
        if data[0] == ord('"'):
            names.append(data[1:-1].decode("latin-1"))
        if data[0] in b'"BM':
            known += 1
        if verbose:
            print("  {0} block, {1} bytes".format(chr(data[0]) if 32 < data[0] < 127 else "?",len(data)))
        tap += data
    return tap,names,bad,lengths,known

# *******************************************************************************************
#
#                                       Main
#
# *******************************************************************************************

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description = "Read a recording of a Lynx tape into a .tap.")
    parser.add_argument("-v","--verbose",action = "store_true",help = "show each leader and block")
    parser.add_argument("wav")
    parser.add_argument("tap")
    args = parser.parse_args()
    samples,rate = readWav(args.wav)
    results = [decode(cycles(samples,rate,rising),False) for rising in (False,True)]
    best = max(results,key = lambda r: (r[4],-r[2],len(r[0])))                       # The most names, B and M blocks
    if args.verbose:
        decode(best[3],True)
    tap,names,bad = best[0],best[1],best[2]
    if not tap:
        sys.exit("wav2tap.py : nothing found in " + args.wav)
    open(args.tap,"wb").write(tap)
    print("{0} : {1} ({2} bytes){3}".format(args.tap,", ".join('"' + n + '"' for n in names) or "no names",
                                            len(tap),", {0} cut short".format(bad) if bad else ""))
