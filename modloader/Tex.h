// A mod's .dff and .txd, loaded directly, with no IMG. The .dff: when the game converts a model it has read, it is given
// the mod's file instead of its own bytes. The .txd: this build never reads a model's txd from an IMG (CTxdStore::LoadTxd does nothing:
// its textures come from the texture databases), so a mod's is read here, the way SA:COOP reads its skins' (OwnSkins.cpp),
// and handed to the model while its .dff is being read.
namespace tex {

struct Memory { unsigned char* start; unsigned length; };  // RwMemory

static void* (*o_open)(int, int, const void*);
static int (*o_close)(void*, void*);
static int (*o_findChunk)(void*, unsigned, unsigned*, unsigned*);
static void* (*o_readDictionary)(void*);
static void* (*o_findNamed)(void*, const char*);
static int (*o_findSlot)(const char*);
static void** g_models;  // CModelInfo::ms_modelInfoPtrs, 20000
static void* (*o_textureRead)(const char*, const char*);
static int (*o_convert)(char*, int, int);

static constexpr int kModels = 20000, kSlots = 512;
struct Own { int file, slot; void* dictionary; bool tried; };
static Own g_own[kSlots];
static int g_owned;
static bool g_listed;
struct Model { int file, model, failures; };
static Model g_dff[kSlots];
static int g_dffs;
static unsigned char* g_streaming;  // CStreaming::ms_aInfoForModel, 0x14 each: size in sectors at 0x0C, load state at 0x10
static int* g_memoryUsed;
static void* (*o_modelByName)(const char*, int*);
static void* g_current;  // the dictionary of the model being read, on the streaming's thread
static int g_taken;

// every mod .dff whose name is a model of the game's, and every .txd whose name is a txd of the game's
static void List() {
    g_listed = true;
    for (int i = 0; i < ml::g_count && g_dffs < kSlots; ++i) {
        const ml::File& f = ml::g_files[i];
        if (!ml::Ends(f.name, ".dff")) continue;
        char stem[24];
        size_t n = strlen(f.name) - 4;
        memcpy(stem, f.name, n);
        stem[n] = 0;
        int model = -1;
        if (o_modelByName(stem, &model) && model >= 0 && model < kModels) g_dff[g_dffs++] = {i, model, 0};
        else ml::Log("no model of the game has this name: %s", f.path);
    }
    for (int i = 0; i < ml::g_count && g_owned < kSlots; ++i) {
        const ml::File& f = ml::g_files[i];
        if (!ml::Ends(f.name, ".txd")) continue;
        char stem[24];
        size_t n = strlen(f.name) - 4;
        memcpy(stem, f.name, n);
        stem[n] = 0;
        const int slot = o_findSlot(stem);
        if (slot < 0) ml::Log("no txd of the game has this name: %s", f.path);
        else g_own[g_owned++] = {i, slot, nullptr, false};
    }
}

static void* Read(const ml::File& f) {
    unsigned char* data = (unsigned char*)malloc(f.size);
    if (!data) return nullptr;
    void* from = fopen(f.path, "rb");
    long size = from && fread(data, 1, f.size, from) == (size_t)f.size ? f.size : -1;
    if (from) fclose(from);
    if (size >= 12) size = ml::FixTxd(data, size);  // the mip levels the game would unpack past their buffers
    void* dictionary = nullptr;
    if (size >= 12) {
        Memory memory = {data, (unsigned)size};
        if (void* stream = o_open(3, 1, &memory)) {  // rwSTREAMMEMORY, rwSTREAMREAD
            if (o_findChunk(stream, 0x16, nullptr, nullptr)) dictionary = o_readDictionary(stream);
            o_close(stream, &memory);
        }
    }
    free(data);
    ml::Log(dictionary ? "textures read: %s" : "its textures could not be read: %s", f.path);
    return dictionary;  // kept as long as the game runs
}

static void* Of(int model) {
    const unsigned char* info = (const unsigned char*)g_models[model];
    if (!info) return nullptr;
    const int slot = *(const short*)(info + 0x24);  // m_nTxdIndex
    for (int i = 0; i < g_owned; ++i) {
        Own& own = g_own[i];
        if (own.slot != slot) continue;
        if (!own.tried) own.tried = true, own.dictionary = Read(ml::g_files[own.file]);
        return own.dictionary;
    }
    return nullptr;
}

// The game looks in its databases first, and they have names a mod's txd uses too ("black", "wheel"): ours come first.
static void* TextureRead(const char* name, const char* mask) {
    if (g_current && name)
        if (unsigned char* found = (unsigned char*)o_findNamed(g_current, name)) {
            ++*(int*)(found + 0x64);  // refCount, as RwTextureRead counts it
            ++g_taken;
            return found;
        }
    return o_textureRead(name, mask);
}

static Model* Dff(int model) {
    for (int i = 0; i < g_dffs; ++i)
        if (g_dff[i].model == model && g_dff[i].failures < 5) return &g_dff[i];
    return nullptr;
}

// The game's conversion of the mod's file in place of what it read: its size is told for the length of the call, and its
// count of the memory in use is put back as it would be for its own, which is what it takes away when it lets go.
static int ConvertFile(Model& own, char* buffer, int stream) {
    const ml::File& f = ml::g_files[own.file];
    const unsigned sectors = (f.size + ml::kSector - 1) / ml::kSector;
    unsigned char* data = (unsigned char*)malloc((size_t)sectors * ml::kSector);
    void* from = data ? fopen(f.path, "rb") : nullptr;
    const bool read = from && fread(data, 1, f.size, from) == (size_t)f.size;
    if (from) fclose(from);
    if (!read || (ml::U32(data) != 0x10 && ml::U32(data) != 0x2B)) {
        ml::Log("cannot read, or not a model: %s", f.path);
        own.failures = 5;
        free(data);
        return o_convert(buffer, own.model, stream);
    }
    memset(data + f.size, 0, (size_t)sectors * ml::kSector - f.size);
    unsigned char* info = g_streaming + (size_t)own.model * 0x14;
    const unsigned its = *(unsigned*)(info + 0x0C);
    *(unsigned*)(info + 0x0C) = sectors;
    const int done = o_convert((char*)data, own.model, stream);
    *(unsigned*)(info + 0x0C) = its;
    if ((done & 0xFF) && info[0x10] == 1) *g_memoryUsed -= ((int)sectors - (int)its) * ml::kSector;
    own.failures = done & 0xFF ? 0 : own.failures + 1;
    free(data);
    ml::Log(done & 0xFF ? "loaded: %s" : "the game could not take it (it asks again): %s", f.path);
    return done;
}

static int Convert(char* buffer, int model, int stream) {
    if (model < 0 || model >= kModels || !ml::g_count) return o_convert(buffer, model, stream);
    if (!g_listed) List();
    void* ours = g_owned ? Of(model) : nullptr;
    Model* file = Dff(model);
    g_current = ours, g_taken = 0;
    const int done = file ? ConvertFile(*file, buffer, stream) : o_convert(buffer, model, stream);
    g_current = nullptr;
    if (ours) ml::Log("materials given the mod's textures: %s%ld", "", g_taken);
    return done;
}

static bool Install(void* game, IAML* aml) {
    auto of = [game](const char* name) { return dlsym(game, name); };
    o_open = (void* (*)(int, int, const void*))of("_Z12RwStreamOpen12RwStreamType18RwStreamAccessTypePKv");
    o_close = (int (*)(void*, void*))of("_Z13RwStreamCloseP8RwStreamPv");
    o_findChunk = (int (*)(void*, unsigned, unsigned*, unsigned*))of("_Z17RwStreamFindChunkP8RwStreamjPjS1_");
    o_readDictionary = (void* (*)(void*))of("_Z25RwTexDictionaryStreamReadP8RwStream");
    o_findNamed = (void* (*)(void*, const char*))of("_Z31RwTexDictionaryFindNamedTextureP15RwTexDictionaryPKc");
    o_findSlot = (int (*)(const char*))of("_ZN9CTxdStore11FindTxdSlotEPKc");
    g_models = (void**)of("_ZN10CModelInfo16ms_modelInfoPtrsE");
    o_modelByName = (void* (*)(const char*, int*))of("_ZN10CModelInfo12GetModelInfoEPKcPi");
    g_streaming = (unsigned char*)of("_ZN10CStreaming16ms_aInfoForModelE");
    g_memoryUsed = (int*)of("_ZN10CStreaming13ms_memoryUsedE");
    void* read = of("_Z13RwTextureReadPKcS0_");
    void* convert = of("_ZN10CStreaming21ConvertBufferToObjectEPcii");
    if (!o_open || !o_close || !o_findChunk || !o_readDictionary || !o_findNamed || !o_findSlot || !g_models || !o_modelByName || !g_streaming || !g_memoryUsed || !read || !convert)
        return false;
    return aml->Hook(read, (void*)TextureRead, (void**)&o_textureRead) && aml->Hook(convert, (void*)Convert, (void**)&o_convert);
}

}  // namespace tex
