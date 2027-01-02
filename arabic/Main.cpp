// libArabic.so v0.3.6.1 (GTA SA 2.11.311 arm64, AML): ARABIC in the Language screen and Arabic menus.
// The game lays out its own English string; when it comes to be drawn, Android's text engine draws the Arabic
// (joined, right to left) into a texture instead. Builds with plain clang + lld, no NDK.
#include <jni.h>
#include "Strings.h"

// the translation and the font travel inside the .so
__asm__(".section .rodata\n"
        ".global g_ttf\n.hidden g_ttf\ng_ttf:\n.incbin \"font.ttf\"\n"
        ".global g_ttf_end\n.hidden g_ttf_end\ng_ttf_end:\n"
        ".global g_words\n.hidden g_words\ng_words:\n.incbin \"arabic.txt\"\n"
        ".global g_words_end\n.hidden g_words_end\ng_words_end:\n.previous\n");
extern "C" __attribute__((visibility("hidden"))) const unsigned char g_ttf[], g_ttf_end[], g_words[], g_words_end[];

typedef unsigned long size_t;
extern "C" {
void* dlopen(const char*, int);
void* dlsym(void*, const char*);
void* malloc(size_t);
int strcmp(const char*, const char*);
void* fopen(const char*, const char*);
int fclose(void*);
int remove(const char*);
size_t fread(void*, size_t, size_t, void*);
size_t fwrite(const void*, size_t, size_t, void*);
int fseek(void*, long, int);
long ftell(void*);
int mkdir(const char*, unsigned);
int rename(const char*, const char*);
int snprintf(char*, size_t, const char*, ...);
int __android_log_print(int, const char*, const char*, ...);
}
#define EXPORT extern "C" __attribute__((visibility("default")))
#define LOG(...) __android_log_print(4, "libArabic", __VA_ARGS__)

struct ModInfo { char guid[48], name[48], version[24], author[48]; unsigned short v[4]; };
static ModInfo info = {"net.ssxl.arabic", "Arabic", "0.3.6.1", "SSXL-Dev", {0, 3, 6, 1}};

// the first 16 virtuals of AML's IAML, in the order of iaml.h
struct IAML {
    virtual void GetCurrentGame(); virtual void GetConfigPath(); virtual void HasMod(); virtual void HasModOfVersion();
    virtual void GetLib(); virtual void GetSym();
    virtual bool Hook(void* target, void* replacement, void** original);
    virtual void HookPLT(); virtual void Unprot(); virtual void Write(); virtual void Read(); virtual void PlaceNOP();
    virtual void PlaceJMP(); virtual void PlaceRET(); virtual void GetDataPath();
    virtual const char* GetAndroidDataPath();
};

EXPORT ModInfo* __GetModInfo() { return &info; }
EXPORT const char* __INeedASpecificGame() { return "com.rockstargames.gtasa"; }

struct Item { void* vtable; const char* key; void (*action)(void*, int); long extra; };
struct Rect { float x0, y0, x1, y1; };

static bool g_on = true;  // Arabic unless another language was picked
static char g_flag[512], g_text[512], g_log[512], g_fontPath[512];

static void Note(const char* what, int number) {
    LOG("%s %d", what, number);
    if (!g_log[0]) return;
    if (void* f = fopen(g_log, "a")) {
        char line[192];
        int n = snprintf(line, sizeof line, "%s %d\n", what, number);
        if (n > 0) fwrite(line, 1, n < (int)sizeof line ? n : sizeof line - 1, f);
        fclose(f);
    }
}

static void SetOn(bool on) {
    g_on = on;
    if (!g_flag[0]) return;
    if (on) remove(g_flag);  // the file means "off"
    else if (void* f = fopen(g_flag, "w")) fclose(f);
}

// ---- game functions ----
static JNIEnv* (*jniEnv)();
static void* (*imageCreate)(int, int, int);
static void* (*imageAlloc)(void*);
static int (*imageDestroy)(void*);
static void* (*rasterCreate)(int, int, int, int);
static void* (*rasterFromImage)(void*, void*);
static void* (*textureCreate)(void*);
static void (*spriteDraw)(void**, const Rect&, const unsigned int&);
static unsigned char* g_font;  // CFont::Details

// ---- text to texture ----
struct Made { const char16_t* ar; int px, max; void* texture; float w, h, text, high; unsigned used; int slots; float sx[8], sy[8]; };
static Made g_cache[96];  // a full page of the menu or the stats must fit, or it is drawn anew every frame  // the oldest is thrown away: a subtitle's texture is large
static unsigned g_tick = 0;
static int (*textureDestroy)(void*);

static void* Upload(const jint* argb, int w, int h, int tw, int th) {
    void* image = imageCreate(tw, th, 32);
    if (!image || !imageAlloc(image)) return nullptr;
    int stride = *(int*)((char*)image + 0x10);
    unsigned char* px = *(unsigned char**)((char*)image + 0x18);
    for (int y = 0; y < th; ++y)
        for (int x = 0; x < tw; ++x) {
            unsigned c = x < w && y < h ? (unsigned)argb[y * w + x] : 0u;
            unsigned char* o = px + (size_t)y * stride + x * 4;
            o[0] = c >> 16, o[1] = c >> 8, o[2] = c, o[3] = c >> 24;
        }
    void* raster = rasterCreate(tw, th, 32, 0x04 | 0x0500);
    void* texture = raster && rasterFromImage(raster, image) ? textureCreate(raster) : nullptr;
    imageDestroy(image);
    if (texture) *(unsigned*)((char*)texture + 0x60) = 0x3302;  // smooth, clamped
    return texture;
}

static jobject g_face = nullptr;
static void Face(JNIEnv* e) {
    static bool tried = false;
    if (tried) return;
    tried = true;
    jclass faceC = e->FindClass("android/graphics/Typeface");
    jstring path = e->NewStringUTF(g_fontPath);
    jobject face = e->CallStaticObjectMethod(faceC, e->GetStaticMethodID(faceC, "createFromFile",
        "(Ljava/lang/String;)Landroid/graphics/Typeface;"), path);
    if (e->ExceptionCheck()) { e->ExceptionClear(); Note("font failed, system font used", 0); return; }
    g_face = e->NewGlobalRef(face);
    Note("font loaded", 1);
}

