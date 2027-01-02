#include "Images.h"

#include <cstdint>
#include <cstring>
#include <map>

#include "shared/game/Game.h"

#define PICTURES(name)                                                                   \
    asm(".pushsection .rodata\n.balign 8\n.global cheatm_" #name "\n.hidden cheatm_" #name \
        "\ncheatm_" #name ":\n.incbin \"" CHEATM_DATA "/" #name ".bin\"\n.popsection\n"); \
    extern "C" const uint8_t cheatm_##name[];

PICTURES(vehicles)
PICTURES(peds)
PICTURES(weapons)
PICTURES(clothes)
PICTURES(neon)  // 64x128, the alpha of the PC menu's neon mask

namespace coop::cheatm::images {

namespace {

struct Head {
    char magic[4];
    uint32_t categories, count;
};
struct Record {
    uint16_t id, category, w, h, format, spare;
    uint32_t at;
};

const uint8_t* Data(Set set) { return set == VEHICLES ? cheatm_vehicles : set == PEDS ? cheatm_peds : set == WEAPONS ? cheatm_weapons : cheatm_clothes; }
const Head* Header(Set set) { return (const Head*)Data(set); }
Record At(Set set, int i) {
    Record r;
    std::memcpy(&r, Data(set) + sizeof(Head) + Header(set)->categories * 48 + (size_t)i * sizeof(Record), sizeof r);
    return r;
}

std::map<int, void*> g_made;  // game thread
int g_left = 0;

void Colour565(uint16_t c, uint8_t* o) {
    o[0] = (uint8_t)(((c >> 11) & 31) * 255 / 31);
    o[1] = (uint8_t)(((c >> 5) & 63) * 255 / 63);
    o[2] = (uint8_t)((c & 31) * 255 / 31);
    o[3] = 255;
}

// one 4x4 block of DXT1, or of DXT5 (8 bytes of alpha before the colours), to RGBA
void Block(const uint8_t* in, bool dxt5, uint8_t out[16][4]) {
    uint8_t alpha[16];
    std::memset(alpha, 255, sizeof alpha);
    if (dxt5) {
        uint8_t a[8] = {in[0], in[1]};
        if (a[0] > a[1])
            for (int i = 1; i < 7; ++i) a[i + 1] = (uint8_t)(((7 - i) * a[0] + i * a[1]) / 7);
        else {
            for (int i = 1; i < 5; ++i) a[i + 1] = (uint8_t)(((5 - i) * a[0] + i * a[1]) / 5);
            a[6] = 0, a[7] = 255;
        }
        uint64_t bits = 0;
        for (int i = 0; i < 6; ++i) bits |= (uint64_t)in[2 + i] << (8 * i);
        for (int i = 0; i < 16; ++i) alpha[i] = a[(bits >> (3 * i)) & 7];
        in += 8;
    }
    uint16_t c0, c1;
    uint32_t bits;
    std::memcpy(&c0, in, 2), std::memcpy(&c1, in + 2, 2), std::memcpy(&bits, in + 4, 4);
    uint8_t c[4][4];
    Colour565(c0, c[0]), Colour565(c1, c[1]);
    bool four = dxt5 || c0 > c1;
    for (int k = 0; k < 3; ++k) {
        c[2][k] = (uint8_t)(four ? (2 * c[0][k] + c[1][k]) / 3 : (c[0][k] + c[1][k]) / 2);
        c[3][k] = (uint8_t)(four ? (c[0][k] + 2 * c[1][k]) / 3 : 0);
    }
    c[2][3] = 255, c[3][3] = four ? 255 : 0;
    for (int i = 0; i < 16; ++i) {
        std::memcpy(out[i], c[(bits >> (2 * i)) & 3], 4);
        if (dxt5) out[i][3] = alpha[i];
    }
}

// the same steps as the round shapes of ui::Disc; sides stretched to powers of two for the phone's GPU
void* Make(Set set, const Record& r) {
    static auto imageCreate = game::Fn<void* (*)(int, int, int)>("_Z13RwImageCreateiii");
    static auto imageAlloc = game::Fn<void* (*)(void*)>("_Z21RwImageAllocatePixelsP7RwImage");
    static auto imageDestroy = game::Fn<int (*)(void*)>("_Z14RwImageDestroyP7RwImage");
    static auto rasterCreate = game::Fn<void* (*)(int, int, int, int)>("_Z14RwRasterCreateiiii");
    static auto rasterFromImage = game::Fn<void* (*)(void*, void*)>("_Z20RwRasterSetFromImageP8RwRasterP7RwImage");
    static auto rasterDestroy = game::Fn<int (*)(void*)>("_Z15RwRasterDestroyP8RwRaster");
    static auto textureCreate = game::Fn<void* (*)(void*)>("_Z15RwTextureCreateP8RwRaster");
    if (!imageCreate || !imageAlloc || !imageDestroy || !rasterCreate || !rasterFromImage || !rasterDestroy || !textureCreate)
        return nullptr;
    int w = 1, h = 1;
    while (w < r.w) w *= 2;
    while (h < r.h) h *= 2;
    void* image = imageCreate(w, h, 32);
    if (!image || !imageAlloc(image)) {
        if (image) imageDestroy(image);
        return nullptr;
    }
    int stride = game::Field<int32_t>(image, 0x10);
    auto* px = game::Field<uint8_t*>(image, 0x18);
    bool dxt5 = r.format == 5;
    size_t size = dxt5 ? 16 : 8, across = (r.w + 3) / 4;
    const uint8_t* src = Data(set) + r.at;
    uint8_t block[16][4];
    size_t have = (size_t)-1;
    for (int y = 0; y < h; ++y) {
        int sy = y * r.h / h;
        for (int x = 0; x < w; ++x) {
            int sx = x * r.w / w;
            size_t b = (size_t)(sy / 4) * across + sx / 4;
            if (b != have) Block(src + b * size, dxt5, block), have = b;
            std::memcpy(px + (size_t)y * stride + x * 4, block[(sy % 4) * 4 + sx % 4], 4);
        }
    }
    void* raster = rasterCreate(w, h, 32, 0x04 | 0x0500);
    bool set_ = raster && rasterFromImage(raster, image);
    imageDestroy(image);
    void* texture = set_ ? textureCreate(raster) : nullptr;
    if (!texture && raster) rasterDestroy(raster);
    return texture;
}

}  // namespace

// the glow under a car: white, its shape in the alpha
void* NeonTexture() {
    static void* made = nullptr;
    static bool tried = false;
    if (tried) return made;
    static auto imageCreate = game::Fn<void* (*)(int, int, int)>("_Z13RwImageCreateiii");
    static auto imageAlloc = game::Fn<void* (*)(void*)>("_Z21RwImageAllocatePixelsP7RwImage");
    static auto imageDestroy = game::Fn<int (*)(void*)>("_Z14RwImageDestroyP7RwImage");
    static auto rasterCreate = game::Fn<void* (*)(int, int, int, int)>("_Z14RwRasterCreateiiii");
    static auto rasterFromImage = game::Fn<void* (*)(void*, void*)>("_Z20RwRasterSetFromImageP8RwRasterP7RwImage");
    static auto textureCreate = game::Fn<void* (*)(void*)>("_Z15RwTextureCreateP8RwRaster");
    tried = true;
    if (!imageCreate || !imageAlloc || !imageDestroy || !rasterCreate || !rasterFromImage || !textureCreate) return nullptr;
    void* image = imageCreate(64, 128, 32);
    if (!image || !imageAlloc(image)) return nullptr;
    int stride = game::Field<int32_t>(image, 0x10);
    auto* px = game::Field<uint8_t*>(image, 0x18);
    for (int y = 0; y < 128; ++y)
        for (int x = 0; x < 64; ++x) {
            uint8_t* o = px + (size_t)y * stride + x * 4;
            o[0] = o[1] = o[2] = 255;
            o[3] = cheatm_neon[y * 64 + x];
        }
    void* raster = rasterCreate(64, 128, 32, 0x04 | 0x0500);
    bool filled = raster && rasterFromImage(raster, image);
    imageDestroy(image);
    made = filled ? textureCreate(raster) : nullptr;
    if (made) game::Field<uint32_t>(made, 0x60) = 0x3302;  // smooth, clamped
    return made;
}

int Count(Set set) { return (int)Header(set)->count; }
int Id(Set set, int i) { return At(set, i).id; }
int Category(Set set, int i) { return At(set, i).category; }
int Categories(Set set) { return (int)Header(set)->categories; }
std::string CategoryName(Set set, int c) {
    const char* p = (const char*)Data(set) + sizeof(Head) + (size_t)c * 48;
    return std::string(p, strnlen(p, 48));
}

void* Texture(Set set, int i) {
    int key = set * 10000 + i;
    auto it = g_made.find(key);
    if (it != g_made.end()) return it->second;
    if (g_left <= 0) return nullptr;
    --g_left;
    return g_made[key] = Make(set, At(set, i));
}

void NewFrame() { g_left = 6; }

}  // namespace coop::cheatm::images
