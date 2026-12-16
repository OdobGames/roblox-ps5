#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ps5_hid.h"

void droid_log(const char *fmt, ...) { (void)fmt; }

typedef struct {
    int scan[16];
    int down[16];
    int n;
} ev_log;

static void record_key(int scan, int down, void *ctx) {
    ev_log *l = ctx;
    assert(l->n < 16);
    l->scan[l->n] = scan;
    l->down[l->n] = down;
    l->n++;
}

int main(void) {
    // 1. HID -> Linux scancode spot checks
    assert(ps5_hid_to_linux_scan(4) == 30);   // A
    assert(ps5_hid_to_linux_scan(26) == 17);  // W
    assert(ps5_hid_to_linux_scan(22) == 31);  // S
    assert(ps5_hid_to_linux_scan(7) == 32);   // D
    assert(ps5_hid_to_linux_scan(44) == 57);  // Space
    assert(ps5_hid_to_linux_scan(40) == 28);  // Enter
    assert(ps5_hid_to_linux_scan(41) == 1);   // Escape
    assert(ps5_hid_to_linux_scan(30) == 2);   // 1
    assert(ps5_hid_to_linux_scan(39) == 11);  // 0
    assert(ps5_hid_to_linux_scan(58) == 59);  // F1
    assert(ps5_hid_to_linux_scan(69) == 88);  // F12
    assert(ps5_hid_to_linux_scan(225) == 42); // LShift
    assert(ps5_hid_to_linux_scan(228) == 97); // RCtrl
    assert(ps5_hid_to_linux_scan(999) == 0);

    // 2. Diff press + hold + modifier + release + disconnect
    uint8_t prev[128] = {0};
    ev_log log;
    ps5_sce_kbd_data kd;

    memset(&kd, 0, sizeof(kd));
    kd.connected = 1;
    kd.nkeys = 2;
    kd.mods = 0x02; // Left Shift -> 42
    kd.keycodes[0] = 26; // W -> 17
    kd.keycodes[1] = 44; // Space -> 57
    memset(&log, 0, sizeof(log));
    ps5_kbd_diff(&kd, prev, record_key, &log);
    assert(log.n == 3);
    assert(prev[17] == 1 && prev[42] == 1 && prev[57] == 1);

    // Repeat same state -> no edges
    memset(&log, 0, sizeof(log));
    ps5_kbd_diff(&kd, prev, record_key, &log);
    assert(log.n == 0);

    // Release Space -> 1 down=0 edge for 57
    kd.nkeys = 1;
    memset(&log, 0, sizeof(log));
    ps5_kbd_diff(&kd, prev, record_key, &log);
    assert(log.n == 1 && log.scan[0] == 57 && log.down[0] == 0);

    // Disconnect -> releases W (17) and LShift (42)
    kd.connected = 0;
    memset(&log, 0, sizeof(log));
    ps5_kbd_diff(&kd, prev, record_key, &log);
    assert(log.n == 2 && log.down[0] == 0 && log.down[1] == 0);
    assert(prev[17] == 0 && prev[42] == 0);

    // 3. Host poll stub is safe
    ps5_mouse_ev mev;
    ps5_hid_poll(record_key, &log, &mev);
    assert(mev.connected == 0);

    printf("test_ps5_hid: all checks passed\n");
    return 0;
}
