#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "ps5_audioin.h"

void droid_log(const char *fmt, ...) { (void)fmt; }

int main(void) {
    // 1. 48k -> 48k mono S16 passthrough
    int16_t src[256];
    for (int i = 0; i < 256; i++) src[i] = (int16_t)(i * 100 - 12000);
    int16_t dst16[512];
    double ph = 0.0;
    int16_t prev = 0;
    int used = ps5_mic_convert(src, 256, 48000, dst16, 256, 48000, 1, 0, &ph, &prev);
    assert(used == 256);
    for (int i = 0; i < 256; i++) assert(dst16[i] == src[i]);

    // 2. 48k -> 48k stereo float conversion
    float dstf[512];
    ph = 0.0; prev = 0;
    used = ps5_mic_convert(src, 256, 48000, dstf, 256, 48000, 2, 1, &ph, &prev);
    assert(used == 256);
    for (int i = 0; i < 256; i++) {
        float exp = src[i] / 32768.0f;
        assert(fabsf(dstf[2 * i] - exp) < 1e-5f);
        assert(fabsf(dstf[2 * i + 1] - exp) < 1e-5f);
    }

    // 3. 48k -> 16k downsampling (3:1)
    int16_t src3[300];
    for (int i = 0; i < 300; i++) src3[i] = (int16_t)(i * 50);
    ph = 0.0; prev = 0;
    used = ps5_mic_convert(src3, 300, 48000, dst16, 100, 16000, 1, 0, &ph, &prev);
    assert(used == 300);
    assert(dst16[0] == 0 && dst16[1] == 150 && dst16[99] == 99 * 150);

    // 4. 16k -> 48k upsampling across multi-chunk boundaries (phase continuity)
    int16_t src16[256];
    for (int i = 0; i < 256; i++) src16[i] = (int16_t)(i * 120);
    ph = 0.0; prev = 0;
    int u1 = ps5_mic_convert(src16, 256, 16000, dst16, 256, 48000, 1, 0, &ph, &prev);
    assert(u1 > 0 && u1 <= 256);
    int rem = 256 - u1;
    int u2 = ps5_mic_convert(src16 + u1, rem, 16000, dst16 + 256, 256, 48000, 1, 0, &ph, &prev);
    assert(u2 > 0 && u2 <= rem);
    assert(dst16[0] == 0 && dst16[3] == 120);

    // 5. Host stub open/read/close
    int r = 0, g = 0;
    ps5_mic *m = ps5_mic_open(&r, &g);
    assert(m != NULL && r == 48000 && g == 256);
    assert(ps5_mic_read(m, dst16) == 256);
    ps5_mic_close(m);

    printf("test_ps5_audioin: all checks passed\n");
    return 0;
}
