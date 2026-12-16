// ps5_hid.c — PS5 USB/Bluetooth Keyboard & Mouse capture (libSceKeyboard + libSceMouse).

#include "ps5_hid.h"
#include <string.h>
#include <time.h>

void droid_log(const char *fmt, ...);

int ps5_hid_to_linux_scan(uint16_t hid) {
    // Inverse of Roblox's Android/Linux evdev -> RBX::KeyCode table (libroblox.so +0xb150c0)
    static const uint8_t letters[26] = {
        30, 48, 46, 32, 18, 33, 34, 35, 23, 36, 37, 38, 50,
        49, 24, 25, 16, 19, 31, 20, 22, 47, 17, 45, 21, 44
    };
    if (hid >= 4 && hid <= 29) return letters[hid - 4];
    if (hid >= 30 && hid <= 39) return (int)(hid - 28); // 1..9 -> 2..10, 0 -> 11
    if (hid >= 58 && hid <= 67) return (int)(hid + 1);  // F1..F10 -> 59..68
    if (hid == 68) return 87; // F11
    if (hid == 69) return 88; // F12
    switch (hid) {
        case 40: return 28;  // Enter
        case 41: return 1;   // Escape
        case 42: return 14;  // Backspace
        case 43: return 15;  // Tab
        case 44: return 57;  // Space
        case 45: return 12;  // Minus
        case 46: return 13;  // Equal
        case 47: return 26;  // Left Bracket
        case 48: return 27;  // Right Bracket
        case 49: return 43;  // Backslash
        case 51: return 39;  // Semicolon
        case 52: return 40;  // Apostrophe
        case 53: return 41;  // Grave / Tilde
        case 54: return 51;  // Comma
        case 55: return 52;  // Period
        case 56: return 53;  // Slash
        case 57: return 58;  // CapsLock
        case 71: return 70;  // ScrollLock
        case 72: return 119; // Pause
        case 73: return 110; // Insert
        case 74: return 102; // Home
        case 75: return 104; // PageUp
        case 76: return 111; // Delete
        case 77: return 107; // End
        case 78: return 109; // PageDown
        case 79: return 106; // Right
        case 80: return 105; // Left
        case 81: return 108; // Down
        case 82: return 103; // Up
        case 83: return 69;  // NumLock
        case 84: return 98;  // KP Slash
        case 85: return 55;  // KP Asterisk
        case 86: return 74;  // KP Minus
        case 87: return 78;  // KP Plus
        case 88: return 96;  // KP Enter
        case 89: return 79;  // KP 1
        case 90: return 80;  // KP 2
        case 91: return 81;  // KP 3
        case 92: return 75;  // KP 4
        case 93: return 76;  // KP 5
        case 94: return 77;  // KP 6
        case 95: return 71;  // KP 7
        case 96: return 72;  // KP 8
        case 97: return 73;  // KP 9
        case 98: return 82;  // KP 0
        case 99: return 83;  // KP Dot
        case 101: return 101;
        case 224: return 29;  // Left Ctrl
        case 225: return 42;  // Left Shift
        case 226: return 56;  // Left Alt
        case 227: return 125; // Left Meta/Super
        case 228: return 97;  // Right Ctrl
        case 229: return 54;  // Right Shift
        case 230: return 100; // Right Alt
        case 231: return 126; // Right Meta/Super
        default: return 0;
    }
}

