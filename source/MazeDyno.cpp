// Maze Dyno by maze179, a ViceHook plugin for GTA VI build 1.0.2.1.
//
// An app on the in-game phone that measures the car you drive: a pull from standing and the braking after it give its power
// and torque over the revs, its times and its braking distance. Nothing in the game or the save is changed.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <xinput.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "natives.h"
#include "Dyno.h"
#include "Screens.h"

#define MOD_VERSION "0.5.1"

namespace {

HMODULE g_module;
constexpr uint32_t APP = 0x4D5A4459;             // "MZDY", no game app has it
constexpr uint64_t ICON = 0x7F76BAFA77B67264ull; // the game's grey placeholder

bool g_open = false;   // our app is on the phone. All of these: script thread only
bool g_select = false; // the player chose our tile, or pressed select in our app
int g_page = 0, g_row = 0; // the page, and the row on the HUD page
int g_action = screens::ACT_RUN; // on the pages about runs
bool g_news = false; // the message about a newer version is up
int g_answer = 0;
int g_rankBy = screens::RANK_POWER, g_rankFirst = 0; // on the page with all cars
dyno::Lights g_lights;
screens::Callouts g_callouts;
std::atomic<bool> g_looked{false}; // the phone's screen has been looked for
screens::Hud g_hud;
dyno::PowerMeter g_meter;
dyno::Run g_run;
std::map<uint32_t, dyno::Runs> g_runs; // by car model
uint32_t g_shown = 0;            // the model the graph is of

std::string PathNextToPlugin(const char* extension) {
    char path[MAX_PATH] = {};
    GetModuleFileNameA(g_module, path, MAX_PATH);
    std::string result(path);
    result.replace(result.find_last_of('.'), std::string::npos, extension);
    return result;
}

void LogLine(const char* mode, const char* fmt, ...) {
    FILE* f = nullptr;
    if (fopen_s(&f, PathNextToPlugin(".log").c_str(), mode) != 0 || !f) return;
    va_list args;
    va_start(args, fmt);
    vfprintf(f, fmt, args);
    va_end(args);
    fputc('\n', f);
    fclose(f);
}

#include "Update.h"

// The HUD's settings are kept in MazeDyno.ini.
void LoadHud() {
    std::string ini = PathNextToPlugin(".ini");
    auto read = [&](const char* key, int otherwise) { return (int)GetPrivateProfileIntA("HUD", key, otherwise, ini.c_str()); };
    g_hud.on = read("Show", g_hud.on) != 0;
    for (int i = 0; i < screens::HUD_ITEMS; i++) g_hud.items[i] = read(screens::HUD_KEYS[i], g_hud.items[i]) != 0;
    g_hud.place = std::clamp(read("Place", g_hud.place), 0, screens::PLACE_COUNT - 1);
    g_hud.opacity = std::clamp(read("Background", g_hud.opacity), 0, 100);
    g_hud.lights = read("StartLights", g_hud.lights) != 0;
    g_hud.frame = read("MeasuringFrame", g_hud.frame) != 0;
    g_hud.units.kind = std::clamp(read("Units", g_hud.units.kind), 0, screens::UNIT_KINDS - 1);
}

void SaveHud() {
    std::string ini = PathNextToPlugin(".ini");
    bool ok = true;
    auto write = [&](const char* key, int value) { ok &= WritePrivateProfileStringA("HUD", key, std::to_string(value).c_str(), ini.c_str()) != 0; };
    write("Show", g_hud.on);
    for (int i = 0; i < screens::HUD_ITEMS; i++) write(screens::HUD_KEYS[i], g_hud.items[i]);
    write("Place", g_hud.place);
    write("Background", g_hud.opacity);
    write("StartLights", g_hud.lights);
    write("MeasuringFrame", g_hud.frame);
    write("Units", g_hud.units.kind);
    if (!ok) LogLine("a", "MazeDyno.ini can't be written: the HUD's settings last until the game closes.");
}

// With VISE in the game, VISE fills the phone's home screen and ViceHook's tiles don't get on it. Then the icon comes from
// our script maze_dyno.luau, which counts its presses in VISE's storage. This reads the count, -1 when there is none.
bool g_vise = false;

int ReadPresses() {
    static std::wstring path;
    static FILETIME seen{};
    static int count = -1;
    if (path.empty()) {
        wchar_t exe[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        path = exe;
        path.resize(path.find_last_of(L"\\/") + 1);
        path += L"scripts\\.data\\maze_dyno.json";
    }
    WIN32_FILE_ATTRIBUTE_DATA about;
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &about) || !CompareFileTime(&about.ftLastWriteTime, &seen)) return count;
    // Shared in every way, so VISE can replace the file meanwhile.
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return count;
    char text[256] = {};
    DWORD got = 0;
    BOOL ok = ReadFile(file, text, sizeof(text) - 1, &got, nullptr);
    CloseHandle(file);
    const char* key = ok ? strstr(text, "\"presses\"") : nullptr;
    const char* value = key ? strchr(key, ':') : nullptr;
    if (value) count = (int)strtod(value + 1, nullptr), seen = about.ftLastWriteTime; // else half written: again next frame
    return count;
}

