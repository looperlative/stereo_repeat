// Copyright (C) 2026 Robert Amstadt
// SPDX-License-Identifier: GPL-3.0-only

// Offline checks for Stereo Repeat, through the real LV2 entry points.
//
//     make test
//     ./build-test/test-plugin libstereo_repeat.so [libdm_repeat.so]
//
// With a native build of unmodified dm-Repeat as the second argument, it also
// checks that each channel is sample for sample what dm-Repeat would output.

#define _GNU_SOURCE
#include <dlfcn.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct D {
    const char* uri;
    void* (*instantiate)(const struct D*, double, const char*, const void* const*);
    void (*connect_port)(void*, uint32_t, void*);
    void (*activate)(void*);
    void (*run)(void*, uint32_t);
    void (*deactivate)(void*);
    void (*cleanup)(void*);
    const void* (*extension_data)(const char*);
} D;

#define RATE  48000
#define BLOCK 64
#define LEN   (BLOCK * 750 * 30)        /* 30 s */

typedef struct { float freq, repeats, feedback, skew, limiter, enabled; } Params;
static const Params defaults = { 4, 4, 100, 0, 0, 1 };

typedef struct { const D* d; void* h; Params p; int stereo; } Plugin;

static float il[LEN], ir[LEN], ol[LEN], or_[LEN], ul[LEN], ur[LEN];
static int failures;

static void check(int ok, const char* what)
{
    printf("  %s  %s\n", ok ? "PASS" : "FAIL", what);
    failures += !ok;
}

static const D* load(const char* path)
{
    void* lib = dlmopen(LM_ID_NEWLM, path, RTLD_NOW);
    if (!lib) { puts(dlerror()); exit(1); }
    const D* (*get)(uint32_t) = (const D* (*)(uint32_t))dlsym(lib, "lv2_descriptor");
    return get(0);
}

static void start(Plugin* p, const D* d, int stereo)
{
    static const void* const none[] = { NULL };
    p->d = d; p->p = defaults; p->stereo = stereo;
    p->h = d->instantiate(d, RATE, "/", none);
    if (!p->h) { puts("instantiate failed"); exit(1); }
    d->connect_port(p->h, 0, &p->p.freq);
    d->connect_port(p->h, 1, &p->p.repeats);
    d->connect_port(p->h, 2, &p->p.feedback);
    d->connect_port(p->h, 3, &p->p.skew);
    d->connect_port(p->h, 4, &p->p.limiter);
    d->connect_port(p->h, stereo ? 9 : 7, &p->p.enabled);
    d->activate(p->h);
}

static void block(Plugin* p, float* a, float* b, float* x, float* y)
{
    if (p->stereo) {
        p->d->connect_port(p->h, 5, a); p->d->connect_port(p->h, 6, b);
        p->d->connect_port(p->h, 7, x); p->d->connect_port(p->h, 8, y);
    } else {
        p->d->connect_port(p->h, 5, a); p->d->connect_port(p->h, 6, x);
    }
    p->d->run(p->h, BLOCK);
}

static void run(Plugin* p, int from, int to)
{
    for (int i = from; i < to; i += BLOCK) block(p, il + i, ir + i, ol + i, or_ + i);
}

static void stop(Plugin* p) { p->d->cleanup(p->h); }
static float rnd(float lo, float hi) { return lo + (hi - lo) * (rand() / (float)RAND_MAX); }
static void silence(void) { memset(il, 0, sizeof il); memset(ir, 0, sizeof ir); }
static void noise(float g) { for (int i = 0; i < LEN; i++) { il[i] = rnd(-g, g); ir[i] = rnd(-g, g); } }

static void random_params(Params* p)
{
    p->repeats = 1 + rand() % 24;
    p->skew = rand() % 3 ? 0 : rnd(-100, 0);
    // Keep every tap inside the 10.9 s buffer, where dm-Repeat works as meant.
    const float lo = p->repeats / 10.f;
    p->freq = lo + rnd(0, 1) * rnd(0, 1) * (50 - lo);
    p->feedback = rand() % 3 ? rnd(-125, 125) : 100;
}

