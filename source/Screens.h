// What the phone and the strip on the screen show, in the style of the game's workshop menus. Only ViceHook's drawing calls.
#pragma once
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>
#include "Dyno.h"
#include "Lang.h"
#include "Names.h"
#include "Phone.h"

namespace screens {

// The colours of the game's own workshop menus: slate, white, and pink for what matters most.
constexpr uint32_t WHITE = 0xEDEDEDFF, SOFT = 0xA9A8B3FF, DARK = 0x22222BFF, PANEL = 0x1A1A22FF, SLATE = 0x2A2A35FF, TRACK = 0x55555EFF, LINE = 0x4A4A55FF, TAB = 0x3E3D48FF;
constexpr uint32_t PINK = 0xFF5FD0FF, BETTER = 0x5FE0FFFF, WORSE = 0xFF7A70FF, RED = 0xFF4B4BFF, YELLOW = 0xFFD27AFF, GREEN = 0x4DFF8AFF, AMBER = 0xFFB020FF;
constexpr int BOLD = 2, PLAIN = 3, LIST = 0; // LIST for names in lists, as in the workshop

struct Live {
    bool inCar = false, hasRpm = false;
    float rpm = 0, redline = 0, idle = 0, speed = 0;
    int gear = 0;
};

// The game's own condensed letters, for what is BOLD and white or grey. They come from the player's game while it runs, as one
// white picture for each of a few sizes, and drawing a part of a picture costs next to nothing. Such a part can't be coloured, so
// other colours, and everything until the letters are there, are in Windows' Bahnschrift, which looks much the same.
struct Glyph { float x, y, w, h, penX, penY, advance; }; // in the picture's pixels
// After the 95 of plain English: the letters of the other languages.
constexpr uint16_t MORE[] = {0xA1, 0xBF, 0xC0, 0xC1, 0xC2, 0xC3, 0xC4, 0xC7, 0xC8, 0xC9, 0xCA, 0xCB, 0xCD, 0xCE, 0xCF, 0xD1, 0xD3, 0xD4, 0xD5, 0xD6, 0xD9, 0xDA, 0xDB, 0xDC, 0xDF, 0xE0, 0xE1, 0xE2, 0xE3,
                             0xE4, 0xE7, 0xE8, 0xE9, 0xEA, 0xEB, 0xED, 0xEE, 0xEF, 0xF1, 0xF3, 0xF4, 0xF5, 0xF6, 0xF9, 0xFA, 0xFB, 0xFC, 0x104, 0x105, 0x106, 0x107, 0x118, 0x119, 0x141, 0x142, 0x143, 0x144,
                             0x152, 0x153, 0x15A, 0x15B, 0x179, 0x17A, 0x17B, 0x17C};
constexpr int GLYPHS = 95 + (int)std::size(MORE);
constexpr int CodeOf(int glyph) { return glyph < 95 ? 32 + glyph : MORE[glyph - 95]; }

// The glyph of the letter at P, which moves on to the next. -1 when it isn't one of them.
inline int GlyphAt(const char*& p) {
    const unsigned char a = (unsigned char)*p++;
    if (a < 0x80) return a >= 32 && a < 127 ? a - 32 : -1;
    if ((a & 0xE0) != 0xC0 || (*p & 0xC0) != 0x80) return -1;
    const int code = (a & 31) << 6 | (*p++ & 63);
    const uint16_t* at = std::lower_bound(std::begin(MORE), std::end(MORE), code);
    return at != std::end(MORE) && *at == code ? 95 + (int)(at - MORE) : -1;
}
struct Letters {
    bool ready = false;
    int texture = 0;
    float em = 0, cap = 0; // the size of the letters and how high a capital is, in the picture's pixels
    Glyph glyphs[GLYPHS] = {}; // from the space on
};
constexpr int LETTER_SIZES = 3;
struct GameFont {
    Letters sizes[LETTER_SIZES]; // from small to large
    float line = 1.2f;     // how high ViceHook makes a line of Bahnschrift of size 1
    float widths[GLYPHS] = {}; // Bahnschrift's, for a size of 1. The layout is made for them, so no text gets wider
};
inline GameFont g_font;
inline float g_shape = 0.5f, g_high = 1024; // what is drawn on, the phone's screen or the window: width by height, and its height in pixels

// How wide a text is for a size of 1. Set once the window is there.
inline float (*g_measure)(const char*, int) = nullptr;
inline float Wide(const std::string& text, int font) {
    static std::unordered_map<std::string, float> known;
    if (known.size() > 3000) known.clear();
    auto [at, added] = known.try_emplace((char)('0' + font) + text, 0.0f);
    if (added) at->second = g_measure(text.c_str(), font);
    return at->second;
}

// ROOM is how wide it can be, in what it is drawn on. The other languages need more letters than English, so theirs get
// smaller when they have to.
inline void Write(const char* text, float x, float y, float size, uint32_t c, int align, int font, float room_ = 0) {
    const std::string said = maze::T(text);
    const char* t = said.c_str();
    if (maze::g_language != maze::ENGLISH && room_ > 0 && *t && g_measure) {
        const float need = Wide(said, font) * size / g_shape * 1.03f;
        if (need > room_) y += size * (1 - room_ / need) * 0.6f, size *= room_ / need;
    }
    // How strong white has to be to look like this colour on the dark panels.
    float strong = c >> 8 == WHITE >> 8 ? 0.93f : c >> 8 == SOFT >> 8 ? 0.64f : 0;
    const Letters* from = nullptr;
    if (strong > 0 && font == BOLD && *t && !paper::g_page)
        for (const Letters& l : g_font.sizes) if (l.ready && (!from || from->em < size * g_high * 0.9f)) from = &l;
    float width = 0, room = 0;
    for (const char* p = t; from && *p;) {
        int i = GlyphAt(p);
        if (i < 0 || from->glyphs[i].advance <= 0) from = nullptr;
        else width += from->glyphs[i].advance, room += g_font.widths[i];
    }
    if (!from) return drawTextFont(t, x, y, size, c, align, font);
    // Capitals as high as Bahnschrift's, on the same line.
    float scale = 0.71f / 1.2f * g_font.line * size / from->cap, wide = scale / g_shape;
    if (room > 0 && width * scale > room * size) wide *= room * size / (width * scale);
    float pen = x - (align == 1 ? 0.5f : align == 2 ? 1.0f : 0.0f) * width * wide, base = y + 0.894f / 1.2f * g_font.line * size;
    for (const char* p = t; *p;) {
        const int i = GlyphAt(p);
        const Glyph& g = from->glyphs[i];
        if (g.w > 0 && i) drawImagePart(from->texture, g.x, g.y, g.w, g.h, pen - g.penX * wide, base - g.penY * scale, g.w * wide, g.h * scale, strong * (c & 255) / 255);
        pen += g.advance * wide;
    }
}

// The phone's screen is 512 by 1024, so everything below is in its pixels.
inline void Box(float x, float y, float w, float h, uint32_t c) { drawRect(x / 512, y / 1024, w / 512, h / 1024, c); }
inline void Text(const char* t, float x, float y, float size, uint32_t c, int align = 0, int font = BOLD, float room = 0) {
    if (!room) room = align == 0 ? 490 - x : align == 1 ? 2 * std::min(x - 26, 486 - x) : x - 22;
    Write(t, x / 512, y / 1024, size / 1024, c, align, font, room / 512);
}
inline void Line(float x1, float y1, float x2, float y2, float w, uint32_t c) { drawLine(x1 / 512, y1 / 1024, x2 / 512, y2 / 1024, w / 1024, c); }

inline uint32_t Mix(uint32_t a, uint32_t b, float t) {
    uint32_t out = 0;
    for (int s = 0; s < 32; s += 8) {
        float x = (float)(a >> s & 255), y = (float)(b >> s & 255);
        out |= (uint32_t)(x + (y - x) * t + 0.5f) << s;
    }
    return out;
}

// In the game's language, and in capitals.
inline std::string Upper(std::string t) {
    t = maze::T(t);
    for (size_t i = 0; i < t.size(); i++) {
        const unsigned char a = t[i], b = i + 1 < t.size() ? t[i + 1] : 0;
        if (a >= 'a' && a <= 'z') t[i] -= 32;
        else if (a == 0xC3 && b >= 0xA0 && b != 0xB7) t[++i] -= 32;
        else if ((a == 0xC4 && (b == 0x85 || b == 0x87 || b == 0x99)) || (a == 0xC5 && (b == 0x82 || b == 0x84 || b == 0x93 || b == 0x9B || b == 0xBA || b == 0xBC))) t[++i]--;
    }
    return t;
}

// White fading to grey at its end: what is chosen, as in the workshop.
inline void Chosen(float x, float y, float w, float h) {
    Box(x, y, w, h, 0xE4E4E4FF);
    drawGradient((x + w * 0.55f) / 512, y / 1024, w * 0.45f / 512, h / 1024, 0xE4E4E4FF, 0x909095FF, 1, 0, 0);
}

// A box whose left side leans, for numbers. With BOTH its right side leans too, for tabs.
inline void Slant(float x, float y, float w, float h, uint32_t c, bool both = false) {
    float lean = h * 0.2f, end = both ? lean : 0;
    float xy[8] = {(x + lean) / 512, y / 1024, (x + w) / 512, y / 1024, (x + w - end) / 512, (y + h) / 1024, x / 512, (y + h) / 1024};
    drawPoly(xy, 4, c);
}

// A bar filled to SHARE, with a mark at MARK (below 0: none): how it was before.
inline void Bar(float x, float y, float w, float share, float mark, uint32_t c = WHITE) {
    Box(x, y, w, 10, TRACK);
    Box(x, y, w * std::clamp(share, 0.0f, 1.0f), 10, c);
    if (mark < 0) return;
    float at = x + (w - 6) * std::clamp(mark, 0.0f, 1.0f);
    Box(at - 2, y - 8, 10, 26, DARK);
    Box(at, y - 6, 6, 22, WHITE);
}

// How long the bars of a number and of the one before are. The better one fills most of the width.
struct Shares { float now, before; };
inline Shares SharesOf(float now, float before, bool lessIsBetter) {
    if (now <= 0) return {0, -1};
    float best = before <= 0 ? now : lessIsBetter ? std::min(now, before) : std::max(now, before);
    auto of = [&](float v) { return 0.88f * (lessIsBetter ? best / v : v / best); };
    return {of(now), before > 0 ? of(before) : -1};
}

enum Page { PAGE_LIVE, PAGE_GRAPH, PAGE_TIMES, PAGE_RANK, PAGE_HUD, PAGES };

inline bool g_banner = false; // the picture is the wide one of 0.5.1 and older

// The top of every page. PAGE is the tab that is open, or -1 without tabs.
inline void Back(int logo, int page) {
    drawGradient(0, 0, 1, 1, 0x34333DFF, 0x202028FF, 0, 0, 0);
    if (logo >= 0 && g_banner) drawImagePart(logo, 20, 10, 280, 280, 22 / 512.0f, 20 / 1024.0f, 54 / 512.0f, 54 / 1024.0f, 1);
    else if (logo >= 0) drawImage(logo, 22 / 512.0f, 20 / 1024.0f, 54 / 512.0f, 54 / 1024.0f, 1);
    Text("MAZE DYNO", logo >= 0 ? 90.0f : 24.0f, 28, 38, WHITE);
    if (page < 0) return;
    constexpr struct { const char* name; float width; } TABS[PAGES] = {{"LIVE", 82}, {"GRAPH", 100}, {"TIMES", 96}, {"CARS", 84}, {"SETUP", 98}};
    float x = 22;
    for (int i = 0; i < PAGES; i++) {
        Slant(x, 92, TABS[i].width, 46, i == page ? 0xE4E4E4FF : TAB, true);
        Text(TABS[i].name, x + TABS[i].width / 2, 99, 30, i == page ? DARK : WHITE, 1, BOLD, TABS[i].width - 14);
        x += TABS[i].width + 2;
    }
}

// ---- Units ----

enum UnitKind { UNITS_METRIC, UNITS_KW, UNITS_US, UNIT_KINDS };
constexpr const char* UNIT_NAMES[UNIT_KINDS] = {"km/h, hp, Nm", "km/h, kW, Nm", "mph, hp, lb-ft"};

struct Units {
    int kind = UNITS_METRIC;