// Script thread.
void OnPhoneSelect(const char*, const char* json, void*) {
    if (g_vise) return;
    const char* id = strstr(json, "\"focused\":");
    bool ours = id && strstr(json, "\"home\":true") && strtoul(id + 10, nullptr, 10) == APP;
    if (ours) g_select = true;
    else g_open = false; // another app
}

// Script thread. The pad's buttons come here too.
void OnKey(DWORD key, WORD, BYTE, BOOL, BOOL, BOOL wasDown, BOOL isUp) {
    if (!g_open || wasDown || isUp) return;
    if (g_news) {
        if (key == VK_UP || key == VK_GAMEPAD_DPAD_UP) g_answer = 0;
        if (key == VK_DOWN || key == VK_GAMEPAD_DPAD_DOWN) g_answer = screens::NewsAnswers(g_update) - 1;
        return;
    }
    int page = g_page;
    if (key == VK_LEFT || key == VK_GAMEPAD_DPAD_LEFT) g_page = std::max(g_page - 1, 0);
    if (key == VK_RIGHT || key == VK_GAMEPAD_DPAD_RIGHT) g_page = std::min(g_page + 1, screens::PAGES - 1);
    if (page != g_page) g_action = screens::ACT_RUN;
    int step = key == VK_UP || key == VK_GAMEPAD_DPAD_UP ? -1 : key == VK_DOWN || key == VK_GAMEPAD_DPAD_DOWN ? 1 : 0;
    if (!step) return;
    if (g_page == screens::PAGE_HUD) {
        g_row = (g_row + screens::HUD_ROWS + step) % screens::HUD_ROWS;
        return;
    }
    if (g_page == screens::PAGE_RANK) {
        int cars = (int)screens::Rank(g_runs, g_rankBy, g_hud.units, 0).size();
        g_rankFirst = std::clamp(g_rankFirst + step, 0, std::max(0, cars - screens::RANK_LINES));
        return;
    }
    auto it = g_runs.find(g_shown);
    screens::Update news = UpdateNews();
    do g_action = (g_action + screens::ACTIONS + step) % screens::ACTIONS;
    while (!screens::Applies(g_action, g_page, g_run.state, it == g_runs.end() ? nullptr : &it->second));
}

Vehicle DrivenCar() {
    Entity player = PLAYER::PLAYER_PED_ID();
    if (!player.valid()) return {};
    Vehicle car = PED::GET_VEHICLE_PED_IS_USING(player, FALSE);
    return car.valid() && VEHICLE::GET_PED_IN_VEHICLE_SEAT(car, -1) == player ? car : Vehicle{};
}

float Field(Vehicle car, const char* name, float otherwise) {
    double v = 0;
    return gameFieldGet(car, name, &v) && std::isfinite(v) ? (float)v : otherwise;
}

