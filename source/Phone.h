// The app on the phone's own screen when VISE runs the phone. VISE's ViceHook can only draw beside the phone, so here the page
// is drawn into a picture in memory, the game draws that picture into a render target, and the phone shows the target as its screen.
// The way a render target is put on the handset was worked out by vise-trailer (bagelshootingvertigo) and Palmshift (Piixell).
#pragma once
#include <deque>
#include <map>
#include <set>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <atomic>
#include <cmath>
#include <string>
#include <vector>
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

namespace paper {

// What a page is made of, written down on the script thread and drawn on another one.
struct Mark {
    enum Kind { RECT, FADE, POLY, LINE, TEXT, IMAGE } kind;
    float a[8] = {};
    uint32_t c1 = 0, c2 = 0;
    int i1 = 0, i2 = 0;
    std::vector<float> xy;
    std::string text;
    bool operator==(const Mark&) const = default;
};
inline std::vector<Mark>* g_page = nullptr; // while a page is written down, on the script thread only
// What moves over a page: a small drawing cut out at X, Y with the size W, H, all as parts of the page, and shown at TOX, TOY.
struct Part { std::vector<Mark> marks; float x, y, w, h, toX, toY; };
inline std::vector<Part>* g_parts = nullptr; // together with g_page
constexpr int WIDE = 720, HIGH = 1280;

template <class T> void Drop(T*& p) { if (p) p->Release(), p = nullptr; }

class Painter {
    ID2D1Factory* d2d = nullptr;
    IDWriteFactory* write = nullptr;
    IWICImagingFactory* wic = nullptr;
    IWICBitmap* sheet = nullptr;
    ID2D1RenderTarget* target = nullptr;
    ID2D1Bitmap* logo = nullptr;
    ID2D1SolidColorBrush* brush = nullptr;

    static D2D1_COLOR_F Colour(uint32_t c) { return {(c >> 24) / 255.0f, (c >> 16 & 255) / 255.0f, (c >> 8 & 255) / 255.0f, (c & 255) / 255.0f}; }
    ID2D1SolidColorBrush* With(uint32_t c) { brush->SetColor(Colour(c)); return brush; }