    bool Miles() const { return kind == UNITS_US; }
    float Speed(float v) const { return v * (Miles() ? dyno::MPH : dyno::KMH); }
    const char* SpeedName() const { return Miles() ? "MPH" : "KM/H"; }
    float Power(float w) const { return w / (kind == UNITS_KW ? 1000.0f : dyno::HP); }
    const char* PowerName() const { return kind == UNITS_KW ? "kW" : "HP"; }
    float Torque(float nm) const { return nm * (Miles() ? 0.7375621f : 1); }
    const char* TorqueName() const { return Miles() ? "lb-ft" : "Nm"; }
    float Length(float m) const { return m * (Miles() ? 3.28084f : 1); }
    const char* LengthName() const { return Miles() ? "ft" : "m"; }
};

// The tests that depend on the units: 0 to 50 or 30, 0 to 100 or 60, 100 to 200 or 60 to 120, braking from 100 or 60.
enum Test { TEST_SHORT, TEST_FULL, TEST_HIGH, TEST_QUARTER, TEST_BRAKE, TESTS };
struct TestInfo { const char *name, *unit, *hint; float dyno::Result::* value; };
constexpr TestInfo TESTS_IN[2][TESTS] = {
    {{"0-50", " km/h", "", &dyno::Result::to50}, {"0-100", " km/h", "Get to 100 km/h", &dyno::Result::to100}, {"100-200", " km/h", "Get to 200 km/h", &dyno::Result::from100To200},
     {"1/4 mile", "", "Hold it for 402 m", &dyno::Result::quarter}, {"Braking 100-0", "", "Brake hard from over 100 to a stop", &dyno::Result::brakeDistance}},
    {{"0-30", " mph", "", &dyno::Result::mphTo30}, {"0-60", " mph", "Get to 60 mph", &dyno::Result::mphTo60}, {"60-120", " mph", "Get to 120 mph", &dyno::Result::mph60To120},
     {"1/4 mile", "", "Hold it for 1,320 ft", &dyno::Result::quarter}, {"Braking 60-0", "", "Brake hard from over 60 to a stop", &dyno::Result::mphBrakeDistance}},
};
inline const TestInfo& TestOf(int test, const Units& units) { return TESTS_IN[units.Miles()][test]; }

// "3.89 s", "27.2 m". The change has a plus or a minus and no unit.
inline void TestText(int test, float v, const Units& units, bool change, char (&out)[32]) {
    if (test == TEST_BRAKE) snprintf(out, sizeof(out), change ? "%+.1f" : "%.1f %s", units.Length(v), units.LengthName());
    else snprintf(out, sizeof(out), change ? "%+.2f" : "%.2f s", v);
}

// What the player chose on the settings page.
enum HudItem { HUD_REVS, HUD_SPEED, HUD_POWER, HUD_TORQUE, HUD_BEST, HUD_ITEMS };
constexpr const char* HUD_NAMES[HUD_ITEMS] = {"Revs and gear", "Speed", "Live power", "Live torque", "Last result"};
constexpr const char* HUD_KEYS[HUD_ITEMS] = {"RevsAndGear", "Speed", "LivePower", "LiveTorque", "LastResult"};
constexpr const char* PLACES[] = {"Top left", "Top right", "Bottom left", "Bottom right", "Bottom centre", "Middle right"};
constexpr int PLACE_COUNT = 6;
enum HudRow { ROW_SHOW, ROW_ITEMS, ROW_PLACE = ROW_ITEMS + HUD_ITEMS, ROW_OPACITY, ROW_LIGHTS, ROW_FRAME, ROW_SOUND, ROW_UNITS, HUD_ROWS };
constexpr int OPACITY_STEP = 20, SOUND_STEP = 25;

struct Hud {
    bool on = false;
    bool items[HUD_ITEMS] = {true, true, true, false, true};
    int place = 1, opacity = 100; // opacity of the panel, in percent
    bool lights = true, frame = true;
    int sound = 100; // how loud, in percent
    Units units;