void ps5_kbd_diff(const ps5_sce_kbd_data *data, uint8_t prev_keys[128], ps5_key_cb cb, void *ctx) {
    if (!prev_keys || !cb) return;
    uint8_t cur[128];
    memset(cur, 0, sizeof(cur));
    if (data && data->connected) {
        int n = data->nkeys;
        if (n < 0) n = 0;
        if (n > 32) n = 32;
        for (int i = 0; i < n; i++) {
            int sc = ps5_hid_to_linux_scan(data->keycodes[i]);
            if (sc > 0 && sc < 128) cur[sc] = 1;
        }
        static const uint8_t mod_scans[8] = { 29, 42, 56, 125, 97, 54, 100, 126 };
        for (int b = 0; b < 8; b++) {
            if (data->mods & (1u << b)) cur[mod_scans[b]] = 1;
        }
    }
    for (int sc = 1; sc < 128; sc++) {
        if (cur[sc] != prev_keys[sc]) {
            prev_keys[sc] = cur[sc];
            cb(sc, cur[sc], ctx);
        }
    }
}

#ifndef DROID_PC

int sceMouseInit(void);
int sceMouseOpen(int32_t user_id, int32_t type, int32_t index, const void *param);
int sceMouseRead(int32_t handle, ps5_sce_mouse_data *data, int32_t num);
int sceMouseClose(int32_t handle);

int sceKeyboardInit(void);
int sceKeyboardOpen(int32_t user_id, int32_t type, int32_t index, const void *param);
int sceKeyboardReadState(int32_t handle, ps5_sce_kbd_data *data);
int sceKeyboardClose(int32_t handle);

int sceSysmoduleLoadModule(uint16_t id);
int sceUserServiceInitialize(const void *);
int sceUserServiceGetInitialUser(int32_t *user);
int droid_import_missing(const char *name) __attribute__((weak));
void *droid_import_now(const char *name) __attribute__((weak));

static int64_t hid_now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static int hid_user = -1;
static int mouse_handle = -1, mouse_inited, mouse_conn, mouse_logged_open, mouse_logged_ev;
static int kbd_handle = -1, kbd_inited, kbd_conn, kbd_logged_open, kbd_logged_ev;
static int64_t last_probe_ms;
static uint8_t prev_kbd_state[128];

static int ensure_user(void) {
    if (hid_user >= 0) return 0;
    int rc = sceUserServiceGetInitialUser(&hid_user);
    if (rc != 0) {
        sceUserServiceInitialize(NULL);
        rc = sceUserServiceGetInitialUser(&hid_user);
    }
    return rc;
}

static int sym_ready(const char *name, uint16_t mod_id, int *tried_load) {
    if (droid_import_missing && !droid_import_missing(name)) return 1;
    if (!*tried_load) {
        *tried_load = 1;
        sceSysmoduleLoadModule(mod_id);
    }
    if (droid_import_now && droid_import_now(name)) return 1;
    return !droid_import_missing || !droid_import_missing(name);
}

static void probe_devices(void) {
    const int64_t now = hid_now_ms();
    if (last_probe_ms && now - last_probe_ms < 2000) return;
    last_probe_ms = now;
    if (ensure_user() != 0) return;

    if (mouse_handle < 0) {
        static int tried_mouse_mod;
        if (sym_ready("sceMouseInit", 0x00A9, &tried_mouse_mod) &&
            sym_ready("sceMouseOpen", 0x00A9, &tried_mouse_mod) &&
            sym_ready("sceMouseRead", 0x00A9, &tried_mouse_mod)) {
            if (!mouse_inited) {
                int ir = sceMouseInit();
                mouse_inited = (ir == 0 || ir == (int)0x80DF0004);
                droid_log("hid: sceMouseInit -> %#x", (unsigned)ir);
            }
            if (mouse_inited) {
                uint8_t param[8] = { 1, 0, 0, 0, 0, 0, 0, 0 }; // Merged mode
                int h = sceMouseOpen(hid_user, 0, 0, param);
                if (h < 0) h = sceMouseOpen(hid_user, 0, 0, NULL);
                if (h >= 0) {
                    mouse_handle = h;
                    if (!mouse_logged_open++)
                        droid_log("hid: sceMouseOpen -> handle %#x (user %d)", h, hid_user);
                }
            }
        }
    }

    if (kbd_handle < 0) {
        static int tried_kbd_mod;
        if (sym_ready("sceKeyboardInit", 0x0106, &tried_kbd_mod) &&
            sym_ready("sceKeyboardOpen", 0x0106, &tried_kbd_mod) &&
            sym_ready("sceKeyboardReadState", 0x0106, &tried_kbd_mod)) {
            if (!kbd_inited) {
                int ir = sceKeyboardInit();
                kbd_inited = (ir == 0 || ir == (int)0x80DA0004);
                droid_log("hid: sceKeyboardInit -> %#x", (unsigned)ir);
            }
            if (kbd_inited) {
                int h = sceKeyboardOpen(hid_user, 0, 0, NULL);
                if (h >= 0) {
                    kbd_handle = h;
                    if (!kbd_logged_open++)
                        droid_log("hid: sceKeyboardOpen -> handle %#x (user %d)", h, hid_user);
                }
            }
        }
    }
}