static bool Render(JNIEnv* e, Made& m, const char16_t* text) {
    Face(e);
    jclass paintC = e->FindClass("android/text/TextPaint");
    jobject paint = e->NewObject(paintC, e->GetMethodID(paintC, "<init>", "(I)V"), 1);
    e->CallVoidMethod(paint, e->GetMethodID(paintC, "setTextSize", "(F)V"), (jfloat)m.px);
    e->CallVoidMethod(paint, e->GetMethodID(paintC, "setColor", "(I)V"), (jint)-1);
    if (g_face)
        e->CallObjectMethod(paint, e->GetMethodID(paintC, "setTypeface", "(Landroid/graphics/Typeface;)Landroid/graphics/Typeface;"), g_face);
    else
        e->CallVoidMethod(paint, e->GetMethodID(paintC, "setFakeBoldText", "(Z)V"), (jboolean)1);
    int len = 0;
    while (text[len]) ++len;
    jstring s = e->NewString((const jchar*)text, len);
    int want = (int)e->CallFloatMethod(paint, e->GetMethodID(paintC, "measureText", "(Ljava/lang/String;)F"), s) + (int)(m.px * 0.3f) + 4;
    int w = want < m.max ? want : m.max;
    if (w < 8 || w > 2048) return false;
    jclass alignC = e->FindClass("android/text/Layout$Alignment");
    jobject centre = e->GetStaticObjectField(alignC, e->GetStaticFieldID(alignC, "ALIGN_CENTER", "Landroid/text/Layout$Alignment;"));
    jclass layoutC = e->FindClass("android/text/StaticLayout");
    jobject layout = e->NewObject(layoutC, e->GetMethodID(layoutC, "<init>",
        "(Ljava/lang/CharSequence;Landroid/text/TextPaint;ILandroid/text/Layout$Alignment;FFZ)V"),
        s, paint, (jint)w, centre, g_face ? 0.82f : 1.0f, 0.0f, (jboolean)0);
    if (e->ExceptionCheck()) return false;
    int h = e->CallIntMethod(layout, e->GetMethodID(layoutC, "getHeight", "()I"));
    if (h < 1 || h > 1024) return false;
    jclass configC = e->FindClass("android/graphics/Bitmap$Config");
    jobject config = e->GetStaticObjectField(configC, e->GetStaticFieldID(configC, "ARGB_8888", "Landroid/graphics/Bitmap$Config;"));
    jclass bitmapC = e->FindClass("android/graphics/Bitmap");
    jobject bitmap = e->CallStaticObjectMethod(bitmapC, e->GetStaticMethodID(bitmapC, "createBitmap",
        "(IILandroid/graphics/Bitmap$Config;)Landroid/graphics/Bitmap;"), (jint)w, (jint)h, config);
    jclass canvasC = e->FindClass("android/graphics/Canvas");
    jobject canvas = e->NewObject(canvasC, e->GetMethodID(canvasC, "<init>", "(Landroid/graphics/Bitmap;)V"), bitmap);
    // like the game's own letters: a black outline with a small drop shadow, then the white fill
    jmethodID draw = e->GetMethodID(layoutC, "draw", "(Landroid/graphics/Canvas;)V");
    jclass styleC = e->FindClass("android/graphics/Paint$Style");
    jmethodID setStyle = e->GetMethodID(paintC, "setStyle", "(Landroid/graphics/Paint$Style;)V");
    jmethodID setColor = e->GetMethodID(paintC, "setColor", "(I)V");
    jobject stroke = e->GetStaticObjectField(styleC, e->GetStaticFieldID(styleC, "STROKE", "Landroid/graphics/Paint$Style;"));
    jobject fill = e->GetStaticObjectField(styleC, e->GetStaticFieldID(styleC, "FILL", "Landroid/graphics/Paint$Style;"));
    jclass joinC = e->FindClass("android/graphics/Paint$Join");
    jobject round = e->GetStaticObjectField(joinC, e->GetStaticFieldID(joinC, "ROUND", "Landroid/graphics/Paint$Join;"));
    e->CallVoidMethod(paint, e->GetMethodID(paintC, "setStrokeJoin", "(Landroid/graphics/Paint$Join;)V"), round);
    e->CallVoidMethod(paint, e->GetMethodID(paintC, "setStrokeWidth", "(F)V"), (jfloat)(m.px * 0.16f));
    e->CallVoidMethod(paint, setStyle, stroke);
    e->CallVoidMethod(paint, setColor, (jint)0xFF000000);
    e->CallVoidMethod(layout, draw, canvas);
    e->CallVoidMethod(paint, e->GetMethodID(paintC, "clearShadowLayer", "()V"));
    e->CallVoidMethod(paint, setStyle, fill);
    e->CallVoidMethod(paint, setColor, (jint)-1);
    e->CallVoidMethod(layout, draw, canvas);
    // where the button icons go: the middle of each run of no-break spaces
    jmethodID lineAt = e->GetMethodID(layoutC, "getLineForOffset", "(I)I");
    jmethodID across = e->GetMethodID(layoutC, "getPrimaryHorizontal", "(I)F");
    jmethodID lineTop = e->GetMethodID(layoutC, "getLineTop", "(I)I");
    m.slots = 0;
    for (int i = 0; i + 8 < len && m.slots < 8; ++i) {
        if (text[i] != 0x00A0 || text[i + 8] != 0x00A0) continue;
        float a = e->CallFloatMethod(layout, across, (jint)(i + 1)), b = e->CallFloatMethod(layout, across, (jint)(i + 8));
        int line = e->CallIntMethod(layout, lineAt, (jint)i);
        m.sx[m.slots] = (a + b) * 0.5f;
        m.sy[m.slots++] = (float)e->CallIntMethod(layout, lineTop, (jint)line);
        i += 8;
    }
    jintArray array = e->NewIntArray(w * h);
    e->CallVoidMethod(bitmap, e->GetMethodID(bitmapC, "getPixels", "([IIIIIII)V"), array, 0, w, 0, 0, w, h);
    if (e->ExceptionCheck()) return false;
    int tw = 1, th = 1;
    while (tw < w) tw *= 2;
    while (th < h) th *= 2;
    jint* pixels = e->GetIntArrayElements(array, nullptr);
    m.texture = Upload(pixels, w, h, tw, th);
    e->ReleaseIntArrayElements(array, pixels, JNI_ABORT);
    m.w = (float)tw, m.h = (float)th, m.text = (float)w, m.high = (float)h;
    return m.texture != nullptr;
}

