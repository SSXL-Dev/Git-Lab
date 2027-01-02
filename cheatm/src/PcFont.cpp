#include "PcFont.h"

#include <jni.h>
#include <mod/amlmod.h>
#include <sys/stat.h>

#include <cmath>
#include <cstdio>
#include <vector>

#include "Actions.h"
#include "common/lib/log/Log.h"
#include "shared/game/Game.h"

#define FONT(name, file)                                                                  \
    asm(".pushsection .rodata\n.global cheatm_" #name "\n.hidden cheatm_" #name           \
        "\ncheatm_" #name ":\n.incbin \"" CHEATM_FONTS "/" file "\"\n.global cheatm_" #name \
        "_end\n.hidden cheatm_" #name "_end\ncheatm_" #name "_end:\n.popsection\n");      \
    extern "C" const uint8_t cheatm_##name[], cheatm_##name##_end[]

FONT(text_ttf, "text.ttf");
FONT(title_ttf, "title.ttf");

namespace coop::cheatm::pcfont {

namespace {

namespace game = coop::game;

struct GameRect {
    float left, top, right, bottom;
};
struct Glyph {
    float u0, v0, u1, v1, w, advance;
};

constexpr int kFirst = 32, kCount = 127 - kFirst, kW = 1024, kH = 1024, kPad = 4;
constexpr float kPixels = 48.0f;

int g_state = 0;  // 0 not tried, 1 ready, -1 failed
Glyph g_glyphs[FACES][kCount];
float g_cell[FACES];
struct Sprite {
    void* texture;
} g_sprite{nullptr};
void (*g_draw)(Sprite*, const GameRect*, const game::CRGBA*, float, float, float, float, float, float, float, float) = nullptr;

bool Failed(JNIEnv* env) {
    if (!env->ExceptionCheck()) return false;
    env->ExceptionClear();
    return true;
}

// Typeface loads from a file only
bool Write(const std::string& path, const uint8_t* from, const uint8_t* to) {
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(from, 1, to - from, f) == (size_t)(to - from);
    fclose(f);
    return ok;
}

bool Render(std::vector<uint32_t>& pixels) {
    const std::string folder = cheatm::Dir() + "fonts/";
    mkdir(folder.c_str(), 0775);
    const std::string files[FACES] = {folder + "text.ttf", folder + "title.ttf"};
    if (!Write(files[TEXT], cheatm_text_ttf, cheatm_text_ttf_end) || !Write(files[TITLE], cheatm_title_ttf, cheatm_title_ttf_end))
        return false;

    JavaVM* vm = aml ? aml->GetJavaVM() : nullptr;
    JNIEnv* env = nullptr;
    if (!vm || vm->GetEnv((void**)&env, JNI_VERSION_1_6) != JNI_OK || !env) return false;
    if (env->PushLocalFrame(64) != JNI_OK) return false;
    bool ok = false;
    do {
        jclass paintC = env->FindClass("android/graphics/Paint");
        jclass typefaceC = env->FindClass("android/graphics/Typeface");
        jclass bitmapC = env->FindClass("android/graphics/Bitmap");
        jclass configC = env->FindClass("android/graphics/Bitmap$Config");
        jclass canvasC = env->FindClass("android/graphics/Canvas");
        if (Failed(env) || !paintC || !typefaceC || !bitmapC || !configC || !canvasC) break;
        jobject paint = env->NewObject(paintC, env->GetMethodID(paintC, "<init>", "(I)V"), 1 | 0x80);
        jmethodID fromFile = env->GetStaticMethodID(typefaceC, "createFromFile", "(Ljava/lang/String;)Landroid/graphics/Typeface;");
        jmethodID setFace = env->GetMethodID(paintC, "setTypeface", "(Landroid/graphics/Typeface;)Landroid/graphics/Typeface;");
        jmethodID ascentOf = env->GetMethodID(paintC, "ascent", "()F");
        jmethodID descentOf = env->GetMethodID(paintC, "descent", "()F");
        jmethodID measure = env->GetMethodID(paintC, "measureText", "(Ljava/lang/String;)F");
        jmethodID drawText = env->GetMethodID(canvasC, "drawText", "(Ljava/lang/String;FFLandroid/graphics/Paint;)V");
        if (Failed(env) || !paint) break;
        env->CallVoidMethod(paint, env->GetMethodID(paintC, "setTextSize", "(F)V"), kPixels);
        env->CallVoidMethod(paint, env->GetMethodID(paintC, "setColor", "(I)V"), (jint)0xFFFFFFFF);
        jobject config = env->GetStaticObjectField(configC, env->GetStaticFieldID(configC, "ARGB_8888", "Landroid/graphics/Bitmap$Config;"));
        jobject bitmap = env->CallStaticObjectMethod(
            bitmapC, env->GetStaticMethodID(bitmapC, "createBitmap", "(IILandroid/graphics/Bitmap$Config;)Landroid/graphics/Bitmap;"),
            kW, kH, config);
        if (Failed(env) || !bitmap) break;
        jobject canvas = env->NewObject(canvasC, env->GetMethodID(canvasC, "<init>", "(Landroid/graphics/Bitmap;)V"), bitmap);
        if (Failed(env) || !canvas) break;

        float x = 0, y = 0;
        bool good = true;
        for (int face = 0; face < FACES && good; ++face) {
            jstring path = env->NewStringUTF(files[face].c_str());
            jobject type = env->CallStaticObjectMethod(typefaceC, fromFile, path);
            if (Failed(env) || !type) {
                good = false;
                break;
            }
            env->CallObjectMethod(paint, setFace, type);
            float ascent = -env->CallFloatMethod(paint, ascentOf);
            float descent = env->CallFloatMethod(paint, descentOf);
            float cellH = std::ceil(ascent + descent) + kPad * 2;
            g_cell[face] = cellH;
            if (x > 0) x = 0, y += g_cell[face - 1];
            for (int i = 0; i < kCount; ++i) {
                const char letter[2] = {(char)(kFirst + i), 0};
                jstring str = env->NewStringUTF(letter);
                float advance = env->CallFloatMethod(paint, measure, str);
                float cell = std::ceil(advance) + kPad * 2;
                if (x + cell > kW) x = 0, y += cellH;
                if (y + cellH > kH) {
                    good = false;
                    break;
                }
                env->CallVoidMethod(canvas, drawText, str, x + kPad, y + kPad + ascent, paint);
                env->DeleteLocalRef(str);
                g_glyphs[face][i] = Glyph{x / kW, y / kH, (x + cell) / kW, (y + cellH) / kH, cell, advance};
                x += cell;
            }
        }
        if (!good || Failed(env)) break;
        jintArray array = env->NewIntArray(kW * kH);
        if (Failed(env) || !array) break;
        env->CallVoidMethod(bitmap, env->GetMethodID(bitmapC, "getPixels", "([IIIIIII)V"), array, 0, kW, 0, 0, kW, kH);
        if (Failed(env)) break;
        pixels.resize((size_t)kW * kH);
        env->GetIntArrayRegion(array, 0, kW * kH, (jint*)pixels.data());
        env->CallVoidMethod(bitmap, env->GetMethodID(bitmapC, "recycle", "()V"));
        ok = !Failed(env);
    } while (false);
    env->PopLocalFrame(nullptr);
    return ok;
}

// the same way into the game as SA:COOP's own font (shared/ui/font)
bool Upload(const std::vector<uint32_t>& argb) {
    auto imageCreate = game::Fn<void* (*)(int, int, int)>("_Z13RwImageCreateiii");
    auto imageAlloc = game::Fn<void* (*)(void*)>("_Z21RwImageAllocatePixelsP7RwImage");
    auto imageDestroy = game::Fn<int (*)(void*)>("_Z14RwImageDestroyP7RwImage");
    auto rasterCreate = game::Fn<void* (*)(int, int, int, int)>("_Z14RwRasterCreateiiii");
    auto rasterFromImage = game::Fn<void* (*)(void*, void*)>("_Z20RwRasterSetFromImageP8RwRasterP7RwImage");
    auto textureCreate = game::Fn<void* (*)(void*)>("_Z15RwTextureCreateP8RwRaster");
    g_draw = game::Fn<decltype(g_draw)>("_ZN9CSprite2d4DrawERK5CRectRK5CRGBAffffffff");
    if (!imageCreate || !imageAlloc || !imageDestroy || !rasterCreate || !rasterFromImage || !textureCreate || !g_draw) return false;
    void* image = imageCreate(kW, kH, 32);
    if (!image || !imageAlloc(image)) return false;
    int stride = game::Field<int32_t>(image, 0x10);
    auto* dst = game::Field<uint8_t*>(image, 0x18);
    for (int row = 0; row < kH; ++row)
        for (int col = 0; col < kW; ++col) {
            uint8_t* o = dst + (size_t)row * stride + col * 4;
            o[0] = o[1] = o[2] = 0xFF, o[3] = (uint8_t)(argb[(size_t)row * kW + col] >> 24);
        }
    void* raster = rasterCreate(kW, kH, 32, 0x04 | 0x0500);
    if (raster) rasterFromImage(raster, image);
    imageDestroy(image);
    void* texture = raster ? textureCreate(raster) : nullptr;
    if (!texture) return false;
    game::Field<uint32_t>(texture, 0x60) = 0x3302;  // smooth, clamped
    g_sprite.texture = texture;
    return true;
}

const Glyph& Find(Face face, char c) {
    int i = (unsigned char)c - kFirst;
    return g_glyphs[face][i >= 0 && i < kCount ? i : '?' - kFirst];
}

// one '?' for a letter of several bytes
bool Continuation(char c) { return ((unsigned char)c & 0xC0) == 0x80; }

}  // namespace

bool Ready() {
    if (g_state == 0) {
        std::vector<uint32_t> pixels;
        g_state = Render(pixels) && Upload(pixels) ? 1 : -1;
        LOGI("The PC menu's fonts: %s", g_state == 1 ? "ready" : "failed, the usual text is used");
    }
    return g_state == 1;
}

float Width(const std::string& text, float px, Face face) {
    if (!Ready()) return 0.0f;
    float scale = px / g_cell[face], w = 0;
    for (char c : text)
        if (!Continuation(c)) w += Find(face, c).advance * scale;
    return w;
}

void Text(float x, float y, const std::string& text, float px, uint32_t argb, int align, Face face) {
    if (!Ready()) return;
    float scale = px / g_cell[face], pad = kPad * scale;
    if (align) x -= Width(text, px, face) * (align == 1 ? 0.5f : 1.0f);
    game::CRGBA colour{(uint8_t)(argb >> 16), (uint8_t)(argb >> 8), (uint8_t)argb, (uint8_t)(argb >> 24)};
    float cx = x - pad;
    for (char c : text) {
        if (Continuation(c)) continue;
        const Glyph& g = Find(face, c);
        if (c != ' ') {
            GameRect r{cx, y - pad, cx + g.w * scale, y - pad + g_cell[face] * scale};
            g_draw(&g_sprite, &r, &colour, g.u0, g.v1, g.u1, g.v1, g.u0, g.v0, g.u1, g.v0);
        }
        cx += g.advance * scale;
    }
}

}  // namespace coop::cheatm::pcfont
