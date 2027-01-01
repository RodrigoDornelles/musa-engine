#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wt_200k_G.c"

#define NOISE_SAMPLES 16384
#define COUNT(array) (sizeof(array) / sizeof((array)[0]))
#define REGIONS COUNT(eas_regions)
#define WAVES COUNT(eas_sampleLengths)
#define RATE 44100.0
#define FRAME_SECONDS (256.0 / RATE)
#define CUTOFF_STEP 200.0
#define BYPASS_CUTOFF (0.4 * RATE)
#define MAX_SAMPLES 65534
#define MAX_OVERSAMPLE 64
#define MAX_VARIANTS REGIONS
#define PI 3.14159265358979323846

typedef struct {
    unsigned wave;
    uint32_t loop_start;
    uint32_t loop_end;
    int cutoff;
    unsigned q;
} Variant;

typedef struct {
    double b0, b1, a1, a2, x1, x2, y1, y2;
} Filter;

static int16_t noise[NOISE_SAMPLES];
static Variant variants[MAX_VARIANTS];
static unsigned variant_count;
static uint16_t region_wave[REGIONS];

static const int16_t* wave_data(unsigned wave, uint32_t* length) {
    if (wave == WAVES) {
        *length = NOISE_SAMPLES;
        return noise;
    }
    *length = eas_sampleLengths[wave] / sizeof(EAS_SAMPLE);
    return (const int16_t*)((const unsigned char*)eas_samples + eas_sampleOffsets[wave]);
}

static double modulation(const S_ARTICULATION* a) {
    const double attack = a->eg2.attackTime, decay = a->eg2.decayTime;
    const double rise = attack > 0 ? 32767.0 / attack * FRAME_SECONDS : 0.0;
    const int frames = (int)(fmin(fmax(rise, 1.0), 4.0) / 2.0 / FRAME_SECONDS);
    double value = 0.0;
    int rising = 1;
    for (int i = 0; i < frames; i++) {
        if (rising) {
            value += attack;
            if (value >= 32767.0) {
                value = 32767.0;
                rising = 0;
            }
        } else {
            value = fmax(value - decay, (double)a->eg2.sustainLevel);
        }
    }
    return value * a->eg2ToFc / 32768.0;
}

static int typical_note(int program, const S_WT_REGION* r) {
    const int low = r->region.rangeLow, high = r->region.rangeHigh;
    if (program < 0 || high - low <= 24) return (low + high) / 2;
    const int note = program >= 32 && program < 40 ? 40 : 60;
    return note < low ? low : note > high ? high : note;
}

static unsigned variant_of(int program, const S_WT_REGION* r) {
    const S_ARTICULATION* a = &eas_articulations[r->artIndex];
    const int generated = (r->region.keyGroupAndFlags & REGION_FLAG_USE_WAVE_GENERATOR) != 0;
    const unsigned wave = generated ? (unsigned)WAVES : r->waveIndex;
    if (a->filterCutoff == 0) return wave;

    uint32_t length;
    const int16_t* data = wave_data(wave, &length);
    if (length > MAX_SAMPLES) length = MAX_SAMPLES;
    uint32_t i = 0;
    while (i < length && !data[i]) i++;
    if (i == length) return wave;

    const double hertz = 440.0 * pow(2.0, (a->filterCutoff + modulation(a) - 6900.0) / 1200.0);
    const double clamped = fmax(fmin(hertz, RATE / 2.0), RATE / 240.0);
    const double pitch = r->tuning + typical_note(program, r) * 100.0;
    const double relative = 6900.0 + 1200.0 * log2(clamped / 440.0) - pitch;
    const int cutoff = (int)(floor(relative / CUTOFF_STEP + 0.5) * CUTOFF_STEP);
    if (440.0 * pow(2.0, (cutoff - 6900.0) / 1200.0) >= BYPASS_CUTOFF) return wave;

    Variant v = {wave, 0, 0, cutoff, a->filterQ};
    const int looped = generated || (r->region.keyGroupAndFlags & REGION_FLAG_IS_LOOPED) != 0;
    const uint32_t end = generated ? NOISE_SAMPLES : r->loopEnd;
    if (looped && end <= length && end > (generated ? 0 : r->loopStart)) {
        v.loop_start = generated ? 0 : r->loopStart;
        v.loop_end = end;
    }
    for (unsigned k = 0; k < variant_count; k++) {
        const Variant* o = &variants[k];
        if (o->wave == v.wave && o->loop_start == v.loop_start && o->loop_end == v.loop_end && o->cutoff == v.cutoff && o->q == v.q)
            return (unsigned)WAVES + 1 + k;
    }
    variants[variant_count] = v;
    return (unsigned)WAVES + 1 + variant_count++;
}

static int referenced(unsigned wave) {
    for (unsigned i = 0; i < REGIONS; i++) {
        if (region_wave[i] == wave) return 1;
    }
    return 0;
}

static uint32_t stored_length(unsigned index) {
    uint32_t length;
    if (index <= WAVES && !referenced(index)) return 0;
    wave_data(index <= WAVES ? index : variants[index - WAVES - 1].wave, &length);
    return index > WAVES && length > MAX_SAMPLES ? MAX_SAMPLES : length;
}

