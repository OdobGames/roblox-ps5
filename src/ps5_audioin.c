// ps5_audioin.c — PS5 microphone capture (libSceAudioIn.sprx) + mono S16 resampling/format conversion.

#include "ps5_audioin.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

void droid_log(const char *fmt, ...);

struct ps5_mic {
    int port;
    int rate;
    int grain;
    int grains;
    int peak;
    int logs;
};

#ifndef DROID_PC

int sceAudioInInit(void);
int sceAudioInOpen(int32_t user, uint32_t type, uint32_t index, uint32_t len, uint32_t freq, uint32_t param);
int sceAudioInInput(int32_t handle, void *dest);
int sceAudioInClose(int32_t handle);
int sceUserServiceInitialize(const void *);
int sceUserServiceGetInitialUser(int32_t *user);
int droid_import_missing(const char *name) __attribute__((weak));

ps5_mic *ps5_mic_open(int *out_rate, int *out_grain) {
    if (droid_import_missing &&
        (droid_import_missing("sceAudioInOpen") || droid_import_missing("sceAudioInInput") ||
         droid_import_missing("sceAudioInClose"))) {
        droid_log("audioin: libSceAudioIn functions not bound on this console");
        return NULL;
    }
    int32_t user = -1;
    int gu = sceUserServiceGetInitialUser(&user);
    if (gu != 0) {
        sceUserServiceInitialize(NULL);
        gu = sceUserServiceGetInitialUser(&user);
    }
    if (!droid_import_missing || !droid_import_missing("sceAudioInInit")) {
        sceAudioInInit();
    }
    static const struct { uint32_t type, grain, rate, param; } tries[] = {
        { 0, 256, 48000, 0 }, // VOICECHAT, 48 kHz S16 mono
        { 0, 256, 16000, 0 }, // VOICECHAT, 16 kHz S16 mono
        { 1, 256, 48000, 0 }, // GENERAL, 48 kHz S16 mono
        { 1, 256, 16000, 0 }, // GENERAL, 16 kHz S16 mono
    };
    int rc[4] = { 0, 0, 0, 0 };
    for (int i = 0; i < 4; i++) {
        const int port = sceAudioInOpen(user, tries[i].type, 0, tries[i].grain, tries[i].rate, tries[i].param);
        rc[i] = port;
        if (port >= 0) {
            ps5_mic *m = calloc(1, sizeof(*m));
            if (!m) {
                sceAudioInClose(port);
                return NULL;
            }
            m->port = port;
            m->rate = (int)tries[i].rate;
            m->grain = (int)tries[i].grain;
            if (out_rate) *out_rate = m->rate;
            if (out_grain) *out_grain = m->grain;
            droid_log("audioin: opened port %#x (user %d, type %u, %u Hz, grain %u, S16 mono)",
                      port, user, tries[i].type, tries[i].rate, tries[i].grain);
            return m;
        }
    }
    droid_log("audioin: sceAudioInOpen failed (user %d, gu %#x; rc %#x, %#x, %#x, %#x)",
              user, gu, (unsigned)rc[0], (unsigned)rc[1], (unsigned)rc[2], (unsigned)rc[3]);
    return NULL;
}

int ps5_mic_read(ps5_mic *m, int16_t *dst) {
    if (!m || !dst) return -1;
    const int r = sceAudioInInput(m->port, dst);
    if (r < 0) {
        memset(dst, 0, sizeof(int16_t) * (size_t)m->grain);
        return r;
    }
    for (int i = 0; i < m->grain; i++) {
        int a = dst[i] < 0 ? -dst[i] : dst[i];
        if (a > m->peak) m->peak = a;
    }
    const int five_sec = (m->rate / m->grain) * 5;
    if (++m->grains >= five_sec) {
        if (m->logs < 10) {
            droid_log("audioin: port %#x, last 5 s: loudest mic sample %d of 32767", m->port, m->peak);
            m->logs++;
        }
        m->grains = 0;
        m->peak = 0;
    }
    return m->grain;
}

void ps5_mic_close(ps5_mic *m) {
    if (!m) return;
    if (m->port >= 0) sceAudioInClose(m->port);
    free(m);
}

#else

ps5_mic *ps5_mic_open(int *out_rate, int *out_grain) {
    ps5_mic *m = calloc(1, sizeof(*m));
    if (!m) return NULL;
    m->port = 1;
    m->rate = 48000;
    m->grain = 256;
    if (out_rate) *out_rate = m->rate;
    if (out_grain) *out_grain = m->grain;
    return m;
}

int ps5_mic_read(ps5_mic *m, int16_t *dst) {
    if (!m || !dst) return -1;
    usleep(5333);
    memset(dst, 0, sizeof(int16_t) * (size_t)m->grain);
    return m->grain;
}

void ps5_mic_close(ps5_mic *m) { free(m); }

#endif

int ps5_mic_convert(const int16_t *src_mono, int src_frames, int src_rate,
                    void *dst, int dst_frames, int dst_rate, int dst_channels, int dst_is_float,
                    double *phase_io, int16_t *prev_sample_io) {
    if (!dst || dst_frames <= 0 || src_rate <= 0 || dst_rate <= 0 ||
        (dst_channels != 1 && dst_channels != 2)) {
        return 0;
    }
    double phase = phase_io ? *phase_io : 0.0;
    int16_t prev = prev_sample_io ? *prev_sample_io : 0;
    const double step = (double)src_rate / (double)dst_rate;
    int16_t *out16 = (int16_t *)dst;
    float *outf = (float *)dst;

    for (int i = 0; i < dst_frames; i++) {
        float val = 0.0f;
        if (src_frames > 0 && src_mono) {
            if (phase < 0.0) {
                const float frac = (float)(phase + 1.0);
                val = (float)prev + ((float)src_mono[0] - (float)prev) * frac;
            } else {
                const int k = (int)phase;
                const float frac = (float)(phase - (double)k);
                const int idx0 = k < src_frames ? k : src_frames - 1;
                const int idx1 = (k + 1) < src_frames ? (k + 1) : src_frames - 1;
                val = (float)src_mono[idx0] + ((float)src_mono[idx1] - (float)src_mono[idx0]) * frac;
            }
            phase += step;
        } else {
            val = (float)prev;
        }
        if (val > 32767.0f) val = 32767.0f;
        if (val < -32768.0f) val = -32768.0f;
        if (dst_is_float) {
            const float fv = val / 32768.0f;
            outf[i * dst_channels] = fv;
            if (dst_channels == 2) outf[i * 2 + 1] = fv;
        } else {
            const int16_t iv = (int16_t)(val >= 0.0f ? val + 0.5f : val - 0.5f);
            out16[i * dst_channels] = iv;
            if (dst_channels == 2) out16[i * 2 + 1] = iv;
        }
    }

    int consumed = 0;
    if (src_frames > 0 && src_mono) {
        consumed = (int)phase;
        if (consumed < 0) consumed = 0;
        if (consumed > src_frames) consumed = src_frames;
        if (consumed > 0) {
            prev = src_mono[consumed - 1];
            phase -= (double)consumed;
        }
    }
    if (phase_io) *phase_io = phase;
    if (prev_sample_io) *prev_sample_io = prev;
    return consumed;
}
