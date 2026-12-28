// The short sounds of the app and of the start lights. They are made here from plain tones, so there are no sound files to install.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace sounds {

enum Sound { TAB, MOVE, SELECT, CANCEL, ARM, LIGHT, GREEN, SOUNDS };
constexpr int RATE = 44100;

// A tone that starts at AT seconds, goes from FROM to TO hertz and fades out over LENGTH seconds. HOLD is the part of it before
// the fade.
struct Tone { float at, length, from, to, level, hold; };

inline std::vector<Tone> TonesOf(int sound) {
    switch (sound) {
    case TAB: return {{0, 0.055f, 1500, 1150, 0.40f, 0}, {0, 0.018f, 3400, 2600, 0.16f, 0}};
    case MOVE: return {{0, 0.040f, 1050, 900, 0.34f, 0}, {0, 0.012f, 2900, 2400, 0.10f, 0}};
    case SELECT: return {{0, 0.080f, 880, 880, 0.36f, 0.1f}, {0.035f, 0.110f, 1320, 1320, 0.36f, 0.1f}};
    case CANCEL: return {{0, 0.090f, 740, 700, 0.36f, 0.1f}, {0.055f, 0.140f, 494, 470, 0.38f, 0.1f}};
    case ARM: return {{0, 0.110f, 587, 587, 0.34f, 0.2f}, {0.080f, 0.110f, 740, 740, 0.34f, 0.2f}, {0.160f, 0.260f, 988, 988, 0.38f, 0.2f}};
    case LIGHT: return {{0, 0.240f, 622, 622, 0.52f, 0.5f}, {0, 0.240f, 1244, 1244, 0.12f, 0.4f}};
    default: return {{0, 0.700f, 1244, 1244, 0.50f, 0.5f}, {0, 0.700f, 1866, 1866, 0.14f, 0.3f}, {0, 0.500f, 622, 622, 0.16f, 0.3f}};
    }
}

inline std::vector<int16_t> Make(int sound) {
    std::vector<Tone> tones = TonesOf(sound);
    float end = 0;
    for (const Tone& t : tones) end = std::max(end, t.at + t.length);
    std::vector<float> mix((size_t)(end * RATE) + 1);
    for (const Tone& t : tones) {
        double turn = 0;
        int count = (int)(t.length * RATE);
        for (int i = 0; i < count; i++) {
            float at = (float)i / count, rise = std::min(1.0f, i / (0.003f * RATE)), fade = at <= t.hold ? 1.0f : (1 - at) / (1 - t.hold);
            turn += 6.283185307 * (t.from + (t.to - t.from) * at) / RATE;
            size_t place = (size_t)(t.at * RATE) + i;
            if (place < mix.size()) mix[place] += t.level * rise * fade * fade * (float)std::sin(turn);
        }
    }
    std::vector<int16_t> out(mix.size());
    for (size_t i = 0; i < mix.size(); i++) out[i] = (int16_t)(std::clamp(mix[i], -1.0f, 1.0f) * 32000);
    return out;
}

// A whole .wav file: one channel, 16 bits.
inline std::vector<uint8_t> Wav(const std::vector<int16_t>& samples) {
    std::vector<uint8_t> file;
    auto number = [&](uint32_t v, int bytes) { for (int i = 0; i < bytes; i++) file.push_back((uint8_t)(v >> 8 * i)); };
    auto word = [&](const char* t) { file.insert(file.end(), t, t + 4); };
    uint32_t size = (uint32_t)samples.size() * 2;
    word("RIFF"), number(36 + size, 4), word("WAVE"), word("fmt "), number(16, 4), number(1, 2), number(1, 2), number(RATE, 4), number(RATE * 2, 4), number(2, 2), number(16, 2);
    word("data"), number(size, 4);
    for (int16_t s : samples) number((uint16_t)s, 2);
    return file;
}

} // namespace sounds