static void assign_waves(void) {
    for (int program = 0; program <= 128; program++) {
        const int melodic = program < 128;
        for (unsigned i = melodic ? eas_banks[0].regionIndex[program] : eas_programs[0].regionIndex; i < REGIONS; i++) {
            region_wave[i] = (uint16_t)variant_of(melodic ? program : -1, &eas_regions[i]);
            if (eas_regions[i].region.keyGroupAndFlags & REGION_FLAG_LAST_REGION) break;
        }
    }
}

static Filter design(double hertz, double q_steps, int oversample) {
    const double rate = RATE * oversample;
    const double resonance = q_steps / 10.0;
    const double q = resonance > 0.0 ? pow(10.0, resonance / 20.0) : 1.0 / sqrt(2.0);
    const double w = 2.0 * tan(PI * hertz / rate);
    const double d = 4.0 + 2.0 * w / q + w * w;
    const double gain = pow(10.0, -resonance / 40.0);
    Filter f = {w * w / d * gain, 2.0 * w * w / d * gain, (-8.0 + 2.0 * w * w) / d, (4.0 - 2.0 * w / q + w * w) / d, 0, 0, 0, 0};
    return f;
}

static double step(Filter* f, double x) {
    const double y = f->b0 * (x + f->x2) + f->b1 * f->x1 - f->a1 * f->y1 - f->a2 * f->y2;
    f->x2 = f->x1;
    f->x1 = x;
    f->y2 = f->y1;
    f->y1 = y;
    return y;
}

static double advance(Filter* f, double from, double to, int oversample) {
    double y = 0.0;
    for (int k = 1; k <= oversample; k++) y = step(f, from + (to - from) * k / oversample);
    return y;
}

static int16_t saturate(double y) { return (int16_t)lrint(fmax(-32768.0, fmin(32767.0, y))); }

static void render(const Variant* v, int16_t* out, uint32_t length) {
    uint32_t source_length;
    const int16_t* in = wave_data(v->wave, &source_length);
    const double hertz = 440.0 * pow(2.0, (v->cutoff - 6900.0) / 1200.0);
    int oversample = (int)ceil(hertz * 4.0 / RATE);
    if (oversample < 1) oversample = 1;
    if (oversample > MAX_OVERSAMPLE) oversample = MAX_OVERSAMPLE;
    Filter f = design(hertz, v->q, oversample);

    const uint32_t start = v->loop_start, end = v->loop_end;
    const uint32_t head = end ? end : length;
    double last = 0.0;
    for (uint32_t i = 0; i < head; i++) {
        out[i] = saturate(advance(&f, last, in[i], oversample));
        last = in[i];
    }
    if (!end) return;

    const uint32_t period = end - start;
    const uint32_t passes = 32768 / period + 4;
    static int16_t steady[MAX_SAMPLES];
    for (uint32_t pass = 0; pass < passes; pass++) {
        for (uint32_t i = 0; i < period; i++) {
            steady[i] = saturate(advance(&f, last, in[start + i], oversample));
            last = in[start + i];
        }
    }
    if (start) {
        const double jump = (double)steady[period - 1] - out[start - 1];
        const uint32_t fade = start < 256 ? start : 256;
        for (uint32_t i = 0; i < fade; i++) out[start - fade + i] = saturate(out[start - fade + i] + jump * (i + 1) / fade);
    }
    memcpy(out + start, steady, period * sizeof *out);
    for (uint32_t i = end; i < length; i++) out[i] = steady[(i - end) % period];
}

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

    uint32_t seed = 4574296u;
    for (int i = 0; i < NOISE_SAMPLES; i++) {
        seed = seed * 214013u + 2531011u;
        noise[i] = (int16_t)(seed >> 16);
    }
    assign_waves();

    u32(out, 0x4254574du);
    u32(out, regions);
    u32(out, arts);
    u32(out, waves + 1 + variant_count);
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
        u16(out, region_wave[i]);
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
    for (unsigned i = 0; i < waves + 1 + variant_count; i++) {
        const uint32_t length = stored_length(i);
        u32(out, offset);
        u32(out, length);
        offset += length;
    }

    size_t originals = 0, filtered_bytes = 0;
    for (unsigned i = 0; i <= waves; i++) {
        uint32_t length;
        const int16_t* data = wave_data(i, &length);
        length = stored_length(i);
        fwrite(data, sizeof *data, length, out);
        originals += (length * sizeof *data + 31) / 32 * 32;
    }
    static int16_t filtered[MAX_SAMPLES];
    for (unsigned i = 0; i < variant_count; i++) {
        const uint32_t length = stored_length(waves + 1 + i);
        render(&variants[i], filtered, length);
        fwrite(filtered, sizeof *filtered, length, out);
        filtered_bytes += (length * sizeof *filtered + 31) / 32 * 32;
    }
    printf("soundbank: %zu KB of sound RAM, %zu KB in %u filtered waves\n", (originals + filtered_bytes) / 1024, filtered_bytes / 1024, variant_count);
    return fclose(out) != 0;
}
