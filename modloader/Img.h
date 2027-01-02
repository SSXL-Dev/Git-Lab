// The mods' loose files made into one IMG (version 2) the game reads like its own.
// Plain C calls only: the build has no NDK headers. tools/test.py runs this same file on a PC.
#pragma once

namespace ml {

constexpr int kSector = 2048, kMaxFiles = 8192, kMaxDepth = 6;
constexpr long kMaxBytes = 32 << 20;

struct File { char path[512]; char name[24]; long size, time; };
static File* g_files;
static int g_count;

static void Log(const char* format, const char* text = "", long number = 0);

static int Lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int Compare(const char* a, const char* b) {
    while (*a && Lower(*a) == Lower(*b)) ++a, ++b;
    return Lower(*a) - Lower(*b);
}
static bool Ends(const char* name, const char* end) {
    unsigned long n = strlen(name), m = strlen(end);
    return n > m && !Compare(name + n - m, end);
}

static unsigned U32(const unsigned char* p) { return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24; }
static void Put32(unsigned char* p, unsigned v) { p[0] = v, p[1] = v >> 8, p[2] = v >> 16, p[3] = v >> 24; }

// A PC texture dictionary made safe for the phone, after coop's shared/game/TxdMips.h (MIT, Karimov-Akbar):
// the game unpacks DXT in 4x4 blocks into a buffer of the level's exact size, so the small levels of a mip chain are
// written past it: a DXT texture keeps its first level alone. A PC never reads the fourth byte of X8R8G8B8, the
// phone takes it as alpha: made opaque. In place; the new size comes back, or -1 for a texture that cannot be made safe.
static long FixTxd(unsigned char* b, long size) {
    if (size < 12 || U32(b) != 0x16) return -1;
    long dictEnd = 12 + (long)U32(b + 4);
    if (dictEnd > size) return -1;
    long in = 12, out = 12;
    while (in + 12 <= dictEnd) {
        long end = in + 12 + (long)U32(b + in + 4);
        if (end > dictEnd || end < in + 12) return -1;
        long s = in + 24, length = end - in;
        long sEnd = s <= end && U32(b + in) == 0x15 && U32(b + in + 12) == 1 ? s + (long)U32(b + in + 16) : 0;
        long cutFrom = 0, cutTo = 0;  // the later mip levels, taken out
        if (sEnd && sEnd <= end && sEnd >= s + 88) {
            unsigned platform = U32(b + s), format = U32(b + s + 76);
            if (platform == 9 && format == 22) {
                long at = s + 88;
                for (int i = 0; i < b[s + 85] && at + 4 <= sEnd && at + 4 + (long)U32(b + at) <= sEnd; ++i) {
                    long next = at + 4 + (long)U32(b + at);
                    for (long p = at + 7; p < next; p += 4) b[p] = 0xFF;
                    at = next;
                }
            }
            bool dxt = platform == 9 ? (format & 0xFFFFFF) == 0x545844 : platform == 8 && b[s + 87] != 0;
            if (dxt) {
                int w = b[s + 80] | b[s + 81] << 8, h = b[s + 82] | b[s + 83] << 8, levels = b[s + 85];
                if (!w || !h || w % 4 || h % 4) return -1;
                long first = s + 88;
                if (levels >= 1 && first + 4 <= sEnd && first + 4 + (long)U32(b + first) <= sEnd) {
                    long firstEnd = first + 4 + (long)U32(b + first), at = first;
                    for (int i = 0; i < levels && at + 4 <= sEnd && at + 4 + (long)U32(b + at) <= sEnd; ++i)
                        at += 4 + (long)U32(b + at);
                    unsigned raster = U32(b + s + 72);
                    if (levels > 1 || (raster & 0x9000u)) {
                        b[s + 85] = 1;
                        Put32(b + s + 72, raster & ~0x9000u);
                        if (platform == 9) b[s + 87] &= (unsigned char)~0x04;
                        cutFrom = firstEnd, cutTo = at;
                    }
                }
            }
        }
        if (cutTo > cutFrom) {
            long gone = cutTo - cutFrom;
            Put32(b + in + 4, U32(b + in + 4) - (unsigned)gone);
            Put32(b + in + 16, U32(b + in + 16) - (unsigned)gone);
            memmove(b + out, b + in, cutFrom - in);
            memmove(b + out + (cutFrom - in), b + cutTo, end - cutTo);
            length -= gone;
        } else {
            memmove(b + out, b + in, length);
        }
        out += length, in = end;
    }
    long tail = size - in;
    memmove(b + out, b + in, tail);
    Put32(b + 4, U32(b + 4) - (unsigned)(in - out));
    return out + tail;
}

// every .dff .txd .col .ifp under a folder; folders and files starting with '.' or '_' are left out (a mod turned off)
static void Scan(const char* dir, int depth) {
    void* d = opendir(dir);
    if (!d) return;
    while (const char* name = NextName(d)) {
        if (name[0] == '.' || name[0] == '_') continue;
        char path[512];
        if (snprintf(path, sizeof path, "%s/%s", dir, name) >= (int)sizeof path) continue;
        long size = 0, time = 0;
        bool folder = false;
        if (!Info(path, folder, size, time)) continue;
        if (folder) {
            if (depth < kMaxDepth) Scan(path, depth + 1);
            continue;
        }
        if (!Ends(name, ".dff") && !Ends(name, ".txd") && !Ends(name, ".col") && !Ends(name, ".ifp")) continue;
        const char* dot = strrchr(name, '.');
        if (dot - name > 19 || strlen(name) > 23) { Log("left out, name too long: %s", path); continue; }
        if (size < 12 || size > kMaxBytes) { Log("left out, empty or over 32 MB: %s", path); continue; }
        if (g_count >= kMaxFiles) break;
        File& f = g_files[g_count++];
        snprintf(f.path, sizeof f.path, "%s", path);
        snprintf(f.name, sizeof f.name, "%s", name);
        f.size = size, f.time = time;
    }
    closedir(d);
}

// by path, any case: of two files of one name the first wins
static int Order(const void* a, const void* b) { return Compare(((const File*)a)->path, ((const File*)b)->path); }

static int Collect(const char* root) {
    if (!g_files) g_files = (File*)malloc(sizeof(File) * kMaxFiles);
    g_count = 0;
    if (!g_files) return 0;
    Scan(root, 0);
    qsort(g_files, g_count, sizeof(File), Order);
    int kept = 0;
    for (int i = 0; i < g_count; ++i) {
        bool twice = false;
        for (int j = 0; j < kept && !twice; ++j) twice = !Compare(g_files[j].name, g_files[i].name);
        if (twice) Log("left out, another mod has this name: %s", g_files[i].path);
        else if (kept != i) g_files[kept++] = g_files[i];
        else ++kept;
    }
    return g_count = kept;
}

static unsigned long long Signature() {
    unsigned long long h = 1469598103934665603ull;
    auto add = [&](const void* p, unsigned long n) {
        for (unsigned long i = 0; i < n; ++i) h = (h ^ ((const unsigned char*)p)[i]) * 1099511628211ull;
    };
    add("ml1", 3);
    for (int i = 0; i < g_count; ++i) {
        add(g_files[i].path, strlen(g_files[i].path));
        add(&g_files[i].size, sizeof(long));
        add(&g_files[i].time, sizeof(long));
    }
    return h;
}

// returns how many files went in
// .dff and .txd are handed to the game as they are read (Tex.h): only .col and .ifp still go through an IMG
static bool Packed(const char* name) { return Ends(name, ".col") || Ends(name, ".ifp"); }

static int Write(const char* to) {
    void* out = fopen(to, "wb");
    if (!out) { Log("cannot write %s", to); return 0; }
    const long table = (8 + 32L * g_count + kSector - 1) / kSector * kSector;
    unsigned char* directory = (unsigned char*)malloc(table);
    if (!directory) { fclose(out); return 0; }
    memset(directory, 0, table);
    bool ok = fwrite(directory, 1, table, out) == (unsigned long)table;
    long sector = table / kSector;
    int in = 0;
    for (int i = 0; ok && i < g_count; ++i) {
        const File& f = g_files[i];
        if (!Packed(f.name)) continue;
        const long room = (f.size + kSector - 1) / kSector * kSector;
        unsigned char* data = (unsigned char*)malloc(room);
        void* from = data ? fopen(f.path, "rb") : nullptr;
        bool read = from && fread(data, 1, f.size, from) == (unsigned long)f.size;
        if (from) fclose(from);
        long size = f.size;
        if (read && Ends(f.name, ".txd")) size = FixTxd(data, size);
        else if (read && Ends(f.name, ".dff") && U32(data) != 0x10 && U32(data) != 0x2B) size = -1;
        if (!read || size < 0) {
            Log(read ? "left out, not a file the phone can take: %s" : "cannot read %s", f.path);
        } else {
            const long sectors = (size + kSector - 1) / kSector;
            memset(data + size, 0, sectors * kSector - size);
            ok = fwrite(data, 1, sectors * kSector, out) == (unsigned long)(sectors * kSector);
            unsigned char* e = directory + 8 + 32L * in++;
            Put32(e, (unsigned)sector);
            e[4] = sectors, e[5] = sectors >> 8;
            memcpy(e + 8, f.name, strlen(f.name));
            sector += sectors;
            Log("%s", f.path);
        }
        if (data) free(data);
    }
    memcpy(directory, "VER2", 4);
    Put32(directory + 4, in);
    ok = ok && !fseek(out, 0, 0) && fwrite(directory, 1, table, out) == (unsigned long)table;
    ok = !fclose(out) && ok;
    free(directory);
    if (!ok) { Log("the IMG was not written whole: is the storage full?"); remove(to); return 0; }
    return in;
}

}  // namespace ml