int main(int argc, char** argv)
{
    const D* ours = load(argv[1]);
    Plugin p, l, r;
    int ok;

    // --- timing and separation: one click per side, half a period apart
    silence(); il[0] = 1; ir[6000] = 1;
    start(&p, ours, 1);
    run(&p, 0, 4 * RATE);
    ok = 1;
    for (int i = 0; i < 4 * RATE; i++) {
        ok &= ol[i] == (i % 12000 == 0 && i < 48000);
        ok &= or_[i] == (i % 12000 == 6000 && i < 48000);
    }
    check(ok, "4 Hz x 4: each side repeats its own click only, on time");
    stop(&p);

    // --- linked limiter
    noise(1);
    for (int i = 0; i < LEN; i++) ir[i] = il[i] * 0.25f;
    start(&p, ours, 1); p.p.limiter = 1; p.p.repeats = 16; p.p.freq = 20;
    run(&p, 0, 5 * RATE);
    float peak = 0, err = 0;
    for (int i = 0; i < 5 * RATE; i++) {
        peak = fmaxf(peak, fabsf(ol[i]));
        err = fmaxf(err, fabsf(or_[i] - ol[i] * 0.25f));
    }
    printf("        (limited peak %.4f, balance error %.1e)\n", peak, err);
    check(peak < 1.0f && peak > 0.5f && err < 1e-5f, "the limiter keeps the left/right balance");
    stop(&p);

    // --- taps that don't fit in the buffer
    silence(); il[0] = ir[0] = 1;
    start(&p, ours, 1); p.p.freq = 0.25f; p.p.repeats = 24;        // 4 s apart
    run(&p, 0, LEN);
    ok = 1;
    for (int i = 0; i < LEN; i++) ok &= ol[i] == (i == 0 || i == 4 * RATE || i == 8 * RATE);
    check(ok, "repeats beyond the buffer are silent, the others are on time");
    stop(&p);

    // --- bypass
    noise(0.5);
    start(&p, ours, 1);
    run(&p, 0, 12 * RATE);
    p.p.enabled = 0;
    run(&p, 12 * RATE, 14 * RATE);
    check(!memcmp(ol + 12 * RATE + BLOCK, il + 12 * RATE + BLOCK, (2 * RATE - BLOCK) * 4) &&
          !memcmp(or_ + 12 * RATE + BLOCK, ir + 12 * RATE + BLOCK, (2 * RATE - BLOCK) * 4),
          "bypassed: both sides are exact copies of the input");
    silence();
    p.p.enabled = 1;
    struct timespec a, b;
    clock_gettime(CLOCK_MONOTONIC, &a);
    run(&p, 14 * RATE, 14 * RATE + BLOCK);
    clock_gettime(CLOCK_MONOTONIC, &b);
    run(&p, 14 * RATE + BLOCK, LEN);
    ok = 1;
    for (int i = 14 * RATE; i < LEN; i++) ok &= ol[i] == 0 && or_[i] == 0;
    check(ok, "switching back on: nothing from before the bypass comes back");
    printf("        (that block took %.1f us)\n",
           (b.tv_sec - a.tv_sec) * 1e6 + (b.tv_nsec - a.tv_nsec) / 1e3);
    stop(&p);

    // --- outputs sharing buffers with inputs, crossed over to be nasty
    noise(0.5);
    start(&p, ours, 1); p.p.limiter = 1;
    start(&l, ours, 1); l.p.limiter = 1;
    ok = 1;
    for (int i = 0; i < 4 * RATE; i += BLOCK) {
        float x[BLOCK], y[BLOCK];
        p.p.enabled = l.p.enabled = (i / RATE) != 2;
        memcpy(x, il + i, sizeof x); memcpy(y, ir + i, sizeof y);
        block(&p, il + i, ir + i, ol + i, or_ + i);
        block(&l, x, y, y, x);
        ok &= !memcmp(y, ol + i, sizeof x) && !memcmp(x, or_ + i, sizeof y);
    }
    check(ok, "works when outputs share the input buffers");
    stop(&p); stop(&l);

    // --- load: the worst case, 24 repeats while the settings keep changing
    noise(0.5);
    start(&p, ours, 1); p.p.repeats = 24; p.p.limiter = 1;
    double worst = 0, total = 0;
    int n = 0;
    for (int i = 0; i < 10 * RATE; i += BLOCK, n++) {
        p.p.freq = 3 + (n % 100) * 0.01f;
        clock_gettime(CLOCK_MONOTONIC, &a);
        block(&p, il + i, ir + i, ol + i, or_ + i);
        clock_gettime(CLOCK_MONOTONIC, &b);
        const double us = (b.tv_sec - a.tv_sec) * 1e6 + (b.tv_nsec - a.tv_nsec) / 1e3;
        total += us; if (us > worst) worst = us;
    }
    printf("        load: mean %.1f us, worst %.1f us of a %.0f us period\n",
           total / n, worst, BLOCK * 1e6 / RATE);
    stop(&p);

    if (argc > 2) {
        const D* theirs = load(argv[2]);
        for (int limited = 0; limited < 2; limited++) {
            noise(0.7f);
            // The limiter is linked, so it only equals two mono ones on equal channels.
            if (limited) memcpy(ir, il, sizeof ir);
            start(&p, ours, 1); start(&l, theirs, 0); start(&r, theirs, 0);
            int bad = -1, changes = 0;
            for (int i = 0; i < LEN; i += BLOCK) {
                if (rand() % 200 == 0) { random_params(&p.p); changes++; }
                if (rand() % 1500 == 0) p.p.enabled = !p.p.enabled;
                p.p.limiter = limited;
                l.p = r.p = p.p;
                block(&p, il + i, ir + i, ol + i, or_ + i);
                block(&l, il + i, NULL, ul + i, NULL);
                block(&r, ir + i, NULL, ur + i, NULL);
                for (int k = i; k < i + BLOCK && bad < 0; k++)
                    if (ol[k] != ul[k] || or_[k] != ur[k]) bad = k;
            }
            if (bad >= 0) printf("        first difference at sample %d: %g/%g vs %g/%g\n",
                                 bad, ol[bad], or_[bad], ul[bad], ur[bad]);
            printf("        (%d setting changes)\n", changes);
            check(bad < 0, limited ? "limiter on: identical to dm-Repeat"
                                   : "limiter off: both sides identical to dm-Repeat");
            stop(&p); stop(&l); stop(&r);
        }
    }
    printf("\n%s\n", failures ? "FAILED" : "all plugin checks passed");
    return failures != 0;
}