static Made* Find(const char16_t* ar, int px, int max) {
    Made* old = &g_cache[0];
    for (Made& c : g_cache) {
        if (c.ar == ar && c.px == px && c.max == max) { c.used = ++g_tick; return &c; }
        if (c.used < old->used) old = &c;
    }
    JNIEnv* e = jniEnv();
    if (!e || e->PushLocalFrame(64) != 0) return nullptr;
    Made m = {};
    m.ar = ar, m.px = px, m.max = max, m.used = ++g_tick;
    bool ok = Render(e, m, ar);
    if (e->ExceptionCheck()) { e->ExceptionDescribe(); e->ExceptionClear(); }
    e->PopLocalFrame(nullptr);
    if (!ok) LOG("could not draw a string");
    if (old->texture) textureDestroy(old->texture);
    *old = m;  // a failure is kept too: the English stays, with no retry every frame
    return old;
}

// English as drawn (without ~tags~, any case) -> Arabic
struct Known { unsigned long long hash; const char16_t* ar; };
static Known g_known[32768];

static unsigned long long Hash(const char16_t* s) {
    unsigned long long h = 1469598103934665603ull;
    bool space = false, any = false;
    while (*s) {
        unsigned c = *s++;
        if (c == '~') {
            while (*s && *s != '~') ++s;
            if (*s) ++s;
            continue;
        }
        if (c == ' ' || c == '\n') { space = any; continue; }
        if (space) h = (h ^ ' ') * 1099511628211ull, space = false;
        if (c >= 'A' && c <= 'Z') c += 32;
        h = (h ^ c) * 1099511628211ull;
        any = true;
    }
    return any ? h : 0;
}

static int g_learnt = 0;  // slots of g_known taken
static bool g_new = false;  // something was learnt since the misses were last forgotten
// true when this pair was not known yet
static bool Remember(unsigned long long h, const char16_t* ar) {
    for (int n = 0; n < 32768; ++n) {
        Known& k = g_known[(h + n) & 32767];
        if (!k.hash || k.hash == h) {
            if (k.hash == h && k.ar == ar) return false;
            if (!k.hash) ++g_learnt;
            k = {h, ar};
            g_new = true;
            return true;
        }
    }
    return false;
}

// the game shows a long subtitle in parts, so the last whole lines are kept to find a part in them
struct Whole { char16_t en[256]; int len; const char16_t* ar; };
static Whole g_whole[6144];
static int g_next = 0;

// without ~tags~, small letters, single spaces
static int Plain(const char16_t* s, char16_t* out, int room) {
    int n = 0;
    bool space = false;
    while (*s && n < room - 2) {
        unsigned c = *s++;
        if (c == '~') {
            while (*s && *s != '~') ++s;
            if (*s) ++s;
            continue;
        }
        if (c == ' ' || c == '\n') { space = n > 0; continue; }
        if (space) out[n++] = ' ', space = false;
        if (c >= 'A' && c <= 'Z') c += 32;
        out[n++] = (char16_t)c;
    }
    out[n] = 0;
    return n;
}

static void Know(const char16_t* en, const char16_t* ar) {
    unsigned long long h = Hash(en);
    if (!h) return;
    if (!Remember(h, ar)) return;
    Whole& w = g_whole[g_next];
    g_next = (g_next + 1) % 6144;
    w.len = Plain(en, w.en, 256);
    w.ar = ar;
}

static bool Ends(unsigned c) { return c == '.' || c == '!' || c == '?' || c == 0x61F; }

// how many sentences start before `upto`
static int Sentences(const char16_t* s, int upto) {
    int n = 0;
    bool open = false;
    for (int i = 0; i < upto && s[i]; ++i) {
        if (Ends(s[i])) open = false;
        else if (s[i] != ' ' && !open) open = true, ++n;
    }
    return n;
}

static char16_t g_pool[65536];
static int g_used = 0;

// the Arabic of the sentences [first, first + count), or all of it when the two do not pair up
static const char16_t* Slice(const Whole& w, int at, int len) {
    int enAll = Sentences(w.en, w.len), arLen = 0;
    while (w.ar[arLen]) ++arLen;
    int arAll = Sentences(w.ar, arLen);
    bool starts = at == 0 || (at >= 2 && Ends(w.en[at - 2]));
    bool ends = Ends(w.en[at + len - 1]);
    if (!starts || !ends || enAll != arAll || g_used + arLen + 1 > 65536) return w.ar;
    int first = Sentences(w.en, at), count = Sentences(w.en + at, len);
    int from = -1, i = 0, seen = 0;
    bool open = false;
    for (; i < arLen; ++i) {
        if (Ends(w.ar[i])) {
            open = false;
            if (seen == first + count) { while (i < arLen && Ends(w.ar[i])) ++i; break; }
        } else if (w.ar[i] != ' ' && !open) {
            open = true;
            if (seen++ == first) from = i;
        }
    }
    if (from < 0) return w.ar;
    char16_t* out = g_pool + g_used;
    for (int k = from; k < i; ++k) g_pool[g_used++] = w.ar[k];
    g_pool[g_used++] = 0;
    return out;
}

// strings with numbers in them: the game fills ~1~ before drawing, the same numbers go into the Arabic
struct Form { char16_t en[128]; const char16_t* ar; };
static Form g_form[1024];
static int g_forms = 0;

