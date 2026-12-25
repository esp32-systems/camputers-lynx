// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      lynx_sound.c
//      Purpose :   The DAC, as sound.
//      Date :      16th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The machine says how long the DAC was at each level ; a sample is the average over its
//      time, with the steady part taken out (the amplifier is not DC coupled). The sound output
//      takes them from a ring, which holds up to a few frames. Flat out there is no sound.
//      At twice the speed it plays at twice the pitch, and so on.
//

#include <stdlib.h>
#include "lynx_local.h"

#define RING            (8192)                                                      // (a power of 2)
#define MOST            (4800)                                                      // Kept waiting, at most
#define VOLUME          (320)                                                       // Of a DAC step

static int16_t ring[RING];
static volatile uint32_t in,out;                                                    // Written, read
static uint32_t phase;                                                              // T-states x the sample rate
static uint32_t total,count;                                                        // The sample being made
static int rate;
static int32_t last,held;                                                           // The filter
static FILE *recording = NULL;                                                      // -wav
static uint32_t recorded;                                                           // Samples in it

static void _Source(int16_t *stereo,int frames) {
    static int16_t value = 0;
    for (int i = 0;i < frames;i++) {
        if (out != in) { value = ring[out & (RING - 1)];__atomic_store_n(&out,out + 1,__ATOMIC_RELEASE); }
        else value -= value / 64;                                                   // Nothing : fade, without a click
        *stereo++ = value;*stereo++ = value;
    }
}

void LYNXSoundInitialise(void) {
    rate = SNDGetSampleFrequency();
    SNDSetSource(_Source);
}

/**
 * @brief      The DAC was at a level (0-63) for a time.
 */
void LYNXSoundRun(int tStates,uint8_t level) {
    if (rate <= 0 || (LYNXIsRunningFast() && recording == NULL)) return;
    const int clock = (recording != NULL || LYNXGetSpeed() == 0) ? LYNX_CLOCK : LYNX_CLOCK * LYNXGetSpeed();
    while (tStates > 0) {
        int n = (clock - (int)phase + rate - 1) / rate;                             // To the end of this sample
        if (n > tStates) n = tStates;
        if (n < 0) n = 0;                                                           // (The speed has just gone down.)
        total += level * n;count += n;phase += n * rate;tStates -= n;
        if ((int)phase < clock) continue;
        phase -= clock;
        if (count == 0) continue;
        int32_t x = total * VOLUME / count;
        total = count = 0;
        held = (x - last) + held - held / 256;                                      // High pass, about 30Hz
        last = x;
        int32_t y = held > 32767 ? 32767 : held < -32768 ? -32768 : held;
        if (recording != NULL) { const int16_t v = y;fwrite(&v,2,1,recording);recorded++; }
        if (in - out < MOST) { ring[in & (RING - 1)] = y;__atomic_store_n(&in,in + 1,__ATOMIC_RELEASE); }
    }
}

void LYNXSoundClear(void) { __atomic_store_n(&out,in,__ATOMIC_RELEASE); }

/**
 * @brief      Record the sound (whatever the speed), as a .wav, 16 bit mono.
 */
bool LYNXRecordSound(const char *name) {
    static const uint8_t blank[44];
    recording = fopen(name,"wb");
    if (recording == NULL) { LOG("Can't write %s",name);return false; }
    recorded = 0;
    fwrite(blank,1,sizeof(blank),recording);                                        // (Its header, when it is known)
    return true;
}

void LYNXRecordSoundEnd(void) {
    if (recording == NULL) return;
    const uint32_t bytes = recorded * 2;
    uint32_t header[11] = { 0x46464952,bytes + 36,0x45564157,0x20746D66,16,0x00010001,rate,rate * 2,0x00100002,0x61746164,bytes };
    fseek(recording,0,SEEK_SET);
    fwrite(header,1,sizeof(header),recording);
    fclose(recording);
    recording = NULL;
}
