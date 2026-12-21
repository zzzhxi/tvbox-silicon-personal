// Synthetic PCM sanity checks for the same C entry point used by the player's real-time tap.
#include "MusicSound.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
#define TAU (2.0 * M_PI)

static YXSoundParams parameters(void) {
    return (YXSoundParams){.active = 1, .band_q = 1.41, .width = 1, .limit = 1, .ceiling = 0.89};
}

static YXSoundEngine *engine(YXSoundParams p, int rate, int channels) {
    YXSoundEngine *e = yx_sound_create();
    CHECK(e);
    yx_sound_set_params(e, &p);
    yx_sound_prepare(e, rate, channels);
    return e;
}

static void render(YXSoundEngine *e, float *buf, int n, int channels, double start, int rate, int chunk) {
    for (int i = 0; i < n; i += chunk) {
        int frames = n - i < chunk ? n - i : chunk;
        AudioBufferList list = {.mNumberBuffers = 1,
            .mBuffers = {{(UInt32)channels, (UInt32)(frames * channels * (int)sizeof(float)), buf + channels * i}}};
        yx_sound_process(e, &list, frames, start + (double)i / rate);
    }
}

static double peak(const float *b, int n) {
    double p = 0;
    for (int i = 0; i < n; i++) {
        CHECK(isfinite(b[i]));
        p = fmax(p, fabs(b[i]));
    }
    return p;
}

/// Measure harmonic, mid or side amplitudes independently of the tap's phase delay.
static double tone(const float *b, int channels, int start, int n, int rate, int hz, int side) {
    double re = 0, im = 0;
    for (int i = start; i < start + n; i++) {
        double l = b[i * channels], r = channels == 1 ? l : b[i * channels + 1];
        double x = 0.5 * (side ? l - r : l + r), phase = TAU * hz * i / rate;
        re += x * cos(phase);
        im += x * sin(phase);
    }
    return 2.0 * hypot(re, im) / n;
}

static void off_and_silence(void) {
    const int sample_rate = 48000, n = 4096;
    float a[n * 2], b[n * 2];
    for (int i = 0; i < n * 2; i++) a[i] = b[i] = (float)(0.4 * sin(i * 0.07));
    YXSoundParams p = parameters();
    p.active = 0;
    YXSoundEngine *e = engine(p, sample_rate, 2);
    render(e, b, n, 2, 0, sample_rate, 257);
    CHECK(!memcmp(a, b, sizeof a));
    yx_sound_destroy(e);
    for (int mode = 0; mode < 3; mode++) {
        p = parameters();
        p.scene_vinyl = mode == 0 ? 0.62 : 0;
        p.scene_room = mode == 1 ? 0.42 : 0;
        p.scene_voice = mode == 2 ? 0.68 : 0;
        memset(b, 0, sizeof b);
        e = engine(p, sample_rate, 2);
        render(e, b, n, 2, 0, sample_rate, 257);
        CHECK(peak(b, n * 2) == 0);
        yx_sound_destroy(e);
    }
    puts("PASS transparent bypass and no noise on silent input");
}

static void room_tail(void) {
    for (int j = 0; j < 4; j++) {
        const int rates[] = {44100, 48000, 96000, 192000};
        int rate = rates[j], n = rate / 4;
        for (int channels = 1; channels <= 2; channels++) {
            float *a = calloc((size_t)n * channels, sizeof(float));
            float *b = calloc((size_t)n * channels, sizeof(float));
            CHECK(a && b);
            YXSoundParams p = parameters();
            a[0] = b[0] = 0.75f;
            YXSoundEngine *e = engine(p, rate, channels);
            render(e, a, n, channels, 0, rate, 245);
            CHECK(peak(a + (rate / 50) * channels, (n - rate / 50) * channels) == 0.0);
            yx_sound_destroy(e);
            p.scene_room = 0.42;
            e = engine(p, rate, channels);
            render(e, b, n, channels, 0, rate, 257);
            double tail = peak(b + (rate / 50) * channels, (n - rate / 50) * channels);
            CHECK(tail > 0.001 && tail < 0.18);
            if (channels == 2) {
                double stereo = 0;
                for (int i = rate / 50; i < n; i++) stereo = fmax(stereo, fabs(b[2 * i] - b[2 * i + 1]));
                CHECK(stereo > 0.001);
            }
            memset(b, 0, (size_t)n * channels * sizeof(float));
            render(e, b, n, channels, 55, rate, 199);
            // The pre-existing short limiter delay may contain old samples; the room must not.
            CHECK(peak(b + (rate / 100) * channels, (n - rate / 100) * channels) == 0.0);
            yx_sound_destroy(e);
            free(a); free(b);
        }
    }
    puts("PASS mono/stereo room reflections at four rates and no old reverb after seek");
}