static void KnowForm(const char16_t* en, const char16_t* ar) {
    for (int i = 0; i < g_forms; ++i)
        if (g_form[i].ar == ar) return;
    if (g_forms == 1024) return;
    char16_t marked[128];
    int n = 0, letters = 0;
    for (const char16_t* s = en; *s && n < 126; ++s) {
        if (s[0] == '~' && s[1] == '1' && s[2] == '~') { marked[n++] = 1; s += 2; continue; }
        marked[n++] = *s;
        if ((*s | 32) >= 'a' && (*s | 32) <= 'z') ++letters;
    }
    marked[n] = 0;
    if (letters < 4) return;
    Form& f = g_form[g_forms++];
    Plain(marked, f.en, 128);
    f.ar = ar;
}

static bool Digit(unsigned c) { return c >= '0' && c <= '9'; }

static const char16_t* Filled(const char16_t* part) {
    for (int i = 0; i < g_forms; ++i) {
        const Form& f = g_form[i];
        const char16_t* at = part;
        const char16_t* from[8];
        int size[8], count = 0, k = 0;
        for (; f.en[k]; ++k) {
            if (f.en[k] == 1) {
                const char16_t* b = at;
                while (Digit(*at)) ++at;
                if (at == b || count == 8) break;
                from[count] = b, size[count++] = (int)(at - b);
            } else if (*at == f.en[k]) ++at;
            else break;
        }
        if (f.en[k] || *at || !count) continue;
        char16_t out[256];
        int n = 0, used = 0;
        for (const char16_t* a = f.ar; *a && n < 240; ++a) {
            if (a[0] == '~' && a[1] == '1' && a[2] == '~') {
                if (used < count)
                    for (int d = 0; d < size[used] && n < 250; ++d) out[n++] = from[used][d];
                ++used;
                a += 2;
            } else out[n++] = *a;
        }
        out[n] = 0;
        // the same text keeps the same pointer: textures are cached by it
        for (int p = 0; p + n < g_used; ++p) {
            int m = 0;
            while (m <= n && g_pool[p + m] == out[m]) ++m;
            if (m > n) return g_pool + p;
        }
        if (g_used + n + 1 > 65536) return nullptr;
        char16_t* kept = g_pool + g_used;
        for (int m = 0; m <= n; ++m) g_pool[g_used++] = out[m];
        return kept;
    }
    return nullptr;
}

static unsigned long long g_miss[4096];  // strings already looked for in vain

static const char16_t* Lookup(const char16_t* s) {
    unsigned long long h = Hash(s);
    if (!h) return nullptr;
    for (int n = 0; n < 16384; ++n) {
        const Known& k = g_known[(h + n) & 32767];
        if (!k.hash) break;
        if (k.hash == h) return k.ar;
    }
    if (!g_on || g_miss[h & 4095] == h) return nullptr;
    char16_t part[256];
    int len = Plain(s, part, 256);
    if (const char16_t* ar = Filled(part)) {
        Remember(h, ar);
        return ar;
    }
    if (len >= 12)
        for (const Whole& w : g_whole)
            for (int at = 0; w.ar && at + len <= w.len; ++at) {
                if (at && w.en[at - 1] != ' ') continue;
                int k = 0;
                while (k < len && w.en[at + k] == part[k]) ++k;
                if (k == len) {
                    const char16_t* ar = Slice(w, at, len);
                    Remember(h, ar);
                    return ar;
                }
            }
    g_miss[h & 4095] = h;
    return nullptr;
}

static void KnowPairs() {
    for (const Pair& p : kPairs) {
        char16_t en[48];
        int n = 0;
        for (; p.en[n] && n < 47; ++n) en[n] = (unsigned char)p.en[n];
        en[n] = 0;
        Know(en, p.ar);
    }
}

static void (*o_print)(float, float, const char16_t*);
static void (*drawRect)(const Rect&, const unsigned char*);

// The game's own button icon, drawn straight into the gap. Handing the token to CFont::PrintString left the gap
// empty on the device. DrawHelpIcon takes "widget_x~" and the icon's top left corner and side, and draws nothing
// while the font's render colour is black.
static void (*drawIcon)(const char*, float, float, float, int);
static unsigned char* g_render;  // CFont::RenderState: the colour is at +0x14

// what an English line with a gap or a token really looks like, a few per launch, for arabic.log
static void Look(const char16_t* s, int slots) {
    static unsigned long long seen[24];
    static int count = 0;
    bool token = false;
    for (const char16_t* p = s; *p && !token; ++p) token = p[0] == '~' && (p[1] == 'm' || p[1] == 'k' || p[1] == 'w');
    if (!g_log[0] || count >= 24 || (!slots && !token)) return;
    unsigned long long h = 1469598103934665603ull;
    for (const char16_t* p = s; *p; ++p) h = (h ^ *p) * 1099511628211ull;
    for (int i = 0; i < count; ++i)
        if (seen[i] == h) return;
    seen[count++] = h;
    char line[180];
    int n = snprintf(line, sizeof line, "icons: gaps %d, colour %d %d %d %d, line ", slots,
        g_font[0], g_font[1], g_font[2], g_font[3]);
    while (*s && n < (int)sizeof line - 2) line[n++] = *s < 128 && *s >= 32 ? (char)*s : '?', ++s;
    line[n++] = '\n';
    if (void* f = fopen(g_log, "a")) { fwrite(line, 1, n, f); fclose(f); }
}