void ps5_hid_poll(ps5_key_cb key_cb, void *key_ctx, ps5_mouse_ev *mouse_out) {
    if (mouse_out) memset(mouse_out, 0, sizeof(*mouse_out));
    if (mouse_handle < 0 || kbd_handle < 0) probe_devices();

    if (mouse_handle >= 0) {
        ps5_sce_mouse_data pkts[16];
        int n = sceMouseRead(mouse_handle, pkts, 16);
        if (n > 0) {
            if (n > 16) n = 16;
            int conn = 0;
            int dx = 0, dy = 0, wh = 0;
            uint32_t btns = 0;
            for (int i = 0; i < n; i++) {
                conn = pkts[i].connected ? 1 : 0;
                btns = pkts[i].buttons;
                if (conn) {
                    dx += pkts[i].x_axis;
                    dy += pkts[i].y_axis;
                    wh += pkts[i].wheel;
                }
            }
            mouse_conn = conn;
            if (conn && !mouse_logged_ev++)
                droid_log("hid: USB/BT mouse connected (buttons=%#x, dx=%d, dy=%d)", btns, dx, dy);
            if (mouse_out) {
                mouse_out->connected = conn;
                mouse_out->dx = dx;
                mouse_out->dy = dy;
                mouse_out->wheel = wh;
                mouse_out->buttons = btns;
            }
        } else if (n < 0 && n != (int)0x80DF0002) {
            sceMouseClose(mouse_handle);
            mouse_handle = -1;
            mouse_conn = 0;
        }
    }

    if (kbd_handle >= 0 && key_cb) {
        ps5_sce_kbd_data kd;
        memset(&kd, 0, sizeof(kd));
        int rc = sceKeyboardReadState(kbd_handle, &kd);
        if (rc >= 0) {
            kbd_conn = kd.connected ? 1 : 0;
            if (kbd_conn && (kd.nkeys > 0 || kd.mods != 0) && !kbd_logged_ev++)
                droid_log("hid: USB/BT keyboard active (nkeys=%d, mods=%#x, first=%u)",
                          kd.nkeys, kd.mods, kd.nkeys > 0 ? kd.keycodes[0] : 0u);
            ps5_kbd_diff(&kd, prev_kbd_state, key_cb, key_ctx);
        } else {
            sceKeyboardClose(kbd_handle);
            kbd_handle = -1;
            kbd_conn = 0;
            ps5_kbd_diff(NULL, prev_kbd_state, key_cb, key_ctx);
        }
    }
}

int ps5_hid_mouse_connected(void) { return mouse_conn; }
int ps5_hid_kbd_connected(void) { return kbd_conn; }

#else

void ps5_hid_poll(ps5_key_cb key_cb, void *key_ctx, ps5_mouse_ev *mouse_out) {
    (void)key_cb; (void)key_ctx;
    if (mouse_out) memset(mouse_out, 0, sizeof(*mouse_out));
}
int ps5_hid_mouse_connected(void) { return 0; }
int ps5_hid_kbd_connected(void) { return 0; }

#endif
