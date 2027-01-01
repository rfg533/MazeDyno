// The mod's texts in the language the game is set to. English is in the code, Texts.h has the others.
// Numbers don't matter when a text is looked up: "Camber -3" is found as "Camber #" and gets its -3 back.
#pragma once
#include <cstdint>
#include <cstring>
#include <iterator>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace maze {

enum Language { ENGLISH, POLISH, GERMAN, FRENCH, SPANISH, PORTUGUESE, LANGUAGE_COUNT };
struct Translation { const char* english; const char* text[LANGUAGE_COUNT - 1]; };
#include "Texts.h"
constexpr const char* LANGUAGE_CODES[LANGUAGE_COUNT] = {"en", "pl", "de", "fr", "es", "pt"};
inline int g_language = ENGLISH;
#ifdef MAZE_MISSING
inline std::set<std::string> g_missing; // only in the tests
#endif

// The text with # for each number, and the numbers. "-3", "+2.5" and "1.5.0" are one number each; the 12 of "Flat-12" has no sign.
inline std::string Pattern(std::string_view text, std::vector<std::string>* numbers) {
    auto digit = [&](size_t i) { return i < text.size() && text[i] >= '0' && text[i] <= '9'; };
    auto letter = [&](size_t i) { return (text[i] | 32) >= 'a' && (text[i] | 32) <= 'z'; };
    std::string out;
    for (size_t i = 0; i < text.size();) {
        const bool sign = (text[i] == '+' || text[i] == '-') && digit(i + 1) && (i == 0 || !(letter(i - 1) || digit(i - 1)));
        if (!sign && !digit(i)) { out += text[i++]; continue; }
        const size_t from = i++;
        while (digit(i) || ((text[i < text.size() ? i : 0] == '.' || text[i < text.size() ? i : 0] == ',') && i < text.size() && digit(i + 1))) i++;
        numbers->push_back(std::string(text.substr(from, i - from)));
        out += '#';
    }
    return out;
}

// The text in the game's language, or as it is when there's no translation.
inline std::string T(const std::string& english) {
    if (g_language <= ENGLISH || g_language >= LANGUAGE_COUNT) return english;
    static const std::unordered_map<std::string_view, const Translation*> table = [] {
        std::unordered_map<std::string_view, const Translation*> all;
        for (const Translation& entry : TEXTS) all.emplace(entry.english, &entry);
        return all;
    }();
    std::vector<std::string> numbers;
    const auto found = table.find(Pattern(english, &numbers));
#ifdef MAZE_MISSING
    if (found == table.end()) g_missing.insert(english);
#endif
    if (found == table.end()) return english;
    std::string out;
    size_t next = 0;
    for (const char* at = found->second->text[g_language - 1]; *at; at++) {
        if (*at == '#' && next < numbers.size()) out += numbers[next++];
        else if (*at == '{' && at[1] >= '1' && at[1] <= '9' && at[2] == '}' && (size_t)(at[1] - '1') < numbers.size()) out += numbers[at[1] - '1'], at += 2;
        else out += *at;
    }
    return out;
}

// The language of the game's own texts, by letters and short words of each language. The game's own number for it means
// nothing we know in this build. Italian is here only so it isn't taken for French or Portuguese.
// Counts the signs of each language in the texts it is given.
struct LanguageSigns {
    std::vector<int> found;
    int letters = 0, texts = 0;

    struct Signs { int language; const char* code; std::vector<const char*> all; };
    static const std::vector<Signs>& All() {
        static const std::vector<Signs> SIGNS = {
            {POLISH, "pl", {"ł", "Ł", "ą", "ę", "ś", "Ś", "ż", "Ż", "ź", "ć", "ń"}},
            {GERMAN, "de", {"ä", "ö", "ü", "Ä", "Ö", "Ü", "ß", " und ", " für ", " der ", " die "}},
            {FRENCH, "fr", {"ê", "è", "œ", " les ", " des ", " du ", " et ", " votre ", " d'", " l'"}},
            {SPANISH, "es", {"ñ", "¿", "¡", "ción", " el ", " los ", " las ", " del ", " y "}},
            {PORTUGUESE, "pt", {"ã", "õ", "ção", " do ", " dos ", " da ", " das ", " em ", " os "}},
            {ENGLISH, "it", {" di ", " il ", " della ", " gli ", "zione", " è ", " le ", " da "}},
        };
        return SIGNS;
    }