static void Icons(const Made& m, const char16_t* s, float left, float top) {
    Look(s, m.slots);
    int slot = 0;
    while (*s && slot < m.slots) {
        if (*s++ != '~') continue;
        const char16_t* name = s;
        while (*s && *s != '~') ++s;
        if (!*s) break;
        int n = (int)(s++ - name);
        static const char widget[] = "widget";
        int k = 0;
        while (k < 6 && k < n && name[k] == (char16_t)widget[k]) ++k;
        if (k < 6 || n > 60) continue;
        char token[64];
        for (int i = 0; i < n; ++i) token[i] = (char)name[i];
        token[n] = '~';
        token[n + 1] = 0;
        unsigned char keep[3] = {g_render[0x14], g_render[0x15], g_render[0x16]};
        g_render[0x14] = g_render[0x15] = g_render[0x16] = 255;
        float side = m.px * 1.15f;
        drawIcon(token, left + m.sx[slot] - side * 0.5f, top + m.sy[slot], side, g_font[3]);
        g_render[0x14] = keep[0], g_render[0x15] = keep[1], g_render[0x16] = keep[2];
        ++slot;
    }
}
static const char16_t* Arabic(unsigned key);
// CText: the main key array at +0 (entries, u16 count at +8), the mission's at +0x20; an entry is 16 bytes:
// the string, then the key hash. Reading the tables themselves finds every line, however the game fetches it.
struct Key { const char16_t* en; unsigned hash; unsigned pad; };
static unsigned char* g_theText;
static const Key* g_seen[2];
static int g_seenCount[2];
static char16_t g_seenFirst[2][8];

static void LearnOne(const char16_t* en, const char16_t* ar) {
    int i = 0;
    while (en[i] && !(en[i] == '~' && en[i + 1] == '1' && en[i + 2] == '~')) ++i;
    if (en[i]) KnowForm(en, ar);
    Know(en, ar);
}

static void Scan() {
    if (!g_theText) return;
    for (int t = 0; t < 2; ++t) {
        const Key* keys = *(const Key**)(g_theText + t * 0x20);
        int count = *(unsigned short*)(g_theText + t * 0x20 + 8);
        if (!keys || count < 1) { g_seen[t] = nullptr; continue; }
        // a mission's table often lands where the last one was: look at the text too
        char16_t first[8] = {};
        for (int i = 0; i < 7 && keys[0].en && keys[0].en[i]; ++i) first[i] = keys[0].en[i];
        bool same = keys == g_seen[t] && count == g_seenCount[t];
        for (int i = 0; same && i < 8; ++i) same = first[i] == g_seenFirst[t][i];
        if (same) continue;
        g_seen[t] = keys, g_seenCount[t] = count;
        for (int i = 0; i < 8; ++i) g_seenFirst[t][i] = first[i];
        int found = 0;
        for (int i = 0; i < count; ++i)
            if (const char16_t* ar = keys[i].en ? Arabic(keys[i].hash) : nullptr) LearnOne(keys[i].en, ar), ++found;
        Note(t ? "mission table, translated:" : "main table, translated:", found);
    }
    if (g_new) {
        g_new = false;
        for (auto& m : g_miss) m = 0;
    }
}

// g_pool (lines with numbers, parts of long ones) and g_known only fill up: after a long play new lines stayed
// English. Near the end everything learnt is forgotten and read from the game again.
static void Flush() {
    for (Made& c : g_cache) {
        if (c.texture) textureDestroy(c.texture);
        c = Made{};
    }
    for (Known& k : g_known) k = Known{};
    for (Whole& w : g_whole) w.ar = nullptr, w.len = 0;
    for (auto& m : g_miss) m = 0;
    g_next = g_forms = g_used = g_learnt = 0;
    g_seen[0] = g_seen[1] = nullptr;
    KnowPairs();
    Note("memory of lines emptied", 1);
}

// ---- what has no Arabic yet ----
// Every table of the game's AMERICAN.GXT is walked once per launch, the missions' too: each line with no Arabic goes
// to files/modloader/Arabic/missing.txt as "#hash|English", the form arabic.txt takes. GXT: u16 version, u16 bits, then "TABL"
// (name[8], offset); a table is "TKEY" (offset in TDAT, hash) and "TDAT" (16-bit text), a mission's after its name[8].
static int (*setDir)(const char*);
static unsigned long long (*openFile)(const char*, const char*);
static int (*readBytes)(unsigned long long, char*, int);
static int (*seekFile)(unsigned long long, int, int);
static int (*closeFile)(unsigned long long);
static char g_missingPath[512];
static unsigned g_listed[32768];

static unsigned Word(const unsigned char* p) { return p[0] | p[1] << 8 | (unsigned)p[2] << 16 | (unsigned)p[3] << 24; }
static bool Tag(const unsigned char* p, const char* tag) { return p[0] == tag[0] && p[1] == tag[1] && p[2] == tag[2] && p[3] == tag[3]; }

static bool Listed(unsigned key) {
    for (unsigned n = 0; n < 32768; ++n) {
        unsigned& k = g_listed[(key + n) & 32767];
        if (k == key) return true;
        if (!k) { k = key; return false; }
    }
    return true;
}

static bool Line(void* out, unsigned key, const unsigned char* text, const unsigned char* end) {
    char line[2048];
    int n = snprintf(line, sizeof line, "#%x|", key), start = n, letters = 0;
    bool tag = false;
    for (; text + 1 < end && n < (int)sizeof line - 8; text += 2) {
        unsigned c = text[0] | text[1] << 8;
        if (!c) break;
        if (c == '~') tag = !tag;
        else if (!tag && (c | 32) >= 'a' && (c | 32) <= 'z') ++letters;
        if (c == '\n') { line[n++] = '~', line[n++] = 'n', line[n++] = '~'; }
        else if (c < 0x80) line[n++] = (char)(c < 32 ? ' ' : c);
        else if (c < 0x800) line[n++] = (char)(0xC0 | c >> 6), line[n++] = (char)(0x80 | (c & 63));
        else line[n++] = (char)(0xE0 | c >> 12), line[n++] = (char)(0x80 | ((c >> 6) & 63)), line[n++] = (char)(0x80 | (c & 63));
    }
    if (letters < 2 || n == start) return false;  // numbers and signs need no translation
    line[n++] = '\n';
    fwrite(line, 1, n, out);
    return true;
}

static int Table(const unsigned char* data, unsigned size, unsigned at, void* out) {
    if (at + 8 > size) return 0;
    if (!Tag(data + at, "TKEY")) at += 8;  // a mission's table starts with its name
    if (at + 8 > size || !Tag(data + at, "TKEY")) return 0;
    unsigned keys = Word(data + at + 4), first = at + 8;
    if (keys > size || first + keys + 8 > size || !Tag(data + first + keys, "TDAT")) return 0;
    unsigned length = Word(data + first + keys + 4), text = first + keys + 8;
    if (length > size || text + length > size) return 0;
    int written = 0;
    for (unsigned k = 0; k + 8 <= keys; k += 8) {
        unsigned offset = Word(data + first + k), key = Word(data + first + k + 4);
        if (offset >= length || Arabic(key) || Listed(key)) continue;
        written += Line(out, key, data + text + offset, data + text + length);
    }
    return written;
}