    void Poly(const Mark& m) {
        ID2D1PathGeometry* shape = nullptr;
        ID2D1GeometrySink* sink = nullptr;
        if (SUCCEEDED(d2d->CreatePathGeometry(&shape)) && SUCCEEDED(shape->Open(&sink))) {
            sink->BeginFigure({m.xy[0] * 512, m.xy[1] * 1024}, D2D1_FIGURE_BEGIN_FILLED);
            for (size_t i = 2; i + 1 < m.xy.size(); i += 2) sink->AddLine({m.xy[i] * 512, m.xy[i + 1] * 1024});
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
            if (SUCCEEDED(sink->Close())) target->FillGeometry(shape, With(m.c1));
        }
        Drop(sink), Drop(shape);
    }
    void Fade(const Mark& m) {
        const D2D1_RECT_F r{m.a[0] * 512, m.a[1] * 1024, (m.a[0] + m.a[2]) * 512, (m.a[1] + m.a[3]) * 1024};
        const float radius = m.a[4] * 1024, line = m.a[5] * 1024;
        const D2D1_GRADIENT_STOP stops[2] = {{0, Colour(m.c1)}, {1, Colour(m.c2)}};
        ID2D1GradientStopCollection* both = nullptr;
        ID2D1LinearGradientBrush* fade = nullptr;
        if (SUCCEEDED(target->CreateGradientStopCollection(stops, 2, &both)) &&
            SUCCEEDED(target->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({r.left, r.top}, m.i1 ? D2D1_POINT_2F{r.right, r.top} : D2D1_POINT_2F{r.left, r.bottom}), both, &fade))) {
            if (line > 0) {
                const float half = line / 2;
                target->DrawRoundedRectangle({{r.left + half, r.top + half, r.right - half, r.bottom - half}, radius, radius}, fade, line);
            } else if (radius > 0) target->FillRoundedRectangle({r, radius, radius}, fade);
            else target->FillRectangle(r, fade);
        }
        Drop(fade), Drop(both);
    }
    void Text(const Mark& m) {
        wchar_t wide[512];
        const int count = MultiByteToWideChar(CP_UTF8, 0, m.text.c_str(), -1, wide, 512) - 1;
        if (count <= 0) return;
        // The fonts of ViceHook's drawTextFont.
        struct Font { const wchar_t* name; DWRITE_FONT_WEIGHT weight; DWRITE_FONT_STRETCH stretch; };
        static const Font FONTS[] = {{L"Segoe UI", DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STRETCH_NORMAL}, {L"Impact", DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL},
            {L"Bahnschrift", DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STRETCH_CONDENSED}, {L"Bahnschrift", DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STRETCH_SEMI_CONDENSED},
            {L"Bahnschrift", DWRITE_FONT_WEIGHT_LIGHT, DWRITE_FONT_STRETCH_NORMAL}, {L"Georgia", DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL}};
        const Font& font = FONTS[m.i2 >= 0 && m.i2 < 6 ? m.i2 : 0];
        IDWriteTextFormat* format = nullptr;
        IDWriteTextLayout* layout = nullptr;
        if (SUCCEEDED(write->CreateTextFormat(font.name, nullptr, font.weight, DWRITE_FONT_STYLE_NORMAL, font.stretch, m.a[2] * 1024, L"en-us", &format))) {
            format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            if (SUCCEEDED(write->CreateTextLayout(wide, count, format, 4096, 4096, &layout))) {
                DWRITE_TEXT_METRICS size{};
                layout->GetMetrics(&size);
                const float width = size.widthIncludingTrailingWhitespace;
                target->DrawTextLayout({m.a[0] * 512 - (m.i1 == 1 ? width / 2 : m.i1 == 2 ? width : 0), m.a[1] * 1024}, layout, With(m.c1));
            }
        }
        Drop(layout), Drop(format);
    }

public:
    bool Start(const wchar_t* picture) {
        if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic))) ||
            FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &d2d)) ||
            FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_ISOLATED, __uuidof(IDWriteFactory), (IUnknown**)&write)) ||
            FAILED(wic->CreateBitmap(WIDE, HIGH, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &sheet)) ||
            FAILED(d2d->CreateWicBitmapRenderTarget(sheet, D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96), &target)) ||
            FAILED(target->CreateSolidColorBrush(Colour(0xFFFFFFFF), &brush))) return false;
        target->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        IWICBitmapDecoder* file = nullptr;
        IWICBitmapFrameDecode* frame = nullptr;
        IWICFormatConverter* as = nullptr;
        if (SUCCEEDED(wic->CreateDecoderFromFilename(picture, nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &file)) && SUCCEEDED(file->GetFrame(0, &frame)) && SUCCEEDED(wic->CreateFormatConverter(&as)) &&
            SUCCEEDED(as->Initialize(frame, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) target->CreateBitmapFromWicBitmap(as, &logo);
        Drop(as), Drop(frame), Drop(file);
        return true;
    }
    void Stop() { Drop(logo), Drop(brush), Drop(target), Drop(sheet), Drop(wic), Drop(write), Drop(d2d); }

    // LEVELS: what each brightness becomes, for a screen that shows them lighter than they are.
    bool Draw(const std::vector<Mark>& page, const WICRect& all, bool clear, const uint8_t* levels, std::vector<uint8_t>& out) {
        target->BeginDraw();
        target->SetTransform(D2D1::Matrix3x2F::Scale(WIDE / 512.0f, HIGH / 1024.0f));
        target->Clear(Colour(clear ? 0 : 0x202028FF));
        for (const Mark& m : page) {
            const float *a = m.a;
            if (m.kind == Mark::RECT) target->FillRectangle({a[0] * 512, a[1] * 1024, (a[0] + a[2]) * 512, (a[1] + a[3]) * 1024}, With(m.c1));
            else if (m.kind == Mark::FADE) Fade(m);
            else if (m.kind == Mark::POLY) Poly(m);
            else if (m.kind == Mark::LINE) target->DrawLine({a[0] * 512, a[1] * 1024}, {a[2] * 512, a[3] * 1024}, With(m.c1), std::max(0.5f, a[4] * 1024));
            else if (m.kind == Mark::TEXT) Text(m);
            else if (logo) {
                const D2D1_SIZE_F size = logo->GetSize();
                const D2D1_RECT_F to{a[0] * 512, a[1] * 1024, (a[0] + a[2]) * 512, (a[1] + a[3]) * 1024}, whole{0, 0, size.width, size.height}, part{a[4], a[5], a[4] + a[6], a[5] + a[7]};
                target->DrawBitmap(logo, to, m.i1 / 255.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, a[6] > 0 ? part : whole);
            }
        }
        if (FAILED(target->EndDraw())) return false;
        IWICBitmapLock* lock = nullptr;
        UINT stride = 0, size = 0;
        BYTE* from = nullptr;
        bool good = SUCCEEDED(sheet->Lock(&all, WICBitmapLockRead, &lock)) && SUCCEEDED(lock->GetStride(&stride)) && SUCCEEDED(lock->GetDataPointer(&size, &from));
        if (good) {
            out.resize((size_t)all.Width * all.Height * 4);
            for (int y = 0; y < all.Height; y++) {
                const BYTE* p = from + (size_t)y * stride;
                uint8_t* q = out.data() + (size_t)y * all.Width * 4;
                for (int x = 0; x < all.Width; x++, p += 4, q += 4) {
                    const int a = clear ? p[3] : 255;
                    auto full = [&](int v) { return levels[a ? std::min(255, v * 255 / a) : 0]; };
                    q[0] = full(p[2]), q[1] = full(p[1]), q[2] = full(p[0]), q[3] = (uint8_t)a;
                }
            }
        }
        Drop(lock);
        return good;
    }
};

