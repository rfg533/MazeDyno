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
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <vector>
#include "natives.h"
#include "Lang.h"
#include "Notes.h"
#include "Drive.h"
#include "Dyno.h"
#include "Screens.h"

#define MOD_VERSION "1.1.0"

namespace {

HMODULE g_module;
#include "Worker.h"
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

// Paths are wide everywhere: the player's name in them can be in any alphabet.
const std::wstring& OwnPath() {
    static const std::wstring own = [] {
        std::wstring path(MAX_PATH, 0);
        DWORD size = 0;
        while ((size = GetModuleFileNameW(g_module, path.data(), (DWORD)path.size())) >= path.size() && path.size() < 32768) path.resize(path.size() * 2);
        path.resize(size);
        return path;
    }();
    return own;
}

std::wstring PathNextToPlugin(const wchar_t* extension) { return OwnPath().substr(0, OwnPath().find_last_of(L'.')) + extension; }

// ViceHook takes its paths as UTF-8.
std::string Utf8(const std::wstring& text) {
    std::string out(WideCharToMultiByte(CP_UTF8, 0, text.data(), (int)text.size(), nullptr, 0, nullptr, nullptr), 0);
    WideCharToMultiByte(CP_UTF8, 0, text.data(), (int)text.size(), out.data(), (int)out.size(), nullptr, nullptr);
    return out;
}

// MazeDyno.ini. What is in it is plain ASCII.
int ReadIni(const wchar_t* section, const wchar_t* key, int otherwise) { return (int)GetPrivateProfileIntW(section, key, otherwise, PathNextToPlugin(L".ini").c_str()); }

template <size_t N> bool ReadIni(const wchar_t* section, const wchar_t* key, char (&out)[N]) {
    wchar_t text[N] = {};
    GetPrivateProfileStringW(section, key, L"", text, (DWORD)N, PathNextToPlugin(L".ini").c_str());
    for (size_t i = 0; i < N; i++) out[i] = text[i] < 128 ? (char)text[i] : '?';
    return out[0] != 0;
}

bool WriteIni(const wchar_t* section, const wchar_t* key, const char* value) {
    return WritePrivateProfileStringW(section, key, std::wstring(value, value + strlen(value)).c_str(), PathNextToPlugin(L".ini").c_str()) != 0;
}

void LogLine(const char* mode, const char* fmt, ...) {
    va_list args, again;
    va_start(args, fmt);
    va_copy(again, args);
    int size = vsnprintf(nullptr, 0, fmt, args);
    va_end(args);
    std::string line(size > 0 ? size + 1 : 1, 0);
    vsnprintf(line.data(), line.size(), fmt, again);
    va_end(again);
    line.back() = '\n';
    Later([line = std::move(line), fresh = *mode == 'w'] {
        FILE* f = nullptr;
        if (_wfopen_s(&f, PathNextToPlugin(L".log").c_str(), fresh ? L"w" : L"a") != 0 || !f) return;
        fwrite(line.data(), 1, line.size(), f);
        fclose(f);
    });
}

#include "Update.h"
#include "Sounds.h"

// The HUD's settings are kept in MazeDyno.ini.
void LoadHud() {
    auto read = [](const std::string& key, int otherwise) { return ReadIni(L"HUD", std::wstring(key.begin(), key.end()).c_str(), otherwise); };
    g_hud.on = read("Show", g_hud.on) != 0;
    for (int i = 0; i < screens::HUD_ITEMS; i++) g_hud.items[i] = read(screens::HUD_KEYS[i], g_hud.items[i]) != 0;
    g_hud.place = std::clamp(read("Place", g_hud.place), 0, screens::PLACE_COUNT - 1);
    g_hud.opacity = std::clamp(read("Background", g_hud.opacity), 0, 100);
    g_hud.lights = read("StartLights", g_hud.lights) != 0;
    g_hud.frame = read("MeasuringFrame", g_hud.frame) != 0;
    g_hud.sound = std::clamp(read("Sounds", g_hud.sound), 0, 100);
    g_hud.units.kind = std::clamp(read("Units", g_hud.units.kind), 0, screens::UNIT_KINDS - 1);
}

void WriteHud(const screens::Hud& hud) {
    bool ok = true;
    auto write = [&](const std::string& key, int value) { ok &= WriteIni(L"HUD", std::wstring(key.begin(), key.end()).c_str(), std::to_string(value).c_str()); };
    write("Show", hud.on);
    for (int i = 0; i < screens::HUD_ITEMS; i++) write(screens::HUD_KEYS[i], hud.items[i]);
    write("Place", hud.place);
    write("Background", hud.opacity);
    write("StartLights", hud.lights);
    write("MeasuringFrame", hud.frame);
    write("Sounds", hud.sound);
    write("Units", hud.units.kind);
    if (!ok) LogLine("a", "MazeDyno.ini can't be written: the HUD's settings last until the game closes.");
}

void SaveHud() {
    Later([hud = g_hud] { WriteHud(hud); });
}

// The sounds are made at the start and kept in Windows' folder for temporary files: ViceHook only plays files.
std::wstring g_soundPaths[sounds::SOUNDS];

void MakeSounds() {
    wchar_t folder[MAX_PATH] = {};
    if (!GetTempPathW(MAX_PATH, folder)) return LogLine("a", "Sounds: no folder for them.");
    std::wstring own = std::wstring(folder) + L"MazeDyno\\";
    CreateDirectoryW(own.c_str(), nullptr);
    int made = 0;
    for (int i = 0; i < sounds::SOUNDS; i++) {
        std::wstring path = own + std::to_wstring(i) + L".wav";
        std::vector<uint8_t> file = sounds::Wav(sounds::Make(i)), there;
        bool same = ReadFileAt(path, &there) && there == file;
        if (same || WriteFileAt(path, file)) g_soundPaths[i] = path, made++;
    }
    LogLine("a", "Sounds: %d of %d ready, volume %d%%.", made, (int)sounds::SOUNDS, g_hud.sound);
}

void Play(int sound) {
    static std::atomic<bool> told{false};
    if (!g_hud.sound || g_soundPaths[sound].empty()) return;
    // The start lights are heard over the engine, the rest stays quiet.
    float loud = sound == sounds::LIGHT || sound == sounds::GREEN ? 0.8f : 0.4f;
    Later([sound, volume = loud * g_hud.sound / 100] {
#ifdef DYNO_TEST_FONTS
        LARGE_INTEGER a, b, rate;
        QueryPerformanceFrequency(&rate), QueryPerformanceCounter(&a);
#endif
        int id = audioPlay(g_soundPaths[sound].c_str(), volume, FALSE);
#ifdef DYNO_TEST_FONTS
        QueryPerformanceCounter(&b);
        static int lines = 0;
        if (lines++ < 40) LogLine("a", "Sound %d started in %.2f ms.", sound, (b.QuadPart - a.QuadPart) * 1000.0 / rate.QuadPart);
#endif
        if (id || told.exchange(true)) return;
        char why[200] = {};
        audioError(why, sizeof(why));
        LogLine("a", "Sounds can't be played: %s", why);
    });
}

// With VISE in the game, VISE fills the phone's home screen and ViceHook's tiles don't get on it. Then the icon comes from
// our script maze_dyno.luau, which counts its presses in VISE's storage. This reads the count, -1 when there is none.
bool g_vise = false;

std::wstring ViseScripts() {
    std::wstring path = maze::ViseFolder(); // it isn't always beside the program
    if (path.empty()) path = maze::FolderOf(nullptr);
    return path + L"scripts\\";
}

// The icon's two files are in the plugin too, so they can't be forgotten. TRUE when they are in VISE's folder.
bool BringIcon() {
    bool good = true;
    for (auto [name, id] : {std::pair{L"maze_dyno.png", "ICON"}, std::pair{L"maze_dyno.luau", "APP"}}) { // the script last, it asks for the picture
        const std::wstring path = ViseScripts() + name;
        if (maze::Exists(path)) continue;
        CreateDirectoryW(ViseScripts().c_str(), nullptr);
        HRSRC found = FindResourceA(g_module, id, (LPCSTR)RT_RCDATA);
        HGLOBAL loaded = found ? LoadResource(g_module, found) : nullptr;
        FILE* file = nullptr;
        if (!loaded || _wfopen_s(&file, path.c_str(), L"wb") || !file) {
            good = false;
            continue;
        }
        good &= fwrite(LockResource(loaded), 1, SizeofResource(g_module, found), file) == SizeofResource(g_module, found);
        good &= fclose(file) == 0;
        LogLine("a", "The app's icon: %ls %s.", name, good ? "is in VISE's scripts folder now" : "couldn't be written");
    }
    return good;
}

int ReadPresses() {
    static const std::wstring path = ViseScripts() + L".data\\maze_dyno.json";
    static FILETIME seen{};
    static int count = -1;
    static ULONGLONG looked = 0;
    // Often enough for a press to feel immediate.
    ULONGLONG clock = GetTickCount64();
    if (clock - looked < 30) return count;
    looked = clock;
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
    if (value) count = (int)strtod(value + 1, nullptr), seen = about.ftLastWriteTime; // else half written: again next time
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
bool g_pad = false; // the last key came from a pad

void OnKey(DWORD key, WORD, BYTE, BOOL, BOOL, BOOL wasDown, BOOL isUp) {
    maze::NoteKey(key, isUp);
    if (!isUp) g_pad = key >= VK_GAMEPAD_A && key <= VK_GAMEPAD_RIGHT_THUMBSTICK_LEFT;
    if (!g_open || wasDown || isUp) return;
    if (g_news) {
        int answer = g_answer;
        if (key == VK_UP || key == VK_GAMEPAD_DPAD_UP) g_answer = 0;
        if (key == VK_DOWN || key == VK_GAMEPAD_DPAD_DOWN) g_answer = screens::NewsAnswers(g_update) - 1;
        if (answer != g_answer) Play(sounds::MOVE);
        return;
    }
    int page = g_page;
    if (key == VK_LEFT || key == VK_GAMEPAD_DPAD_LEFT) g_page = std::max(g_page - 1, 0);
    if (key == VK_RIGHT || key == VK_GAMEPAD_DPAD_RIGHT) g_page = std::min(g_page + 1, screens::PAGES - 1);
    static int turns = 0;
    if (page != g_page && turns++ < 60) LogLine("a", "Tab %d to %d by key %X at %llu.", page, g_page, (unsigned)key, GetTickCount64());
    if (page != g_page) g_action = screens::ACT_RUN, Play(sounds::TAB);
    int step = key == VK_UP || key == VK_GAMEPAD_DPAD_UP ? -1 : key == VK_DOWN || key == VK_GAMEPAD_DPAD_DOWN ? 1 : 0;
    if (!step) return;
    if (g_page == screens::PAGE_HUD) {
        g_row = (g_row + screens::HUD_ROWS + step) % screens::HUD_ROWS;
        Play(sounds::MOVE);
        return;
    }
    if (g_page == screens::PAGE_RANK) {
        int cars = (int)screens::Rank(g_runs, g_rankBy, g_hud.units, 0).size();
        int first = g_rankFirst;
        g_rankFirst = std::clamp(g_rankFirst + step, 0, std::max(0, cars - screens::RANK_LINES));
        if (first != g_rankFirst) Play(sounds::MOVE);
        return;
    }
    auto it = g_runs.find(g_shown);
    screens::Update news = UpdateNews();
    int action = g_action;
    do g_action = (g_action + screens::ACTIONS + step) % screens::ACTIONS;
    while (!screens::Applies(g_action, g_page, g_run.state, it == g_runs.end() ? nullptr : &it->second));
    if (action != g_action) Play(sounds::MOVE);
}

// Whether a PNG is much wider than high, from its header. Up to 0.5.1 ours was a banner, and it stays when only the .asi is replaced.
bool IsWidePicture(const std::wstring& path) {
    FILE* file = nullptr;
    unsigned char head[24] = {};
    if (_wfopen_s(&file, path.c_str(), L"rb") || !file) return false;
    bool good = fread(head, 1, sizeof(head), file) == sizeof(head);
    fclose(file);
    auto number = [&](int at) { return head[at] << 24 | head[at + 1] << 16 | head[at + 2] << 8 | head[at + 3]; };
    return good && number(16) > 2 * number(20);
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

// Kilograms. ViceHook's number is the car's own, else the game's function gives it.
float MassOf(Vehicle car) {
    float mass = 0;
    if (vehicleHandlingGet(car, VH_HANDLING_MASS, &mass) && std::isfinite(mass) && mass > 50) return mass;
    mass = vh::invoke<float>(0xA558E927B96DD88Cull, car);
    return std::isfinite(mass) && mass > 50 && mass < 200000 ? mass : 0;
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
    drive::Car own;
    if ((live.redline <= 0 || gear <= -99) && drive::Read(&car, &own)) {
        live.rpm = own.speed * dyno::RPM, live.redline = own.redline * dyno::RPM, live.idle = own.idle * dyno::RPM;
        live.hasRpm = live.rpm > 1;
        const int forward = own.ratios[0] < 0 ? 1 : 0; // the first is reverse
        live.gear = own.gear >= forward ? own.gear - forward + 1 : -1;
        *shifting = own.target != own.gear;
    }
    return live;
}

// The game's window while it is in front, else a height of 0.
struct Window { float shape = 16.0f / 9, height = 0; };
Window GameWindow() {
    HWND window = GetForegroundWindow();
    DWORD process = 0;
    RECT r{};
    if (window && GetWindowThreadProcessId(window, &process) && process == GetCurrentProcessId() && GetClientRect(window, &r) && r.right > 0 && r.bottom > 0) return {(float)r.right / r.bottom, (float)r.bottom};
    return {};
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

void WriteRuns(const std::map<uint32_t, dyno::Runs>& all) {
    std::wstring path = PathNextToPlugin(L".runs"), fresh = path + L".new";
    FILE* f = nullptr;
    if (_wfopen_s(&f, fresh.c_str(), L"w") != 0 || !f) {
        LogLine("a", "MazeDyno.runs can't be written: the runs last until the game closes.");
        return;
    }
    fprintf(f, "MazeDyno 1\n");
    for (auto& [model, runs] : all) {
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
    if (!ok || !MoveFileExW(fresh.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) LogLine("a", "MazeDyno.runs can't be written: the runs last until the game closes.");
}

void SaveRuns() {
    Later([all = g_runs] { WriteRuns(all); });
}

void LoadRuns() {
    FILE* f = nullptr;
    if (_wfopen_s(&f, PathNextToPlugin(L".runs").c_str(), L"r") != 0 || !f) return;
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

// ---- The language ----
//
// [Language] Use in MazeDyno.ini is auto, or a language's code. Auto goes by the texts of the messages in the player's phone.
// Until there are enough of them it is what Maze Speedworks found in the workshop, and then the language of Windows.
bool g_autoLanguage = true;

int LanguageOf(const char* code) {
    for (int i = 0; i < maze::LANGUAGE_COUNT; i++) if (!_stricmp(code, maze::LANGUAGE_CODES[i])) return i;
    return -1;
}

void ReadLanguage() {
    const std::wstring ini = PathNextToPlugin(L".ini");
    auto read = [](const std::wstring& path, const char* key) {
        wchar_t raw[16] = {};
        GetPrivateProfileStringW(L"Language", std::wstring(key, key + strlen(key)).c_str(), L"", raw, 16, path.c_str());
        return Utf8(raw);
    };
    const std::string use = read(ini, "Use");
    if (use.empty()) WritePrivateProfileStringW(L"Language", L"Use", L"auto", ini.c_str());
    int language = LanguageOf(use.c_str());
    const char* by = "MazeDyno.ini";
    g_autoLanguage = language < 0;
    if (language < 0) language = LanguageOf(read(ini, "Found").c_str()), by = "the last game";
    if (language < 0) {
        std::wstring other = ini;
        const size_t at = other.rfind(L"MazeDyno.ini");
        if (at != std::wstring::npos) language = LanguageOf(read(other.replace(at, 12, L"MazeSpeedworks.ini"), "Found").c_str()), by = "Maze Speedworks";
    }
    if (language < 0) {
        by = "Windows";
        switch (PRIMARYLANGID(GetUserDefaultUILanguage())) {
        case LANG_POLISH: language = maze::POLISH; break;
        case LANG_GERMAN: language = maze::GERMAN; break;
        case LANG_FRENCH: language = maze::FRENCH; break;
        case LANG_SPANISH: language = maze::SPANISH; break;
        case LANG_PORTUGUESE: language = maze::PORTUGUESE; break;
        default: language = maze::ENGLISH;
        }
    }
    maze::g_language = language;
    LogLine("a", "Language: \"%s\" by %s.", maze::LANGUAGE_CODES[language], by);
}

// Once a game, in small steps: see LanguageLook. The script's own thread only. The functions may be missing in an older
// ViceHook, so they are looked up.
void FollowLanguage(ULONGLONG clock) {
    if (!g_autoLanguage) return;
    static maze::LanguageLook<VhPhoneThread> look;
    if (!look.now) {
        HMODULE hook = nullptr; // whatever its file is called: where one of its functions is
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&showNotification, &hook);
        if (hook) {
            look.threads = (int (*)(VhPhoneThread*, int))GetProcAddress(hook, "phoneThreads");
            look.messages = (int (*)(uint32_t, uint32_t*, int))GetProcAddress(hook, "phoneMessages");
            look.label = (int (*)(uint32_t, char*, int))GetProcAddress(hook, "textLabelGet");
        }
        look.now = [] {
            LARGE_INTEGER rate, time;
            QueryPerformanceFrequency(&rate), QueryPerformanceCounter(&time);
            return time.QuadPart * 1000.0 / rate.QuadPart;
        };
        if (!look.threads || !look.messages || !look.label) g_autoLanguage = false;
        return;
    }
    if (!look.Step(clock)) return;
    g_autoLanguage = false; // done for this game
    if (look.state != look.FOUND) {
        LogLine("a", "Language: stays \"%s\", %s (longest call %.1f ms, %s).", maze::LANGUAGE_CODES[maze::g_language],
            look.state == look.SLOW_CALL ? "reading the game's texts is slow here" : "too few messages on the phone", look.longest, look.slowest);
        return;
    }
    std::string why;
    look.signs.Language(&why);
    LogLine("a", "Language: \"%s\" by %d messages, %d letters (%s), longest call %.1f ms, %s.", maze::LANGUAGE_CODES[look.language],
        look.signs.texts, look.signs.letters, why.c_str(), look.longest, look.slowest);
    if (look.language == maze::g_language) return;
    maze::g_language = look.language;
    const std::string code = maze::LANGUAGE_CODES[look.language];
    WritePrivateProfileStringW(L"Language", L"Found", std::wstring(code.begin(), code.end()).c_str(), PathNextToPlugin(L".ini").c_str());
}

// The game's letters, once ViceHook has them ready. GameFont=0 in MazeDyno.ini keeps Windows' own.
constexpr const char* GAME_FONT = "gta_art_deco_condensed_bold";

int g_slow = 0; // frames of ours that took long

void LoadGameFont() {
    static bool done = false, asked = false;
    static int next = 0;
    static float height = 0;
    if (done) return;
    if (!asked) {
        asked = true, done = !ReadIni(L"HUD", L"GameFont", 1);
        if (done) return LogLine("a", "Letters: Windows' own, as MazeDyno.ini says.");
    }
    // Nothing can be measured until ViceHook has found the window.
    if (!height && (!(height = GameWindow().height) || getTextWidthFont("HH", 0.1f, screens::BOLD) <= 0)) {
        height = 0;
        return;
    }
    // Small ones for lists and the HUD, larger ones for big numbers, the largest only for a high resolution.
    constexpr float SIZES[screens::LETTER_SIZES] = {36, 84, 168};
    float em = SIZES[next];
    screens::Letters letters;
    int width = 0, high = 0;
    int state = gameAtlasAt(GAME_FONT, em, &letters.texture, &width, &high);
    if (!state) return;
    if (state < 0) {
        char why[200] = {};
        gameAtlasAtError(GAME_FONT, em, why, sizeof(why));
        done = true;
        return LogLine("a", "Letters: Windows' own instead of the game's at %.0f: %s", em, why);
    }
    int count = 0;
    for (int i = 0; i < screens::GLYPHS; i++) {
        VhAtlasPlace p{};
        if (!gameAtlasAtGlyph(GAME_FONT, em, GAME_FONT, screens::CodeOf(i), &p)) continue;
        letters.glyphs[i] = {(float)p.x, (float)p.y, (float)p.w, (float)p.h, p.originX, p.originY, p.advance};
        count++;
    }
    letters.em = em, letters.cap = letters.glyphs['H' - 32].h;
    letters.ready = letters.cap > 0.5f * em && letters.cap < em;
    if (!next) {
        float pair = getTextWidthFont("HH", 0.1f, screens::BOLD), line = getTextHeight("H", 0.1f, screens::BOLD) * 10, shape = GameWindow().shape;
        for (int i = 0; i < screens::GLYPHS; i++) {
            const int code = screens::CodeOf(i);
            char text[5] = {'H', (char)code, 'H', 0};
            if (code > 127) text[1] = (char)(0xC0 | code >> 6), text[2] = (char)(0x80 | (code & 63)), text[3] = 'H';
            screens::g_font.widths[i] = std::max(0.0f, getTextWidthFont(text, 0.1f, screens::BOLD) - pair) * shape / 0.1f;
        }
        if (line > 0.8f && line < 1.6f) screens::g_font.line = line;
    }
    preloadTextures(&letters.texture, 1);
    LogLine("a", "Letters: %s at %.0f, %d of %d, %s. Picture %d of %d x %d, capital %.0f high, window %.0f high.", GAME_FONT, em, count, screens::GLYPHS, letters.ready ? "in use" : "not used", letters.texture, width, high, letters.cap, height);
    screens::g_font.sizes[next] = letters;
    done = ++next == (height > 1300 ? 3 : 2);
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
    if (!maze::OnlyOne("MazeDyno")) return; // in mods and in plugins
    LogLine("w", "Maze Dyno " MOD_VERSION);
    g_vise = GetModuleHandleW(L"vise_core.dll") != nullptr;
#ifdef DYNO_TEST_VISE
    g_vise = true;
#endif
    ReadLanguage();
    screens::g_measure = [](const char* text, int font) { return getTextWidthFont(text, 0.1f, font) * GameWindow().shape / 0.1f; };
    if (!g_vise && !phoneAppAdd(APP, ICON)) {
        LogLine("a", "The app can't be added to the phone: ViceHook.log says why.");
        showNotification(maze::T("Maze Dyno: the app can't be added to the phone").c_str());
        return;
    }
    if (!eventSubscribe(g_module, "phone_select", OnPhoneSelect, nullptr)) LogLine("a", "No phone_select event.");
    LoadHud();
    LoadRuns();
    MakeSounds();
    double files = since();
    if (!g_vise) phoneFocusedApp();
    Look();
    while (!g_looked) WAIT(0);
    double phoneTook = since();
    FinishUpdate(OwnFiles());
    screens::g_about = "Version " MOD_VERSION " by maze179";
    screens::g_banner = IsWidePicture(PathNextToPlugin(L".png"));
    int logo = createTexture(Utf8(PathNextToPlugin(L".png")).c_str());
    int name = layerBegin(0);
    screens::NamePage();
    layerEnd();
    int app = layerBegin(0);
    layerEnd();
    handset::Screen handScreen;
    handScreen.Start([](const char* text) { LogLine("a", "%s", text); });
    const bool onPhone = g_vise && ReadIni(L"Phone", L"OwnScreen", 1);
    const float gamma = std::clamp(ReadIni(L"Phone", L"Darken", 220), 100, 300) / 100.0f; // the phone's screen glows, so it shows colours lighter
    int presses = ReadPresses();
    if (g_vise && !BringIcon()) {
        LogLine("a", "VISE runs the phone, but maze_dyno.luau and maze_dyno.png couldn't be put in its scripts folder: the app has no icon.");
        showNotification(maze::T("Maze Dyno: copy maze_dyno.luau and maze_dyno.png into VISE's scripts folder to get the app's icon.").c_str());
    }
    maze::TellNews(PathNextToPlugin(L".ini").c_str(), MOD_VERSION, "What's new in Maze Dyno " MOD_VERSION, {"The app speaks your game's language now.", "English, German, French, Spanish, Portuguese and Polish.", "Choose another one with Use in MazeDyno.ini."});
    StartUpdateCheck();
    LogLine("a", "Ready: %.1f ms for files, %.1f ms beside the game for the phone, %.1f ms for the rest. Picture %d, layers %d and %d. Icon from %s, %d presses so far, runs of %d cars kept.", files, phoneTook, since(), logo, name, app, g_vise ? "VISE" : "ViceHook", presses, (int)g_runs.size());
    double worked = 0, most = 0;
    int frames = 0, reports = 0;

    double time = 0;
    ULONGLONG doneAt = 0, drawnAt = 0, runClock = 0;
    int up = 0, phoneOpens = 0, toldNews = screens::NEWS_NONE, seenNews = screens::NEWS_NONE;
    int heard = 0; // how many start lights were on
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
                sum += ms, top = std::max(top, ms), g_slow += ms > 2;
#ifdef DYNO_TEST_FONTS
                static int slow = 0;
                if (ms > 2 && slow++ < 60) LogLine("a", "Slow frame: %.1f ms, app %d, page %d, state %d.", ms, (int)g_open, g_page, (int)g_run.state);
#endif
            }
        } timer(worked, most, (double)rate.QuadPart);
        if (++frames == 1200) {
            if (reports++ < 6) LogLine("a", "Time a frame: %.3f ms on average, %.2f ms at most, %d over 2 ms so far.", worked / frames, most, g_slow);
            worked = most = frames = 0;
        }
        LoadGameFont();
        ULONGLONG clock = GetTickCount64();
        FollowLanguage(clock);
        float step = MISC::GET_FRAME_TIME();
        bool phone = phoneScreenOpen();
        if (maze::Noting()) {
            // After the other Maze mods, which use the same place on the screen.
            static ULONGLONG ready = 0, quiet = 0;
            const bool world = PLAYER::PLAYER_PED_ID().valid() && !CAM::IS_SCREEN_FADED_OUT() && !DLC::GET_IS_LOADING_SCREEN_ACTIVE();
            if (!world) ready = 0;
            else if (!ready) ready = clock;
            static ULONGLONG asked = 0;
            if (world && clock - asked > 250) {
                asked = clock;
                if (maze::OthersFirst({"MazeSpeedworksUpdating", "MazeEnginesUpdating", "MazeWheelsUpdating", "MazeExhaustsUpdating"})) quiet = clock;
            }
            if (world && !phone && clock - ready > 20000 && clock - quiet > 1000) maze::ShowNote(g_module, clock);
        }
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
        // The car's numbers are only read while something shows or measures them.
        bool shows = g_run.Active() || g_hud.on || (doneAt && clock - doneAt < 6000);
        screens::Live live;
        live.inCar = car.valid();
        if (shows || phone || !loggedCar) live = ReadCar(car, &shifting);
        if (car.valid() && (car != meterCar || shows || phone)) model = ENTITY::GET_ENTITY_MODEL(car), g_shown = model;
        if (car.valid() && live.redline <= 0) drive::Look(); // ViceHook doesn't tell, so the game is asked
        if (car.valid() && !loggedCar && drive::g_state != 1) {
            loggedCar = true;
            LogLine("a", "Engine and gears from %s (%d, %.0f ms beside the game). Mass %.0f kg.", drive::g_state == 0 ? "ViceHook" : drive::g_state == 2 ? "the game" : "nowhere", (int)drive::g_state, drive::g_tookMs, MassOf(car));
            LogLine("a", "First car %08X: %.0f rpm, idle %.0f, redline %.0f, gear %d, %.1f m/s, frame %.4f s.", model, live.rpm, live.idle, live.redline, live.gear, live.speed, step);
        }

        screens::Update news = UpdateNews();
        if (news.state != toldNews && car.valid()) {
            toldNews = news.state;
            if (news.state == screens::NEWS_OUT) showNotification(maze::T("Maze Dyno " + std::string(news.tag) + " is out. Open the app on your phone to get it.").c_str());
            if (news.state == screens::NEWS_READY) showNotification(maze::T("Maze Dyno " + std::string(news.tag) + " is ready. It starts with the next game.").c_str());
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
                Play(ask && g_answer ? sounds::CANCEL : sounds::SELECT);
                if (ask && g_answer == 0) TakeUpdate();
                else {
                    if (ask) SkipUpdate();
                    g_news = false;
                }
            } else if (g_page == screens::PAGE_HUD) g_hud.Choose(g_row), SaveHud(), Play(sounds::SELECT), LogLine("a", "Settings: row %d chosen, HUD %s.", g_row, g_hud.on ? "on" : "off");
            else if (g_page == screens::PAGE_RANK) g_rankBy = (g_rankBy + 1) % screens::RANK_KINDS, g_rankFirst = 0, Play(sounds::SELECT);
            else if (g_run.state == dyno::BRAKING) endNow = true, Play(sounds::SELECT);
            else if (g_run.Active()) g_run.Cancel(), g_callouts.Clear(), Play(sounds::CANCEL);
            else if (g_action == screens::ACT_KEEP) {
                auto it = g_runs.find(g_shown);
                if (it != g_runs.end()) it->second.ChangeBase(), SaveRuns(), Play(sounds::SELECT), LogLine("a", "Baseline of %08X %s.", g_shown, it->second.hasBase ? "kept" : "removed");
            } else if (car.valid()) g_run.Arm(), runCar = car, g_page = screens::PAGE_LIVE, Play(sounds::ARM);
            if (g_action != screens::ACT_KEEP) g_action = screens::ACT_RUN;
        }
        // One sample for the run and for the HUD's live power. No time passes while the game is paused.
        float mass = 0;
        dyno::Sample sample{};
        bool measure = car.valid() && step > 0 && (g_run.Active() || g_hud.on);
        if (measure) {
            time += step;
            mass = MassOf(car);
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
                drive::Car geared;
                for (int gear = 1; gear < 12 && before != dyno::RUNNING && before != dyno::BRAKING; gear++) {
                    float ratio = 0;
                    if (!vehicleHandlingGet(car, VH_HANDLING_GEAR_RATIO(gear), &ratio) || !(ratio > 0)) {
                        if (gear == 1) drive::Read(&car, &geared);
                        ratio = geared.ratios[geared.ratios[0] < 0 ? gear : gear - 1];
                    }
                    g_run.ratios[gear] = std::isfinite(ratio) && ratio > 0 ? ratio : 0;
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
                    if (g_run.result.partial) g_callouts.Add({"Power", "NOT ALL OF IT", "Change up once more next time", screens::WHITE}), LogLine("a", "Not full power: the last gear ended too early.");
                    if (g_page != screens::PAGE_TIMES) g_page = screens::PAGE_GRAPH;
                    g_action = screens::ACT_RUN;
                }
                LogRun(g_run.result, runModel, seconds, (clock - runClock) / 1000.0);
            }
        }
        if (g_run.state != dyno::READY) g_lights.Off();
        // One sound for each light that comes on, another for green.
        int lit = g_lights.On() ? g_lights.Shown(time) : 0;
        if (lit > heard) Play(lit == 4 ? sounds::GREEN : sounds::LIGHT);
        heard = lit;
        // The messages of a run can stay up a little longer than its strip.
        bool draws = g_run.Active() || g_hud.on || g_callouts.Any() || (doneAt && clock - doneAt < 6000);
        Window window = draws ? GameWindow() : Window{};
        float shape = window.shape;
        double beat = clock / 1000.0;
        screens::g_shape = shape, screens::g_high = std::max(720.0f, window.height);
        if (g_run.Active() || (doneAt && clock - doneAt < 6000)) {
            int lights = g_lights.On() ? g_lights.Shown(time) : -1;
            if (g_hud.frame) screens::Frame(g_run.state, beat, shape);
            screens::Strip(live, g_run.state, g_run.result, g_run.Seconds(), shape, g_hud.units, lights, phone, beat);
            if (lights >= 0) screens::StartLights(lights, shape);
        }
        g_callouts.Draw(beat, shape);

        if (g_hud.on && car.valid() && !CAM::IS_SCREEN_FADED_OUT() && (!HudInTheWay(car, live.speed, clock) || g_run.Active())) {
            auto it = g_runs.find(model);
            screens::DrawHud(g_hud, live, g_meter.power, g_meter.torque, it == g_runs.end() ? nullptr : &it->second.last, shape, g_run.state, beat, g_run.Seconds());
        }

        bool inHand = false; // on the phone's own screen, else ViceHook draws it
        if (onPhone) {
            if (g_open) inHand = handScreen.Show(paper::g_studio, clock);
            else handScreen.Close(clock);
        }
        if (g_open && clock - drawnAt >= 50) {
            drawnAt = clock;
            auto it = g_runs.find(g_shown);
            const dyno::Runs* runs = it == g_runs.end() ? nullptr : &it->second;
            screens::g_button = !g_pad ? screens::BUTTON_NONE : getPadKind() == VH_PAD_PLAYSTATION ? screens::BUTTON_CROSS : screens::BUTTON_A;
            std::vector<paper::Mark> page;
            std::vector<paper::Part> parts;
            if (inHand) paper::g_page = &page, paper::g_parts = &parts, news.share = std::floor(news.share * 5) / 5; // few different pages
            else layerBegin(app);
            screens::g_shape = 0.5f, screens::g_high = 1024;
            if (g_news && news.state != screens::NEWS_NONE) screens::NewsPage(logo, news, g_answer);
            else if (g_page == screens::PAGE_LIVE) screens::LivePage(logo, live, g_run.state, g_action, news, g_hud.units);
            else if (g_page == screens::PAGE_HUD) screens::HudPage(logo, g_hud, g_row);
            else if (g_page == screens::PAGE_TIMES) screens::TimesPage(logo, runs, g_run.state, g_action, g_hud.units, live.inCar);
            else if (g_page == screens::PAGE_RANK) screens::RankPage(logo, screens::Rank(g_runs, g_rankBy, g_hud.units, g_shown), g_rankBy, g_rankFirst, g_hud.units);
            else screens::GraphPage(logo, runs, g_run.state, g_action, g_hud.units, live.inCar, screens::CarName(g_shown));
            if (inHand) {
                paper::g_page = nullptr, paper::g_parts = nullptr;
                handScreen.Want(paper::g_studio, std::move(page), std::move(parts), PathNextToPlugin(L".png"), gamma);
            } else layerEnd();
        }
        int want = g_open && !inHand ? app : focus ? name : 0;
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
        maze::LetGo();
        keyboardHandlerUnregister(OnKey);
        scriptUnregister(module);
    }
    return TRUE;
}