static void ListMissing() {
    static bool done = false;
    if (done || !setDir || !openFile || !readBytes || !seekFile || !closeFile) return;
    done = true;
    constexpr int kRoom = 4 << 20;
    unsigned char* data = (unsigned char*)malloc(kRoom);
    if (!data) return;
    setDir("TEXT");
    unsigned long long file = openFile("AMERICAN.GXT", "rb");
    int size = 0;
    if (file) {
        // in pieces, the last ones smaller: a read past the end gives nothing
        for (int piece = 4096; piece >= 1; piece /= 2)
            while (size + piece <= kRoom) {
                seekFile(file, size, 0);
                if (readBytes(file, (char*)data + size, piece) != piece) break;
                size += piece;
            }
        closeFile(file);
    }
    setDir("");
    if (size < 16 || !Tag(data + 4, "TABL") || (data[2] | data[3] << 8) != 16) {
        Note("AMERICAN.GXT not read, bytes:", size);
        return;
    }
    void* out = fopen(g_missingPath, "w");
    if (!out) return;
    unsigned tables = Word(data + 8) / 12;
    int written = 0;
    for (unsigned t = 0; t < tables && 12 + (t + 1) * 12 <= (unsigned)size; ++t)
        written += Table(data, (unsigned)size, Word(data + 12 + t * 12 + 8), out);
    fclose(out);
    Note("lines with no Arabic, listed in missing.txt:", written);
}

static const int* g_screen;
static void Print(float x, float y, const char16_t* s) {
    if (g_used > 56000 || g_learnt > 24000) Flush();
    ListMissing();
    Scan();
    const char16_t* ar = s ? Lookup(s) : nullptr;
    if (!ar || !g_on) return o_print(x, y, s);
    unsigned int color = *(unsigned int*)g_font;
    float scaleY = *(float*)(g_font + 8);
    bool centre = g_font[0x19], right = g_font[0x1a];
    float room = centre ? *(float*)(g_font + 0x2c) : right ? x - *(float*)(g_font + 0x30) : *(float*)(g_font + 0x28) - x;
    int px = (int)(18.0f * scaleY + 0.5f);
    int max = (int)room;
    if (max < px * 4) max = 2048;
    if (max > 2048) max = 2048;
    max &= ~15;  // whole steps: a line that slides in is not drawn anew at every pixel
    if (px < 8 || px > 200) return o_print(x, y, s);
    Made* m = Find(ar, px, max);
    if (!m || !m->texture) return o_print(x, y, s);
    float left = centre ? x - m->text * 0.5f : right ? x - m->text : x;
    // A help box at the top of the screen ran under the MENU and CHEAT buttons at its middle: it starts below them.
    if (g_font[0x1b] && g_screen) {
        float width = (float)g_screen[2], height = (float)g_screen[3];  // RsGlobal: maximumWidth +8, maximumHeight +0xC
        float right_edge = centre ? x + *(float*)(g_font + 0x2c) * 0.5f : right ? x : *(float*)(g_font + 0x28);
        float below = height * 0.085f;
        if (y < below && right_edge > width * 0.5f - height * 0.29f) y = below;
    }
    float top = y - px * (g_face ? 0.17f : 0.12f);  // Arabic letters sit lower than the game's capitals
    if (g_font[0x1b]) {  // the box behind help messages, sized for the Arabic
        float l = centre ? x - *(float*)(g_font + 0x2c) * 0.5f - 4 : right ? *(float*)(g_font + 0x30) - 4 : x - 4;
        float r = centre ? x + *(float*)(g_font + 0x2c) * 0.5f + 4 : right ? x + 4 : *(float*)(g_font + 0x28) + 4;
        drawRect(Rect{l, y - 4, r, y + m->high + 4}, g_font + 0x24);
        g_font[0x1b] = 0;
    }
    static bool drew = false;
    if (!drew && ar != kPairs[0].ar) { drew = true; Note("first Arabic text drawn", 1); }
    void* sprite = m->texture;
    spriteDraw(&sprite, Rect{left, top + m->h, left + m->w, top}, color);
    Icons(*m, s, left, top);
}

// ---- menu ----
static const char kKey[] = "LAR_ARB";
static void (*o_ctor)(void*);
static const char16_t* (*o_get)(void*, const char*);
static void (*g_addItem)(void*, Item*);
static void (*o_lang[7])(void*, int);  // [0] is English

static void PickArabic(void* screen, int arg) {
    SetOn(true);
    o_lang[0](screen, arg);  // the English text underneath
}
template <int N> static void PickOther(void* screen, int arg) {
    SetOn(false);
    o_lang[N](screen, arg);
}

static void Ctor(void* screen) {
    o_ctor(screen);
    char* s = (char*)screen;
    int count = *(int*)(s + 0x24);
    Item** items = *(Item***)(s + 0x28);
    if (count < 1 || !items) return;
    Item* item = (Item*)malloc(sizeof(Item));
    if (!item) return;
    *item = {items[0]->vtable, kKey, PickArabic, 0};
    g_addItem(screen, item);
}

static unsigned (*keyHash)(const char*);

// key hash -> Arabic: the built-in lines, then files/modloader/Arabic/arabic.txt over them
struct Entry { unsigned key; const char16_t* ar; };
static Entry g_table[16384];
static int g_entries = 0;

static void Put(unsigned key, const char16_t* ar) {
    for (unsigned n = 0; n < 16384; ++n) {
        Entry& e = g_table[(key + n) & 16383];
        if (e.ar && e.key != key) continue;
        if (!e.ar && ++g_entries > 14000) return;
        e = {key, ar};
        return;
    }
}
static const char16_t* Arabic(unsigned key) {
    for (unsigned n = 0; n < 16384; ++n) {
        const Entry& e = g_table[(key + n) & 16383];
        if (!e.ar) break;
        if (e.key == key) return e.ar;
    }
    return nullptr;
}

