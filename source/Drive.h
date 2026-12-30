// The engine and the gearbox of a car, read from the game itself. For players whose ViceHook doesn't give
// "vehicle.engine..." and "vehicle.gearbox..." (the one inside VISE). Reads only, and only when the game's code looks as expected.
#pragma once
#include <windows.h>
#include <psapi.h>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#pragma comment(lib, "psapi.lib")

namespace drive {

struct Car {
    float speed = 0, redline = 0, idle = 0; // radians a second
    int gear = 0, target = 0, count = 0;    // 0 is reverse, 1 first
    float ratios[12] = {};
};

typedef void*(__fastcall* ResolveFn)(void* handle);
typedef uint8_t*(__fastcall* PartFn)(uint32_t id);
inline ResolveFn g_resolve = nullptr;
inline PartFn g_gearbox = nullptr, g_engine = nullptr;
inline std::atomic<int> g_state{0}; // 0 not looked yet, 1 looking, 2 found, 3 not there
inline float g_tookMs = 0;

// The start of _GET_NUM_AVAILABLE_VEHICLE_GEARS and of GET_VEHICLE_ENVEFF_SCALE (it gives rpm). -1 is any byte.
inline constexpr int16_t GEARS[] = {0x48,0x83,0xEC,0x38,0x48,0x8B,0x01,0x48,0x8B,0x49,0x08,0x48,0x89,0x44,0x24,0x28,0x48,0x89,0x4C,0x24,0x30,0x48,0x85,0xC0,0x74,-1,
    0x48,0x8D,0x4C,0x24,0x28,0xE8,-1,-1,-1,-1,0x48,0x85,0xC0,0x74,-1,0x8B,0x88,0x9C,0,0,0,0xE8,-1,-1,-1,-1,0x8B,0x80,0xE4,0,0,0};
inline constexpr int16_t REVS[] = {0x48,0x83,0xEC,0x68,0xC5,0xF8,0x29,0x74,0x24,0x50,0x48,0x8B,0x01,0x48,0x8B,0x49,0x08,0x48,0x89,0x44,0x24,0x30,0x48,0x89,0x4C,0x24,0x38,0x48,0x85,0xC0,0x74,-1,
    0x48,0x8D,0x4C,0x24,0x30,0xE8,-1,-1,-1,-1,0xC5,0xFA,0x10,0x05,-1,-1,-1,-1,0x48,0x85,0xC0,0x74,-1,0x8B,0x88,0x9C,0,0,0,0xC5,0xF8,0x28,0xF0,0xE8,-1,-1,-1,-1};
constexpr int GEARS_RESOLVE = 31, GEARS_PART = 47, REVS_RESOLVE = 37, REVS_PART = 65; // where the calls are in them

// The only place with these bytes, else null.
template <size_t N> const uint8_t* Only(const uint8_t* from, size_t size, const int16_t (&want)[N]) {
    const uint8_t *found = nullptr, *end = size > N ? from + size - N : from;
    for (const uint8_t* p = from; p < end; p++) {
        p = (const uint8_t*)memchr(p, want[0], end - p);
        if (!p) break;
        if (p[1] != want[1] || p[2] != want[2] || p[3] != want[3]) continue;
        size_t i = 4;
        while (i < N && (want[i] < 0 || p[i] == want[i])) i++;
        if (i < N) continue;
        if (found) return nullptr;
        found = p;
    }
    return found;
}
inline const uint8_t* Called(const uint8_t* call) { return *call == 0xE8 ? call + 5 + *(const int32_t*)(call + 1) : nullptr; }

inline bool LookIn(const uint8_t* image) {
    __try {
        auto dos = (const IMAGE_DOS_HEADER*)image;
        if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
        auto nt = (const IMAGE_NT_HEADERS64*)(image + dos->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.SizeOfImage < 0x4000000) return false; // not the game
        auto part = IMAGE_FIRST_SECTION(nt);
        const uint8_t *gears = nullptr, *revs = nullptr;
        for (int i = 0; i < nt->FileHeader.NumberOfSections; i++) {
            if (!(part[i].Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
            if (!gears) gears = Only(image + part[i].VirtualAddress, part[i].Misc.VirtualSize, GEARS);
            if (!revs) revs = Only(image + part[i].VirtualAddress, part[i].Misc.VirtualSize, REVS);
        }
        if (!gears || !revs || Called(gears + GEARS_RESOLVE) != Called(revs + REVS_RESOLVE)) return false;
        g_resolve = (ResolveFn)Called(gears + GEARS_RESOLVE);
        g_gearbox = (PartFn)Called(gears + GEARS_PART), g_engine = (PartFn)Called(revs + REVS_PART);
        return g_resolve && g_gearbox && g_engine;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// Launchers name the game's module differently, so every big one is asked. Beside the game: it's a hundred megabytes of code.
inline void Look() {
    int none = 0;
    if (!g_state.compare_exchange_strong(none, 1)) return;
    HANDLE thread = CreateThread(nullptr, 0, [](void*) -> DWORD {
        LARGE_INTEGER rate, from, to;
        QueryPerformanceFrequency(&rate), QueryPerformanceCounter(&from);
        static HMODULE all[2048];
        DWORD bytes = 0;
        bool found = false;
        if (EnumProcessModules(GetCurrentProcess(), all, sizeof(all), &bytes))
            for (DWORD i = 0; i < bytes / sizeof(HMODULE) && i < 2048 && !found; i++) found = LookIn((const uint8_t*)all[i]);
        if (!found) found = LookIn((const uint8_t*)GetModuleHandleW(nullptr));
        QueryPerformanceCounter(&to);
        g_tookMs = (to.QuadPart - from.QuadPart) * 1000.0f / rate.QuadPart;
        g_state = found ? 2 : 3;
        return 0;
    }, nullptr, CREATE_SUSPENDED, nullptr);
    if (!thread) { g_state = 3; return; }
    SetThreadPriority(thread, THREAD_PRIORITY_BELOW_NORMAL);
    ResumeThread(thread);
    CloseHandle(thread);
}

inline bool Sane(float v, float most) { return std::isfinite(v) && v >= 0 && v < most; }

// On the script thread. HANDLE is the car's 16 bytes. False for what has no such engine: bicycles, boats without a gearbox.
inline bool Read(const void* handle, Car* out) {
    *out = {};
    if (g_state != 2) return false;
    __try {
        uint8_t copy[16];
        memcpy(copy, handle, 16);
        auto car = (const uint8_t*)g_resolve(copy);
        if (!car) return false;
        const uint32_t id = *(const uint32_t*)(car + 0x9C);
        const uint8_t *engine = g_engine(id), *box = g_gearbox(id);
        if (!engine || !box) return false;
        const uint32_t engines = *(const uint32_t*)(engine + 0xEC);
        auto first = *(const uint8_t* const*)(engine + 0xF0);
        if (!engines || engines > 8 || !first) return false;
        Car c;
        c.speed = *(const float*)(first + 0x34), c.redline = *(const float*)(first + 0x70), c.idle = *(const float*)(first + 0x74);
        c.gear = *(const int*)(box + 0xD4), c.target = *(const int*)(box + 0xDC), c.count = *(const int*)(box + 0xE4);
        if (!Sane(c.speed, 5000) || !Sane(c.redline, 5000) || !Sane(c.idle, c.redline + 1) || c.redline < 50) return false;
        if (c.count < 1 || c.count > 20 || c.gear < 0 || c.gear >= c.count || c.target < 0 || c.target >= c.count) return false;
        auto ratios = *(const float* const*)(box + 0x38);
        const int known = *(const int*)(box + 0x40);
        for (int i = 0; ratios && i < known && i < c.count && i < 12; i++) c.ratios[i] = std::isfinite(ratios[i]) && fabsf(ratios[i]) < 50 ? ratios[i] : 0;
        *out = c;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

} // namespace drive