// The thread that draws what is asked for, one after another. It ends by itself when nothing came for a while, and it keeps the
// plugin loaded until then. One for the whole plugin.
inline uint64_t IdOf(const std::vector<Mark>& page) {
    uint64_t id = 14695981039346656037ull;
    auto add = [&](const void* at, size_t n) { for (size_t i = 0; i < n; i++) id = (id ^ ((const uint8_t*)at)[i]) * 1099511628211ull; };
    for (const Mark& m : page) {
        const int kind = m.kind;
        add(&kind, sizeof(kind)), add(m.a, sizeof(m.a)), add(&m.c1, 4), add(&m.c2, 4), add(&m.i1, 4), add(&m.i2, 4), add(m.text.data(), m.text.size());
        if (!m.xy.empty()) add(m.xy.data(), m.xy.size() * sizeof(float));
    }
    return id ? id : 1;
}
struct Job { uint64_t id = 0; std::vector<Mark> marks; WICRect cut{}; bool part = false; };
struct Drawn { uint64_t id = 0; int wide = 0, high = 0; std::vector<uint8_t> pixels; };
class Studio {
    SRWLOCK lock = SRWLOCK_INIT;
    CONDITION_VARIABLE wake = CONDITION_VARIABLE_INIT;
    std::deque<Job> jobs;
    std::deque<Drawn> done;
    std::set<uint64_t> asked; // the script thread's
    std::wstring picture;
    uint8_t levels[256] = {};
    bool runs = false;
    std::atomic<bool> bad{false};

