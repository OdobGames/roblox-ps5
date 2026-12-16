#pragma once

#include <stdint.h>

// PS5 USB/Bluetooth Mouse (libSceMouse.sprx) and Keyboard (libSceKeyboard.sprx) polling.
// Converts PS5/USB HID keycodes to Linux input scan codes expected by Roblox's nativePassKeyEvent.

typedef struct {
    uint64_t timestamp;
    int32_t connected;
    uint32_t buttons;
    int32_t x_axis;
    int32_t y_axis;
    int32_t wheel;
    int32_t tilt;
    uint8_t reserve[8];
} ps5_sce_mouse_data;
_Static_assert(sizeof(ps5_sce_mouse_data) == 40, "SceMouseData must be 40 bytes");

typedef struct {
    uint64_t timestamp;
    uint8_t padding[8];
    int32_t connected;
    int32_t nkeys;
    uint32_t locks;
    uint32_t mods;
    uint16_t keycodes[32];
} ps5_sce_kbd_data;
_Static_assert(sizeof(ps5_sce_kbd_data) == 96, "SceKeyboardData must be 96 bytes");

typedef struct {
    int connected;
    int dx;
    int dy;
    int wheel;
    uint32_t buttons;
} ps5_mouse_ev;

typedef void (*ps5_key_cb)(int linux_scan, int down, void *ctx);

// Map USB HID usage ID (0..255) to Linux evdev scancode (0..127), or 0 if unmapped.
int ps5_hid_to_linux_scan(uint16_t hid);

// Diff current PS5 keyboard state against prev_keys[128], invoking cb for each edge.
void ps5_kbd_diff(const ps5_sce_kbd_data *data, uint8_t prev_keys[128], ps5_key_cb cb, void *ctx);

// Poll PS5 keyboard and mouse handles (opens on demand / hot-plug); safe to call every frame.
void ps5_hid_poll(ps5_key_cb key_cb, void *key_ctx, ps5_mouse_ev *mouse_out);

int ps5_hid_mouse_connected(void);
int ps5_hid_kbd_connected(void);
