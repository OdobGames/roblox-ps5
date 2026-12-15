// Roblox's asset store, put right before the engine opens it, so that nobody has to clear a cache.
//
// Roblox lists each asset it downloads in files/appData/rbx-storage.db (SQLite) and keeps the big
// ones as files, cache/rbx-storage/<2 hex>/<32 hex>; a row whose content is NULL says "it is in its
// file". Our writer (bionic_shim.c mc_writer) puts those files on the disk behind the game, and the
// app can be closed at any moment: the rows are on the disk by then and the files still waiting are
// not. Measured 2026-12-15, after one session closed while playing: 73 of 1,267 rows without their
// file. Here those rows go, so the engine asks for the assets again.
// - a row whose file is missing or shorter than the row says: the row is deleted
// - a database SQLite calls damaged: it goes, with its files (the engine makes a new one)
// - a new install over older data: the store starts clean
// The account, the settings and the saves are elsewhere and are never touched.
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "store_guard.h"
#include "../third_party/sqlite/sqlite3.h"

void droid_log(const char *, ...);
// SQLite's signbit() (title/build-title.sh renames it): no new import from the console's libc
int store_signbit(double v) { return __builtin_signbit(v) != 0; }

typedef struct { unsigned char id[16]; long long size; } blob;
static int blob_cmp(const void *a, const void *b) { return memcmp(a, b, 16); }

static int hex_id(const char *s, unsigned char *id) {
    for (int i = 0; i < 32; i++) {
        const char c = s[i];
        const int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (v < 0) return 0;
        id[i / 2] = (unsigned char)(i & 1 ? id[i / 2] | v : v << 4);
    }
    return s[32] == 0;
}

// every file of the store and its size, sorted. 0: a folder could not be read (nothing is judged)
static int blobs_read(const char *dir, blob **out, size_t *count) {
    *out = NULL;
    *count = 0;
    size_t cap = 0;
    DIR *d = opendir(dir);
    if (!d) return errno == ENOENT;
    int ok = 1;
    for (struct dirent *e; ok && (e = readdir(d));) {
        if (strlen(e->d_name) != 2 || e->d_name[0] == '.') continue;
        char sub[900];
        snprintf(sub, sizeof(sub), "%s/%s", dir, e->d_name);
        DIR *s = opendir(sub);
        if (!s) {
            ok = errno == ENOTDIR;
            continue;
        }
        for (struct dirent *f; (f = readdir(s));) {
            blob b;
            if (!hex_id(f->d_name, b.id)) continue;
            char p[1200];
            struct stat st;
            snprintf(p, sizeof(p), "%s/%s", sub, f->d_name);
            if (stat(p, &st) != 0) continue;
            b.size = (long long)st.st_size;
            if (*count == cap) {
                cap = cap ? cap * 2 : 4096;
                blob *n = realloc(*out, cap * sizeof(blob));
                if (!n) { ok = 0; break; }
                *out = n;
            }
            (*out)[(*count)++] = b;
        }
        closedir(s);
    }
    closedir(d);
    if (*count) qsort(*out, *count, sizeof(blob), blob_cmp);
    return ok;
}

// SQLite's unix VFS without what the console's sandbox refuses: its full-path step lstat()s every
// folder from the root, and it opens with O_NOFOLLOW | O_CLOEXEC. Our paths are absolute already.
static int open_errno;
static int plain_open(const char *path, int flags, int mode) {
    const int fd = open(path, flags & (O_ACCMODE | O_CREAT | O_EXCL | O_TRUNC), mode);
    if (fd < 0) open_errno = errno;
    return fd;
}
static int plain_path(sqlite3_vfs *v, const char *in, int n, char *out) {
    (void)v;
    return snprintf(out, (size_t)n, "%s", in) < n ? SQLITE_OK : SQLITE_CANTOPEN;
}
static const char *vfs_ready(void) {
    static sqlite3_vfs mine;
    if (mine.zName) return mine.zName;
    sqlite3_vfs *base = sqlite3_vfs_find("unix-none"); // no file locks: nobody else has it open yet
    if (!base) return NULL;
    base->xSetSystemCall(base, "open", (sqlite3_syscall_ptr)plain_open);
    mine = *base;
    mine.pNext = NULL;
    mine.zName = "droid-store";
    mine.xFullPathname = plain_path;
    return sqlite3_vfs_register(&mine, 0) == SQLITE_OK ? mine.zName : NULL;
}