    void Run() {
        const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        {
            Painter painter;
            const bool good = painter.Start(picture.c_str());
            AcquireSRWLockExclusive(&lock);
            for (bad = !good; !bad;) {
                if (jobs.empty() && !SleepConditionVariableSRW(&wake, &lock, 3000, 0) && jobs.empty()) break;
                if (jobs.empty()) continue;
                const Job job = std::move(jobs.front());
                jobs.pop_front();
                ReleaseSRWLockExclusive(&lock);
                Drawn out{job.id, job.cut.Width, job.cut.Height};
                const bool drawn = painter.Draw(job.marks, job.cut, job.part, levels, out.pixels);
                AcquireSRWLockExclusive(&lock);
                if (drawn) done.push_back(std::move(out));
                else bad = true;
            }
            runs = false;
            ReleaseSRWLockExclusive(&lock);
            painter.Stop();
        }
        if (SUCCEEDED(com)) CoUninitialize();
    }
    static DWORD WINAPI Main(void* me) {
        HMODULE self = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&Main, &self);
        ((Studio*)me)->Run();
        FreeLibraryAndExitThread(self, 0);
    }

public:
    bool Bad() const { return bad; }
    // Each drawing only once. A page goes before the parts.
    void Ask(Job&& job, const std::wstring& file, float gamma) {
        if (bad || !asked.insert(job.id).second) return;
        AcquireSRWLockExclusive(&lock);
        if (job.part) jobs.push_back(std::move(job));
        else jobs.push_front(std::move(job));
        if (!runs) {
            picture = file;
            for (int i = 0; i < 256; i++) levels[i] = (uint8_t)std::lround(255 * std::pow(i / 255.0, gamma));
            HMODULE self = nullptr; // given back by the thread
            GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)&Main, &self);
            HANDLE thread = CreateThread(nullptr, 0, Main, this, 0, nullptr);
            if (thread) runs = true, CloseHandle(thread);
            else bad = true, FreeLibrary(self);
        }
        ReleaseSRWLockExclusive(&lock);
        WakeConditionVariable(&wake);
    }
    bool Take(Drawn& out) {
        AcquireSRWLockExclusive(&lock);
        const bool have = !done.empty();
        if (have) out = std::move(done.front()), done.pop_front();
        ReleaseSRWLockExclusive(&lock);
        return have;
    }
};
inline Studio g_studio;

} // namespace paper

namespace screens {
// The pages below call these: on paper while a page is written down, else ViceHook's own.
inline void drawRect(float x, float y, float w, float h, uint32_t c) {
    if (!paper::g_page) return ::drawRect(x, y, w, h, c);
    if (c & 255) paper::g_page->push_back({paper::Mark::RECT, {x, y, w, h}, c});
}
inline void drawGradient(float x, float y, float w, float h, uint32_t from, uint32_t to, int across, float radius, float line) {
    if (!paper::g_page) return ::drawGradient(x, y, w, h, from, to, across, radius, line);
    paper::g_page->push_back({paper::Mark::FADE, {x, y, w, h, radius, line}, from, to, across});
}
inline void drawPoly(const float* xy, int n, uint32_t c) {
    if (!paper::g_page) return ::drawPoly(xy, n, c);
    if ((c & 255) && n > 2) paper::g_page->push_back({paper::Mark::POLY, {}, c, 0, 0, 0, std::vector<float>(xy, xy + 2 * n)});
}
inline void drawLine(float x1, float y1, float x2, float y2, float width, uint32_t c) {
    if (!paper::g_page) return ::drawLine(x1, y1, x2, y2, width, c);
    if (c & 255) paper::g_page->push_back({paper::Mark::LINE, {x1, y1, x2, y2, width}, c});
}
inline void drawTextFont(const char* t, float x, float y, float size, uint32_t c, int align, int font) {
    if (!paper::g_page) return ::drawTextFont(t, x, y, size, c, align, font);
    if ((c & 255) && t && *t && size > 0) paper::g_page->push_back({paper::Mark::TEXT, {x, y, size}, c, 0, align, font, {}, t});
}
// The only picture on the pages is the app's own.
inline void drawImage(int texture, float x, float y, float w, float h, float opacity) {
    if (!paper::g_page) return ::drawImage(texture, x, y, w, h, opacity);
    paper::g_page->push_back({paper::Mark::IMAGE, {x, y, w, h}, 0, 0, (int)(opacity * 255)});
}
inline void drawImagePart(int texture, float sx, float sy, float sw, float sh, float x, float y, float w, float h, float opacity) {
    if (!paper::g_page) return ::drawImagePart(texture, sx, sy, sw, sh, x, y, w, h, opacity);
    paper::g_page->push_back({paper::Mark::IMAGE, {x, y, w, h, sx, sy, sw, sh}, 0, 0, (int)(opacity * 255)});
}
} // namespace screens

