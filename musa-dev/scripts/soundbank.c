#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "wt_200k_G.c"

#define NOISE_SAMPLES 16384
#define COUNT(array) (sizeof(array) / sizeof((array)[0]))

static void u16(FILE* out, unsigned value) {
    uint16_t v = (uint16_t)value;
    fwrite(&v, sizeof v, 1, out);
}

static void u32(FILE* out, uint32_t value) { fwrite(&value, sizeof value, 1, out); }

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    FILE* out = fopen(argv[1], "wb");
    if (!out) return 1;

    const unsigned regions = (unsigned)COUNT(eas_regions);
    const unsigned arts = (unsigned)COUNT(eas_articulations);
    const unsigned waves = (unsigned)COUNT(eas_sampleLengths);

    u32(out, 0x4254574du);
    u32(out, regions);
    u32(out, arts);
    u32(out, waves + 1);
    for (int program = 0; program < 128; program++) u16(out, eas_banks[0].regionIndex[program]);
    u32(out, eas_programs[0].regionIndex);

    for (unsigned i = 0; i < regions; i++) {
        const S_WT_REGION* r = &eas_regions[i];
        const int noise = (r->region.keyGroupAndFlags & REGION_FLAG_USE_WAVE_GENERATOR) != 0;
        u16(out, r->region.keyGroupAndFlags);
        u16(out, (unsigned)r->region.rangeLow | (unsigned)r->region.rangeHigh << 8);
        u16(out, (uint16_t)r->tuning);
        u16(out, (uint16_t)r->gain);
        u32(out, noise ? 0 : r->loopStart);
        u32(out, noise ? NOISE_SAMPLES : r->loopEnd);
        u16(out, noise ? waves : r->waveIndex);
        u16(out, r->artIndex);
    }

    for (unsigned i = 0; i < arts; i++) {
        const S_ARTICULATION* a = &eas_articulations[i];
        u16(out, (uint16_t)a->eg1.attackTime);
        u16(out, (uint16_t)a->eg1.decayTime);
        u16(out, (uint16_t)a->eg1.sustainLevel);
        u16(out, (uint16_t)a->eg1.releaseTime);
        u32(out, (uint32_t)(int32_t)a->pan);
    }

    uint32_t offset = 0;
    for (unsigned i = 0; i < waves; i++) {
        const uint32_t length = eas_sampleLengths[i] / sizeof(EAS_SAMPLE);
        u32(out, offset);
        u32(out, length);
        offset += length;
    }
    u32(out, offset);
    u32(out, NOISE_SAMPLES);

    for (unsigned i = 0; i < waves; i++) {
        fwrite((const unsigned char*)eas_samples + eas_sampleOffsets[i], 1, eas_sampleLengths[i], out);
    }
    uint32_t seed = 4574296u;
    for (int i = 0; i < NOISE_SAMPLES; i++) {
        seed = seed * 214013u + 2531011u;
        u16(out, seed >> 16);
    }
    return fclose(out) != 0;
}