// 1: checked (and repaired); 0: left as it was; -1: damaged
static int db_repair(const char *db_path, const char *blob_dir) {
    sqlite3 *db = NULL;
    open_errno = 0;
    // (exclusive: the WAL needs no -shm)
    int rc = sqlite3_open_v2(db_path, &db, SQLITE_OPEN_READWRITE, vfs_ready());
    if (rc == SQLITE_OK) rc = sqlite3_exec(db, "PRAGMA locking_mode=EXCLUSIVE", NULL, NULL, NULL);
    sqlite3_stmt *q = NULL;
    int result = 0;
    if (rc == SQLITE_OK) rc = sqlite3_prepare_v2(db, "PRAGMA quick_check(1)", -1, &q, NULL);
    if (rc == SQLITE_OK) {
        rc = sqlite3_step(q);
        const char *said = rc == SQLITE_ROW ? (const char *)sqlite3_column_text(q, 0) : NULL;
        if (said && strcmp(said, "ok")) {
            droid_log("store: the database is damaged: %s", said);
            rc = SQLITE_CORRUPT;
        } else if (rc == SQLITE_ROW) rc = SQLITE_OK;
    }
    sqlite3_finalize(q);
    q = NULL;
    blob *blobs = NULL;
    size_t n = 0;
    if (rc == SQLITE_OK && !blobs_read(blob_dir, &blobs, &n)) {
        droid_log("store: its files could not be listed (errno %d): left as it is", errno);
        goto out;
    }
    if (rc == SQLITE_OK) rc = sqlite3_prepare_v2(db, "SELECT id, size FROM files WHERE content IS NULL", -1, &q, NULL);
    if (rc == SQLITE_ERROR) { // no such table: a store not filled yet, or another layout
        droid_log("store: no table of ours in it (%s): left as it is", sqlite3_errmsg(db));
        goto out;
    }
    if (rc == SQLITE_OK) {
        unsigned char (*gone)[16] = NULL;
        size_t bad = 0, cap = 0, rows = 0, cut = 0;
        int full = 0;
        while ((rc = sqlite3_step(q)) == SQLITE_ROW) {
            if (sqlite3_column_bytes(q, 0) != 16) continue;
            rows++;
            blob key;
            memcpy(key.id, sqlite3_column_blob(q, 0), 16);
            const blob *b = n ? bsearch(&key, blobs, n, sizeof(blob), blob_cmp) : NULL;
            if (b && b->size >= sqlite3_column_int64(q, 1)) continue;
            cut += b != NULL;
            if (bad == cap) {
                cap = cap ? cap * 2 : 256;
                void *g = realloc(gone, cap * 16);
                if (!g) { full = 1; break; }
                gone = g;
            }
            memcpy(gone[bad++], key.id, 16);
        }
        sqlite3_finalize(q);
        q = NULL;
        if (full || rc == SQLITE_DONE) rc = SQLITE_OK;
        if (rc == SQLITE_OK && bad) {
            rc = sqlite3_exec(db, "BEGIN IMMEDIATE", NULL, NULL, NULL);
            if (rc == SQLITE_OK) rc = sqlite3_prepare_v2(db, "DELETE FROM files WHERE id=?", -1, &q, NULL);
            for (size_t i = 0; rc == SQLITE_OK && i < bad; i++) {
                sqlite3_bind_blob(q, 1, gone[i], 16, SQLITE_STATIC);
                rc = sqlite3_step(q) == SQLITE_DONE ? SQLITE_OK : sqlite3_errcode(db);
                sqlite3_reset(q);
            }
            sqlite3_finalize(q);
            q = NULL;
            if (rc == SQLITE_OK) rc = sqlite3_exec(db, "COMMIT", NULL, NULL, NULL);
        }
        if (rc == SQLITE_OK) {
            droid_log("store: %zu assets in files, %zu without a whole file (%zu cut short): %s", rows, bad, cut,
                      bad ? "asked for again" : "all good");
            result = 1;
        }
        free(gone);
    }
out:
    if (rc == SQLITE_CORRUPT || rc == SQLITE_NOTADB) result = -1;
    else if (rc != SQLITE_OK && rc != SQLITE_ERROR) droid_log("store: not checked (%s, code %d, errno %d)", db ? sqlite3_errmsg(db) : "no memory",
                                                                          db ? sqlite3_extended_errcode(db) : rc, open_errno);
    sqlite3_finalize(q);
    sqlite3_close(db);
    free(blobs);
    return result;
}