    void Add(const char* raw) {
        found.resize(All().size());
        letters += (int)strlen(raw), texts++;
        const std::string text = " " + std::string(raw) + " ";
        for (size_t i = 0; i < All().size(); i++) {
            for (const char* sign : All()[i].all) {
                for (size_t at = text.find(sign); at != std::string::npos; at = text.find(sign, at + 1)) found[i]++;
            }
        }
    }

    int Language(std::string* why = nullptr) const {
        int best = 0, language = ENGLISH;
        for (size_t i = 0; i < All().size(); i++) {
            const int count = i < found.size() ? found[i] : 0;
            if (why) *why += (i ? " " : "") + std::string(All()[i].code) + " " + std::to_string(count);
            if (count > best) best = count, language = All()[i].language;
        }
        return best >= 5 ? language : ENGLISH;
    }
};

// Finds the game's language from the phone's messages without holding the game up: one call to ViceHook a step, and it is
// over once two looks in a row agree. On some launchers these calls take long (MazeDyno#1): the second slow one
// ends it, and the language stays as it was. The first may only be slow because the game has just loaded. Thread is VhPhoneThread; a template so the tests can do without ViceHook.
template <class Thread>
struct LanguageLook {
    int (*threads)(Thread*, int) = nullptr;
    int (*messages)(uint32_t, uint32_t*, int) = nullptr;
    int (*label)(uint32_t, char*, int) = nullptr;
    double (*now)() = nullptr; // milliseconds

    static constexpr double SLOW = 8;     // ms, one call
    static constexpr int LOOKS = 60;      // then it gives up
    enum State { LOOKING, FOUND, SLOW_CALL, GAVE_UP } state = LOOKING;
    int language = -1;
    double longest = 0;
    const char* slowest = "";
    LanguageSigns signs;

    // True in the step it ends in.
    bool Step(uint64_t clock) {
        if (state != LOOKING || clock < next) return false;
        switch (part) {
        case 0: {
            if (looks++ >= LOOKS) return End(GAVE_UP);
            count = 0, at = 0, labels.clear(), signs = {};
            if (!Timed("phoneThreads", [&] { count = threads(all, 24); })) return End(SLOW_CALL);
            count = count > 24 ? 24 : count;
            if (count <= 0) return Wait(clock);
            part = 1;
            return false;
        }
        case 1: {
            uint32_t keys[24] = {};
            int n = 0;
            if (!Timed("phoneMessages", [&] { n = messages(all[at].thread, keys, 24); })) return End(SLOW_CALL);
            for (int k = 0; k < n && k < 24; k++) labels.push_back(keys[k]);
            if (++at < count && labels.size() < 120) return false;
            at = 0, part = 2;
            return false;
        }
        default: {
            if (at < (int)labels.size()) {
                char raw[512] = {};
                int length = 0;
                if (!Timed("textLabelGet", [&] { length = label(labels[at], raw, sizeof(raw)); })) return End(SLOW_CALL);
                raw[sizeof(raw) - 1] = 0;
                if (length > 0) signs.Add(raw);
                if (++at < (int)labels.size()) return false;
            }
            const int guess = signs.Language();
            // Little text without the signs of another language isn't English yet.
            if (guess == ENGLISH && signs.letters < 600) return Wait(clock);
            if (guess != before) { before = guess; return Wait(clock); }
            language = guess;
            return End(FOUND);
        }
        }
    }

private:
    Thread all[24] = {};
    std::vector<uint32_t> labels;
    uint64_t next = 0;
    int part = 0, count = 0, at = 0, looks = 0, slow = 0, before = -1;

    bool Wait(uint64_t clock) { part = 0, next = clock + (looks < 12 ? 5000 : 60000); return false; }
    bool End(State end) { state = end; labels.clear(); return true; }
    template <class Call> bool Timed(const char* name, Call call) {
        const double start = now();
        call();
        const double took = now() - start;
        if (took > longest) longest = took, slowest = name;
        return took <= SLOW || ++slow < 2;
    }
};

} // namespace maze
