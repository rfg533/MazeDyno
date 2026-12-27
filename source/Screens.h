// What the phone and the strip on the screen show, in the colours of Maze Speedworks. Only ViceHook's drawing calls.
#pragma once
#include <cstdio>
#include "Dyno.h"

namespace screens {

constexpr uint32_t WHITE = 0xFFF0FAFF, PINK = 0xFF4FB4FF, SOFT_PINK = 0xFF8FD0FF, TEAL = 0x5FFFF0FF, YELLOW = 0xFFD27AFF, SOFT = 0xD9C6EEFF, CARD = 0x2A0B4FE0, EDGE = 0x7C3A9CFF;
constexpr int BOLD = 2, PLAIN = 3;

struct Live {
    bool inCar = false, hasRpm = false;
    float rpm = 0, redline = 0, idle = 0, speed = 0;
    int gear = 0;
};

// The phone's screen is 512 by 1024, so everything below is in its pixels.
inline void Box(float x, float y, float w, float h, uint32_t c) { drawRect(x / 512, y / 1024, w / 512, h / 1024, c); }
inline void Text(const char* t, float x, float y, float size, uint32_t c, int align = 0, int font = BOLD) { drawTextFont(t, x / 512, y / 1024, size / 1024, c, align, font); }
inline void Line(float x1, float y1, float x2, float y2, float w, uint32_t c) { drawLine(x1 / 512, y1 / 1024, x2 / 512, y2 / 1024, w / 1024, c); }

inline uint32_t Mix(uint32_t a, uint32_t b, float t) {
    uint32_t out = 0;
    for (int s = 0; s < 32; s += 8) {
        float x = (float)(a >> s & 255), y = (float)(b >> s & 255);
        out |= (uint32_t)(x + (y - x) * t + 0.5f) << s;
    }
    return out;
}

// Yellow, orange, pink, as on the logo's brake disc.
inline uint32_t Sun(float t) {
    if (t < 0.45f) return Mix(0xFFF0A0FF, 0xFFB84DFF, t / 0.45f);
    if (t < 0.75f) return Mix(0xFFB84DFF, 0xFF5F8FFF, (t - 0.45f) / 0.3f);
    return Mix(0xFF5F8FFF, 0xD72C96FF, std::min(1.0f, (t - 0.75f) / 0.25f));
}

inline void Card(float x, float y, float w, float h) {
    Box(x, y, w, h, EDGE);
    Box(x + 2, y + 2, w - 4, h - 4, 0x1D0838FF);
}

inline void Back(int logo) {
    for (int i = 0; i < 32; i++) Box(0, i * 32.0f, 512, 32.5f, Mix(0x45157AFF, 0x17062AFF, std::min(1.0f, i / 22.0f)));
    if (logo >= 0) drawImage(logo, 26 / 512.0f, 52 / 1024.0f, 460 / 512.0f, 115 / 1024.0f, 1);
    else Text("Maze Dyno", 256, 80, 60, WHITE, 1);
}

// What the player chose on the HUD page.
constexpr int PAGES = 3;
enum HudItem { HUD_REVS, HUD_SPEED, HUD_POWER, HUD_TORQUE, HUD_BEST, HUD_ITEMS };
constexpr const char* HUD_NAMES[HUD_ITEMS] = {"Revs and gear", "Speed", "Live power", "Live torque", "Last result"};
constexpr const char* HUD_KEYS[HUD_ITEMS] = {"RevsAndGear", "Speed", "LivePower", "LiveTorque", "LastResult"};
constexpr const char* PLACES[] = {"Top left", "Top right", "Bottom left", "Bottom right", "Bottom centre"};
constexpr int PLACE_COUNT = 5, HUD_ROWS = HUD_ITEMS + 2; // the switch, the items, the place

struct Hud {
    bool on = false;
    bool items[HUD_ITEMS] = {true, true, true, false, true};
    int place = 1;

