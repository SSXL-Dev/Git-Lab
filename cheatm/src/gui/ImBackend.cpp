#include "ImBackend.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <mutex>
#include <string>
#include <vector>
#include <time.h>

#include "../Actions.h"
#include "../PcFont.h"
#include "common/lib/log/Log.h"
#include "imgui_internal.h"
#include "shared/game/Game.h"
#include "shared/ui/Ui.h"

namespace coop::cheatm::gui {
namespace {

// RenderWare's 2D vertex on the phone, as CSprite2d::SetVertices of 2.11.311 fills it
struct Vertex {
    float x, y, z, rhw;
    uint32_t rgba;  // bytes r, g, b, a: ImGui's own order
    float u, v;
};
static_assert(sizeof(Vertex) == 28, "RwOpenGLVertex");

int (*Draw)(int, Vertex*, int, uint16_t*, int) = nullptr;
int (*StateSet)(int, void*) = nullptr;
int (*StateGet)(int, void*) = nullptr;
const float* g_nearZ = nullptr;
const float* g_rhw = nullptr;

ImFont* g_text = nullptr;
ImFont* g_title = nullptr;
int g_state = 0;  // 0 not tried, 1 ready, -1 failed

struct Event {
    int type, id;
    float x, y;
};
std::mutex g_mutex;
std::vector<Event> g_events;  // from the UI thread

// the one finger ImGui follows
struct Press {
    int id = -1;
    bool down = false;    // the finger is on the screen
    bool sent = false;    // ImGui's button is down
    bool scroll = false;  // it became a slide of the list
    bool up = false;      // lifted: the button goes up next frame
    float x0 = 0, y0 = 0, x = 0, y = 0, lastY = 0, held = 0;
    int frames = 0;
} g_press;
bool g_dragged = false;
float g_speed = 0;  // the slide going on after the finger left
ImGuiID g_scrolled = 0;

uint64_t Ms() {
    timespec t{};
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

void* MakeTexture(const unsigned char* rgba, int w, int h) {
    auto imageCreate = game::Fn<void* (*)(int, int, int)>("_Z13RwImageCreateiii");
    auto imageAlloc = game::Fn<void* (*)(void*)>("_Z21RwImageAllocatePixelsP7RwImage");
    auto imageDestroy = game::Fn<int (*)(void*)>("_Z14RwImageDestroyP7RwImage");
    auto rasterCreate = game::Fn<void* (*)(int, int, int, int)>("_Z14RwRasterCreateiiii");
    auto rasterFromImage = game::Fn<void* (*)(void*, void*)>("_Z20RwRasterSetFromImageP8RwRasterP7RwImage");
    auto textureCreate = game::Fn<void* (*)(void*)>("_Z15RwTextureCreateP8RwRaster");
    if (!imageCreate || !imageAlloc || !imageDestroy || !rasterCreate || !rasterFromImage || !textureCreate) return nullptr;
    void* image = imageCreate(w, h, 32);
    if (!image || !imageAlloc(image)) return nullptr;
    int stride = game::Field<int32_t>(image, 0x10);
    auto* pixels = game::Field<uint8_t*>(image, 0x18);
    for (int y = 0; y < h; ++y) std::memcpy(pixels + (size_t)y * stride, rgba + (size_t)y * w * 4, (size_t)w * 4);
    void* raster = rasterCreate(w, h, 32, 0x04 | 0x0500);
    bool filled = raster && rasterFromImage(raster, image);
    imageDestroy(image);
    void* texture = filled ? textureCreate(raster) : nullptr;
    if (texture) game::Field<uint32_t>(texture, 0x60) = 0x3302;  // smooth, clamped
    return texture;
}

// CheatMenuMgr::ApplyStyle of the PC menu, then its sizes brought from the PC's 1366 x 768 to this screen
void Style(float scale) {
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowPadding = {8, 8}, s.WindowRounding = 5, s.FramePadding = {8, 8}, s.FrameRounding = 5, s.PopupRounding = 5;
    s.ItemSpacing = {7, 7}, s.ItemInnerSpacing = {7, 7}, s.IndentSpacing = 25, s.ScrollbarSize = 12;
    s.ScrollbarRounding = 10, s.GrabMinSize = 5, s.GrabRounding = 3;
    s.ChildBorderSize = s.WindowBorderSize = s.FrameBorderSize = s.TabBorderSize = s.PopupBorderSize = 0;
    ImVec4* c = s.Colors;
    const ImVec4 g15{.15f, .15f, .15f, .95f}, g25{.25f, .25f, .25f, 1}, g20{.2f, .2f, .2f, 1};
    const ImVec4 dim{.8f, .8f, .83f, .31f}, dark{.12f, .12f, .12f, 1};
    c[ImGuiCol_Text] = {.8f, .8f, .83f, 1}, c[ImGuiCol_TextDisabled] = {.35f, .33f, .3f, 1};
    c[ImGuiCol_WindowBg] = c[ImGuiCol_PopupBg] = {.06f, .05f, .06f, .95f}, c[ImGuiCol_ChildBg] = {0, 0, 0, 0};
    c[ImGuiCol_Border] = dark, c[ImGuiCol_BorderShadow] = g20;
    c[ImGuiCol_FrameBg] = c[ImGuiCol_MenuBarBg] = c[ImGuiCol_ScrollbarBg] = c[ImGuiCol_Separator] = c[ImGuiCol_Button] =
        c[ImGuiCol_Tab] = g15;
    c[ImGuiCol_FrameBgHovered] = c[ImGuiCol_ButtonHovered] = c[ImGuiCol_TabHovered] = c[ImGuiCol_HeaderHovered] = g25;
    c[ImGuiCol_FrameBgActive] = c[ImGuiCol_ButtonActive] = c[ImGuiCol_TabActive] = g20;
    c[ImGuiCol_TitleBg] = {.12f, .12f, .12f, .94f}, c[ImGuiCol_TitleBgActive] = {.07f, .07f, .09f, 1};
    c[ImGuiCol_ScrollbarGrab] = {.5f, .5f, .5f, .3f}, c[ImGuiCol_ScrollbarGrabHovered] = {.7f, .7f, .7f, .3f};
    c[ImGuiCol_ScrollbarGrabActive] = {.9f, .9f, .9f, .3f};
    c[ImGuiCol_CheckMark] = c[ImGuiCol_SliderGrab] = c[ImGuiCol_SliderGrabActive] = dim;
    c[ImGuiCol_Header] = {0, 0, 0, 0}, c[ImGuiCol_HeaderActive] = {.06f, .05f, .07f, 1};
    c[ImGuiCol_ResizeGrip] = g25, c[ImGuiCol_ResizeGripHovered] = c[ImGuiCol_ResizeGripActive] = dim;
    s.ScaleAllSizes(scale);
    s.ScrollbarSize *= 1.6f;    // for a finger
    s.TouchExtraPadding = {3 * scale, 3 * scale};
}

bool Make() {
    Draw = game::Fn<decltype(Draw)>("_Z28RwIm2DRenderIndexedPrimitive15RwPrimitiveTypeP14RwOpenGLVertexiPti");
    StateSet = game::Fn<decltype(StateSet)>("_Z16RwRenderStateSet13RwRenderStatePv");
    StateGet = game::Fn<decltype(StateGet)>("_Z16RwRenderStateGet13RwRenderStatePv");
    g_nearZ = (const float*)game::Addr("_ZN9CSprite2d11NearScreenZE");
    g_rhw = (const float*)game::Addr("_ZN9CSprite2d13RecipNearClipE");
    if (!Draw || !StateSet || !StateGet || !g_nearZ || !g_rhw || !pcfont::Ready()) return false;  // Ready writes the fonts
    const std::string folder = cheatm::Dir() + "fonts/";
    for (const char* name : {"text.ttf", "title.ttf"}) {
        FILE* f = fopen((folder + name).c_str(), "rb");  // ImGui asserts on a missing file
        if (!f) return false;
        fclose(f);
    }
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr, io.LogFilename = nullptr;
    io.ConfigWindowsMoveFromTitleBarOnly = true;
    float SH = ui::ScreenH();
    // the PC's sizes: screen height / 54.85, its text 1.15 and its title 2 times that
    g_text = io.Fonts->AddFontFromFileTTF((folder + "text.ttf").c_str(), std::floor(SH / 54.85f * 1.15f));
    g_title = io.Fonts->AddFontFromFileTTF((folder + "title.ttf").c_str(), std::floor(SH / 54.85f * 2.0f));
    if (!g_text || !g_title) return false;
    unsigned char* pixels = nullptr;
    int w = 0, h = 0;
    io.Fonts->GetTexDataAsRGBA32(&pixels, &w, &h);
    void* atlas = MakeTexture(pixels, w, h);
    if (!atlas) return false;
    io.Fonts->SetTexID(atlas);
    Style(SH / 768.0f);
    return true;
}

// Sutherland-Hodgman against one edge of the clip rectangle: the game's scissor is not relied on
int Cut(const Vertex* in, int n, Vertex* out, int axis, float limit, float side) {
    int made = 0;
    for (int i = 0; i < n; ++i) {
        const Vertex &a = in[i], &b = in[(i + 1) % n];
        float da = ((axis ? a.y : a.x) - limit) * side, db = ((axis ? b.y : b.x) - limit) * side;
        if (da >= 0) out[made++] = a;
        if ((da >= 0) != (db >= 0)) {
            float t = da / (da - db);
            Vertex m = a;
            m.x = a.x + (b.x - a.x) * t, m.y = a.y + (b.y - a.y) * t;
            m.u = a.u + (b.u - a.u) * t, m.v = a.v + (b.v - a.v) * t;
            uint32_t colour = 0;
            for (int k = 0; k < 32; k += 8) {
                float ca = (float)((a.rgba >> k) & 255), cb = (float)((b.rgba >> k) & 255);
                colour |= (uint32_t)(ca + (cb - ca) * t + 0.5f) << k;
            }
            m.rgba = colour;
            out[made++] = m;
        }
    }
    return made;
}

std::vector<Vertex> g_vertices;
std::vector<uint16_t> g_indices;

void Flush(void* texture) {
    if (g_indices.empty()) return;
    void* raster = texture ? *(void**)texture : nullptr;  // RwTexture's first field
    StateSet(1, raster);                                  // TEXTURERASTER
    Draw(3, g_vertices.data(), (int)g_vertices.size(), g_indices.data(), (int)g_indices.size());  // triangle list
    g_vertices.clear(), g_indices.clear();
}

void Render(ImDrawData* data) {
    // state, ours: TEXTUREADDRESS clamp, no z, flat blend, linear, src alpha / inverse, vertex alpha, no fog, no culling
    static const int kState[][2] = {{2, 3}, {6, 0}, {8, 0}, {9, 2}, {10, 5}, {11, 6}, {12, 1}, {14, 0}, {20, 1}};
    void* before[std::size(kState)] = {};
    void* raster = nullptr;
    StateGet(1, &raster);
    for (size_t i = 0; i < std::size(kState); ++i) {
        StateGet(kState[i][0], &before[i]);
        StateSet(kState[i][0], (void*)(intptr_t)kState[i][1]);
    }
    const float z = *g_nearZ, rhw = *g_rhw;
    for (int n = 0; n < data->CmdListsCount; ++n) {
        const ImDrawList* list = data->CmdLists[n];
        for (const ImDrawCmd& cmd : list->CmdBuffer) {
            if (cmd.UserCallback) continue;
            const ImVec4 clip = cmd.ClipRect;
            void* texture = (void*)cmd.GetTexID();
            for (unsigned e = 0; e + 3 <= cmd.ElemCount; e += 3) {
                Vertex poly[2][12];
                for (int k = 0; k < 3; ++k) {
                    const ImDrawVert& v = list->VtxBuffer[cmd.VtxOffset + list->IdxBuffer[cmd.IdxOffset + e + k]];
                    poly[0][k] = {v.pos.x, v.pos.y, z, rhw, v.col, v.uv.x, v.uv.y};
                }
                int count = 3;
                bool inside = true;
                for (int k = 0; k < 3; ++k)
                    inside &= poly[0][k].x >= clip.x && poly[0][k].x <= clip.z && poly[0][k].y >= clip.y && poly[0][k].y <= clip.w;
                Vertex* result = poly[0];
                if (!inside) {
                    count = Cut(poly[0], count, poly[1], 0, clip.x, 1);
                    count = Cut(poly[1], count, poly[0], 0, clip.z, -1);
                    count = Cut(poly[0], count, poly[1], 1, clip.y, 1);
                    count = Cut(poly[1], count, poly[0], 1, clip.w, -1);
                }
                if (count < 3) continue;
                if (g_vertices.size() + count > 1500 || g_indices.size() + (count - 2) * 3 > 3000) Flush(texture);
                uint16_t first = (uint16_t)g_vertices.size();
                g_vertices.insert(g_vertices.end(), result, result + count);
                for (int k = 2; k < count; ++k) {
                    g_indices.push_back(first);
                    g_indices.push_back((uint16_t)(first + k - 1));
                    g_indices.push_back((uint16_t)(first + k));
                }
            }
            Flush(texture);
        }
    }
    for (size_t i = 0; i < std::size(kState); ++i) StateSet(kState[i][0], before[i]);
    StateSet(1, raster);
}

// the window of the list under a finger, going up through its parents to one that can slide
ImGuiWindow* Slider_(ImGuiWindow* w) {
    while (w && w->ScrollMax.y <= 0 && (w->Flags & ImGuiWindowFlags_ChildWindow)) w = w->ParentWindow;
    return w && w->ScrollMax.y > 0 ? w : nullptr;
}

// A finger is no mouse: a tap clicks, a slide up or down moves the list, a slide sideways or a finger that stays holds
// the button down (sliders, the title, the corner, the scroll bar)
void Input(float dt) {
    std::vector<Event> events;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        events.swap(g_events);
    }
    ImGuiIO& io = ImGui::GetIO();
    ImGuiContext& g = *ImGui::GetCurrentContext();
    Press& p = g_press;
    if (p.up && p.sent) {  // the frame after the button went down
        io.AddMouseButtonEvent(0, false);
        p.sent = false;
    } else if (p.up && !p.sent) {
        io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);  // nothing stays lit under a finger that left
        p = {};
    }
    for (const Event& e : events) {
        if (e.type == 2) {
            if (p.id == e.id && p.down) {
                p.x = e.x, p.y = e.y;
            } else if (!p.down && !p.sent) {
                p = {};
                p.id = e.id, p.down = true;
                p.x0 = p.x = e.x, p.y0 = p.y = p.lastY = e.y;
                g_dragged = false, g_speed = 0;
                io.AddMousePosEvent(e.x, e.y);
            }
        } else if (e.type == 1 && e.id == p.id && p.down) {
            p.x = e.x, p.y = e.y, p.down = false;
        }
    }
    if (p.id < 0) {
        ImGuiWindow* w = g_scrolled ? ImGui::FindWindowByID(g_scrolled) : nullptr;
        if (w && std::fabs(g_speed) > 30.0f) {
            ImGui::SetScrollY(w, w->Scroll.y + g_speed * dt);
            g_speed *= std::exp(-3.5f * dt);
        }
        return;
    }
    ++p.frames;
    const float slop = ui::ScreenH() * 0.015f;
    const float dx = p.x - p.x0, dy = p.y - p.y0;
    if (!p.sent && !p.scroll && !p.up && p.frames > 1) {  // the second frame: ImGui knows what is under the finger
        ImGuiWindow* over = g.HoveredWindow;
        bool direct = false;  // the title, the sizing corner, the scroll bar: the mouse's way at once
        if (over) {
            ImGuiWindow* root = over->RootWindow;
            const float grip = ui::ScreenH() * 0.06f;
            direct = p.y0 < root->Pos.y + ui::ScreenH() * 0.075f ||  // the menu's name: it moves the window
                     (p.x0 > root->Pos.x + root->Size.x - grip && p.y0 > root->Pos.y + root->Size.y - grip) ||
                     (over->ScrollbarY && p.x0 > over->Pos.x + over->Size.x - g.Style.ScrollbarSize * 1.5f);
        }
        ImGuiWindow* list = Slider_(over);
        if (direct || std::fabs(dx) > slop) {
            io.AddMousePosEvent(p.x0, p.y0);
            io.AddMouseButtonEvent(0, true);
            p.sent = true;
        } else if (std::fabs(dy) > slop && list) {
            p.scroll = true, g_dragged = true;
            g_scrolled = list->ID;
            io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
        } else if (!p.down) {  // a tap
            io.AddMouseButtonEvent(0, true);
            p.sent = true;
        } else if ((p.held += dt) > 0.18f) {
            io.AddMouseButtonEvent(0, true);
            p.sent = true;
        }
    }
    if (p.scroll) {
        if (ImGuiWindow* w = ImGui::FindWindowByID(g_scrolled)) {
            float moved = p.lastY - p.y;
            ImGui::SetScrollY(w, w->Scroll.y + moved);
            if (p.down) g_speed = g_speed * 0.6f + moved / dt * 0.4f;
        }
        p.lastY = p.y;
    } else if (p.sent || p.down) {
        io.AddMousePosEvent(p.x, p.y);
    }
    if (!p.down && (p.sent || p.scroll)) {
        p.up = true;
        if (p.scroll) p = {};
    }
}

}  // namespace

