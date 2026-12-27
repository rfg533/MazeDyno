// What the phone and the strip on the screen show, in the colours of Maze Speedworks. Only ViceHook's drawing calls.
#pragma once
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "Dyno.h"
#include "Names.h"

namespace screens {

constexpr uint32_t WHITE = 0xFFF0FAFF, PINK = 0xFF4FB4FF, SOFT_PINK = 0xFF8FD0FF, TEAL = 0x5FFFF0FF, YELLOW = 0xFFD27AFF, SOFT = 0xD9C6EEFF, CARD = 0x2A0B4FE0, EDGE = 0x7C3A9CFF;
constexpr uint32_t GREEN = 0x4DFF8AFF, AMBER = 0xFFB020FF;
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

// ---- Units ----

enum UnitKind { UNITS_METRIC, UNITS_KW, UNITS_US, UNIT_KINDS };
constexpr const char* UNIT_NAMES[UNIT_KINDS] = {"km/h, hp, Nm", "km/h, kW, Nm", "mph, hp, lb-ft"};

struct Units {
    int kind = UNITS_METRIC;

    bool Miles() const { return kind == UNITS_US; }
    float Speed(float v) const { return v * (Miles() ? dyno::MPH : dyno::KMH); }
    const char* SpeedName() const { return Miles() ? "mph" : "km/h"; }
    float Power(float w) const { return w / (kind == UNITS_KW ? 1000.0f : dyno::HP); }
    const char* PowerName() const { return kind == UNITS_KW ? "kW" : "hp"; }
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
enum Page { PAGE_LIVE, PAGE_GRAPH, PAGE_TIMES, PAGE_RANK, PAGE_HUD, PAGES };
enum HudItem { HUD_REVS, HUD_SPEED, HUD_POWER, HUD_TORQUE, HUD_BEST, HUD_ITEMS };
constexpr const char* HUD_NAMES[HUD_ITEMS] = {"Revs and gear", "Speed", "Live power", "Live torque", "Last result"};
constexpr const char* HUD_KEYS[HUD_ITEMS] = {"RevsAndGear", "Speed", "LivePower", "LiveTorque", "LastResult"};
constexpr const char* PLACES[] = {"Top left", "Top right", "Bottom left", "Bottom right", "Bottom centre"};
constexpr int PLACE_COUNT = 5;
enum HudRow { ROW_SHOW, ROW_ITEMS, ROW_PLACE = ROW_ITEMS + HUD_ITEMS, ROW_OPACITY, ROW_LIGHTS, ROW_FRAME, ROW_UNITS, HUD_ROWS };
constexpr int OPACITY_STEP = 20;

struct Hud {
    bool on = false;
    bool items[HUD_ITEMS] = {true, true, true, false, true};
    int place = 1, opacity = 100; // opacity of the panel, in percent
    bool lights = true, frame = true;
    Units units;