// Reads the car. The gear counts from 1 for first.
screens::Live ReadCar(Vehicle car, bool* shifting) {
    screens::Live live;
    *shifting = false;
    if (!car.valid()) return live;
    live.inCar = true;
    live.speed = ENTITY::GET_ENTITY_SPEED(car);
    live.rpm = std::max(0.0f, Field(car, "vehicle.engine.speed", 0) * dyno::RPM);
    live.redline = std::max(0.0f, Field(car, "vehicle.engine.redline_speed", 0) * dyno::RPM);
    live.idle = std::max(0.0f, Field(car, "vehicle.engine.idle_speed", 0) * dyno::RPM);
    live.hasRpm = live.rpm > 1;
    float gear = Field(car, "vehicle.gearbox.current_gear", -99), first = Field(car, "vehicle.gearbox.first_forward_gear", -99);
    float target = Field(car, "vehicle.gearbox.target_gear", -1), reverse = Field(car, "vehicle.gearbox.reverse_gear", -1);
    if (gear > -99 && first > -99) {
        live.gear = gear >= first ? (int)(gear - first) + 1 : gear == reverse ? -1 : 0;
        *shifting = target >= 0 && target != gear;
    }
    return live;
}

float WindowShape() {
    HWND window = GetForegroundWindow();
    DWORD process = 0;
    RECT r{};
    if (window && GetWindowThreadProcessId(window, &process) && process == GetCurrentProcessId() && GetClientRect(window, &r) && r.right > 0 && r.bottom > 0) return (float)r.right / r.bottom;
    return 16.0f / 9;
}

void LogRun(const dyno::Result& r, uint32_t model, double game, double clock) {
    LogLine("a", "Run: car %08X, mass %.0f kg, redline %.0f rpm, graph %s.", model, r.mass, r.redline, r.valid ? "yes" : "no");
    LogLine("a", "  %.0f hp at %.0f rpm, %.0f Nm at %.0f rpm, 0-50 in %.2f s, 0-100 in %.2f s, fastest %.0f km/h, %.2f s of game time in %.2f s.",
            r.peakPower / dyno::HP, r.peakPowerRpm, r.peakTorque, r.peakTorqueRpm, r.to50, r.to100, r.topSpeed * dyno::KMH, game, clock);
    LogLine("a", "  100-200 in %.2f s, quarter mile in %.2f s at %.0f km/h, braking 100-0 in %.1f m and %.2f s.",
            r.from100To200, r.quarter, r.quarterSpeed * dyno::KMH, r.brakeDistance, r.brakeTime);
    LogLine("a", "  mph: 0-30 in %.2f s, 0-60 in %.2f s, 60-120 in %.2f s, braking 60-0 in %.1f m and %.2f s.", r.mphTo30, r.mphTo60, r.mph60To120, r.mphBrakeDistance, r.mphBrakeTime);
    if (!r.valid) for (auto& s : g_run.stretches) LogLine("a", "  no graph: gear %d, %d samples, %.0f to %.0f km/h, %.1f rpm for each m/s, gearbox %.3f.", s.gear, s.samples, s.from * dyno::KMH, s.to * dyno::KMH, s.low, s.ratio);
    auto points = [](std::string line, const std::vector<dyno::Point>& curve) {
        for (auto& p : curve) {
            char text[64];
            snprintf(text, sizeof(text), " %.0f:%.0f:%.0f:%.0f", p.rpm, p.power / dyno::HP, p.torque, p.speed * dyno::KMH);
            line += text;
        }
        LogLine("a", "%s", line.c_str());
    };
    points("  graph, rpm:hp:Nm:km/h", r.curve);
    for (auto& [gear, curve] : r.gears) points("  gear " + std::to_string(gear) + " as measured", curve);
}

// ---- The kept runs ----
//
// MazeDyno.runs is text: "car MODEL", then for each run "run MASS REDLINE TO50 TO100 TOP 100TO200 QUARTER ITS_SPEED
// BRAKE_DISTANCE BRAKE_TIME" (the newest first) and its "gear N RPM POWER SPEED ..." lines. The baseline is the same with
// "base" and "bgear", and "best" holds the records: the same numbers, then the power and torque with their revs. 0.5 added
// the five numbers for mph. The curves are made again from these. An older version reads what it knows and skips the rest.

constexpr float dyno::Result::* NUMBERS[] = {&dyno::Result::mass, &dyno::Result::redline, &dyno::Result::to50, &dyno::Result::to100, &dyno::Result::topSpeed,
    &dyno::Result::from100To200, &dyno::Result::quarter, &dyno::Result::quarterSpeed, &dyno::Result::brakeDistance, &dyno::Result::brakeTime,
    &dyno::Result::mphTo30, &dyno::Result::mphTo60, &dyno::Result::mph60To120, &dyno::Result::mphBrakeDistance, &dyno::Result::mphBrakeTime,
    &dyno::Result::peakPower, &dyno::Result::peakPowerRpm, &dyno::Result::peakTorque, &dyno::Result::peakTorqueRpm};
