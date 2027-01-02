// libModLoader.so v0.3.6.1 (GTA SA 2.11.311 arm64, AML): the PC Mod Loader's way for models and textures.
// Put .dff .txd .col .ifp anywhere under files/modloader/<a mod>/ : they take the place of the game's own, its files
// untouched. Builds with plain clang + lld, no NDK.
typedef unsigned long size_t;
extern "C" {
void* dlopen(const char*, int);
void* dlsym(void*, const char*);
void* malloc(size_t);
void free(void*);
void* memcpy(void*, const void*, size_t);
void* memmove(void*, const void*, size_t);
void* memset(void*, int, size_t);
size_t strlen(const char*);
char* strrchr(const char*, int);
void qsort(void*, size_t, size_t, int (*)(const void*, const void*));
void* fopen(const char*, const char*);
int fclose(void*);
size_t fread(void*, size_t, size_t, void*);
size_t fwrite(const void*, size_t, size_t, void*);
int fseek(void*, long, int);
int remove(const char*);
int mkdir(const char*, unsigned);
int snprintf(char*, size_t, const char*, ...);
void* opendir(const char*);
void* readdir(void*);
int closedir(void*);
int stat(const char*, void*);
int __android_log_print(int, const char*, const char*, ...);
}

// bionic's arm64 struct dirent: the name at 19; struct stat: mode at 16, size at 48, modified at 88
static const char* NextName(void* dir) {
    void* e = readdir(dir);
    return e ? (const char*)e + 19 : nullptr;
}
static bool Info(const char* path, bool& folder, long& size, long& time) {
    alignas(16) unsigned char s[256] = {};
    if (stat(path, s)) return false;
    folder = (*(unsigned*)(s + 16) & 0170000) == 0040000;
    size = *(long*)(s + 48);
    time = *(long*)(s + 88);
    return true;
}

#include "Img.h"

#define EXPORT extern "C" __attribute__((visibility("default")))

struct ModInfo { char guid[48], name[48], version[24], author[48]; unsigned short v[4]; };
static ModInfo info = {"net.ssxl.modloader", "ModLoader", "0.3.6.1", "SSXL-Dev", {0, 3, 6, 1}};

// the first 16 virtuals of AML's IAML, in the order of iaml.h
struct IAML {
    virtual void GetCurrentGame(); virtual void GetConfigPath(); virtual void HasMod(); virtual void HasModOfVersion();
    virtual void GetLib(); virtual void GetSym();
    virtual bool Hook(void* target, void* replacement, void** original);
    virtual void HookPLT(); virtual void Unprot(); virtual void Write(); virtual void Read(); virtual void PlaceNOP();
    virtual void PlaceJMP(); virtual void PlaceRET(); virtual void GetDataPath();
    virtual const char* GetAndroidDataPath();
};

#include "Tex.h"

EXPORT ModInfo* __GetModInfo() { return &info; }
EXPORT const char* __INeedASpecificGame() { return "com.rockstargames.gtasa"; }

static char g_root[400], g_log[512], g_img[512], g_sig[512];
static const char kName[] = "modloader/.modloader.img";  // where it is, from the files folder
// What the game is told. A model's texture database is taken from its IMG's name: what follows the '\\', less ".img"
// (TEXDB\\GTA3.IMG gives gta3). A name without a '\\' crashes at the first model, so ours says gta3 too.
static const char kMount[] = "modloader\\gta3.img";

static void ml::Log(const char* format, const char* text, long number) {
    char line[700];
    int n = snprintf(line, sizeof line - 1, format, text, number);
    if (n < 0) return;
    if (n > (int)sizeof line - 2) n = sizeof line - 2;
    __android_log_print(4, "libModLoader", "%s", line);
    if (void* f = fopen(g_log, "a")) {
        line[n] = '\n';
        fwrite(line, 1, n + 1, f);
        fclose(f);
    }
}

static unsigned char* g_images;  // CStreaming::ms_files: 8 of { char name[40]; bool hasDirectory; int stream; }
static int (*g_addImage)(const char*, bool);
static void (*o_loadDirectory)(const char*, int);
static const unsigned char* g_storage;

// the IMG of the mods, made again only when a file was added, changed or removed
static int Build() {
    ml::Collect(g_root);
    int found = 0;
    for (int i = 0; i < ml::g_count; ++i)
        if (ml::Packed(ml::g_files[i].name)) ++found;
    if (!found) { remove(g_img); remove(g_sig); return 0; }
    unsigned long long now = ml::Signature(), was = 0;
    if (void* f = fopen(g_sig, "rb")) {
        if (fread(&was, 1, sizeof was, f) != sizeof was) was = 0;
        fclose(f);
    }
    if (was == now) {
        if (void* f = fopen(g_img, "rb")) {
            fclose(f);
            ml::Log("no change since the last start, files: %s%ld", "", found);
            return found;
        }
    }
    remove(g_sig);
    int in = ml::Write(g_img);
    if (in)
        if (void* f = fopen(g_sig, "wb")) { fwrite(&now, 1, sizeof now, f); fclose(f); }
    return in;
}