namespace handset {

// The part of VISE's table of UI functions that is needed here, from vise/game_ui.hpp. The table only ever grows at its end.
constexpr size_t RELEASE_AT = 296, RGBA_AT = 592;
struct Table { uint32_t size, version, available, reserved; void* ctx; uint8_t rest[8168]; };
typedef int(__cdecl* RgbaFn)(void*, const char*, uint32_t, uint32_t, const uint8_t*, size_t, uint64_t*);
typedef int(__cdecl* ReleaseFn)(void*, uint64_t);

inline uint32_t Joaat(const char* t) {
    uint32_t h = 0;
    for (; *t; t++) h += (uint8_t)*t, h += h << 10, h ^= h >> 6;
    h += h << 3, h ^= h >> 11;
    return h + (h << 15);
}

class Screen {
    // Every page and every part has a picture of its own and keeps it as long as the game runs. None is ever changed or given
    // back: on Vodka Continued Native a picture in the place of another one can go on showing that one.
    struct Picture { uint64_t key = 0; char name[32] = {}; };
    struct Shown { uint64_t id; float x, y, w, h; }; // the middle and the size, as parts of the screen
    static constexpr uint64_t SETTLE = 500;
    static constexpr size_t MOST = 256u << 20; // bytes in all
    void (*log)(const char*) = nullptr;
    void* ctx = nullptr;
    RgbaFn rgba = nullptr;
    ReleaseFn release = nullptr;
    std::map<uint64_t, Picture> pictures;
    std::vector<Shown> now, before; // the page and then its parts
    size_t bytes = 0;
    uint64_t askedApi = 0, opened = 0, settle = 0, giving = 0, gave = 0;
    int target = 0, own = 0, draws = 0, failures = 0, asked = 0, fresh = 0;
    bool attached = false, confirmed = false, off = false, told = false, shownOnce = false, returned = false;
    Entity phone{};
    paper::Drawn drawn;

    void Say(const char* format, int a = 0, int b = 0) { char text[200]; snprintf(text, sizeof(text), format, a, b); log(text); }
    static bool Valid(Entity e) { return e.valid() && ENTITY::DOES_ENTITY_EXIST(e); }
    static int ScreenOf(Entity e) { return vh::invoke<int>(0x05DB53CE80F94EE6ull, e, 0); }
    static void Give(Entity e, int id) { vh::invoke<int>(0x8322B5196D98C143ull, e, 0, id); }