// UTF-8 lines "KEY|Arabic" or "#hash|Arabic"; ; starts a comment, ~n~ is a new line
static void Parse(const unsigned char* p, const unsigned char* end, char16_t* out) {
    if (end - p >= 3 && p[0] == 0xEF && p[1] == 0xBB && p[2] == 0xBF) p += 3;
    while (p < end) {
        const unsigned char* eol = p;
        while (eol < end && *eol != '\n') ++eol;
        const unsigned char* stop = eol;
        while (stop > p && (stop[-1] == '\r' || stop[-1] == ' ')) --stop;
        const unsigned char* bar = p;
        while (bar < stop && *bar != '|') ++bar;
        if (*p != ';' && bar < stop && bar > p && bar - p < 16) {
            char name[16];
            int n = 0;
            for (const unsigned char* c = p; c < bar; ++c) name[n++] = (char)*c;
            name[n] = 0;
            unsigned key = 0;
            if (name[0] == '#')
                for (int i = 1; i < n; ++i) {
                    char c = name[i] | 32;
                    key = key * 16 + (c >= 'a' ? c - 'a' + 10 : c - '0');
                }
            else key = keyHash(name);
            char16_t* first = out;
            for (const unsigned char* c = bar + 1; c < stop;) {
                if (stop - c >= 3 && c[0] == '~' && c[1] == 'n' && c[2] == '~') { *out++ = '\n'; c += 3; continue; }
                unsigned u = *c++;
                if (u >= 0xE0 && u < 0xF0 && stop - c >= 2) { u = (u & 15) << 12 | (c[0] & 63) << 6 | (c[1] & 63); c += 2; }
                else if (u >= 0xC0 && u < 0xE0 && stop - c >= 1) { u = (u & 31) << 6 | (c[0] & 63); c += 1; }
                else if (u >= 0x80) continue;
                *out++ = (char16_t)u;
            }
            if (out > first) { *out++ = 0; Put(key, first); }
        }
        p = eol + 1;
    }
}

static void Words(const unsigned char* data, size_t size) {
    char16_t* out = (char16_t*)malloc((size + 2) * sizeof(char16_t));  // lives as long as the game
    if (out) Parse(data, data + size, out);
}

static void Write(const char* path, const unsigned char* data, size_t size) {
    if (void* f = fopen(path, "wb")) { fwrite(data, 1, size, f); fclose(f); }
}

// files/modloader/Arabic/arabic.txt: written from the built-in copy, and again after an update unless its first line was removed
static void LoadText() {
    const unsigned char* mine = g_words;
    size_t mineSize = g_words_end - g_words;
    Words(mine, mineSize);
    Note("built-in lines:", g_entries);
    unsigned char* data = nullptr;
    long size = 0;
    if (void* f = fopen(g_text, "rb")) {
        fseek(f, 0, 2);
        size = ftell(f);
        fseek(f, 0, 0);
        if (size > 0 && size < (8 << 20)) data = (unsigned char*)malloc(size);
        if (data && fread(data, 1, size, f) != (size_t)size) data = nullptr;
        fclose(f);
    }
    bool automatic = data && size > 12 && data[0] == ';' && data[2] == 'a' && data[3] == 'u' && data[4] == 't' && data[5] == 'o';
    bool same = automatic;
    if (data && size > 8 && data[0] == ';' && data[2] == 'A' && data[3] == 'r') automatic = true;  // the v0.6 file
    for (int i = 0; same && i < 12; ++i) same = data[i] == mine[i];  // "; auto v0.9 "
    if (!data || (automatic && !same)) {
        Write(g_text, mine, mineSize);
        Note("arabic.txt written", (int)mineSize);
    } else {
        int before = g_entries;
        Words(data, size);
        Note("arabic.txt read, new lines:", g_entries - before);
    }
}
// "ARABIC" in the language the menus are in, told by what the game calls English there. It is drawn by the game's own
// letters; with Arabic picked the text underneath is English, and "ARABIC" is drawn as the Arabic word (kPairs[0]).
static bool Starts(const char* text, const char* with) {  // no strncmp among the stand-ins
    while (*with)
        if (*text++ != *with++) return false;
    return true;
}
static const char16_t* Label(const char16_t* english) {
    char name[12] = {};
    for (int i = 0; english && i < 11 && english[i]; ++i)
        name[i] = english[i] < 128 ? (char)(english[i] >= 'a' && english[i] <= 'z' ? english[i] - 32 : english[i]) : '?';
    if (Starts(name, "ANGL")) return u"ARABE";                          // French
    if (Starts(name, "ENGLISCH")) return u"ARABISCH";                   // German
    if (!strcmp(name, "INGLESE")) return u"ARABO";                           // Italian
    if (Starts(name, "INGL")) return u"ARABE";                          // Spanish: its accented A is not plain
    return u"ARABIC";
}
static const char16_t* Get(void* text, const char* key) {
    if (key && !strcmp(key, kKey)) return Label(o_get(text, "FEL_ENG"));
    const char16_t* en = o_get(text, key);
    if (key && en) {
        if (const char16_t* ar = Arabic(keyHash(key))) {
            int i = 0;
            while (en[i] && !(en[i] == '~' && en[i + 1] == '1' && en[i + 2] == '~')) ++i;
            if (en[i]) KnowForm(en, ar);
            Know(en, ar);
            if (g_new) {
                g_new = false;
                for (auto& m : g_miss) m = 0;
            }
        }
    }
    return en;
}

template <class T> static bool Sym(void* game, T& out, const char* name) {
    out = (T)dlsym(game, name);
    if (!out) LOG("missing %s", name);
    return out != nullptr;
}