// the old stores' files, deleted slowly behind the game (a delete takes the console up to ~1 s)
static void tree_delete(const char *dir) {
    DIR *d = opendir(dir);
    if (!d) return;
    for (struct dirent *e; (e = readdir(d));) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char p[1000];
        struct stat st;
        snprintf(p, sizeof(p), "%s/%s", dir, e->d_name);
        if (lstat(p, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) tree_delete(p);
        else {
            unlink(p);
            usleep(50 * 1000);
        }
    }
    closedir(d);
    rmdir(dir);
}
static void *trash_main(void *arg) {
    sleep(120); // (the start and the first game's loading go first)
    tree_delete(arg);
    free(arg);
    return NULL;
}

// the store out of the way in a few renames: the engine makes a new one
static void store_reset(const char *data) {
    static const char *const parts[] = { "files/appData/rbx-storage.db", "files/appData/rbx-storage.db-wal",
        "files/appData/rbx-storage.db-shm", "files/appData/rbx-storage.db-journal", "files/appData/rbx-storage.id",
        "files/appData/rbx-storage", "files/appData/rbx-storage-sc", "cache/rbx-storage" };
    char trash[600], from[700], to[800];
    snprintf(trash, sizeof(trash), "%s/store-trash", data);
    mkdir(trash, 0777);
    int made = -1;
    for (int i = 0; i < 100 && made != 0; i++) { // (a name of its own, also twice in one second)
        snprintf(trash, sizeof(trash), "%s/store-trash/%lld-%d", data, (long long)time(NULL), i);
        made = mkdir(trash, 0777);
        if (made != 0 && errno != EEXIST) break;
    }
    if (made != 0) {
        droid_log("store: %s could not be made (errno %d): left as it is", trash, errno);
        return;
    }
    int moved = 0;
    for (size_t i = 0; i < sizeof(parts) / sizeof(parts[0]); i++) {
        snprintf(from, sizeof(from), "%s/%s", data, parts[i]);
        snprintf(to, sizeof(to), "%s/%zu", trash, i);
        if (rename(from, to) == 0) moved++;
        else if (errno != ENOENT) droid_log("store: %s could not be moved (errno %d)", from, errno);
    }
    droid_log("store: started clean (%d parts out; the account and the settings stay)", moved);
}

void store_guard_run(const char *data, int fresh) {
    struct timespec a, b;
    clock_gettime(CLOCK_MONOTONIC, &a);
    char db[600], blobs[600], trash[600];
    struct stat st;
    snprintf(db, sizeof(db), "%s/files/appData/rbx-storage.db", data);
    snprintf(blobs, sizeof(blobs), "%s/cache/rbx-storage", data);
    snprintf(trash, sizeof(trash), "%s/store-trash", data);
    if (stat(db, &st) == 0) {
        if (fresh) store_reset(data);
        else if (db_repair(db, blobs) < 0) store_reset(data);
        clock_gettime(CLOCK_MONOTONIC, &b);
        droid_log("store: checked in %lld ms", (long long)(b.tv_sec - a.tv_sec) * 1000 + (b.tv_nsec - a.tv_nsec) / 1000000);
    }
    if (stat(trash, &st) == 0) {
        pthread_t t;
        char *arg = strdup(trash);
        if (arg && pthread_create(&t, NULL, trash_main, arg) == 0) pthread_detach(t);
        else free(arg);
    }
}
