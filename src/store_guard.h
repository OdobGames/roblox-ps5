// Roblox's asset store checked before the engine opens it: see store_guard.c
#pragma once
// data: the game's data folder. fresh: the app was just installed (or replaced) over older data
void store_guard_run(const char *data, int fresh);