static void vinyl_harmonics(void) {
    const int rate = 48000, n = 24000;
    float *a = malloc((size_t)n * sizeof(float)), *b = malloc((size_t)n * sizeof(float));
    CHECK(a && b);
    for (int i = 0; i < n; i++) a[i] = b[i] = (float)(0.8 * sin(TAU * 1000 * i / rate));
    YXSoundParams p = parameters();
    YXSoundEngine *e = engine(p, rate, 1);
    render(e, a, n, 1, 0, rate, 383);
    yx_sound_destroy(e);
    p.scene_vinyl = 0.62;
    e = engine(p, rate, 1);
    render(e, b, n, 1, 0, rate, 257);
    CHECK(tone(a, 1, n / 2, n / 2, rate, 3000, 0) < 0.00001);
    CHECK(tone(b, 1, n / 2, n / 2, rate, 3000, 0) > 0.012);
    CHECK(tone(b, 1, n / 2, n / 2, rate, 1000, 0) > 0.48);
    CHECK(peak(b, n) < 0.88);
    yx_sound_destroy(e);
    free(a); free(b);
    puts("PASS vinyl generates measurable harmonic color without clipping");
}

static void vocal_focus(void) {
    const int rate = 48000, n = rate / 2;
    float *a = malloc((size_t)n * 2 * sizeof(float)), *b = malloc((size_t)n * 2 * sizeof(float));
    CHECK(a && b);
    for (int i = 0; i < n; i++) {
        double t = TAU * i / rate;
        double mid = 0.27 * sin(850 * t) + 0.37 * sin(7200 * t);
        double side = 0.18 * sin(1600 * t);
        a[i * 2] = b[i * 2] = (float)(mid + side);
        a[i * 2 + 1] = b[i * 2 + 1] = (float)(mid - side);
    }
    YXSoundParams p = parameters();
    YXSoundEngine *e = engine(p, rate, 2);
    render(e, a, n, 2, 0, rate, 257);
    yx_sound_destroy(e);
    p.scene_voice = 0.68;
    e = engine(p, rate, 2);
    render(e, b, n, 2, 0, rate, 229);
    CHECK(tone(b, 2, n / 2, n / 2, rate, 850, 0) > 0.95 * tone(a, 2, n / 2, n / 2, rate, 850, 0));
    CHECK(tone(b, 2, n / 2, n / 2, rate, 1600, 1) < 0.82 * tone(a, 2, n / 2, n / 2, rate, 1600, 1));
    CHECK(tone(b, 2, n / 2, n / 2, rate, 7200, 0) < 0.96 * tone(a, 2, n / 2, n / 2, rate, 7200, 0));
    yx_sound_destroy(e);
    free(a); free(b);
    puts("PASS vocal preserves speech-band center while reducing side signal and sibilance");
}

static void switches_and_ceiling(void) {
    const int rate = 48000, n = rate / 2;
    float *b = malloc((size_t)n * 2 * sizeof(float));
    CHECK(b);
    YXSoundParams p = parameters();
    YXSoundEngine *e = engine(p, rate, 2);
    double prev = 0;
    for (int mode = 0; mode < 5; mode++) {
        for (int i = 0; i < n; i++)
            b[2 * i] = b[2 * i + 1] = (float)(1.05 * sin(TAU * 120 * i / rate));
        p.scene_vinyl = mode == 1 ? 0.62 : 0;
        p.scene_room = mode == 2 ? 0.42 : 0;
        p.scene_voice = mode == 3 ? 0.68 : 0;
        yx_sound_set_params(e, &p);
        render(e, b, n, 2, (double)mode * n / rate, rate, 257);
        CHECK(peak(b, n * 2) < 0.891);
        CHECK(fabs(b[0] - prev) < 0.13);
        for (int i = 1; i < n; i++) CHECK(fabs(b[2 * i] - b[2 * (i - 1)]) < 0.13);
        prev = b[(n - 1) * 2];
    }
    yx_sound_destroy(e);
    free(b);
    puts("PASS switching on continuous audio stays smooth and below the limiter ceiling");
}

int main(void) {
    off_and_silence();
    room_tail();
    vinyl_harmonics();
    vocal_focus();
    switches_and_ceiling();
    return 0;
}