constexpr int RUN_NUMBERS = 15, BEST_NUMBERS = 19; // a run's peaks come from its curve
constexpr float MOST[] = {1e6f, 1e5f, 100, 100, 1000, 100, 100, 1000, 1000, 100, 100, 100, 100, 1000, 100, 1e8f, 1e5f, 1e6f, 1e5f};

void SaveRuns() {
    std::string path = PathNextToPlugin(".runs"), fresh = path + ".new";
    FILE* f = nullptr;
    if (fopen_s(&f, fresh.c_str(), "w") != 0 || !f) {
        LogLine("a", "MazeDyno.runs can't be written: the runs last until the game closes.");
        return;
    }
    fprintf(f, "MazeDyno 1\n");
    for (auto& [model, runs] : g_runs) {
        fprintf(f, "car %08X\n", model);
        auto numbers = [&](const dyno::Result& r, const char* what, int count) {
            fprintf(f, "%s", what);
            for (int i = 0; i < count; i++) fprintf(f, " %.9g", r.*NUMBERS[i]);
            fputc('\n', f);
        };
        auto write = [&](const dyno::Result& r, const char* run, const char* pull) {
            numbers(r, run, RUN_NUMBERS);
            for (auto& [gear, curve] : r.gears) {
                fprintf(f, "%s %d", pull, gear);
                for (auto& p : curve) fprintf(f, " %.6g %.6g %.6g", p.rpm, p.power, p.speed);
                fputc('\n', f);
            }
        };
        if (runs.hasLast) write(runs.last, "run", "gear");
        if (runs.hasBefore) write(runs.before, "run", "gear");
        if (runs.hasBase) write(runs.base, "base", "bgear");
        numbers(runs.best, "best", BEST_NUMBERS);
    }
    bool ok = !ferror(f);
    ok &= fclose(f) == 0;
    if (!ok || !MoveFileExA(fresh.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) LogLine("a", "MazeDyno.runs can't be written: the runs last until the game closes.");
}

void LoadRuns() {
    FILE* f = nullptr;
    if (fopen_s(&f, PathNextToPlugin(".runs").c_str(), "r") != 0 || !f) return;
    static char line[16384];
    dyno::Runs* runs = nullptr;
    dyno::Result* r = nullptr;
    bool known = fgets(line, sizeof(line), f) && !strncmp(line, "MazeDyno 1", 10);
    auto sane = [](float v, float most) { return std::isfinite(v) && v >= 0 && v <= most; };
    while (known && fgets(line, sizeof(line), f)) {
        unsigned model = 0;
        bool base = !strncmp(line, "base ", 5), best = !strncmp(line, "best ", 5);
        if (sscanf_s(line, "car %x", &model) == 1) {
            runs = &g_runs[model], r = nullptr;
        } else if (runs && (base || best || !strncmp(line, "run ", 4))) {
            dyno::Result read;
            char* at = line + (base || best ? 5 : 4);
            int count = 0;
            bool ok = true;
            for (; count < (best ? BEST_NUMBERS : RUN_NUMBERS); count++) {
                char* end = at;
                float v = strtof(at, &end);
                if (end == at) break;
                ok &= sane(v, MOST[count]);
                read.*NUMBERS[count] = v, at = end;
            }
            r = nullptr;
            if (best) {
                if (ok && count == BEST_NUMBERS) runs->best = read;
                continue;
            }
            if (!ok || count < 5 || (base ? runs->hasBase : runs->hasBefore)) continue;
            if (base) r = &runs->base, runs->hasBase = true;
            else if (runs->hasLast) r = &runs->before, runs->hasBefore = true;
            else r = &runs->last, runs->hasLast = true;
            *r = read;
        } else if (r && !strncmp(line, r == &runs->base ? "bgear " : "gear ", r == &runs->base ? 6 : 5)) {
            char* at = line + (r == &runs->base ? 6 : 5);
            int gear = (int)strtol(at, &at, 10);
            std::vector<dyno::Point> curve;
            while (curve.size() < 100) {
                float v[3];
                bool ok = true;
                for (float& x : v) {
                    char* end = at;
                    x = strtof(at, &end);
                    ok &= end != at;
                    at = end;
                }
                if (!ok || !sane(v[0], 1e5f) || v[0] < 1 || !sane(v[1], 1e8f) || !sane(v[2], 1000)) break;
                curve.push_back({v[0], v[1], v[1] / (v[0] / dyno::RPM), v[2]});
            }
            if (gear > 0 && !curve.empty()) r->gears.push_back({gear, curve});
        }
    }
    fclose(f);
    for (auto it = g_runs.begin(); it != g_runs.end();) {
        if (!it->second.hasLast) it = g_runs.erase(it);
        else it->second.Rebuild(), ++it;
    }
}

// ---- Where the HUD would be in the way ----
//
// A workshop is a building the car stands in, and mostly the game shows it there with a camera of its own or a shop's menu.
// Nothing hides while driving, so tunnels and car parks don't matter. Looked at four times a second.
bool HudInTheWay(Vehicle car, float speed, ULONGLONG clock) {
    constexpr uint32_t STATES = VH_STATE_LOADING | VH_STATE_FADED_OUT | VH_STATE_MAP | VH_STATE_PAUSE_MENU | VH_STATE_SWITCHING | VH_STATE_CUTSCENE | VH_STATE_DEAD | VH_STATE_SHOP_MENU;
    static ULONGLONG looked = 0;
    static bool parked = false, camUseless = false, hide = false;
    static int still = 0, lines = 0, logged = -1;
    if (clock - looked < 250) return hide;
    looked = clock;
    uint32_t states = gameState(nullptr) & STATES;
    int interior = INTERIOR::GET_INTERIOR_FROM_ENTITY(car);
    bool inside = interior != 0 && interior != -1, camera = !CAM::IS_GAMEPLAY_CAM_RENDERING();
    if (camera && speed > 5) camUseless = true; // some mod's driving camera
    bool sign = inside || (camera && !camUseless);
    still = speed < 0.5f ? still + 1 : 0;
    if (!sign || speed > 3) parked = false;
    else if (still >= 2) parked = true;
    hide = parked || states;
    int now = (int)(states << 3) | inside << 2 | (int)camera << 1 | (int)parked;
    if (now != logged && (hide || logged > 0) && lines++ < 60) LogLine("a", "HUD %s: %s, %s camera, states %X, %.1f m/s.", hide ? "hidden" : "shown", inside ? "in a building" : "outside", camera ? "special" : "normal", states, speed);
    logged = now;
    return hide;
}

// The first look for the phone's screen goes through the whole game and takes over half a second. Here it holds no frame up.
DWORD WINAPI LookThread(void* self) {
    phoneScreenOpen();
    g_looked = true;
    FreeLibraryAndExitThread((HMODULE)self, 0);
}

void Look() {
    HMODULE self = nullptr;
    HANDLE thread = nullptr;
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)&LookThread, &self) && !(thread = CreateThread(nullptr, 0, LookThread, self, 0, nullptr))) FreeLibrary(self);
    if (thread) CloseHandle(thread);
    else phoneScreenOpen(), g_looked = true;
}