bool Init() {
    if (g_state == 0) {
        g_state = Make() ? 1 : -1;
        LOGI("Cheat-M: ImGui %s", g_state == 1 ? "ready" : "cannot draw, the plain window is used");
    }
    return g_state == 1;
}

void Frame(void (*build)()) {
    if (!Init()) return;
    static uint64_t last = 0;
    uint64_t now = Ms();
    float dt = last ? std::clamp((now - last) / 1000.0f, 0.001f, 0.1f) : 0.016f;
    last = now;
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = {ui::ScreenW(), ui::ScreenH()};
    io.DeltaTime = dt;
    Input(dt);
    ImGui::NewFrame();
    build();
    ImGui::Render();
    Render(ImGui::GetDrawData());
}

void Touch(int type, int id, float x, float y) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_events.size() < 256 || type == 1) g_events.push_back({type, id, x, y});
}

void Reset() {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_events.clear();
    g_press = {}, g_speed = 0, g_dragged = false;
    if (g_state == 1) {
        ImGui::GetIO().ClearInputKeys();
        ImGui::GetIO().AddMouseButtonEvent(0, false);
        ImGui::GetIO().AddMousePosEvent(-FLT_MAX, -FLT_MAX);
    }
}

bool Dragged() { return g_dragged; }
ImFont* TextFont() { return g_text; }
ImFont* TitleFont() { return g_title; }

}  // namespace coop::cheatm::gui