    void Choose(int row) {
        if (row == ROW_SHOW) on = !on;
        else if (row < ROW_PLACE) items[row - ROW_ITEMS] = !items[row - ROW_ITEMS];
        else if (row == ROW_PLACE) place = (place + 1) % PLACE_COUNT;
        else if (row == ROW_OPACITY) opacity = opacity < OPACITY_STEP ? 100 : opacity - OPACITY_STEP;
        else if (row == ROW_LIGHTS) lights = !lights;
        else if (row == ROW_FRAME) frame = !frame;
        else if (row == ROW_SOUND) sound = sound < SOUND_STEP ? 100 : sound - SOUND_STEP;
        else units.kind = (units.kind + 1) % UNIT_KINDS;
    }
};

// Small print at the bottom of every page: the version and the author.
inline const char* g_about = "";
inline void About() { Text(g_about, 256, 981, 25, SOFT, 1, PLAIN); }

// The button that selects, drawn beside the action: none when the player uses the keyboard.
enum Button { BUTTON_NONE, BUTTON_A, BUTTON_CROSS };
inline int g_button = BUTTON_NONE;

inline void Disc(float x, float y, float radius, uint32_t c) {
    float xy[48];
    for (int i = 0; i < 24; i++) xy[2 * i] = (x + radius * cosf(i * 6.2831853f / 24)) / 512, xy[2 * i + 1] = (y + radius * sinf(i * 6.2831853f / 24)) / 1024;
    drawPoly(xy, 24, c);
}

// A row that can be chosen, with the button on it when it is.
inline void Choice(const char* text, float y, float h, bool chosen, bool play = false, bool several = false) {
    if (chosen) Chosen(22, y, 468, h);
    else Box(22, y, 468, h, PANEL);
    uint32_t c = chosen ? DARK : WHITE;
    if (play) {
        float xy[6] = {46 / 512.0f, (y + h / 2 - 17) / 1024, 74 / 512.0f, (y + h / 2) / 1024, 46 / 512.0f, (y + h / 2 + 17) / 1024};
        drawPoly(xy, 3, c);
    }
    float size = strlen(text) > 17 ? 36.0f : 42.0f;
    Text(text, play ? 88.0f : 46.0f, y + h / 2 - size * 0.6f, size, c, 0, BOLD, (!chosen ? 480.0f : several ? 385.0f : 425.0f) - (play ? 88 : 46));
    if (!chosen) return;
    if (g_button) {
        Disc(456, y + h / 2, 23, DARK);
        if (g_button == BUTTON_A) Text("A", 456, y + h / 2 - 20, 34, WHITE, 1);
        else for (float way : {-1.0f, 1.0f}) Line(446, y + h / 2 - 10 * way, 466, y + h / 2 + 10 * way, 4, WHITE);
    }
    for (int i = 0; several && i < 2; i++) {
        float x = g_button ? 408.0f : 456.0f, at = y + h / 2 + (i ? 5 : -5), tip = i ? 13.0f : -13.0f;
        float xy[6] = {(x - 12) / 512, at / 1024, (x + 12) / 512, at / 1024, x / 512, (at + tip) / 1024};
        drawPoly(xy, 3, DARK);
    }
}

// What select does now. SEVERAL: up and down choose between several actions.
inline void Foot(const char* action, bool several = false, bool play = false) {
    Choice(Upper(action).c_str(), 896, 72, true, play, several);
    About();
}

// A line over the button.
inline void Note(const char* text) { Text(text, 26, 856, 28, SOFT, 0, PLAIN); }

// Nothing to show yet.
inline void Nothing(const char* title, const char* text) {
    Box(22, 400, 468, 150, PANEL);
    Text(Upper(title).c_str(), 256, 424, 50, WHITE, 1);
    Text(text, 256, 492, 30, SOFT, 1, PLAIN);
}

// What select does on the pages about runs. Up and down go through those that apply now.
enum Action { ACT_RUN, ACT_KEEP, ACTIONS };

// The newer version, as far as the pages need to know. TAG is without the v.
enum News { NEWS_NONE, NEWS_OUT, NEWS_LOADING, NEWS_READY, NEWS_FAILED };
struct Update {
    int state = NEWS_NONE;
    char tag[24] = {}, mine[24] = {}; // and the version that runs now
    float share = 0;
};

inline bool Applies(int action, int page, dyno::State s, const dyno::Runs* runs) {
    if (action == ACT_RUN) return true;
    if (s == dyno::STOPPING || s == dyno::READY || s == dyno::RUNNING || s == dyno::BRAKING) return false;
    return (page == PAGE_GRAPH || page == PAGE_TIMES) && runs && runs->hasLast;
}

inline void ActionFoot(int page, int action, dyno::State s, const dyno::Runs* runs, bool inCar) {
    char text[64];
    bool several = false;
    for (int i = ACT_RUN + 1; i < ACTIONS; i++) several |= Applies(i, page, s, runs);
    if (!Applies(action, page, s, runs)) action = ACT_RUN;
    if (action == ACT_KEEP) snprintf(text, sizeof(text), runs->LastIsBase() ? "Remove baseline" : "Keep as baseline");
    else if (s == dyno::BRAKING) snprintf(text, sizeof(text), "End here");
    else if (s == dyno::STOPPING || s == dyno::READY || s == dyno::RUNNING) snprintf(text, sizeof(text), "Cancel the run");
    else if (!inCar) snprintf(text, sizeof(text), "Get in a car to start");
    else return Foot("Start run", several, true);
    Foot(text, several);
}

// What goes on, what to do now, and what comes next.
struct Told { const char *title, *now, *next; };
inline Told StateText(dyno::State s, bool inCar) {
    if (!inCar) return {"No car", "Get in a car", "Then start a run"};
    switch (s) {
    case dyno::STOPPING: return {"Get ready", "Stop the car", "Then put the phone away"};
    case dyno::READY: return {"Ready", "Put the phone away", "Then full throttle"};
    case dyno::RUNNING: return {"Measuring", "Hold full throttle", "Then brake to a stop"};
    case dyno::BRAKING: return {"Braking", "Brake to a stop", "Or end the run here"};
    case dyno::DONE: return {"Done", "See the graph", "Your result is saved"};
    case dyno::TOO_SHORT: return {"Too short", "Hold it longer", "This run isn't saved"};
    default: return {"Next run", "Find a long, flat road", "Then start a run"};
    }
}

// ---- The message about a newer version, over the pages ----

// How many answers it has. The first is Download or Try again, the second Ignore. Else there is only one, which closes it.
inline int NewsAnswers(int state) { return state == NEWS_OUT || state == NEWS_FAILED ? 2 : 1; }

inline void NewsPage(int logo, const Update& update, int answer) {
    Back(logo, -1);
    char text[64];
    Box(22, 110, 468, 62, PANEL);
    const char* title = update.state == NEWS_LOADING ? "DOWNLOADING" : update.state == NEWS_READY ? "READY" : update.state == NEWS_FAILED ? "DOWNLOAD FAILED" : "NEW VERSION";
    Text(title, 46, 119, 42, update.state == NEWS_READY ? GREEN : update.state == NEWS_FAILED ? AMBER : PINK);
    Box(22, 174, 468, 440, SLATE);
    Text(update.tag, 256, 216, 140, WHITE, 1);
    snprintf(text, sizeof(text), "You have %s", update.mine);
    if (update.state != NEWS_LOADING) Text(text, 256, 376, 36, SOFT, 1);
    const char *first = "Your results and settings", *second = "are kept.";
    if (update.state == NEWS_LOADING) {
        Bar(46, 396, 420, update.share, -1, PINK);
        first = "You can keep playing.", second = "";
    } else if (update.state == NEWS_READY) first = "It starts when you", second = "start the game again.";
    else if (update.state == NEWS_FAILED) first = "Nothing was changed.", second = "MazeDyno.log says why.";
    Text(first, 256, 480, 34, WHITE, 1, PLAIN);
    Text(second, 256, 524, 34, WHITE, 1, PLAIN);
    const char* answers[2] = {update.state == NEWS_OUT ? "DOWNLOAD" : update.state == NEWS_FAILED ? "TRY AGAIN" : update.state == NEWS_READY ? "OK" : "HIDE", "IGNORE"};
    int count = NewsAnswers(update.state);
    for (int i = 0; i < count; i++) Choice(answers[i], 700 + i * 96.0f, 84, i == answer);
    About();
}

inline void GearText(int gear, char (&out)[8]) { snprintf(out, sizeof(out), gear > 0 ? "%d" : gear < 0 ? "R" : "N", gear); }

// A rev counter like the game's own: a ring, a number for every 1000, red from the redline on.
// Something that moves over the page, drawn within X, Y, W, H and shown at TOX, TOY. On the phone's own screen it is a picture of
// its own, so there must only be few different ones: no DRAW may depend on a number that can be anything.
template <class F> void Moving(float x, float y, float w, float h, float toX, float toY, F draw) {
    if (!paper::g_page || !paper::g_parts) return;
    std::vector<paper::Mark>* page = paper::g_page;
    paper::Part part{{}, x / 512, y / 1024, w / 512, h / 1024, toX / 512, toY / 1024};
    paper::g_page = &part.marks;
    draw();
    paper::g_page = page;
    paper::g_parts->push_back(std::move(part));
}

// A text in the middle of X whose numbers change: letter by letter, so there are only ten pictures for all of them.
inline void Counter(const std::string& number, const std::string& rest, float x, float y, float size, uint32_t c) {
    if (!paper::g_parts || !g_measure) return Text((number + rest).c_str(), x, y, size, c, 1, BOLD, 176);
    const std::string behind = maze::T("#" + rest).substr(rest.empty() ? 0 : 1);
    const float cell = Wide("0", BOLD) * size, tail = rest.empty() ? 0 : Wide(behind, BOLD) * size, pad = size * 0.12f;
    float at = x - (cell * number.size() + tail) / 2;
    for (char d : number) {
        const char one[2] = {d, 0};
        Moving(100, 100, cell + 2 * pad, size * 1.25f, at - pad, y, [&] { Text(one, 100 + pad + cell / 2, 100, size, c, 1); });
        at += cell;
    }
    if (tail > 0) Moving(100, 100, tail + 2 * pad, size * 1.25f, at - pad, y, [&] { drawTextFont(behind.c_str(), (100 + pad) / 512, 100 / 1024.0f, size / 1024, c, 0, BOLD); });
}

inline void Gauge(const Live& live, float cx, float cy, float radius) {
    constexpr float FROM = 145, SWEEP = 233, WIDE = 26, RAD = 3.14159265f / 180;
    int top = live.redline > 0 ? std::clamp((int)std::ceil(live.redline * 1.05f / 1000), 2, 16) : 8;
    auto angle = [&](float rpm) { return (FROM + SWEEP * std::clamp(rpm / (top * 1000.0f), 0.0f, 1.0f)) * RAD; };
    auto arc = [&](float from, float to, uint32_t c) {
        int pieces = std::max(1, (int)std::ceil((to - from) / (3 * RAD)));
        for (int i = 0; i < pieces; i++) {
            float a = from + (to - from) * i / pieces, b = std::min(to, from + (to - from) * (i + 1.06f) / pieces), in = radius - WIDE;
            float xy[8] = {cx + in * cosf(a), cy + in * sinf(a), cx + radius * cosf(a), cy + radius * sinf(a), cx + radius * cosf(b), cy + radius * sinf(b), cx + in * cosf(b), cy + in * sinf(b)};
            for (int k = 0; k < 8; k += 2) xy[k] /= 512, xy[k + 1] /= 1024;
            drawPoly(xy, 4, c);
        }
    };
    Disc(cx, cy, radius + 14, 0x26262FFF);
    for (int i = 0; i < 72; i++) {
        float a = i * 5 * RAD, b = (i + 1.1f) * 5 * RAD, ring = radius + 14;
        Line(cx + ring * cosf(a), cy + ring * sinf(a), cx + ring * cosf(b), cy + ring * sinf(b), 3, WHITE);
    }
    float red = live.redline > 0 ? live.redline : top * 1000.0f;
    arc(angle(0), angle(red), TRACK);
    if (live.redline > 0) arc(angle(red), angle(top * 1000.0f), RED);
    if (live.hasRpm && live.rpm > 0 && !paper::g_parts) arc(angle(0), angle(std::min(live.rpm, red)), WHITE);
    if (live.hasRpm && live.rpm > 0 && paper::g_parts) {
        // In steps of three degrees, each a piece of its own.
        const int steps = (int)std::lround((angle(std::min(live.rpm, red)) / RAD - FROM) / 3);
        for (int i = 0; i < steps; i++) {
            const float a = (FROM + 3 * i) * RAD, b = a + 3.3f * RAD, in = radius - WIDE;
            float left = 1e9f, up = 1e9f, right = 0, down = 0;
            for (float t : {a, b}) for (float r : {in, radius}) left = std::min(left, cx + r * cosf(t)), right = std::max(right, cx + r * cosf(t)), up = std::min(up, cy + r * sinf(t)), down = std::max(down, cy + r * sinf(t));
            Moving(left - 3, up - 3, right - left + 6, down - up + 6, left - 3, up - 3, [&] { arc(a, b, WHITE); });
        }
    }
    char text[16];
    int every = top > 10 ? 2 : 1;
    for (int i = 0; i <= top; i++) {
        float a = angle(i * 1000.0f), c = cosf(a), s = sinf(a), out = radius - WIDE + 4, in = radius - WIDE - (i % every ? 6 : 12);
        Line(cx + out * c, cy + out * s, cx + in * c, cy + in * s, 4, WHITE);
        if (i % every) continue;
        snprintf(text, sizeof(text), "%d", i);
        Text(text, cx + (radius - 58) * c, cy + (radius - 58) * s - 17, 30, live.redline > 0 && i * 1000.0f >= live.redline ? WORSE : WHITE, 1);
    }
}

inline bool Busy(dyno::State s) { return s == dyno::STOPPING || s == dyno::READY || s == dyno::RUNNING || s == dyno::BRAKING; }

inline void LivePage(int logo, const Live& live, dyno::State state, int action, const Update& update, const Units& units) {
    Back(logo, PAGE_LIVE);
    constexpr float CX = 256, CY = 378;
    Gauge(live, CX, CY, 200);
    char text[64], gear[8];
    snprintf(text, sizeof(text), "%.0f", units.Speed(live.speed));
    if (paper::g_parts) Counter(text, "", CX, 300, 124, WHITE);
    else Text(text, CX, 300, 124, WHITE, 1);
    Text(units.SpeedName(), CX, 418, 32, SOFT, 1);
    if (live.hasRpm) snprintf(text, sizeof(text), "%.0f RPM", live.rpm);
    else snprintf(text, sizeof(text), "NO REVS");
    if (paper::g_parts && live.hasRpm) Counter(std::to_string((int)std::lround(live.rpm / 10) * 10), " RPM", CX - 6, 494, 34, WHITE);
    else Text(text, CX - 6, 494, 34, WHITE, 1, BOLD, 176);
    GearText(live.gear, gear);
    drawGradient(346 / 512.0f, 470 / 1024.0f, 86 / 512.0f, 86 / 1024.0f, PANEL, PANEL, 0, 12 / 1024.0f, 0);
    const char* shown = live.inCar ? gear : "-";
    if (paper::g_parts) Moving(346, 470, 86, 86, 346, 470, [&] { Text(shown, 389, 474, 68, PINK, 1); });
    else Text(shown, 389, 474, 68, PINK, 1);
    Told told = StateText(state, live.inCar);
    std::string title = Upper(told.title), now = told.now, next = told.next;
    if (update.state != NEWS_NONE && !Busy(state)) {
        const char* news[] = {"", "Version %s is out", "Version %s: %.0f%%", "Version %s is ready", "Version %s didn't load"};
        snprintf(text, sizeof(text), news[update.state], update.tag, update.share * 100);
        title = "UPDATE", now = text;
        next = update.state == NEWS_OUT ? "Open the app again to get it" : update.state == NEWS_LOADING ? "You can keep playing" : update.state == NEWS_READY ? "It starts with the next game" : "Open the app again to retry";
    }
    Box(22, 622, 468, 60, PANEL);
    Text(title.c_str(), 46, 630, 42, state == dyno::BRAKING ? BETTER : PINK);
    Box(22, 684, 468, 180, SLATE);
    Text(Upper(now).c_str(), 46, 708, maze::T(now).size() > 19 ? 42.0f : maze::T(now).size() > 15 ? 46.0f : 50.0f, WHITE);
    Text(next.c_str(), 46, 786, 34, SOFT, 0, PLAIN);
    ActionFoot(PAGE_LIVE, action, state, nullptr, live.inCar);
}

inline float Round(float v, float step) { return std::ceil(v / step) * step; }

inline void Curve(const dyno::Result& r, bool power, float x, float y, float w, float h, float low, float high, float most, const Units& units, uint32_t c, float width) {
    for (size_t i = 1; i < r.curve.size(); i++) {
        auto& a = r.curve[i - 1];
        auto& b = r.curve[i];
        auto px = [&](const dyno::Point& p) { return x + w * (p.rpm - low) / (high - low); };
        auto py = [&](const dyno::Point& p) { return y + h * (1 - (power ? units.Power(p.power) : units.Torque(p.torque)) / most); };
        Line(px(a), py(a), px(b), py(b), width, c);
    }
}

// A change that reads as zero is neither better nor worse.
inline uint32_t ChangeColour(const char* text, bool better) { return !strpbrk(text, "123456789") ? SOFT : better ? BETTER : WORSE; }

// "+12" in blue when it got better, red when it got worse.
inline void Change(float d, bool lessIsBetter, const char* format, float x, float y) {
    char text[32];
    snprintf(text, sizeof(text), format, d);
    Text(text, x, y, 32, ChangeColour(text, lessIsBetter ? d <= 0 : d >= 0), 2);
}

// Under the numbers: what they are compared with.
inline void Against(const dyno::Runs& runs, const char* note) {
    Note(runs.LastIsBase() ? "This run is the baseline." : note ? note : runs.hasBase ? "Compared with the baseline." : runs.hasBefore ? "Compared with the run before." : "Results are kept for comparing.");
}

// The name of a car without its year, and the year.
inline std::pair<std::string, std::string> NameAndYear(const std::string& car) {
    size_t at = car.rfind(" (");
    if (at == std::string::npos || car.back() != ')') return {car, ""};
    return {car.substr(0, at), car.substr(at + 2, car.size() - at - 3)};
}

inline void GraphPage(int logo, const dyno::Runs* runs, dyno::State state, int action, const Units& units, bool inCar, const std::string& car = "") {
    const dyno::Result *now = runs && runs->hasLast ? &runs->last : nullptr, *before = now ? runs->Other() : nullptr;
    Back(logo, PAGE_GRAPH);
    if (!now) {
        Nothing("No run yet", "Your power graph shows up here.");
        ActionFoot(PAGE_GRAPH, action, state, runs, inCar);
        return;
    }
    char text[80];
    // The car and its power.
    Box(22, 152, 468, 96, PANEL);
    auto [name, year] = NameAndYear(car);
    size_t long_ = name.size();
    Text(Upper(name).c_str(), 42, year.empty() ? 178.0f : 160.0f, long_ > 20 ? 25.0f : long_ > 13 ? 30.0f : long_ > 11 ? 35.0f : 42.0f, WHITE);
    Text(year.c_str(), 42, 206, 32, SOFT);
    if (now->valid) snprintf(text, sizeof(text), now->partial ? "%.0f+" : "%.0f", units.Power(now->peakPower));
    else snprintf(text, sizeof(text), "-");
    Text(text, 424, 156, 84, WHITE, 2);
    Text(units.PowerName(), 472, 194, 36, SOFT, 2);
    constexpr float X = 42, Y = 312, W = 428, H = 206;
    Box(22, 256, 468, 304, PANEL);
    if (now->valid) {
        float low = now->curve.front().rpm, high = now->curve.back().rpm, most = std::max(units.Power(now->peakPower), units.Torque(now->peakTorque));
        bool compare = before && before->valid;
        if (compare) {
            low = std::min(low, before->curve.front().rpm), high = std::max(high, before->curve.back().rpm);
            most = std::max(most, std::max(units.Power(before->peakPower), units.Torque(before->peakTorque)));
        }
        low = std::floor(low / 1000) * 1000, high = Round(high, 1000);
        float step = 50;
        for (float s : {100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f}) if (most * 1.02f / step > 4) step = s;
        most = Round(most * 1.02f, step);
        for (float v = 0; v <= most + 1; v += step) {
            float y = Y + H * (1 - v / most);
            Box(X, y, W, 2, LINE);
            if (v > 0 && v < most) snprintf(text, sizeof(text), "%.0f", v), Text(text, X + 2, y - 27, 25, SOFT, 0, PLAIN);
        }
        float every = high - low > 6000 ? 2000.0f : 1000.0f;
        for (float v = low; v <= high + 1; v += every) {
            snprintf(text, sizeof(text), "%.0f", v);
            Text(text, X + W * (v - low) / (high - low), Y + H + 6, 26, SOFT, v == low ? 0 : v + every > high + 1 ? 2 : 1, PLAIN);
        }
        if (compare) {
            Curve(*before, false, X, Y, W, H, low, high, most, units, 0xEDEDED60, 3);
            Curve(*before, true, X, Y, W, H, low, high, most, units, 0xFF5FD070, 3);
        }
        Curve(*now, false, X, Y, W, H, low, high, most, units, WHITE, 6);
        Curve(*now, true, X, Y, W, H, low, high, most, units, PINK, 6);
        Text(("POWER " + std::string(units.PowerName())).c_str(), 42, 264, 32, PINK, 0, BOLD, 205);
        Text(("TORQUE " + std::string(units.TorqueName())).c_str(), 470, 264, 32, WHITE, 2, BOLD, 205);
    } else {
        Text("NO GRAPH FROM THIS RUN", 256, 366, 42, WHITE, 1);
        Text("Hold full throttle through a gear.", 256, 426, 30, SOFT, 1, PLAIN);
    }
    dyno::Shared shared = before ? dyno::Compare(*now, *before) : dyno::Shared{};
    struct Row { std::string name, value; float now, change; bool compared, less; const char* changed; };
    std::vector<Row> rows;
    char part[32];
    auto peak = [&](const char* name, float v, const char* unit, float change) {
        snprintf(part, sizeof(part), v <= 0 ? "-" : now->partial ? "%.0f+ %s" : "%.0f %s", v, unit);
        rows.push_back({name, part, v, change, v > 0 && shared.valid, false, "%+.0f"});
    };
    peak("Power", units.Power(now->peakPower), units.PowerName(), units.Power(shared.power));
    peak("Torque", units.Torque(now->peakTorque), units.TorqueName(), units.Torque(shared.torque));
    for (int test : {TEST_FULL, TEST_QUARTER}) {
        const TestInfo& info = TestOf(test, units);
        float v = now->*info.value, old = before ? before->*info.value : 0;
        if (v > 0) TestText(test, v, units, false, part);
        else snprintf(part, sizeof(part), "-");
        rows.push_back({std::string(info.name) + info.unit, part, v, v - old, v > 0 && old > 0, true, "%+.2f"});
    }
    for (int i = 0; i < 4; i++) {
        const Row& row = rows[i];
        float y = 572 + i * 70.0f;
        Text(Upper(row.name).c_str(), 24, y + 5, 34, WHITE, 0, BOLD, 235);
        Slant(344, y, 146, 44, PANEL);
        Text(row.value.c_str(), 480, y + 1, 38, WHITE, 2);
        if (row.compared) Change(row.change, row.less, row.changed, 336, y + 6);
        Shares share = SharesOf(row.now, row.compared ? row.now - row.change : 0, row.less);
        Bar(22, y + 48, 468, share.now, share.before);
    }
    const char* what = runs->hasBase ? "Baseline" : "Run before";
    if (shared.valid) snprintf(text, sizeof(text), "%s compared at %.0f-%.0f rpm.", what, shared.low, shared.high);
    else snprintf(text, sizeof(text), before && before->partial ? "%s was not full power." : "%s: too few of the same revs.", what);
    if (now->partial) Note("Not full power: change up once more.");
    else Against(*runs, before && now->valid && before->valid ? text : nullptr);
    ActionFoot(PAGE_GRAPH, action, state, runs, inCar);
}

inline void TimesPage(int logo, const dyno::Runs* runs, dyno::State state, int action, const Units& units, bool inCar) {
    const dyno::Result *now = runs && runs->hasLast ? &runs->last : nullptr, *before = now ? runs->Other() : nullptr;
    Back(logo, PAGE_TIMES);
    if (!now) {
        Nothing("No run yet", "Your times show up here.");
        ActionFoot(PAGE_TIMES, action, state, runs, inCar);
        return;
    }
    char text[32], note[96], best[32];
    for (int i = 0; i <= TESTS; i++) {
        float y = 152 + i * 117.0f;
        bool speed = i == TESTS;
        float dyno::Result::* field = speed ? &dyno::Result::topSpeed : TestOf(i, units).value;
        float v = now->*field, old = before ? before->*field : 0, record = runs->best.*field;
        std::string name = speed ? "Fastest" : std::string(TestOf(i, units).name) + TestOf(i, units).unit;
        auto write = [&](float value, bool change, char (&out)[32]) {
            if (!speed) TestText(i, value, units, change, out);
            else if (change) snprintf(out, sizeof(out), "%+.0f", units.Speed(value));
            else snprintf(out, sizeof(out), "%.0f %s", units.Speed(value), units.SpeedName());
        };
        // Under the name: how it was reached, and the record.
        int n = 0;
        note[0] = 0;
        if (v <= 0 && !speed) n = snprintf(note, sizeof(note), "%s", TestOf(i, units).hint);
        else if (i == TEST_QUARTER) n = snprintf(note, sizeof(note), "at %.0f %s", units.Speed(now->quarterSpeed), units.SpeedName());
        else if (i == TEST_BRAKE) n = snprintf(note, sizeof(note), "in %.2f s", units.Miles() ? now->mphBrakeTime : now->brakeTime);
        if (v > 0 && record > 0) write(record, false, best), snprintf(note + n, sizeof(note) - n, "%sbest %s", n ? ", " : "", best);
        Text(Upper(name).c_str(), 24, y + 4, 38, WHITE, 0, BOLD, 280);
        Text(note, 24, y + 50, 28, SOFT, 0, PLAIN, v > 0 ? 360.0f : 460.0f);
        if (v > 0) write(v, false, text);
        else snprintf(text, sizeof(text), "-");
        Slant(314, y, 176, 48, PANEL);
        Text(text, 480, y + 1, 42, WHITE, 2);
        bool change = v > 0 && old > 0;
        if (change) {
            write(v - old, true, text);
            Text(text, 480, y + 49, 32, ChangeColour(text, speed ? v >= old : v <= old), 2);
        }
        Shares share = SharesOf(v, change ? old : 0, !speed);
        Bar(22, y + 90, 468, share.now, share.before);
    }
    Against(*runs, nullptr);
    ActionFoot(PAGE_TIMES, action, state, runs, inCar);
}

// ---- All cars, the best first ----

enum RankBy { RANK_POWER, RANK_FULL, RANK_QUARTER, RANK_BRAKE, RANK_KINDS };
struct Ranked { std::string name; float value; bool driven; };

inline std::string CarName(uint32_t model) {
    if (const char* name = names::Of(model)) return name;
    char text[24];
    snprintf(text, sizeof(text), "Car %08X", model);
    return text;
}

inline int RankTest(int by) { return by == RANK_FULL ? TEST_FULL : by == RANK_QUARTER ? TEST_QUARTER : TEST_BRAKE; }

template <class Map> std::vector<Ranked> Rank(const Map& all, int by, const Units& units, uint32_t driven) {
    std::vector<Ranked> out;
    float dyno::Result::* field = by == RANK_POWER ? &dyno::Result::peakPower : TestOf(RankTest(by), units).value;
    for (auto& [model, runs] : all) if (runs.best.*field > 0) out.push_back({CarName(model), runs.best.*field, model == driven});
    std::stable_sort(out.begin(), out.end(), [&](const Ranked& a, const Ranked& b) { return by == RANK_POWER ? a.value > b.value : a.value < b.value; });
    return out;
}

constexpr int RANK_LINES = 7;

inline void RankPage(int logo, const std::vector<Ranked>& cars, int by, int first, const Units& units) {
    Back(logo, PAGE_RANK);
    std::string title = by == RANK_POWER ? "Power" : TestOf(RankTest(by), units).name;
    if (by == RANK_FULL) title += TestOf(TEST_FULL, units).unit;
    if (cars.empty()) Nothing("No results yet", "Run a car and it shows up here.");
    else Text(Upper("Best " + title).c_str(), 26, 156, 38, WHITE, 0, BOLD, 340);
    char text[64], value[32];
    if (!cars.empty()) {
        snprintf(text, sizeof(text), "%d-%d / %d", first + 1, std::min(first + RANK_LINES, (int)cars.size()), (int)cars.size());
        Text(text, 486, 159, 34, SOFT, 2);
    }
    for (int i = 0; i < RANK_LINES && first + i < (int)cars.size(); i++) {
        const Ranked& car = cars[first + i];
        int place = first + i + 1;
        float y = 210 + i * 92.0f;
        if (car.driven) Chosen(22, y, 468, 88);
        else drawGradient(22 / 512.0f, (y + 88) / 1024, 468 / 512.0f, 2 / 1024.0f, LINE, 0x4A4A5500, 1, 0, 0);
        snprintf(text, sizeof(text), "%d", place);
        Text(text, 58, y + 21, 42, car.driven ? DARK : place == 1 ? PINK : SOFT, 1);
        if (by == RANK_POWER) snprintf(value, sizeof(value), "%.0f %s", units.Power(car.value), units.PowerName());
        else TestText(RankTest(by), car.value, units, false, value);
        // Long names get smaller, so they stay clear of the number.
        auto [name, year] = NameAndYear(car.name);
        size_t n = name.size();
        float size = n > 20 ? 21.0f : n > 16 ? 25.0f : n > 13 ? 29.0f : 35.0f;
        Text(name.c_str(), 94, y + (year.empty() ? 42 : 28) - size * 0.6f, size, car.driven ? DARK : WHITE, 0, LIST);
        Text(year.c_str(), 95, y + 50, 28, car.driven ? 0x4A4A55FF : SOFT, 0, PLAIN);
        Text(value, 476, y + 21, 42, car.driven ? DARK : WHITE, 2);
    }
    if (!cars.empty()) Note(cars.size() > RANK_LINES ? "Up and down scroll." : "The best result of each car.");
    int next = (by + 1) % RANK_KINDS;
    snprintf(text, sizeof(text), "Sort by %s", next == RANK_POWER ? "power" : next == RANK_BRAKE ? "braking" : TestOf(RankTest(next), units).name);
    Foot(text, cars.size() > RANK_LINES);
}

inline void HudPage(int logo, const Hud& hud, int row) {
    Back(logo, PAGE_HUD);
    char percent[16], loud[16];
    snprintf(percent, sizeof(percent), "%d%%", hud.opacity);
    snprintf(loud, sizeof(loud), hud.sound ? "%d%%" : "OFF", hud.sound);
    for (int i = 0; i < HUD_ROWS; i++) {
        float y = 150 + i * 61.0f;
        bool chosen = i == row, item = i >= ROW_ITEMS && i < ROW_PLACE;
        const char* value = i == ROW_PLACE ? PLACES[hud.place] : i == ROW_OPACITY ? percent : i == ROW_SOUND ? loud : i == ROW_UNITS ? UNIT_NAMES[hud.units.kind] : nullptr;
        bool on = i == ROW_SHOW ? hud.on : i == ROW_LIGHTS ? hud.lights : i == ROW_FRAME ? hud.frame : item && hud.items[i - ROW_ITEMS];
        const char* name = i == ROW_SHOW ? "HUD while driving" : item ? HUD_NAMES[i - ROW_ITEMS] : i == ROW_PLACE ? "Place" : i == ROW_OPACITY ? "Background" :
                           i == ROW_LIGHTS ? "Start lights" : i == ROW_FRAME ? "Corner marks" : i == ROW_SOUND ? "Sounds" : "Units";
        bool part = item || i == ROW_PLACE || i == ROW_OPACITY, faint = part && !hud.on; // of the HUD
        if (chosen) Chosen(22, y, 468, 59);
        else drawGradient(22 / 512.0f, (y + 59) / 1024, 468 / 512.0f, 2 / 1024.0f, LINE, 0x4A4A5500, 1, 0, 0);
        Text(name, part ? 68.0f : 42.0f, y + 11, 32, chosen ? DARK : faint ? SOFT : WHITE, 0, LIST, value ? 215.0f : 320.0f);
        Text(value ? value : on ? "ON" : "OFF", 476, y + 9, value ? 34.0f : 38.0f, chosen ? DARK : faint || (!value && !on) ? SOFT : value ? WHITE : BETTER, 2, BOLD, 175);
    }
    Foot(row == ROW_PLACE ? "Move it" : row == ROW_OPACITY || row == ROW_SOUND || row == ROW_UNITS ? "Change" : "On or off", true);
}

inline uint32_t Fade(uint32_t c, float share) { return (c & 0xFFFFFF00) | (uint32_t)((c & 255) * std::clamp(share, 0.0f, 1.0f) + 0.5f); }

// The colour of a running measurement, 0 when there is none.
inline uint32_t StateColour(dyno::State s) { return s == dyno::RUNNING ? PINK : s == dyno::BRAKING ? BETTER : s == dyno::READY ? AMBER : 0; }
// 0 to 1 and back, about once a second.
inline float Pulse(double time) { return 0.5f + 0.5f * (float)sin(time * 6.0); }

// Thin marks in the corners of the game's picture while a run is measured, like in a camera's viewfinder. They breathe slowly.
inline void Frame(dyno::State state, double time, float shape) {
    uint32_t c = StateColour(state);
    if (!c || state == dyno::READY) return;
    constexpr float AWAY = 0.015f, ARM = 0.045f, THIN = 0.003f;
    c = Fade(c, 0.35f + 0.25f * Pulse(time * 0.6));
    for (int i = 0; i < 4; i++) {
        bool right = i & 1, low = i & 2;
        drawRect(right ? 1 - (AWAY + ARM) / shape : AWAY / shape, low ? 1 - AWAY - THIN : AWAY, ARM / shape, THIN, c);
        drawRect(right ? 1 - (AWAY + THIN) / shape : AWAY / shape, low ? 1 - AWAY - ARM : AWAY + THIN, THIN / shape, ARM - THIN, c);
    }
}

inline void Lamp(float x, float y, float r, uint32_t c, float shape) {
    float xy[48];
    for (int i = 0; i < 24; i++) xy[2 * i] = x + r / shape * cosf(i * 6.2831853f / 24), xy[2 * i + 1] = y + r * sinf(i * 6.2831853f / 24);
    drawPoly(xy, 24, c);
}

// The start lights under the strip. SHOWN is from Lights::Shown.
inline void StartLights(int shown, float shape) {
    float w = 0.36f / shape, h = 0.125f, x = 0.5f - w / 2, y = 0.135f, edge = 0.002f;
    drawRect(x, y, w, h, shown == 4 ? GREEN : LINE);
    drawRect(x + edge / shape, y + edge, w - 2 * edge / shape, h - 2 * edge, 0x1A1A22F2);
    for (int i = 0; i < 3; i++) {
        float cx = 0.5f + (i - 1) * 0.112f / shape, cy = y + h / 2;
        bool lit = i < shown;
        uint32_t c = shown == 4 ? GREEN : AMBER;
        if (lit) Lamp(cx, cy, 0.052f, Fade(c, 0.28f), shape);
        Lamp(cx, cy, 0.042f, lit ? c : TAB, shape);
        if (lit) Lamp(cx - 0.012f / shape, cy - 0.013f, 0.010f, 0xFFFFFFB0, shape);
    }
}

// ---- Big messages during a run ----

struct Callout { std::string name, value, note; uint32_t noteColour = WHITE; };

// They come one after another. The one on the screen leaves sooner when another waits.
class Callouts {
public:
    void Clear() { waiting.clear(), since = -1; }
    void Add(const Callout& c) { waiting.push_back(c); }
    bool Any() const { return !waiting.empty(); }
    // Every frame, TIME in seconds.
    void Draw(double time, float shape) {
        if (waiting.empty()) return;
        if (since < 0) since = time;
        double age = time - since, stay = waiting.size() > 1 ? 1.4 : 2.8;
        if (age >= stay) {
            waiting.erase(waiting.begin()), since = time;
            if (waiting.empty()) return Clear();
            age = 0;
        }
        const Callout& c = waiting.front();
        float in = std::min(1.0f, (float)age / 0.15f), out = waiting.size() > 1 ? 1.0f : std::min(1.0f, (float)(stay - age) / 0.4f), show = std::min(in, out);
        float w = 0.62f / shape, h = c.note.empty() ? 0.125f : 0.16f, x = 0.5f - w / 2, y = 0.135f - 0.02f * (1 - in);
        uint32_t dark = Fade(0x1A1A22E8, show), clear = 0x1A1A2200;
        drawGradient(x, y, w * 0.3f, h, clear, dark, 1, 0, 0);
        drawRect(x + w * 0.3f, y, w * 0.4f, h, dark);
        drawGradient(x + w * 0.7f, y, w * 0.3f, h, dark, clear, 1, 0, 0);
        Write(Upper(c.name).c_str(), 0.5f, y + 0.008f, 0.032f, Fade(PINK, show), 1, BOLD, w * 0.94f);
        Write(c.value.c_str(), 0.5f, y + 0.037f, 0.076f, Fade(WHITE, show), 1, BOLD, w * 0.94f);
        if (!c.note.empty()) Write(c.note.c_str(), 0.5f, y + 0.12f, 0.029f, Fade(c.noteColour, show), 1, BOLD, w * 0.94f);
    }

private:
    std::vector<Callout> waiting;
    double since = -1;
};

// A test just passed: its time, and how it compares.
inline Callout TestCallout(int test, const dyno::Result& now, const dyno::Runs* runs, const Units& units) {
    const TestInfo& info = TestOf(test, units);
    char value[32], change[32];
    TestText(test, now.*info.value, units, false, value);
    Callout c{std::string(info.name) + info.unit, value, "", WHITE};
    // During a run the last one is still the one before.
    const dyno::Result* other = !runs ? nullptr : runs->hasBase ? &runs->base : runs->hasLast ? &runs->last : nullptr;
    if (!other || other->*info.value <= 0) return c;
    float d = now.*info.value - other->*info.value;
    TestText(test, d, units, true, change);
    c.note = std::string(change) + (runs->hasBase ? " to the baseline" : " to the last run"), c.noteColour = ChangeColour(change, d <= 0);
    return c;
}

// The records a run beat, in the units the player reads. Empty when none of them shows.
inline Callout RecordCallout(uint32_t beaten, const std::string& car, const Units& units) {
    std::string list;
    for (int i = 0; i < dyno::RECORD_COUNT; i++) {
        if (!(beaten >> i & 1)) continue;
        const char* name = dyno::RECORDS[i].value == &dyno::Result::peakPower ? "Power" : nullptr;
        for (int test : {TEST_FULL, TEST_HIGH, TEST_QUARTER, TEST_BRAKE}) if (TestOf(test, units).value == dyno::RECORDS[i].value) name = TestOf(test, units).name;
        if (name) list += (list.empty() ? "" : ", ") + maze::T(name);
    }
    return {car, list.empty() ? "" : "NEW RECORD!", list, YELLOW};
}

// The panel on the game's screen. It is as high as what the player chose.
inline void DrawHud(const Hud& hud, const Live& live, float power, float torque, const dyno::Result* last, float shape, dyno::State state = dyno::IDLE, double time = 0, double seconds = 0) {
    const Units& units = hud.units;
    float back = hud.opacity / 100.0f;
    // Rows from top to bottom, each with a name, a number and maybe a bar. MARK is the peak of the last run.
    struct Row { std::string name; char value[40]; bool bar; float share, mark; };
    std::vector<Row> rows;
    auto add = [&](std::string name, const char* format, float v, const char* unit) { rows.push_back({name, "", false, 0, -1}), snprintf(rows.back().value, 40, format, v, unit); };
    auto full = [&](float now, float peak) {
        float most = std::max(peak * 1.15f, now);
        if (most > 0) rows.back().bar = true, rows.back().share = now / most, rows.back().mark = peak > 0 ? peak / most : -1;
    };
    if (hud.items[HUD_SPEED]) add("SPEED", "%.0f %s", units.Speed(live.speed), units.SpeedName());
    if (hud.items[HUD_POWER]) add("POWER", "%.0f %s", units.Power(power), units.PowerName()), full(power, last && last->valid ? last->peakPower : 0);
    if (hud.items[HUD_TORQUE]) add("TORQUE", "%.0f %s", units.Torque(torque), units.TorqueName()), full(torque, last && last->valid ? last->peakTorque : 0);
    if (hud.items[HUD_BEST] && last) {
        if (last->valid) add("LAST RUN", last->partial ? "%.0f+ %s" : "%.0f %s", units.Power(last->peakPower), units.PowerName());
        for (int test : {TEST_FULL, TEST_SHORT}) {
            const TestInfo& info = TestOf(test, units);
            if (last->*info.value <= 0) continue;
            add(std::string("LAST ") + info.name, "%.2f %s", last->*info.value, "s");
            break;
        }
    }
    bool revs = hud.items[HUD_REVS];
    if (rows.empty() && !revs) return;
    constexpr float HEAD = 0.040f, REVS = 0.060f, ROW = 0.037f, BAR = 0.014f, PAD = 0.008f;
    uint32_t measured = StateColour(state);
    float h = 2 * PAD + (measured ? HEAD : 0) + (revs ? REVS : 0), w = 0.30f / shape;
    for (const Row& row : rows) h += ROW + (row.bar ? BAR : 0);
    // Middle right leaves the bottom corner free, for example for the speedometer of another mod.
    bool middle = hud.place == 5;
    float x = hud.place == 4 ? 0.5f - w / 2 : middle || hud.place % 2 ? 1 - w - 0.03f / shape : 0.03f / shape;
    float y = hud.place < 2 ? 0.045f : (middle ? 0.595f : 0.955f) - h, in = 0.014f / shape, left = x + in, right = x + w - in, wide = w - 2 * in;
    if (hud.opacity > 0) drawRect(x, y, w, h, Fade(0x2A2A35E6, back));
    if (measured) {
        drawRect(x, y, w, HEAD, Fade(PANEL, back));
        drawRect(x, y + HEAD - 0.003f, w, 0.003f, Fade(measured, 0.45f + 0.55f * Pulse(time)));
        Write(Upper(StateText(state, true).title).c_str(), left, y + 0.003f, 0.030f, measured, 0, BOLD, wide * 0.75f);
        char text[16];
        snprintf(text, sizeof(text), "%.1f s", seconds);
        if (state != dyno::READY) Write(text, right, y + 0.003f, 0.030f, WHITE, 2, BOLD);
        y += HEAD;
    }
    y += PAD;
    auto bar = [&](float bx, float by, float bw, float share, float mark, uint32_t c) {
        drawRect(bx, by, bw, 0.009f, 0x8A8A9080);
        drawRect(bx, by, bw * std::clamp(share, 0.0f, 1.0f), 0.009f, c);
        if (mark < 0) return;
        float at = bx + (bw - 0.004f / shape) * std::clamp(mark, 0.0f, 1.0f);
        drawRect(at - 0.0015f / shape, by - 0.0055f, 0.007f / shape, 0.020f, DARK);
        drawRect(at, by - 0.004f, 0.004f / shape, 0.017f, WHITE);
    };
    if (revs) {
        char text[24], gear[8];
        GearText(live.gear, gear);
        drawGradient(left, y + 0.002f, 0.050f / shape, 0.050f, PANEL, PANEL, 0, 0.008f, 0);
        Write(gear, left + 0.025f / shape, y + 0.004f, 0.040f, PINK, 1, BOLD);
        if (live.hasRpm) snprintf(text, sizeof(text), "%.0f RPM", live.rpm);
        else snprintf(text, sizeof(text), "NO REVS");
        Write(text, right, y, 0.030f, WHITE, 2, BOLD);
        float top = live.redline > 0 ? live.redline : 7000, share = live.rpm / top, from = left + 0.060f / shape;
        bar(from, y + 0.039f, right - from, share, -1, share > 0.94f ? RED : WHITE);
        y += REVS;
    }
    for (const Row& row : rows) {
        Write(row.name.c_str(), left, y + 0.002f, 0.028f, SOFT, 0, BOLD, wide * 0.55f);
        Write(row.value, right, y, 0.031f, WHITE, 2, BOLD);
        y += ROW;
        if (row.bar) bar(left, y, wide, row.share, row.mark, WHITE), y += BAR;
    }
}

// Under our tile while it has focus: the game shows no name for it.
inline void NamePage() {
    drawGradient(150 / 512.0f, 866 / 1024.0f, 212 / 512.0f, 58 / 1024.0f, 0x23232DF0, 0x23232DF0, 0, 26 / 1024.0f, 0);
    Text("Maze Dyno", 256, 877, 31, WHITE, 1, LIST);
}

// The strip on the game's screen, for when the phone is away. Shape is the window's width to height. LIGHTS is from
// Lights::Shown, or -1 without them.
inline void Strip(const Live& live, dyno::State state, const dyno::Result& r, double seconds, float shape, const Units& units, int lights, bool phone, double time) {
    float h = 0.078f, w = 0.62f / shape, x = 0.5f - w / 2, y = 0.045f;
    uint32_t colour = StateColour(state);
    drawRect(x, y, w, h, 0x2A2A35F0);
    if (colour) drawRect(x, y, w, 0.004f, Fade(colour, 0.45f + 0.55f * Pulse(time)));
    char text[128], gear[8];
    if (state == dyno::RUNNING || state == dyno::BRAKING) {
        // A tab on top says what goes on.
        bool running = state == dyno::RUNNING;
        float tw = (running ? 0.18f : 0.23f) / shape, lean = 0.008f / shape;
        float xy[8] = {0.5f - tw / 2 + lean, y - 0.034f, 0.5f + tw / 2 - lean, y - 0.034f, 0.5f + tw / 2, y, 0.5f - tw / 2, y};
        drawPoly(xy, 4, PANEL);
        if (running) Lamp(0.5f - tw / 2 + 0.022f / shape, y - 0.017f, 0.007f, Fade(PINK, 0.3f + 0.7f * Pulse(time)), shape);
        Write(running ? "MEASURING" : "BRAKE TO A STOP", 0.5f + (running ? 0.009f / shape : 0), y - 0.033f, 0.029f, colour, 1, BOLD, tw - (running ? 0.07f : 0.03f) / shape);
        float share = live.redline > 0 ? std::clamp(live.rpm / live.redline, 0.0f, 1.0f) : 0, left = x + w * 0.03f, wide = w * 0.94f;
        drawRect(left, y + 0.058f, wide, 0.010f, 0x8A8A9080);
        drawRect(left, y + 0.058f, wide * share, 0.010f, share > 0.94f ? RED : WHITE);
        GearText(live.gear, gear);
        snprintf(text, sizeof(text), "%.0f %s", units.Speed(live.speed), units.SpeedName());
        Write(text, left, y + 0.010f, 0.040f, WHITE, 0, BOLD);
        snprintf(text, sizeof(text), "%.0f RPM", live.rpm);
        Write(gear, 0.5f - 0.075f / shape, y + 0.010f, 0.040f, PINK, 1, BOLD);
        Write(text, 0.5f - 0.045f / shape, y + 0.014f, 0.033f, SOFT, 0, BOLD);
        snprintf(text, sizeof(text), "%.1f s", seconds);
        Write(text, left + wide, y + 0.010f, 0.040f, WHITE, 2, BOLD);
        return;
    }
    if (state == dyno::DONE) {
        int n = 0;
        text[0] = 0;
        if (r.valid) n = snprintf(text, sizeof(text), r.partial ? "%.0f+ %s    %.0f+ %s" : "%.0f %s    %.0f %s", units.Power(r.peakPower), units.PowerName(), units.Torque(r.peakTorque), units.TorqueName());
        for (int test : {TEST_FULL, TEST_SHORT}) {
            const TestInfo& info = TestOf(test, units);
            if (r.*info.value <= 0) continue;
            char reached[48];
            snprintf(reached, sizeof(reached), "%s in %.2f s", info.name, r.*info.value);
            snprintf(text + n, sizeof(text) - n, "%s%s", n ? "    " : "", maze::T(reached).c_str());
            break;
        }
    } else if (state == dyno::READY && !phone) snprintf(text, sizeof(text), lights >= 0 && lights < 4 ? "WAIT FOR GREEN" : "FULL THROTTLE!");
    else {
        Told told = StateText(state, live.inCar);
        snprintf(text, sizeof(text), "%s", Upper(state == dyno::TOO_SHORT ? std::string(told.title) + ". " + told.now : told.now).c_str());
    }
    Write(text, 0.5f, y + h * 0.26f, h * 0.46f, state == dyno::READY ? lights >= 0 && lights < 4 ? AMBER : GREEN : WHITE, 1, BOLD, w * 0.94f);
}

} // namespace screens