    bool Api(uint64_t clock) {
        if (rgba) return true;
        if (clock - askedApi < 1000 && askedApi) return false;
        askedApi = clock;
        HMODULE core = GetModuleHandleW(L"vise_core.dll");
        auto get = core ? (int(__cdecl*)(void*, uint32_t))GetProcAddress(core, "vise_core_get_gameui_api") : nullptr;
        static Table table;
        if (!get || !get(&table, sizeof(table)) || !table.available || table.size < RGBA_AT + sizeof(void*)) return false;
        ctx = table.ctx;
        memcpy(&release, (uint8_t*)&table + RELEASE_AT, sizeof(release));
        memcpy(&rgba, (uint8_t*)&table + RGBA_AT, sizeof(rgba));
        return rgba != nullptr;
    }
    // The phone in the player's hand, as the game has it.
    static Entity InHand() {
        const Ped ped = PLAYER::PLAYER_PED_ID();
        if (!ped.valid()) return {};
        const uint32_t model = (uint32_t)vh::invoke<uint64_t>(0xC9C4698B309482AEull, ped);
        if (!model) return {};
        for (uint64_t hand : {0x562E4C2A72A20A2Full, 0xECDA45FE2912BC38ull}) {
            const Entity e = vh::invoke<Entity>(hand, ped);
            if (Valid(e) && (uint32_t)ENTITY::GET_ENTITY_MODEL(e) == model) return e;
        }
        return {};
    }
    void Sprites(const std::vector<Shown>& all) {
        for (const Shown& s : all) {
            const auto p = pictures.find(s.id);
            if (p == pictures.end()) continue;
            vh::invoke<void>(0x9F47B86CD5A28148ull, p->second.key, (int)Joaat(p->second.name), s.x, s.y, s.w, s.h, 0.0f, 255, 255, 255, 255, 0.0f, 0.0f, 1.0f, 1.0f);
        }
    }
    void Draw() {
        HUD::SET_TEXT_RENDER_ID(target);
        // For the first frames the page before is under the new one, which may not be there yet.
        if (fresh > 0) Sprites(before);
        Sprites(now);
        HUD::SET_TEXT_RENDER_ID(vh::invoke<int>(0x92C93F43E72CA7D7ull));
        draws++;
        if (fresh > 0) fresh--;
    }
    void GiveUp(const char* why) {
        if (++failures >= 3) off = true;
        log(why);
        if (off) log("The app is shown beside the phone from now on.");
    }

public:
    void Start(void (*to)(const char*)) {
        log = to;
    }
    bool Holds() const { return target != 0; }
    // The page to show from now on, and what is over it. The one before stays until there is a picture of the new one.
    void Want(paper::Studio& studio, std::vector<paper::Mark>&& page, std::vector<paper::Part>&& parts, const std::wstring& file, float gamma) {
        std::vector<Shown> next{{paper::IdOf(page), 0.5f, 0.5f, 1, 1}};
        const uint64_t id = next[0].id;
        studio.Ask({id, std::move(page), {0, 0, paper::WIDE, paper::HIGH}, false}, file, gamma);
        for (paper::Part& p : parts) {
            WICRect cut{(int)std::floor(p.x * paper::WIDE), (int)std::floor(p.y * paper::HIGH), (int)std::ceil(p.w * paper::WIDE), (int)std::ceil(p.h * paper::HIGH)};
            cut.X = std::clamp(cut.X, 0, paper::WIDE - 8), cut.Y = std::clamp(cut.Y, 0, paper::HIGH - 8);
            cut.Width = std::clamp(cut.Width, 8, paper::WIDE - cut.X), cut.Height = std::clamp(cut.Height, 8, paper::HIGH - cut.Y);
            const uint64_t part = paper::IdOf(p.marks) * 31 + (uint64_t)cut.X * 4099 + (uint64_t)cut.Y * 65537 + cut.Width;
            const float w = (float)cut.Width / paper::WIDE, h = (float)cut.Height / paper::HIGH;
            next.push_back({part, (float)cut.X / paper::WIDE + w / 2 + p.toX - p.x, (float)cut.Y / paper::HIGH + h / 2 + p.toY - p.y, w, h});
            studio.Ask({part, std::move(p.marks), cut, true}, file, gamma);
        }
        if (!pictures.count(id)) return;
        if (now.empty() || now[0].id != id) before = std::move(now), fresh = 6;
        now = std::move(next);
    }
    // Once a frame on the script thread while the app is open. TRUE while the phone shows it or is about to.
    bool Show(paper::Studio& studio, uint64_t clock) {
        if (off) return false;
        if (giving) { // the last one is still being given back
            Close(clock);
            return true;
        }
        if (!opened) opened = clock;
        if (studio.Bad()) { off = true, log("The app's pages can't be drawn in memory, so it is shown beside the phone."); return false; }
        if (!Api(clock)) {
            if (clock - opened < 1500) return true;
            if (!told) told = true, Say("VISE gives no pictures, so the app is shown beside the phone.");
            return false;
        }
        for (int i = 0; i < 4 && studio.Take(drawn); i++) {
            Picture next;
            sprintf_s(next.name, "maze_dyno_part_%d", (int)pictures.size());
            const int answer = rgba(ctx, next.name, drawn.wide, drawn.high, drawn.pixels.data(), drawn.pixels.size(), &next.key);
            if (!answer && next.key) {
                pictures[drawn.id] = next, bytes += drawn.pixels.size();
                if (pictures.size() <= 3 || pictures.size() % 20 == 0) Say("Pictures for the phone's screen: %d, %d MB.", (int)pictures.size(), (int)(bytes >> 20));
                if (bytes > MOST) { off = true, log("That is enough pictures, so the app is shown beside the phone until the next game."); return false; }
            } else if (!told) told = true, Say("VISE didn't take a picture: %d.", answer);
        }
        const Entity hand = InHand();
        if (!hand.valid() || now.empty()) {
            if (clock - opened < 3000 || attached) return true;
            GiveUp(now.empty() ? "No page for the phone's screen came." : "The phone in the hand wasn't found.");
            return false;
        }
        if (target && !(phone == hand)) { Close(clock); return true; }
        if (!target) {
            target = vh::invoke<int>(0x1C97BB4B57671734ull, paper::WIDE, paper::HIGH, 28, FALSE);
            if (target <= 0) { target = 0, GiveUp("The game gave no picture for the phone's screen."); return false; }
            phone = hand, draws = 0, attached = confirmed = false;
        }
        if (draws >= 3) { // there is a page on it before the phone gets it
            const int shown = ScreenOf(hand);
            if (!attached) {
                // It reads -1 for a moment after the phone appears.
                if ((shown <= 0 || shown == target) && clock - opened < 3000) { Draw(); return true; }
                if (shown <= 0 || shown == target) { GiveUp("The phone's own screen wasn't found."); Close(clock); return false; }
                own = shown, attached = true, gave = clock;
                Say("Giving the phone the app's picture: %d instead of %d.", target, own);
                Give(hand, target);
            } else if (shown == target) {
                if (!confirmed && !shownOnce) shownOnce = true, Say("The app is on the phone's own screen: picture %d instead of %d.", target, own);
                confirmed = true, failures = 0;
            } else if (confirmed) { // the game took it back, for a call or another app
                own = shown, confirmed = false, gave = clock;
                Give(hand, target);
            } else if (clock - gave > 700 && asked < 3) { // the game can be slow to say so, and other apps don't wait for it either
                asked++; // on 1.0.2.1 it never says so, though the page is on the phone
                gave = clock;
                Give(hand, target);
            }
        }
        Draw();
        return true;
    }
    // Once a frame on the script thread while the app is closed: gives the phone its own screen back, then the picture to the game.
    void Close(uint64_t clock) {
        opened = 0;
        if (!target) { giving = 0; return; }
        if (!giving) giving = clock, settle = 0, returned = false;
        if (attached && Valid(phone)) {
            const int shown = ScreenOf(phone);
            // Always once, the game may not have told of ours yet. A picture of another app stays.
            if (shown == target || (!returned && (shown == own || shown <= 0))) {
                Give(phone, own), returned = true;
                if (clock - giving < 2000) return;
            }
        }
        if (!settle) settle = clock;
        if (clock - settle < SETTLE) return; // the game draws a frame or two behind
        vh::invoke<void>(0xB349B42239365CDFull, target);
        target = own = draws = 0, giving = settle = 0, attached = confirmed = false, phone = {}, fresh = 0, now.clear(), before.clear();
    }
};

} // namespace handset