static bool Same(const char* a, const char* b) {
    while (*a && *a == *b) ++a, ++b;
    return *a == *b;
}

// The game looks for a file it only reads inside the APK and the asset packs, never in its files folder: our IMG is
// asked for in the storage area (1), which is that folder. Both the streaming and the directory's reader come here.
static int (*o_fileOpen)(int, void**, const char*, int);
static int FileOpen(int area, void** file, const char* name, int access) {
    // the reader may put a folder before the name
    if (name && access == 0 && (Same(name, kMount) || ml::Ends(name, kMount)))
        return o_fileOpen(1, file, kName, 0);
    return o_fileOpen(area, file, name, access);
}

// the game's StorageRootPath, a libc++ string, for the log
static const char* Root() {
    if (!g_storage) return "?";
    return g_storage[0] & 1 ? *(const char* const*)(g_storage + 16) : (const char*)g_storage + 1;
}

static void AddMods() {
    int files = Build();
    ml::Log("mod files found: %s%ld", "", ml::g_count);
    if (!files) return;  // no .col or .ifp: no IMG at all
    int image = 0;
    for (int i = 1; i < 8 && !image; ++i)
        if (Same((const char*)g_images + i * 0x30, kMount)) image = i;  // added at an earlier load
    if (!image) image = g_addImage(kMount, false);  // false: the game's own loop does not read it again
    unsigned char* entry = g_images + image * 0x30;
    if (image <= 0) {  // slot 0 is gta3.img's: 0 back means all 8 are taken
        ml::Log("no free place for another IMG");
    } else if (*(int*)(entry + 0x2c)) {
        o_loadDirectory((const char*)entry, image);
        ml::Log("in the game, files: %s%ld", "", files);
    } else {
        entry[0] = 0;
        ml::Log("the game did not open the mods' IMG, its storage folder: %s", Root());
    }
}

// The game keeps the first place it is told for a name: ours is read just before gta3.img, its image 0.
// (CStreaming::LoadCdDirectory() is copied into Init2 and never called: the one with the name is the place to hook.)
static void LoadDirectory(const char* name, int id) {
    if (id == 0) AddMods();
    o_loadDirectory(name, id);
}

EXPORT void OnModLoad() {
    void* amlLib = dlopen("libAML.so", 2);
    auto getInterface = amlLib ? (void* (*)(const char*))dlsym(amlLib, "GetInterface") : nullptr;
    IAML* aml = getInterface ? (IAML*)getInterface("AMLInterface") : nullptr;
    void* game = dlopen("libGame.so", 2);
    if (!aml || !game) return;
    const char* files = aml->GetAndroidDataPath();
    if (!files || !files[0]) files = "/storage/emulated/0/Android/data/com.rockstargames.gtasa/files";
    const char* slash = files[strlen(files) - 1] == '/' ? "" : "/";
    snprintf(g_root, sizeof g_root, "%s%smodloader", files, slash);
    mkdir(g_root, 0775);
    char cars[440];
    snprintf(cars, sizeof cars, "%s/CustomCars", g_root);
    mkdir(cars, 0775);  // the place for cars' .dff and .txd
    snprintf(g_log, sizeof g_log, "%s/modloader.log", g_root);
    snprintf(g_img, sizeof g_img, "%s/.modloader.img", g_root);
    snprintf(g_sig, sizeof g_sig, "%s/.modloader.sig", g_root);
    remove(g_log);

    g_images = (unsigned char*)dlsym(game, "_ZN10CStreaming8ms_filesE");
    g_addImage = (int (*)(const char*, bool))dlsym(game, "_ZN10CStreaming14AddImageToListEPKcb");
    void* load = dlsym(game, "_ZN10CStreaming15LoadCdDirectoryEPKci");
    void* open = dlsym(game, "_Z11OS_FileOpen14OSFileDataAreaPPvPKc16OSFileAccessType");
    g_storage = (const unsigned char*)dlsym(game, "StorageRootPath");
    if (!g_images || !g_addImage || !load || !open) { ml::Log("wrong game version, off"); return; }
    if (!aml->Hook(open, (void*)FileOpen, (void**)&o_fileOpen)) { ml::Log("the hook failed, off"); return; }
    if (!aml->Hook(load, (void*)LoadDirectory, (void**)&o_loadDirectory)) { ml::Log("the hook failed, off"); return; }
    if (!tex::Install(game, aml)) ml::Log("the mods' textures are off: this is not the expected game");
    ml::Log("ModLoader 0.3.6.1, built " __DATE__ " " __TIME__);
}