    void Choose(int row) {
        if (row == 0) on = !on;
        else if (row <= HUD_ITEMS) items[row - 1] = !items[row - 1];
        else place = (place + 1) % PLACE_COUNT;
    }
};

inline void Foot(int page, const char* action) {
    Card(28, 880, 456, 62);
    Text(action, 256, 894, 30, TEAL, 1);
    for (int i = 0; i < PAGES; i++) Box(218 + i * 28.0f, 962, 20, 6, i == page ? PINK : EDGE);
    Text("<", 60, 948, 30, SOFT, 1);
    Text(">", 452, 948, 30, SOFT, 1);
}

inline const char* ActionText(dyno::State s) {
    return s == dyno::STOPPING || s == dyno::READY || s == dyno::RUNNING ? "Select: cancel" : s == dyno::DONE || s == dyno::TOO_SHORT ? "Select: run again" : "Select: start a run";
}

inline const char* StateText(dyno::State s, bool inCar) {
    if (!inCar) return "Get in a car to start";
    switch (s) {
    case dyno::STOPPING: return "Stop the car";
    case dyno::READY: return "Ready. Full throttle!";
    case dyno::RUNNING: return "Measuring. Brake to end";
    case dyno::DONE: return "Done. See the graph";
    case dyno::TOO_SHORT: return "Too short. Hold it longer";
    default: return "Find a long, flat road";
    }
}

inline void GearText(int gear, char (&out)[8]) { snprintf(out, sizeof(out), gear > 0 ? "%d" : gear < 0 ? "R" : "N", gear); }

inline void LivePage(int logo, const Live& live, dyno::State state) {
    Back(logo);
    // Rev counter: 240 degrees, 48 pieces.
    constexpr float CX = 256, CY = 400, OUTER = 196, INNER = 160;
    float top = live.redline > 0 ? live.redline * 1.08f : 8000;
    float share = std::clamp(live.rpm / top, 0.0f, 1.0f);
    for (int i = 0; i < 48; i++) {
        float at = (i + 0.5f) / 48;
        float a = (150 + 240.0f * (i + 0.08f) / 48) * 3.14159265f / 180, b = (150 + 240.0f * (i + 0.92f) / 48) * 3.14159265f / 180;
        float xy[8] = {CX + INNER * cosf(a), CY + INNER * sinf(a), CX + OUTER * cosf(a), CY + OUTER * sinf(a), CX + OUTER * cosf(b), CY + OUTER * sinf(b), CX + INNER * cosf(b), CY + INNER * sinf(b)};
        for (int k = 0; k < 8; k += 2) xy[k] /= 512, xy[k + 1] /= 1024;
        bool red = live.redline > 0 && at * top > live.redline;
        drawPoly(xy, 4, at <= share && live.hasRpm ? Sun(at) : red ? 0x8A2380FF : 0x3A1168FF);
    }
    char text[64], gear[8];
    GearText(live.gear, gear);
    Text(live.inCar ? gear : "-", CX, 280, 130, WHITE, 1);
    if (live.hasRpm) snprintf(text, sizeof(text), "%.0f", live.rpm);
    else snprintf(text, sizeof(text), "-");
    Text(text, CX, 424, 60, TEAL, 1);
    Text("rpm", CX, 486, 28, SOFT, 1, PLAIN);
    Card(28, 560, 220, 130);
    Card(264, 560, 220, 130);
    snprintf(text, sizeof(text), "%.0f", live.speed * dyno::KMH);
    Text(text, 138, 572, 62, WHITE, 1);
    Text("km/h", 138, 642, 26, SOFT, 1, PLAIN);
    snprintf(text, sizeof(text), live.redline > 0 ? "%.0f" : "-", live.redline);
    Text(text, 374, 572, 62, WHITE, 1);
    Text("redline", 374, 642, 26, SOFT, 1, PLAIN);
    Text(StateText(state, live.inCar), 256, 738, 42, state == dyno::READY ? TEAL : SOFT_PINK, 1);
    Text("Start from a standstill, hold full", 256, 796, 25, SOFT, 1, PLAIN);
    Text("throttle, then brake.", 256, 826, 25, SOFT, 1, PLAIN);
    Foot(0, ActionText(state));
}

inline float Round(float v, float step) { return std::ceil(v / step) * step; }

inline void Curve(const dyno::Result& r, bool power, float x, float y, float w, float h, float low, float high, float most, uint32_t c, float width) {
    for (size_t i = 1; i < r.curve.size(); i++) {
        auto& a = r.curve[i - 1];
        auto& b = r.curve[i];
        auto px = [&](const dyno::Point& p) { return x + w * (p.rpm - low) / (high - low); };
        auto py = [&](const dyno::Point& p) { return y + h * (1 - (power ? p.power / dyno::HP : p.torque) / most); };
        Line(px(a), py(a), px(b), py(b), width, c);
    }
}

// "+12" in teal when it got better, pink when it got worse.
inline void Change(float now, float before, bool lessIsBetter, const char* format, float x, float y) {
    if (now <= 0 || before <= 0) return;
    char text[32];
    float d = now - before;
    snprintf(text, sizeof(text), format, d);
    Text(text, x, y, 26, (lessIsBetter ? d <= 0 : d >= 0) ? TEAL : SOFT_PINK, 2);
}

inline void GraphPage(int logo, const dyno::Result* now, const dyno::Result* before, dyno::State state) {
    Back(logo);
    if (!now) {
        Text("No run yet", 256, 420, 54, WHITE, 1);
        Text("Your power graph shows up here.", 256, 492, 27, SOFT, 1, PLAIN);
        Foot(1, ActionText(state));
        return;
    }
    char text[80];
    constexpr float X = 44, Y = 226, W = 424, H = 300;
    Card(28, 186, 456, 384);
    if (now->valid) {
        float low = now->curve.front().rpm, high = now->curve.back().rpm, most = std::max(now->peakPower / dyno::HP, now->peakTorque);
        bool compare = before && before->valid;
        if (compare) {
            low = std::min(low, before->curve.front().rpm), high = std::max(high, before->curve.back().rpm);
            most = std::max(most, std::max(before->peakPower / dyno::HP, before->peakTorque));
        }
        low = std::floor(low / 1000) * 1000, high = Round(high, 1000);
        float step = most > 800 ? 200.0f : most > 300 ? 100.0f : 50.0f;
        most = Round(most * 1.02f, step);
        for (float v = 0; v <= most + 1; v += step) {
            float y = Y + H * (1 - v / most);
            Box(X, y, W, 1.5f, 0x5A2A80FF);
            if (v > 0 && v < most) snprintf(text, sizeof(text), "%.0f", v), Text(text, X + 2, y - 20, 18, 0xA98BC8FF, 0, PLAIN);
        }
        float every = high - low > 6000 ? 2000.0f : 1000.0f;
        for (float v = low; v <= high + 1; v += every) {
            snprintf(text, sizeof(text), "%.0f", v / 1000);
            Text(text, X + W * (v - low) / (high - low), Y + H + 2, 20, SOFT, 1, PLAIN);
        }
        if (compare) {
            Curve(*before, false, X, Y, W, H, low, high, most, 0x5FFFF060, 2.5f);
            Curve(*before, true, X, Y, W, H, low, high, most, 0xFF4FB470, 2.5f);
        }
        Curve(*now, false, X, Y, W, H, low, high, most, TEAL, 5);
        Curve(*now, true, X, Y, W, H, low, high, most, PINK, 5);
        Box(44, 206, 22, 6, PINK);
        Text("Power, hp", 72, 194, 22, WHITE, 0, PLAIN);
        Box(196, 206, 22, 6, TEAL);
        Text("Torque, Nm", 224, 194, 22, WHITE, 0, PLAIN);
        Text("x1000 rpm", 256, 549, 17, SOFT, 1, PLAIN);
    } else {
        Text("No graph from this run", 256, 330, 38, WHITE, 1);
        Text("Hold full throttle through a gear.", 256, 384, 24, SOFT, 1, PLAIN);
    }
    struct Row { const char* name; float now, before; const char *format, *change; bool less; float rpm; };
    const dyno::Result none{};
    const dyno::Result& old = before ? *before : none;
    Row rows[] = {
        {"Power", now->peakPower / dyno::HP, old.peakPower / dyno::HP, "%.0f hp", "%+.0f", false, now->peakPowerRpm},
        {"Torque", now->peakTorque, old.peakTorque, "%.0f Nm", "%+.0f", false, now->peakTorqueRpm},
        {"0-50 km/h", now->to50, old.to50, "%.2f s", "%+.2f", true, 0},
        {"0-100 km/h", now->to100, old.to100, "%.2f s", "%+.2f", true, 0},
    };
    for (int i = 0; i < 4; i++) {
        float y = 586 + i * 60.0f;
        Text(rows[i].name, 40, y + 6, 30, SOFT_PINK);
        if (rows[i].now > 0) snprintf(text, sizeof(text), rows[i].format, rows[i].now);
        else snprintf(text, sizeof(text), "-");
        Text(text, 372, y, 40, WHITE, 2);
        Change(rows[i].now, rows[i].before, rows[i].less, rows[i].change, 474, y + 10);
        Box(40, y + 53, 434, 1.5f, 0x5A2A80FF);
    }
    Text(before ? "Compared with this car's run before." : "For comparing runs. Results are kept.", 256, 838, 23, SOFT, 1, PLAIN);
    Foot(1, ActionText(state));
}

inline void HudPage(int logo, const Hud& hud, int row) {
    Back(logo);
    Text("HUD while driving", 256, 190, 44, WHITE, 1);
    for (int i = 0; i < HUD_ROWS; i++) {
        float y = 254 + i * 80.0f + (i ? 10 : 0) + (i == HUD_ROWS - 1 ? 10 : 0);
        bool chosen = i == row, place = i == HUD_ROWS - 1, on = i == 0 ? hud.on : !place && hud.items[i - 1];
        Box(28, y, 456, 70, chosen ? PINK : EDGE);
        Box(chosen ? 32.0f : 30.0f, y + (chosen ? 4 : 2), chosen ? 448.0f : 452.0f, chosen ? 62.0f : 66.0f, chosen ? 0x45157AFF : 0x1D0838FF);
        Text(i == 0 ? "Show the HUD" : place ? "Place" : HUD_NAMES[i - 1], 50, y + 16, 33, i && !hud.on ? SOFT : WHITE);
        if (place) {
            Text(PLACES[hud.place], 462, y + 17, 31, TEAL, 2);
            continue;
        }
        Box(388, y + 20, 74, 30, on ? TEAL : EDGE);
        Box(390, y + 22, 70, 26, on ? 0x0E6F74FF : 0x17062AFF);
        Box(on ? 430.0f : 394.0f, y + 26, 26, 18, on ? WHITE : SOFT);
    }
    Foot(2, row == HUD_ROWS - 1 ? "Select: move it" : "Select: on or off");
}

// The panel on the game's screen. It is as high as what the player chose.
inline void DrawHud(const Hud& hud, const Live& live, float power, float torque, const dyno::Result* last, float shape) {
    struct Cell { const char *name; char value[32]; };
    Cell cells[4];
    int count = 0;
    auto add = [&](const char* name, const char* format, float v) { cells[count].name = name, snprintf(cells[count++].value, 32, format, v); };
    if (hud.items[HUD_SPEED]) add("km/h", "%.0f", live.speed * dyno::KMH);
    if (hud.items[HUD_POWER]) add("hp", "%.0f", power / dyno::HP);
    if (hud.items[HUD_TORQUE]) add("Nm", "%.0f", torque);
    bool revs = hud.items[HUD_REVS], best = hud.items[HUD_BEST] && last;
    if (!count && !revs && !best) return;
    constexpr float REVS = 0.062f, CELLS = 0.066f, BEST = 0.034f, PAD = 0.008f;
    float h = 2 * PAD + (revs ? REVS : 0) + (count ? CELLS : 0) + (best ? BEST : 0), w = 0.30f / shape;
    float x = hud.place == 4 ? 0.5f - w / 2 : hud.place % 2 ? 1 - w - 0.03f / shape : 0.03f / shape;
    float y = hud.place < 2 ? 0.045f : 0.955f - h, edge = 0.002f, in = 0.012f / shape;
    drawRect(x, y, w, h, 0xFF5FB8E0);
    drawRect(x + edge / shape, y + edge, w - 2 * edge / shape, h - 2 * edge, 0x2B0D5CE0);
    y += PAD;
    char text[96], gear[8];
    if (revs) {
        GearText(live.gear, gear);
        drawTextFont(gear, x + in + 0.015f / shape, y - 0.004f, 0.056f, WHITE, 1, BOLD);
        float top = live.redline > 0 ? live.redline : 7000, left = x + in + 0.042f / shape, wide = w - 2 * in - 0.042f / shape;
        float share = std::clamp(live.rpm / top, 0.0f, 1.0f);
        for (int i = 0; i < 24; i++) {
            float at = (i + 0.5f) / 24;
            drawRect(left + wide * i / 24, y + 0.004f, wide / 24 * 0.8f, 0.018f, at <= share ? Sun(at) : 0x4A1F78FF);
        }
        if (live.hasRpm) snprintf(text, sizeof(text), "%.0f rpm", live.rpm);
        else snprintf(text, sizeof(text), "no revs");
        drawTextFont(text, left + wide, y + 0.026f, 0.024f, TEAL, 2, BOLD);
        y += REVS;
    }
    for (int i = 0; i < count; i++) {
        float cx = x + w * (i + 0.5f) / count;
        drawTextFont(cells[i].value, cx, y - 0.002f, 0.042f, i ? YELLOW : WHITE, 1, BOLD);
        drawTextFont(cells[i].name, cx, y + 0.041f, 0.018f, SOFT, 1, PLAIN);
    }
    if (count) y += CELLS;
    if (best) {
        int n = 0;
        text[0] = 0;
        if (last->valid) n = snprintf(text, sizeof(text), "Last: %.0f hp", last->peakPower / dyno::HP);
        if (last->to100) snprintf(text + n, sizeof(text) - n, "%s0-100 %.2f s", n ? "   " : "Last: ", last->to100);
        else if (last->to50) snprintf(text + n, sizeof(text) - n, "%s0-50 %.2f s", n ? "   " : "Last: ", last->to50);
        drawTextFont(text, x + w / 2, y + 0.003f, 0.023f, SOFT_PINK, 1, BOLD);
    }
}

// Under our tile while it has focus: the game shows no name for it.
inline void NamePage() {
    Box(156, 868, 200, 52, PINK);
    Box(158, 870, 196, 48, 0x2A0B4FFF);
    Text("Maze Dyno", 256, 876, 32, WHITE, 1);
}

// The strip on the game's screen, for when the phone is away. Shape is the window's width to height.
inline void Strip(const Live& live, dyno::State state, const dyno::Result& r, double seconds, float shape) {
    float h = 0.075f, w = 0.62f / shape, x = 0.5f - w / 2, y = 0.045f, edge = 0.002f;
    drawRect(x, y, w, h, 0xFF5FB8FF);
    drawRect(x + edge / shape, y + edge, w - 2 * edge / shape, h - 2 * edge, 0x2B0D5CF2);
    char text[128], gear[8];
    if (state == dyno::RUNNING) {
        float share = live.redline > 0 ? std::clamp(live.rpm / live.redline, 0.0f, 1.0f) : 0;
        for (int i = 0; i < 40; i++)
            drawRect(x + w * (0.03f + 0.94f * i / 40), y + h * 0.68f, w * 0.94f / 40 * 0.82f, h * 0.17f, (i + 0.5f) / 40 <= share ? Sun((i + 0.5f) / 40) : 0x3A1168FF);
        GearText(live.gear, gear);
        snprintf(text, sizeof(text), "%.0f km/h", live.speed * dyno::KMH);
        drawTextFont(text, x + w * 0.03f, y + h * 0.13f, h * 0.42f, WHITE, 0, BOLD);
        snprintf(text, sizeof(text), "gear %s   %.0f rpm", gear, live.rpm);
        drawTextFont(text, 0.5f, y + h * 0.17f, h * 0.36f, TEAL, 1, BOLD);
        snprintf(text, sizeof(text), "%.1f s", seconds);
        drawTextFont(text, x + w * 0.97f, y + h * 0.13f, h * 0.42f, WHITE, 2, BOLD);
        return;
    }
    if (state == dyno::DONE) {
        int n = 0;
        if (r.valid) n = snprintf(text, sizeof(text), "%.0f hp    %.0f Nm", r.peakPower / dyno::HP, r.peakTorque);
        if (r.to100) snprintf(text + n, sizeof(text) - n, "%s0-100 in %.2f s", n ? "    " : "", r.to100);
        else if (r.to50) snprintf(text + n, sizeof(text) - n, "%s0-50 in %.2f s", n ? "    " : "", r.to50);
    } else snprintf(text, sizeof(text), "%s", StateText(state, live.inCar));
    drawTextFont(text, 0.5f, y + h * 0.26f, h * 0.46f, state == dyno::READY ? TEAL : WHITE, 1, BOLD);
}

} // namespace screens