    void Choose(int row) {
        if (row == ROW_SHOW) on = !on;
        else if (row < ROW_PLACE) items[row - ROW_ITEMS] = !items[row - ROW_ITEMS];
        else if (row == ROW_PLACE) place = (place + 1) % PLACE_COUNT;
        else if (row == ROW_OPACITY) opacity = opacity < OPACITY_STEP ? 100 : opacity - OPACITY_STEP;
        else if (row == ROW_LIGHTS) lights = !lights;
        else if (row == ROW_FRAME) frame = !frame;
        else units.kind = (units.kind + 1) % UNIT_KINDS;
    }
};

// Small print at the bottom of every page: the version and the author.
inline const char* g_about = "";
inline void About() { Text(g_about, 256, 988, 19, 0x9A86B8FF, 1, PLAIN); }

// The big button at the bottom: what select does now. FULL is the filled one that starts a run. Two small arrows when up and
// down choose between several actions.
inline void Foot(int page, const char* action, bool several = false, bool full = false) {
    constexpr float Y = 868, H = 80;
    if (full) {
        for (int i = 0; i < 24; i++) Box(28 + i * 19.0f, Y, 19.2f, H, Mix(0xFF3FA4FF, 0xFF9A4DFF, i / 23.0f));
        Box(28, Y, 456, 4, 0xFFE3F4FF);
        Box(28, Y + H - 4, 456, 4, 0x7A1450FF);
        // A play sign beside the word.
        float width = (float)strlen(action) * 23, left = (several ? 240.0f : 256.0f) - width / 2 - 30;
        float xy[6] = {left / 512, (Y + 23) / 1024, (left + 28) / 512, (Y + 40) / 1024, left / 512, (Y + 57) / 1024};
        drawPoly(xy, 3, WHITE);
        Text(action, several ? 262.0f : 278.0f, Y + 12, 52, WHITE, 1);
    } else {
        Card(28, Y, 456, H);
        Text(action, several ? 240.0f : 256.0f, Y + 23, 32, TEAL, 1);
    }
    for (int i = 0; several && i < 2; i++) {
        float y = i ? Y + 47 : Y + 33, tip = i ? 12.0f : -12.0f;
        float xy[6] = {446 / 512.0f, y / 1024, 470 / 512.0f, y / 1024, 458 / 512.0f, (y + tip) / 1024};
        drawPoly(xy, 3, full ? WHITE : SOFT_PINK);
    }
    for (int i = 0; i < PAGES; i++) Box(256 - (int)PAGES * 14.0f + 4 + i * 28.0f, 970, 20, 6, i == page ? PINK : EDGE);
    About();
    Text("<", 60, 954, 30, SOFT, 1);
    Text(">", 452, 954, 30, SOFT, 1);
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
    else return Foot(page, "START RUN", several, true);
    Foot(page, text, several);
}

inline const char* StateText(dyno::State s, bool inCar) {
    if (!inCar) return "No car";
    switch (s) {
    case dyno::STOPPING: return "Stop the car";
    case dyno::READY: return "Ready. Put the phone away";
    case dyno::RUNNING: return "MEASURING. Full throttle!";
    case dyno::BRAKING: return "Now brake to a stop!";
    case dyno::DONE: return "Done. See the graph";
    case dyno::TOO_SHORT: return "Too short. Hold it longer";
    default: return "Find a long, flat road";
    }
}

// ---- The message about a newer version, over the pages ----

// How many answers it has. The first is Download or Try again, the second Ignore. Else there is only one, which closes it.
inline int NewsAnswers(int state) { return state == NEWS_OUT || state == NEWS_FAILED ? 2 : 1; }

inline void NewsPage(int logo, const Update& update, int answer) {
    Back(logo);
    char text[64];
    Card(28, 200, 456, 470);
    const char* title = update.state == NEWS_LOADING ? "Downloading" : update.state == NEWS_READY ? "Ready" : update.state == NEWS_FAILED ? "Download failed" : "New version";
    Text(title, 256, 232, 50, update.state == NEWS_READY ? GREEN : update.state == NEWS_FAILED ? AMBER : SOFT_PINK, 1);
    Text(update.tag, 256, 300, 130, WHITE, 1);
    snprintf(text, sizeof(text), "You have %s", update.mine);
    if (update.state != NEWS_LOADING) Text(text, 256, 448, 30, TEAL, 1);
    const char *first = "Your results and settings", *second = "are kept.";
    if (update.state == NEWS_LOADING) {
        float share = std::clamp(update.share, 0.0f, 1.0f);
        Box(60, 460, 392, 26, EDGE);
        Box(62, 462, 388, 22, 0x17062AFF);
        for (int i = 0; i < 40; i++) if ((i + 0.5f) / 40 <= share) Box(63 + i * 9.7f, 464, 8, 18, Sun((i + 0.5f) / 40));
        first = "You can keep playing.", second = "";
    } else if (update.state == NEWS_READY) first = "It starts when you", second = "start the game again.";
    else if (update.state == NEWS_FAILED) first = "Nothing was changed.", second = "MazeDyno.log says why.";
    Text(first, 256, 540, 28, SOFT, 1, PLAIN);
    Text(second, 256, 576, 28, SOFT, 1, PLAIN);
    const char* answers[2] = {update.state == NEWS_OUT ? "DOWNLOAD" : update.state == NEWS_FAILED ? "TRY AGAIN" : update.state == NEWS_READY ? "OK" : "HIDE", "IGNORE"};
    int count = NewsAnswers(update.state);
    for (int i = 0; i < count; i++) {
        float y = 700 + i * 104.0f;
        if (i == answer) for (int k = 0; k < 24; k++) Box(28 + k * 19.0f, y, 19.2f, 88, Mix(0xFF3FA4FF, 0xFF9A4DFF, k / 23.0f));
        else Card(28, y, 456, 88);
        Text(answers[i], 256, y + 18, 50, i == answer ? WHITE : SOFT, 1);
    }
    Text(count > 1 ? "Up and down choose, select confirms." : "Press select.", 256, 926, 23, SOFT, 1, PLAIN);
    About();
}

inline void GearText(int gear, char (&out)[8]) { snprintf(out, sizeof(out), gear > 0 ? "%d" : gear < 0 ? "R" : "N", gear); }

inline void LivePage(int logo, const Live& live, dyno::State state, int action, const Update& update, const Units& units) {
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
    snprintf(text, sizeof(text), "%.0f", units.Speed(live.speed));
    Text(text, 138, 572, 62, WHITE, 1);
    Text(units.SpeedName(), 138, 642, 26, SOFT, 1, PLAIN);
    snprintf(text, sizeof(text), live.redline > 0 ? "%.0f" : "-", live.redline);
    Text(text, 374, 572, 62, WHITE, 1);
    Text("redline", 374, 642, 26, SOFT, 1, PLAIN);
    Text(StateText(state, live.inCar), 256, 724, 42, state == dyno::READY || state == dyno::RUNNING || state == dyno::BRAKING ? TEAL : SOFT_PINK, 1);
    const char *first = "From a standstill, hold full throttle.", *second = "Then brake hard to a stop.";
    if (update.state != NEWS_NONE && !(state == dyno::STOPPING || state == dyno::READY || state == dyno::RUNNING || state == dyno::BRAKING)) {
        const char* news[] = {"", "Version %s is out.", "Downloading version %s: %.0f%%", "Version %s is ready.", "Version %s didn't download."};
        snprintf(text, sizeof(text), news[update.state], update.tag, update.share * 100);
        first = text;
        second = update.state == NEWS_OUT ? "Open the app again to get it." : update.state == NEWS_LOADING ? "You can keep playing." : update.state == NEWS_READY ? "It starts with the next game." : "Open the app again to retry.";
    }
    Text(first, 256, 784, 25, SOFT, 1, PLAIN);
    Text(second, 256, 814, 25, SOFT, 1, PLAIN);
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

// "+12" in teal when it got better, pink when it got worse.
inline void Change(float d, bool lessIsBetter, const char* format, float x, float y) {
    char text[32];
    snprintf(text, sizeof(text), format, d);
    Text(text, x, y, 26, (lessIsBetter ? d <= 0 : d >= 0) ? TEAL : SOFT_PINK, 2);
}

// Under the numbers: what they are compared with.
inline void Against(const dyno::Runs& runs, const char* note) {
    Text(runs.LastIsBase() ? "This run is the baseline." : note ? note : runs.hasBase ? "Compared with the baseline." : runs.hasBefore ? "Compared with the run before." : "For comparing runs. Results are kept.", 256, 828, 23, SOFT, 1, PLAIN);
}

inline void GraphPage(int logo, const dyno::Runs* runs, dyno::State state, int action, const Units& units, bool inCar) {
    const dyno::Result *now = runs && runs->hasLast ? &runs->last : nullptr, *before = now ? runs->Other() : nullptr;
    Back(logo);
    if (!now) {
        Text("No run yet", 256, 420, 54, WHITE, 1);
        Text("Your power graph shows up here.", 256, 492, 27, SOFT, 1, PLAIN);
        ActionFoot(PAGE_GRAPH, action, state, runs, inCar);
        return;
    }
    char text[80];
    constexpr float X = 44, Y = 226, W = 424, H = 300;
    Card(28, 186, 456, 384);
    if (now->valid) {
        float low = now->curve.front().rpm, high = now->curve.back().rpm, most = std::max(units.Power(now->peakPower), units.Torque(now->peakTorque));
        bool compare = before && before->valid;
        if (compare) {
            low = std::min(low, before->curve.front().rpm), high = std::max(high, before->curve.back().rpm);
            most = std::max(most, std::max(units.Power(before->peakPower), units.Torque(before->peakTorque)));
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
            Curve(*before, false, X, Y, W, H, low, high, most, units, 0x5FFFF060, 2.5f);
            Curve(*before, true, X, Y, W, H, low, high, most, units, 0xFF4FB470, 2.5f);
        }
        Curve(*now, false, X, Y, W, H, low, high, most, units, TEAL, 5);
        Curve(*now, true, X, Y, W, H, low, high, most, units, PINK, 5);
        Box(44, 206, 22, 6, PINK);
        snprintf(text, sizeof(text), "Power, %s", units.PowerName());
        Text(text, 72, 194, 22, WHITE, 0, PLAIN);
        Box(196, 206, 22, 6, TEAL);
        snprintf(text, sizeof(text), "Torque, %s", units.TorqueName());
        Text(text, 224, 194, 22, WHITE, 0, PLAIN);
        Text("x1000 rpm", 256, 549, 17, SOFT, 1, PLAIN);
    } else {
        Text("No graph from this run", 256, 330, 38, WHITE, 1);
        Text("Hold full throttle through a gear.", 256, 384, 24, SOFT, 1, PLAIN);
    }
    dyno::Shared shared = before ? dyno::Compare(*now, *before) : dyno::Shared{};
    struct Row { std::string name, value; bool compared; float change; const char* changed; bool less; };
    std::vector<Row> rows;
    char part[32];
    auto peak = [&](const char* name, float v, const char* unit, float change) {
        snprintf(part, sizeof(part), v > 0 ? "%.0f %s" : "-", v, unit);
        rows.push_back({name, part, v > 0 && shared.valid, change, "%+.0f", false});
    };
    peak("Power", units.Power(now->peakPower), units.PowerName(), units.Power(shared.power));
    peak("Torque", units.Torque(now->peakTorque), units.TorqueName(), units.Torque(shared.torque));
    for (int test : {TEST_FULL, TEST_QUARTER}) {
        const TestInfo& info = TestOf(test, units);
        float v = now->*info.value, old = before ? before->*info.value : 0;
        if (v > 0) TestText(test, v, units, false, part);
        else snprintf(part, sizeof(part), "-");
        rows.push_back({std::string(info.name) + info.unit, part, v > 0 && old > 0, v - old, "%+.2f", true});
    }
    for (int i = 0; i < 4; i++) {
        float y = 582 + i * 59.0f;
        Text(rows[i].name.c_str(), 40, y + 6, 30, SOFT_PINK);
        Text(rows[i].value.c_str(), 372, y, 40, WHITE, 2);
        if (rows[i].compared) Change(rows[i].change, rows[i].less, rows[i].changed, 474, y + 10);
        Box(40, y + 52, 434, 1.5f, 0x5A2A80FF);
    }
    const char* what = runs->hasBase ? "Baseline" : "Run before";
    if (shared.valid) snprintf(text, sizeof(text), "%s compared over %.0f-%.0f rpm.", what, shared.low, shared.high);
    else snprintf(text, sizeof(text), "%s: too few of the same revs.", what);
    Against(*runs, before && now->valid && before->valid ? text : nullptr);
    ActionFoot(PAGE_GRAPH, action, state, runs, inCar);
}

inline void TimesPage(int logo, const dyno::Runs* runs, dyno::State state, int action, const Units& units, bool inCar) {
    const dyno::Result *now = runs && runs->hasLast ? &runs->last : nullptr, *before = now ? runs->Other() : nullptr;
    Back(logo);
    if (!now) {
        Text("No run yet", 256, 420, 54, WHITE, 1);
        Text("Your times show up here.", 256, 492, 27, SOFT, 1, PLAIN);
        ActionFoot(PAGE_TIMES, action, state, runs, inCar);
        return;
    }
    char text[32], note[96], best[32];
    for (int i = 0; i <= TESTS; i++) {
        float y = 186 + i * 106.0f;
        Card(28, y, 456, 98);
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
        Text(name.c_str(), 46, y + 16, 31, SOFT_PINK);
        Text(note, 46, y + 56, 20, SOFT, 0, PLAIN);
        if (v > 0) write(v, false, text);
        else snprintf(text, sizeof(text), "-");
        bool change = v > 0 && old > 0;
        Text(text, 466, y + (change ? 8 : 24), 44, WHITE, 2);
        if (change) {
            write(v - old, true, text);
            Text(text, 466, y + 58, 26, (speed ? v >= old : v <= old) ? TEAL : SOFT_PINK, 2);
        }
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

constexpr int RANK_LINES = 9;

inline void RankPage(int logo, const std::vector<Ranked>& cars, int by, int first, const Units& units) {
    Back(logo);
    std::string title = by == RANK_POWER ? "Power" : TestOf(RankTest(by), units).name;
    if (by == RANK_FULL) title += TestOf(TEST_FULL, units).unit;
    Text(("Your cars: " + title).c_str(), 256, 186, 40, WHITE, 1);
    if (cars.empty()) {
        Text("No results yet", 256, 440, 50, WHITE, 1);
        Text("Run a car and it shows up here.", 256, 508, 27, SOFT, 1, PLAIN);
    }
    char text[64], value[32];
    for (int i = 0; i < RANK_LINES && first + i < (int)cars.size(); i++) {
        const Ranked& car = cars[first + i];
        int place = first + i + 1;
        float y = 246 + i * 64.0f;
        Box(28, y, 456, 57, car.driven ? PINK : EDGE);
        Box(30, y + 2, 452, 53, car.driven ? 0x45157AFF : 0x1D0838FF);
        snprintf(text, sizeof(text), "%d", place);
        Text(text, 62, y + 10, 36, place == 1 ? YELLOW : place <= 3 ? SOFT_PINK : SOFT, 1);
        if (by == RANK_POWER) snprintf(value, sizeof(value), "%.0f %s", units.Power(car.value), units.PowerName());
        else TestText(RankTest(by), car.value, units, false, value);
        // Long names get smaller, so they stay clear of the number.
        Text(car.name.c_str(), 96, y + (car.name.size() > 15 ? 17 : 13), car.name.size() > 20 ? 23.0f : car.name.size() > 15 ? 26.0f : 31.0f, WHITE);
        Text(value, 470, y + 12, 33, TEAL, 2);
    }
    if (cars.size() > RANK_LINES) {
        snprintf(text, sizeof(text), "%d to %d of %d. Up and down scroll.", first + 1, std::min(first + RANK_LINES, (int)cars.size()), (int)cars.size());
        Text(text, 256, 830, 23, SOFT, 1, PLAIN);
    } else if (!cars.empty()) Text("The best result of each car.", 256, 830, 23, SOFT, 1, PLAIN);
    int next = (by + 1) % RANK_KINDS;
    snprintf(text, sizeof(text), "Sort by %s", next == RANK_POWER ? "power" : next == RANK_BRAKE ? "braking" : TestOf(RankTest(next), units).name);
    Foot(PAGE_RANK, text, cars.size() > RANK_LINES);
}

inline void HudPage(int logo, const Hud& hud, int row) {
    Back(logo);
    Text("Settings", 256, 184, 42, WHITE, 1);
    char percent[16];
    snprintf(percent, sizeof(percent), "%d%%", hud.opacity);
    for (int i = 0; i < HUD_ROWS; i++) {
        float y = 240 + i * 56.0f;
        bool chosen = i == row, item = i >= ROW_ITEMS && i < ROW_PLACE;
        const char* value = i == ROW_PLACE ? PLACES[hud.place] : i == ROW_OPACITY ? percent : i == ROW_UNITS ? UNIT_NAMES[hud.units.kind] : nullptr;
        bool on = i == ROW_SHOW ? hud.on : i == ROW_LIGHTS ? hud.lights : i == ROW_FRAME ? hud.frame : item && hud.items[i - ROW_ITEMS];
        const char* name = i == ROW_SHOW ? "HUD while driving" : item ? HUD_NAMES[i - ROW_ITEMS] : i == ROW_PLACE ? "Place" : i == ROW_OPACITY ? "Background" :
                           i == ROW_LIGHTS ? "Start lights" : i == ROW_FRAME ? "Corner marks" : "Units";
        bool part = item || i == ROW_PLACE || i == ROW_OPACITY; // of the HUD
        Box(28, y, 456, 50, chosen ? PINK : EDGE);
        Box(chosen ? 32.0f : 30.0f, y + (chosen ? 4 : 2), chosen ? 448.0f : 452.0f, chosen ? 42.0f : 46.0f, chosen ? 0x45157AFF : 0x1D0838FF);
        Text(name, part ? 64.0f : 46.0f, y + 9, 28, part && !hud.on ? SOFT : WHITE);
        if (value) {
            Text(value, 466, y + 10, 26, TEAL, 2);
            continue;
        }
        Box(400, y + 13, 66, 25, on ? TEAL : EDGE);
        Box(402, y + 15, 62, 21, on ? 0x0E6F74FF : 0x17062AFF);
        Box(on ? 438.0f : 405.0f, y + 18, 23, 15, on ? WHITE : SOFT);
    }
    Foot(PAGE_HUD, row == ROW_PLACE ? "Move it" : row == ROW_OPACITY || row == ROW_UNITS ? "Change" : "On or off", true);
}

inline uint32_t Fade(uint32_t c, float share) { return (c & 0xFFFFFF00) | (uint32_t)((c & 255) * std::clamp(share, 0.0f, 1.0f) + 0.5f); }

// The colour of a running measurement, 0 when there is none.
inline uint32_t StateColour(dyno::State s) { return s == dyno::RUNNING ? PINK : s == dyno::BRAKING ? TEAL : s == dyno::READY ? AMBER : 0; }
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
    drawRect(x, y, w, h, shown == 4 ? GREEN : 0xFF5FB8FF);
    drawRect(x + edge / shape, y + edge, w - 2 * edge / shape, h - 2 * edge, 0x17062AF2);
    for (int i = 0; i < 3; i++) {
        float cx = 0.5f + (i - 1) * 0.112f / shape, cy = y + h / 2;
        bool lit = i < shown;
        uint32_t c = shown == 4 ? GREEN : AMBER;
        if (lit) Lamp(cx, cy, 0.052f, Fade(c, 0.28f), shape);
        Lamp(cx, cy, 0.042f, lit ? c : 0x3A1168FF, shape);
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
        for (int i = 0; i < 24; i++) drawRect(x + w * i / 24, y, w / 24, h, Fade(0x17062AE0, show * sinf((i + 0.5f) / 24 * 3.14159265f)));
        drawTextFont(c.name.c_str(), 0.5f, y + 0.008f, 0.032f, Fade(SOFT_PINK, show), 1, BOLD);
        drawTextFont(c.value.c_str(), 0.5f, y + 0.037f, 0.076f, Fade(WHITE, show), 1, BOLD);
        if (!c.note.empty()) drawTextFont(c.note.c_str(), 0.5f, y + 0.12f, 0.029f, Fade(c.noteColour, show), 1, BOLD);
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
    c.note = std::string(change) + (runs->hasBase ? " to the baseline" : " to the last run"), c.noteColour = d <= 0 ? TEAL : SOFT_PINK;
    return c;
}

// The records a run beat, in the units the player reads. Empty when none of them shows.
inline Callout RecordCallout(uint32_t beaten, const std::string& car, const Units& units) {
    std::string list;
    for (int i = 0; i < dyno::RECORD_COUNT; i++) {
        if (!(beaten >> i & 1)) continue;
        const char* name = dyno::RECORDS[i].value == &dyno::Result::peakPower ? "Power" : nullptr;
        for (int test : {TEST_FULL, TEST_HIGH, TEST_QUARTER, TEST_BRAKE}) if (TestOf(test, units).value == dyno::RECORDS[i].value) name = TestOf(test, units).name;
        if (name) list += (list.empty() ? "" : ", ") + std::string(name);
    }
    return {car, list.empty() ? "" : "NEW RECORD!", list, YELLOW};
}

// The panel on the game's screen. It is as high as what the player chose.
inline void DrawHud(const Hud& hud, const Live& live, float power, float torque, const dyno::Result* last, float shape, dyno::State state = dyno::IDLE, double time = 0) {
    const Units& units = hud.units;
    float back = hud.opacity / 100.0f;
    struct Cell { const char *name; char value[32]; };
    Cell cells[4];
    int count = 0;
    auto add = [&](const char* name, const char* format, float v) { cells[count].name = name, snprintf(cells[count++].value, 32, format, v); };
    if (hud.items[HUD_SPEED]) add(units.SpeedName(), "%.0f", units.Speed(live.speed));
    if (hud.items[HUD_POWER]) add(units.PowerName(), "%.0f", units.Power(power));
    if (hud.items[HUD_TORQUE]) add(units.TorqueName(), "%.0f", units.Torque(torque));
    bool revs = hud.items[HUD_REVS], best = hud.items[HUD_BEST] && last;
    if (!count && !revs && !best) return;
    constexpr float REVS = 0.062f, CELLS = 0.066f, BEST = 0.034f, PAD = 0.008f;
    float h = 2 * PAD + (revs ? REVS : 0) + (count ? CELLS : 0) + (best ? BEST : 0), w = 0.30f / shape;
    float x = hud.place == 4 ? 0.5f - w / 2 : hud.place % 2 ? 1 - w - 0.03f / shape : 0.03f / shape;
    float y = hud.place < 2 ? 0.045f : 0.955f - h, edge = 0.002f, in = 0.012f / shape;
    // While a run is measured the edge is thicker and pulses. It stays without a background too.
    uint32_t measured = StateColour(state);
    if (measured) edge = 0.005f;
    uint32_t line = measured ? Fade(measured, 0.45f + 0.55f * Pulse(time)) : Fade(0xFF5FB8E0, back);
    drawRect(x, y, w, edge, line);
    drawRect(x, y + h - edge, w, edge, line);
    drawRect(x, y + edge, edge / shape, h - 2 * edge, line);
    drawRect(x + w - edge / shape, y + edge, edge / shape, h - 2 * edge, line);
    if (hud.opacity > 0) drawRect(x + edge / shape, y + edge, w - 2 * edge / shape, h - 2 * edge, Fade(0x2B0D5CE0, back));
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
        if (last->valid) n = snprintf(text, sizeof(text), "Last: %.0f %s", units.Power(last->peakPower), units.PowerName());
        for (int test : {TEST_FULL, TEST_SHORT}) {
            const TestInfo& info = TestOf(test, units);
            if (last->*info.value <= 0) continue;
            snprintf(text + n, sizeof(text) - n, "%s%s %.2f s", n ? "   " : "Last: ", info.name, last->*info.value);
            break;
        }
        drawTextFont(text, x + w / 2, y + 0.003f, 0.023f, SOFT_PINK, 1, BOLD);
    }
}

// Under our tile while it has focus: the game shows no name for it.
inline void NamePage() {
    Box(156, 868, 200, 52, PINK);
    Box(158, 870, 196, 48, 0x2A0B4FFF);
    Text("Maze Dyno", 256, 876, 32, WHITE, 1);
}

// The strip on the game's screen, for when the phone is away. Shape is the window's width to height. LIGHTS is from
// Lights::Shown, or -1 without them.
inline void Strip(const Live& live, dyno::State state, const dyno::Result& r, double seconds, float shape, const Units& units, int lights, bool phone, double time) {
    float h = 0.075f, w = 0.62f / shape, x = 0.5f - w / 2, y = 0.045f, edge = 0.002f;
    uint32_t colour = StateColour(state);
    if (colour) edge = 0.004f;
    drawRect(x, y, w, h, colour ? Fade(colour, 0.5f + 0.5f * Pulse(time)) : 0xFF5FB8FF);
    drawRect(x + edge / shape, y + edge, w - 2 * edge / shape, h - 2 * edge, 0x2B0D5CF2);
    char text[128], gear[8];
    if (state == dyno::RUNNING || state == dyno::BRAKING) {
        // A tab on top says what goes on.
        const char* tab = state == dyno::RUNNING ? "MEASURING" : "BRAKE TO A STOP!";
        float tw = (state == dyno::RUNNING ? 0.17f : 0.21f) / shape;
        drawRect(0.5f - tw / 2, y - 0.03f, tw, 0.03f, state == dyno::RUNNING ? 0xD71F7AFF : 0x0B8F8AFF);
        if (state == dyno::RUNNING) Lamp(0.5f - tw / 2 + 0.016f / shape, y - 0.015f, 0.007f, Fade(WHITE, 0.3f + 0.7f * Pulse(time)), shape);
        drawTextFont(tab, 0.5f + (state == dyno::RUNNING ? 0.008f / shape : 0), y - 0.0285f, 0.026f, WHITE, 1, BOLD);
        float share = live.redline > 0 ? std::clamp(live.rpm / live.redline, 0.0f, 1.0f) : 0;
        for (int i = 0; i < 40; i++)
            drawRect(x + w * (0.03f + 0.94f * i / 40), y + h * 0.68f, w * 0.94f / 40 * 0.82f, h * 0.17f, (i + 0.5f) / 40 <= share ? Sun((i + 0.5f) / 40) : 0x3A1168FF);
        GearText(live.gear, gear);
        snprintf(text, sizeof(text), "%.0f %s", units.Speed(live.speed), units.SpeedName());
        drawTextFont(text, x + w * 0.03f, y + h * 0.13f, h * 0.42f, WHITE, 0, BOLD);
        snprintf(text, sizeof(text), "gear %s   %.0f rpm", gear, live.rpm);
        drawTextFont(text, 0.5f, y + h * 0.17f, h * 0.36f, TEAL, 1, BOLD);
        snprintf(text, sizeof(text), "%.1f s", seconds);
        drawTextFont(text, x + w * 0.97f, y + h * 0.13f, h * 0.42f, WHITE, 2, BOLD);
        return;
    }
    if (state == dyno::DONE) {
        int n = 0;
        text[0] = 0;
        if (r.valid) n = snprintf(text, sizeof(text), "%.0f %s    %.0f %s", units.Power(r.peakPower), units.PowerName(), units.Torque(r.peakTorque), units.TorqueName());
        for (int test : {TEST_FULL, TEST_SHORT}) {
            const TestInfo& info = TestOf(test, units);
            if (r.*info.value <= 0) continue;
            snprintf(text + n, sizeof(text) - n, "%s%s in %.2f s", n ? "    " : "", info.name, r.*info.value);
            break;
        }
    } else if (state == dyno::READY && !phone) snprintf(text, sizeof(text), lights >= 0 && lights < 4 ? "Wait for green" : "FULL THROTTLE!");
    else snprintf(text, sizeof(text), "%s", StateText(state, live.inCar));
    drawTextFont(text, 0.5f, y + h * 0.26f, h * 0.46f, state == dyno::READY ? lights >= 0 && lights < 4 ? AMBER : GREEN : WHITE, 1, BOLD);
}

} // namespace screens
