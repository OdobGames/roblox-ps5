#pragma once
#include <stdint.h>

// PS5 microphone capture via libSceAudioIn.sprx (used by AAudio input and OpenSL recorder).
typedef struct ps5_mic ps5_mic;

ps5_mic *ps5_mic_open(int *out_rate, int *out_grain);
int ps5_mic_read(ps5_mic *m, int16_t *dst);
void ps5_mic_close(ps5_mic *m);

// Convert mono S16 PCM at src_rate into dst (1 or 2 ch, S16 or float) at dst_rate.
// Returns number of source frames consumed from src_mono[0..src_frames).
int ps5_mic_convert(const int16_t *src_mono, int src_frames, int src_rate,
                    void *dst, int dst_frames, int dst_rate, int dst_channels, int dst_is_float,
                    double *phase_io, int16_t *prev_sample_io);