void ScriptMain() {
    LARGE_INTEGER rate, begin;
    QueryPerformanceFrequency(&rate);
    QueryPerformanceCounter(&begin);
    auto since = [&] {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        double ms = (now.QuadPart - begin.QuadPart) * 1000.0 / rate.QuadPart;
        begin = now;
        return ms;
    };
    LogLine("w", "Maze Dyno " MOD_VERSION);
    g_vise = GetModuleHandleW(L"vise_core.dll") != nullptr;
#ifdef DYNO_TEST_VISE
    g_vise = true;
#endif
    if (!g_vise && !phoneAppAdd(APP, ICON)) {
        LogLine("a", "The app can't be added to the phone: ViceHook.log says why.");
        showNotification("Maze Dyno: the app can't be added to the phone");
        return;
    }
    if (!eventSubscribe(g_module, "phone_select", OnPhoneSelect, nullptr)) LogLine("a", "No phone_select event.");
    LoadHud();
    LoadRuns();
    double files = since();
    if (!g_vise) phoneFocusedApp();
    Look();
    while (!g_looked) WAIT(0);
    double phoneTook = since();
    FinishUpdate(OwnFiles());
    screens::g_about = "Version " MOD_VERSION " by maze179";
    int logo = createTexture(PathNextToPlugin(".png").c_str());
    int name = layerBegin(0);
    screens::NamePage();
    layerEnd();
    int app = layerBegin(0);
    layerEnd();
    int presses = ReadPresses();
    StartUpdateCheck();
    LogLine("a", "Ready: %.1f ms for files, %.1f ms beside the game for the phone, %.1f ms for the rest. Picture %d, layers %d and %d. Icon from %s, %d presses so far, runs of %d cars kept.", files, phoneTook, since(), logo, name, app, g_vise ? "VISE" : "ViceHook", presses, (int)g_runs.size());
    double worked = 0, most = 0;
    int frames = 0, reports = 0;

    double time = 0;
    ULONGLONG doneAt = 0, drawnAt = 0, runClock = 0;
    int up = 0, phoneOpens = 0, toldNews = screens::NEWS_NONE, seenNews = screens::NEWS_NONE;
    bool wasOpen = false, loggedCar = false;
    Vehicle runCar, meterCar;
    uint32_t model = 0, runModel = 0;
    for (;; WAIT(0)) {
        // How long a frame of ours takes, for the log.
        struct Timer {
            LARGE_INTEGER start, end;
            double &sum, &top, rate;
            Timer(double& s, double& t, double r) : sum(s), top(t), rate(r) { QueryPerformanceCounter(&start); }
            ~Timer() {
                QueryPerformanceCounter(&end);
                double ms = (end.QuadPart - start.QuadPart) * 1000 / rate;
                sum += ms, top = std::max(top, ms);
            }
        } timer(worked, most, (double)rate.QuadPart);
        if (++frames == 1200) {
            if (reports++ < 6) LogLine("a", "Time a frame: %.3f ms on average, %.2f ms at most.", worked / frames, most);
            worked = most = frames = 0;
        }
        ULONGLONG clock = GetTickCount64();
        float step = MISC::GET_FRAME_TIME();
        bool phone = phoneScreenOpen();
        bool focus = !g_vise && phone && phoneFocusedApp() == APP;
        if (phone && !wasOpen && phoneOpens++ < 3 && !g_vise) LogLine("a", "Phone opened, our tile was put on it %d times.", phoneAppShown(APP));
        if (phone && g_vise) {
            int now = ReadPresses();
            // A press can reach the file a moment late. One from before this opening of the phone doesn't count.
            if (wasOpen && now != presses) g_select = true;
            presses = now;
        }
        wasOpen = phone;
        if (!phone) g_open = false, g_select = false;
        // Keep the choice on our tile while our app is up.
        if (g_open) {
            holdGamePad(g_module, "Maze Dyno", XINPUT_GAMEPAD_DPAD_LEFT | XINPUT_GAMEPAD_DPAD_RIGHT | XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_DOWN);
            for (int key : {VK_LEFT, VK_RIGHT, VK_UP, VK_DOWN}) blockGameKey(key);
        }

        bool shifting = false;
        Vehicle car = DrivenCar();
        screens::Live live = ReadCar(car, &shifting);
        if (car.valid()) model = ENTITY::GET_ENTITY_MODEL(car), g_shown = model;
        if (car.valid() && !loggedCar) {
            loggedCar = true;
            LogLine("a", "First car %08X: %.0f rpm, idle %.0f, redline %.0f, gear %d, %.1f m/s, frame %.4f s.", model, live.rpm, live.idle, live.redline, live.gear, live.speed, step);
        }

        screens::Update news = UpdateNews();
        if (news.state != toldNews && car.valid()) {
            toldNews = news.state;
            if (news.state == screens::NEWS_OUT) showNotification(("Maze Dyno " + std::string(news.tag) + " is out. Open the app on your phone to get it.").c_str());
            if (news.state == screens::NEWS_READY) showNotification(("Maze Dyno " + std::string(news.tag) + " is ready. It starts with the next game.").c_str());
        }

        // The message comes when the app opens and at each new step. It stays away from a run. One with a question comes back
        // until it is answered.
        if (!g_open) {
            g_news = false;
            if (news.state == screens::NEWS_OUT || news.state == screens::NEWS_FAILED) seenNews = screens::NEWS_NONE;
        } else if (news.state != seenNews && !g_run.Active()) {
            seenNews = news.state, g_news = news.state != screens::NEWS_NONE, g_answer = 0;
        }

        bool endNow = false; // the braking part, the pull is kept
        if (g_select) {
            g_select = false;
            if (!g_open) g_open = true, LogLine("a", "App opened.");
            else if (g_news) {
                bool ask = screens::NewsAnswers(news.state) == 2;
                if (ask && g_answer == 0) TakeUpdate();
                else {
                    if (ask) SkipUpdate();
                    g_news = false;
                }
            } else if (g_page == screens::PAGE_HUD) g_hud.Choose(g_row), SaveHud(), LogLine("a", "Settings: row %d chosen, HUD %s.", g_row, g_hud.on ? "on" : "off");
            else if (g_page == screens::PAGE_RANK) g_rankBy = (g_rankBy + 1) % screens::RANK_KINDS, g_rankFirst = 0;
            else if (g_run.state == dyno::BRAKING) endNow = true;
            else if (g_run.Active()) g_run.Cancel(), g_callouts.Clear();
            else if (g_action == screens::ACT_KEEP) {
                auto it = g_runs.find(g_shown);
                if (it != g_runs.end()) it->second.ChangeBase(), SaveRuns(), LogLine("a", "Baseline of %08X %s.", g_shown, it->second.hasBase ? "kept" : "removed");
            } else if (car.valid()) g_run.Arm(), runCar = car, g_page = screens::PAGE_LIVE;
            if (g_action != screens::ACT_KEEP) g_action = screens::ACT_RUN;
        }
        // One sample for the run and for the HUD's live power. No time passes while the game is paused.
        float mass = 0;
        dyno::Sample sample{};
        bool measure = car.valid() && step > 0 && (g_run.Active() || g_hud.on);
        if (measure) {
            time += step;
            vehicleHandlingGet(car, VH_HANDLING_MASS, &mass);
            sample = {time, live.speed, ENTITY::GET_ENTITY_COORDS(car, TRUE).z, live.rpm, live.gear, shifting};
        }
        if (!car.valid() || car != meterCar) g_meter.Clear();
        meterCar = car;
        if (measure && g_hud.on) g_meter.Feed(sample, mass);
        if (g_run.Active()) {
            bool ended = false;
            double seconds = g_run.Seconds();
            if (!car.valid() || car != runCar) {
                if (g_run.state == dyno::BRAKING) endNow = true;
                else g_run.Cancel(), g_callouts.Clear();
            } else if (measure && !endNow) {
                dyno::State before = g_run.state;
                g_run.redline = live.redline;
                for (int gear = 1; gear < 12 && before != dyno::RUNNING && before != dyno::BRAKING; gear++) {
                    float ratio = 0;
                    g_run.ratios[gear] = vehicleHandlingGet(car, VH_HANDLING_GEAR_RATIO(gear), &ratio) && std::isfinite(ratio) && ratio > 0 ? ratio : 0;
                }
                dyno::Result had = g_run.live;
                ended = g_run.Feed(sample, mass);
                if (g_run.state == dyno::READY) {
                    // The lights wait until the phone is away.
                    if (phone || !g_hud.lights) g_lights.Off();
                    else if (!g_lights.On()) {
                        LARGE_INTEGER chance;
                        QueryPerformanceCounter(&chance);
                        g_lights.Start(time, (chance.QuadPart / 7 % 1000) / 1000.0f);
                    }
                }
                if (before == dyno::READY && g_run.state == dyno::RUNNING) {
                    runClock = clock, runModel = model, had = {};
                    g_callouts.Clear();
                    float reaction = g_lights.On() ? g_lights.Reaction(time) : 99;
                    char text[32];
                    snprintf(text, sizeof(text), "%.2f s", reaction);
                    if (reaction < 0) g_callouts.Add({"Reaction", "FALSE START", "Your times still count", screens::WHITE});
                    else if (reaction < 5) g_callouts.Add({"Reaction", text, "", screens::WHITE});
                    if (reaction < 5) LogLine("a", "Start: %.2f s after green.", reaction);
                }
                if (before == dyno::RUNNING) {
                    auto it = g_runs.find(runModel);
                    for (int test : {screens::TEST_FULL, screens::TEST_HIGH, screens::TEST_QUARTER}) {
                        auto value = screens::TestOf(test, g_hud.units).value;
                        if (had.*value <= 0 && g_run.live.*value > 0) g_callouts.Add(screens::TestCallout(test, g_run.live, it == g_runs.end() ? nullptr : &it->second, g_hud.units));
                    }
                }
            }
            if (endNow) g_run.EndBraking(), ended = true;
            if (ended) {
                doneAt = clock;
                if (g_run.state == dyno::DONE) {
                    dyno::Runs& runs = g_runs[runModel];
                    if (g_run.result.*screens::TestOf(screens::TEST_BRAKE, g_hud.units).value > 0) g_callouts.Add(screens::TestCallout(screens::TEST_BRAKE, g_run.result, &runs, g_hud.units));
                    screens::Callout record = screens::RecordCallout(runs.Add(g_run.result), screens::CarName(runModel), g_hud.units);
                    if (!record.value.empty()) g_callouts.Add(record), LogLine("a", "Record: %s.", record.note.c_str());
                    SaveRuns();
                    g_run.result = g_runs[runModel].last;
                    if (g_page != screens::PAGE_TIMES) g_page = screens::PAGE_GRAPH;
                    g_action = screens::ACT_RUN;
                }
                LogRun(g_run.result, runModel, seconds, (clock - runClock) / 1000.0);
            }
        }
        if (g_run.state != dyno::READY) g_lights.Off();
        float shape = g_run.Active() || g_hud.on || doneAt ? WindowShape() : 1.78f;
        double beat = clock / 1000.0;
        if (g_run.Active() || (doneAt && clock - doneAt < 6000)) {
            int lights = g_lights.On() ? g_lights.Shown(time) : -1;
            if (g_hud.frame) screens::Frame(g_run.state, beat, shape);
            screens::Strip(live, g_run.state, g_run.result, g_run.Seconds(), shape, g_hud.units, lights, phone, beat);
            if (lights >= 0) screens::StartLights(lights, shape);
        }
        g_callouts.Draw(beat, shape);

        if (g_hud.on && car.valid() && !CAM::IS_SCREEN_FADED_OUT() && (!HudInTheWay(car, live.speed, clock) || g_run.Active())) {
            auto it = g_runs.find(model);
            screens::DrawHud(g_hud, live, g_meter.power, g_meter.torque, it == g_runs.end() ? nullptr : &it->second.last, shape, g_run.state, beat);
        }

        if (g_open && clock - drawnAt >= 50) {
            drawnAt = clock;
            auto it = g_runs.find(g_shown);
            const dyno::Runs* runs = it == g_runs.end() ? nullptr : &it->second;
            layerBegin(app);
            if (g_news && news.state != screens::NEWS_NONE) screens::NewsPage(logo, news, g_answer);
            else if (g_page == screens::PAGE_LIVE) screens::LivePage(logo, live, g_run.state, g_action, news, g_hud.units);
            else if (g_page == screens::PAGE_HUD) screens::HudPage(logo, g_hud, g_row);
            else if (g_page == screens::PAGE_TIMES) screens::TimesPage(logo, runs, g_run.state, g_action, g_hud.units, live.inCar);
            else if (g_page == screens::PAGE_RANK) screens::RankPage(logo, screens::Rank(g_runs, g_rankBy, g_hud.units, g_shown), g_rankBy, g_rankFirst, g_hud.units);
            else screens::GraphPage(logo, runs, g_run.state, g_action, g_hud.units, live.inCar);
            layerEnd();
        }
        int want = g_open ? app : focus ? name : 0;
        if (want != up) {
            if (!phoneScreenShow(want) && want) LogLine("a", "The phone's screen can't be drawn on.");
            up = want;
        }
    }
}

} // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = module;
        DisableThreadLibraryCalls(module);
        scriptRegister(module, ScriptMain);
        keyboardHandlerRegister(OnKey);
    } else if (reason == DLL_PROCESS_DETACH) {
        g_updateStop = true;
        keyboardHandlerUnregister(OnKey);
        scriptUnregister(module);
    }
    return TRUE;
}
