// Maze Dyno by maze179, a ViceHook plugin for GTA VI build 1.0.2.1.
//
// An app on the in-game phone that measures the car you drive: a pull from standing gives its power and torque over the
// revs and its 0 to 50 and 0 to 100 km/h times. Nothing in the game or the save is changed.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <xinput.h>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include "natives.h"
#include "Dyno.h"
#include "Screens.h"

#define MOD_VERSION "0.3.1"

namespace {

HMODULE g_module;
constexpr uint32_t APP = 0x4D5A4459;             // "MZDY", no game app has it
constexpr uint64_t ICON = 0x7F76BAFA77B67264ull; // the game's grey placeholder

bool g_open = false;   // our app is on the phone. All of these: script thread only
bool g_select = false; // the player chose our tile, or pressed select in our app
int g_page = 0, g_row = 0; // the page, and the row on the HUD page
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

// The HUD's settings are kept in MazeDyno.ini.
void LoadHud() {
    std::string ini = PathNextToPlugin(".ini");
    auto read = [&](const char* key, int otherwise) { return (int)GetPrivateProfileIntA("HUD", key, otherwise, ini.c_str()); };
    g_hud.on = read("Show", g_hud.on) != 0;
    for (int i = 0; i < screens::HUD_ITEMS; i++) g_hud.items[i] = read(screens::HUD_KEYS[i], g_hud.items[i]) != 0;
    g_hud.place = std::clamp(read("Place", g_hud.place), 0, screens::PLACE_COUNT - 1);
}

void SaveHud() {
    std::string ini = PathNextToPlugin(".ini");
    bool ok = true;
    auto write = [&](const char* key, int value) { ok &= WritePrivateProfileStringA("HUD", key, std::to_string(value).c_str(), ini.c_str()) != 0; };
    write("Show", g_hud.on);
    for (int i = 0; i < screens::HUD_ITEMS; i++) write(screens::HUD_KEYS[i], g_hud.items[i]);
    write("Place", g_hud.place);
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
    if (key == VK_LEFT || key == VK_GAMEPAD_DPAD_LEFT) g_page = std::max(g_page - 1, 0);
    if (key == VK_RIGHT || key == VK_GAMEPAD_DPAD_RIGHT) g_page = std::min(g_page + 1, screens::PAGES - 1);
    if (g_page != 2) return;
    if (key == VK_UP || key == VK_GAMEPAD_DPAD_UP) g_row = (g_row + screens::HUD_ROWS - 1) % screens::HUD_ROWS;
    if (key == VK_DOWN || key == VK_GAMEPAD_DPAD_DOWN) g_row = (g_row + 1) % screens::HUD_ROWS;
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
// MazeDyno.runs is text: "car MODEL", then for each run "run MASS REDLINE TO50 TO100 TOP" (the newest first) and its
// "gear N RPM POWER SPEED ..." lines. The curves are made again from these.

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
        for (const dyno::Result* r : {runs.hasLast ? &runs.last : nullptr, runs.hasBefore ? &runs.before : nullptr}) {
            if (!r) continue;
            fprintf(f, "run %.6g %.6g %.6g %.6g %.6g\n", r->mass, r->redline, r->to50, r->to100, r->topSpeed);
            for (auto& [gear, curve] : r->gears) {
                fprintf(f, "gear %d", gear);
                for (auto& p : curve) fprintf(f, " %.6g %.6g %.6g", p.rpm, p.power, p.speed);
                fputc('\n', f);
            }
        }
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
        dyno::Result read;
        if (sscanf_s(line, "car %x", &model) == 1) {
            runs = &g_runs[model], r = nullptr;
        } else if (runs && sscanf_s(line, "run %f %f %f %f %f", &read.mass, &read.redline, &read.to50, &read.to100, &read.topSpeed) == 5) {
            r = nullptr;
            if (runs->hasBefore || !sane(read.mass, 1e6f) || !sane(read.redline, 1e5f) || !sane(read.to50, 100) || !sane(read.to100, 100) || !sane(read.topSpeed, 1000)) continue;
            if (runs->hasLast) r = &runs->before, runs->hasBefore = true;
            else r = &runs->last, runs->hasLast = true;
            *r = read;
        } else if (r && !strncmp(line, "gear ", 5)) {
            char* at = line + 5;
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

void ScriptMain() {
    LARGE_INTEGER rate, begin, ready;
    QueryPerformanceFrequency(&rate);
    QueryPerformanceCounter(&begin);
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
    if (!g_vise) phoneFocusedApp();
    phoneScreenOpen();
    int logo = createTexture(PathNextToPlugin(".png").c_str());
    int name = layerBegin(0);
    screens::NamePage();
    layerEnd();
    int app = layerBegin(0);
    layerEnd();
    int presses = ReadPresses();
    QueryPerformanceCounter(&ready);
    LogLine("a", "Ready in %.1f ms. Picture %d, layers %d and %d. Icon from %s, %d presses so far, runs of %d cars kept.", (ready.QuadPart - begin.QuadPart) * 1000.0 / rate.QuadPart, logo, name, app, g_vise ? "VISE" : "ViceHook", presses, (int)g_runs.size());
    double worked = 0, most = 0;
    int frames = 0, reports = 0;

    double time = 0;
    ULONGLONG doneAt = 0, drawnAt = 0, runClock = 0;
    int up = 0, phoneOpens = 0;
    bool wasOpen = false, loggedCar = false;
    Vehicle runCar, meterCar;
    uint32_t model = 0;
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

        if (g_select) {
            g_select = false;
            if (!g_open) g_open = true, LogLine("a", "App opened.");
            else if (g_page == 2) g_hud.Choose(g_row), SaveHud(), LogLine("a", "HUD: row %d chosen, now %s.", g_row, g_hud.on ? "on" : "off");
            else if (g_run.Active()) g_run.Cancel();
            else if (car.valid()) g_run.Arm(), runCar = car, g_page = 0;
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
            if (!car.valid() || car != runCar) g_run.Cancel();
            else if (measure) {
                dyno::State before = g_run.state;
                g_run.redline = live.redline;
                for (int gear = 1; gear < 12 && before != dyno::RUNNING; gear++) {
                    float ratio = 0;
                    g_run.ratios[gear] = vehicleHandlingGet(car, VH_HANDLING_GEAR_RATIO(gear), &ratio) && std::isfinite(ratio) && ratio > 0 ? ratio : 0;
                }
                double seconds = g_run.Seconds();
                bool ended = g_run.Feed(sample, mass);
                if (before == dyno::READY && g_run.state == dyno::RUNNING) runClock = clock;
                if (ended) {
                    doneAt = clock;
                    if (g_run.state == dyno::DONE) {
                        g_runs[model].Add(g_run.result);
                        SaveRuns();
                        g_run.result = g_runs[model].last;
                        g_page = 1;
                    }
                    LogRun(g_run.result, model, seconds, (clock - runClock) / 1000.0);
                }
            }
        }
        if (g_run.Active() || (doneAt && clock - doneAt < 6000)) screens::Strip(live, g_run.state, g_run.result, g_run.Seconds(), WindowShape());

        if (g_hud.on && car.valid() && !CAM::IS_SCREEN_FADED_OUT()) {
            auto it = g_runs.find(model);
            screens::DrawHud(g_hud, live, g_meter.power, g_meter.torque, it == g_runs.end() ? nullptr : &it->second.last, WindowShape());
        }

        if (g_open && clock - drawnAt >= 50) {
            drawnAt = clock;
            auto it = g_runs.find(g_shown);
            const dyno::Runs* runs = it == g_runs.end() ? nullptr : &it->second;
            layerBegin(app);
            if (g_page == 0) screens::LivePage(logo, live, g_run.state);
            else if (g_page == 2) screens::HudPage(logo, g_hud, g_row);
            else screens::GraphPage(logo, runs ? &runs->last : nullptr, runs && runs->hasBefore ? &runs->before : nullptr, g_run.state);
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
        keyboardHandlerUnregister(OnKey);
        scriptUnregister(module);
    }
    return TRUE;
}