EXPORT void OnModLoad() {
    void* amlLib = dlopen("libAML.so", 2);
    auto getInterface = amlLib ? (void* (*)(const char*))dlsym(amlLib, "GetInterface") : nullptr;
    IAML* aml = getInterface ? (IAML*)getInterface("AMLInterface") : nullptr;
    void* game = dlopen("libGame.so", 2);
    if (!aml || !game) { LOG("AML or libGame.so missing"); return; }

    void *ctor, *get, *print, *lang[7];
    static const char* const kLang[7] = {
        "_ZN14LanguageScreen7EnglishEP12SelectScreeni", "_ZN14LanguageScreen6FrenchEP12SelectScreeni",
        "_ZN14LanguageScreen7ItalianEP12SelectScreeni", "_ZN14LanguageScreen6GermanEP12SelectScreeni",
        "_ZN14LanguageScreen7SpanishEP12SelectScreeni", "_ZN14LanguageScreen8JapeneseEP12SelectScreeni",
        "_ZN14LanguageScreen7RussianEP12SelectScreeni"};
    int ok = (int)Sym(game, ctor, "_ZN14LanguageScreenC2Ev") & (int)Sym(game, get, "_ZN5CText3GetEPKc")
        & (int)Sym(game, print, "_ZN5CFont11PrintStringEffPs") & (int)Sym(game, keyHash, "_ZN7CKeyGen15GetUppercaseKeyEPKc") & (int)Sym(game, textureDestroy, "_Z16RwTextureDestroyP9RwTexture") & (int)Sym(game, drawRect, "_ZN9CSprite2d8DrawRectERK5CRectRK5CRGBA") & (int)Sym(game, g_addItem, "_ZN12SelectScreen7AddItemEPNS_13MenuSelectionE")
        & (int)Sym(game, g_font, "_ZN5CFont7DetailsE") & (int)Sym(game, g_render, "_ZN5CFont11RenderStateE") & (int)Sym(game, drawIcon, "_ZN15CTouchInterface12DrawHelpIconEPKcfffi") & (int)Sym(game, jniEnv, "_Z24NVThreadGetCurrentJNIEnvv")
        & (int)Sym(game, imageCreate, "_Z13RwImageCreateiii") & (int)Sym(game, imageAlloc, "_Z21RwImageAllocatePixelsP7RwImage")
        & (int)Sym(game, imageDestroy, "_Z14RwImageDestroyP7RwImage") & (int)Sym(game, rasterCreate, "_Z14RwRasterCreateiiii")
        & (int)Sym(game, rasterFromImage, "_Z20RwRasterSetFromImageP8RwRasterP7RwImage")
        & (int)Sym(game, textureCreate, "_Z15RwTextureCreateP8RwRaster") & (int)Sym(game, spriteDraw, "_ZN9CSprite2d4DrawERK5CRectRK5CRGBA");
    for (int i = 0; i < 7; ++i) ok &= (int)Sym(game, lang[i], kLang[i]);
    if (!ok) { LOG("wrong game version, off"); return; }
    g_theText = (unsigned char*)dlsym(game, "TheText");
    g_screen = (const int*)dlsym(game, "RsGlobal");
    Sym(game, setDir, "_ZN8CFileMgr6SetDirEPKc"), Sym(game, openFile, "_ZN8CFileMgr8OpenFileEPKcS1_");
    Sym(game, readBytes, "_ZN8CFileMgr9ReadBytesEyPci"), Sym(game, seekFile, "_ZN8CFileMgr4SeekEyii");
    Sym(game, closeFile, "_ZN8CFileMgr9CloseFileEy");

    const char* files = aml->GetAndroidDataPath();
    if (!files || !files[0]) files = "/storage/emulated/0/Android/data/com.rockstargames.gtasa/files";
    int n = 0;
    while (files[n]) ++n;
    const char* slash = files[n - 1] == '/' ? "" : "/";
    // everything of this mod is in files/modloader/Arabic; what an older build kept in files/Text is moved there
    snprintf(g_text, sizeof g_text, "%s%smodloader", files, slash);
    mkdir(g_text, 0775);
    snprintf(g_text, sizeof g_text, "%s%smodloader/Arabic", files, slash);
    mkdir(g_text, 0775);
    static const char* const kMoved[] = {"arabic.off", "arabic.txt", "arabic.ttf"};
    for (const char* name : kMoved) {
        char from[512], to[512];
        snprintf(from, sizeof from, "%s%sText/%s", files, slash, name);
        snprintf(to, sizeof to, "%s%smodloader/Arabic/%s", files, slash, name);
        if (void* f = fopen(to, "rb")) fclose(f);  // never over a file that is already there
        else rename(from, to);
    }
    snprintf(g_flag, sizeof g_flag, "%s%smodloader/Arabic/arabic.off", files, slash);
    snprintf(g_log, sizeof g_log, "%s%smodloader/Arabic/arabic.log", files, slash);
    snprintf(g_text, sizeof g_text, "%s%smodloader/Arabic/arabic.txt", files, slash);
    remove(g_log);
    snprintf(g_missingPath, sizeof g_missingPath, "%s%smodloader/Arabic/missing.txt", files, slash);
    if (void* f = fopen(g_flag, "r")) { g_on = false; fclose(f); }
    snprintf(g_fontPath, sizeof g_fontPath, "%s%smodloader/Arabic/arabic.ttf", files, slash);
    if (void* f = fopen(g_fontPath, "rb")) fclose(f);  // a font put there by the player stays
    else Write(g_fontPath, g_ttf, g_ttf_end - g_ttf);
    LoadText();

    KnowPairs();

    void (*repl[7])(void*, int) = {PickOther<0>, PickOther<1>, PickOther<2>, PickOther<3>, PickOther<4>, PickOther<5>, PickOther<6>};
    for (int i = 0; i < 7; ++i) aml->Hook(lang[i], (void*)repl[i], (void**)&o_lang[i]);
    aml->Hook(get, (void*)Get, (void**)&o_get);
    aml->Hook(print, (void*)Print, (void**)&o_print);
    aml->Hook(ctor, (void*)Ctor, (void**)&o_ctor);
    Note("v0.3.6.1 (" __DATE__ " " __TIME__ ") hooks installed, arabic on:", g_on);
}
