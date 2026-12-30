// Updates. At start, a thread of its own asks GitHub for the newest release (nothing about the player or the game is sent).
// When it is newer, the app offers it. Only when the player chooses it are the files downloaded, checked against GitHub's
// SHA-256 and put in place of the old ones. ViceHook runs a copy of the plugin, so the file isn't locked. The new version
// starts with the next game. [Updates] CheckAtStart=0 turns all of it off, and so does a "no" to ViceHook's own check.
#pragma once

constexpr const wchar_t* RELEASE_PATH = L"/repos/rfg533/MazeDyno/releases/latest";
constexpr const char* DOWNLOAD_PATH = "/rfg533/MazeDyno/releases/download/";
constexpr size_t BIGGEST_FILE = 20 << 20;

struct UpdateFile {
    std::string name; // in the release
    std::wstring target;
    std::string sha256;
    size_t size = 0;
    std::vector<uint8_t> data;
};
enum UpdateState { UPDATE_NONE, UPDATE_OFFERED, UPDATE_LOADING, UPDATE_DONE, UPDATE_FAILED };
std::atomic<int> g_update{UPDATE_NONE};
std::atomic<bool> g_updateStop{false};
std::atomic<size_t> g_updateGot{0}, g_updateSize{0};
std::string g_updateTag; // these two are written before g_update says OFFERED, and only read after that
std::vector<UpdateFile> g_updateFiles;

bool WebGet(const wchar_t* host, const std::wstring& path, size_t most, std::vector<uint8_t>* out, std::atomic<size_t>* got) {
    out->clear();
    bool good = false;
    HINTERNET session = WinHttpOpen(L"MazeDyno", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0);
    HINTERNET server = session ? WinHttpConnect(session, host, INTERNET_DEFAULT_HTTPS_PORT, 0) : nullptr;
    HINTERNET request = server ? WinHttpOpenRequest(server, L"GET", path.c_str(), nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE) : nullptr;
    DWORD status = 0, size = sizeof(status);
    if (request) WinHttpSetTimeouts(request, 8000, 8000, 10000, 15000);
    if (request && WinHttpSendRequest(request, nullptr, 0, nullptr, 0, 0, 0) && WinHttpReceiveResponse(request, nullptr) &&
        WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &size, nullptr) && status == 200) {
        std::vector<uint8_t> part(64 << 10);
        DWORD count = 0;
        while (!g_updateStop && WinHttpReadData(request, part.data(), (DWORD)part.size(), &count)) {
            if (!count) {
                good = true;
                break;
            }
            if (out->size() + count > most) break;
            out->insert(out->end(), part.begin(), part.begin() + count);
            if (got) *got += count;
        }
    }
    if (!good) LogLine("a", "Update: no answer from GitHub (status %u, error %u).", (unsigned)status, (unsigned)GetLastError());
    for (HINTERNET handle : {request, server, session}) if (handle) WinHttpCloseHandle(handle);
    return good;
}

// The value of the first "key": after FROM, and before END. A key inside a text has its quotes escaped, so it doesn't match.
std::string JsonValue(const std::string& json, const char* key, size_t from, size_t end, size_t* after = nullptr) {
    const std::string wanted = std::string("\"") + key + "\"";
    for (size_t at = json.find(wanted, from); at != std::string::npos && at < end; at = json.find(wanted, at + 1)) {
        size_t next = json.find_first_not_of(" \r\n\t", at + wanted.size());
        if ((at && json[at - 1] == '\\') || next == std::string::npos || json[next] != ':') continue;
        next = json.find_first_not_of(" \r\n\t", next + 1);
        if (next == std::string::npos) return {};
        size_t stop = json[next] == '"' ? json.find('"', next + 1) : json.find_first_of(",}] \r\n\t", next);
        if (stop == std::string::npos) return {};
        if (after) *after = stop;
        return json[next] == '"' ? json.substr(next + 1, stop - next - 1) : json.substr(next, stop - next);
    }
    return {};
}

// "v1.2.3" as numbers. FALSE for anything else: the tag also goes into an address.
bool ReadVersion(const std::string& text, int (&parts)[3]) {
    char rest = 0;
    const char* start = text.c_str() + (text[0] == 'v');
    return *start >= '0' && *start <= '9' && text.find_first_not_of("v.0123456789") == std::string::npos &&
           sscanf_s(start, "%5d.%5d.%5d%c", &parts[0], &parts[1], &parts[2], &rest, 1) == 3;
}

bool IsNewer(const std::string& tag, const char* current) {
    int theirs[3] = {}, ours[3] = {};
    if (!ReadVersion(tag, theirs) || !ReadVersion(current, ours)) return false;
    return std::lexicographical_compare(ours, ours + 3, theirs, theirs + 3);
}

// Fills in size and SHA-256 of each file. FALSE when the release doesn't have them all.
bool FindFiles(const std::string& json, std::vector<UpdateFile>* files) {
    size_t assets = json.find("\"assets\"");
    if (assets == std::string::npos) return false;
    for (UpdateFile& file : *files) {
        file.sha256.clear();
        for (size_t at = assets; at != std::string::npos;) {
            size_t after = std::string::npos;
            std::string name = JsonValue(json, "name", at, json.size(), &after);
            if (after == std::string::npos) break;
            at = after;
            if (name != file.name) continue;
            size_t end = std::min(json.find("\"browser_download_url\"", at), json.size());
            std::string digest = JsonValue(json, "digest", at, end);
            file.size = strtoul(JsonValue(json, "size", at, end).c_str(), nullptr, 10);
            if (digest.rfind("sha256:", 0) == 0 && digest.size() == 71 && file.size && file.size <= BIGGEST_FILE) file.sha256 = digest.substr(7);
            break;
        }
        if (file.sha256.empty()) return false;
    }
    return true;
}

std::string Sha256(const std::vector<uint8_t>& data) {
    uint8_t hash[32] = {};
    if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, (PUCHAR)data.data(), (ULONG)data.size(), hash, sizeof(hash)) != 0) return {};
    char text[65] = {};
    for (int i = 0; i < 32; i++) sprintf_s(text + i * 2, 3, "%02x", hash[i]);
    return text;
}

bool WriteFileAt(const std::wstring& path, const std::vector<uint8_t>& data) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    bool good = WriteFile(file, data.data(), (DWORD)data.size(), &written, nullptr) && written == data.size() && FlushFileBuffers(file);
    CloseHandle(file);
    return good;
}

bool Exists(const std::wstring& path) { return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

bool ReadFileAt(const std::wstring& path, std::vector<uint8_t>* data) {
    data->clear();
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD size = GetFileSize(file, nullptr), got = 0;
    bool good = size <= BIGGEST_FILE;
    if (good) data->resize(size), good = ReadFile(file, data->data(), size, &got, nullptr) && got == size;
    CloseHandle(file);
    return good;
}

// All files or none. The old ones stay next to the new ones as .old. The game keeps the picture open while it runs, so a
// file like that waits as .next, and FinishUpdate puts it in place at the next start. The plugin itself never waits.
bool InstallFiles(const std::vector<UpdateFile>& files) {
    bool good = true;
    DWORD error = 0;
    std::string at;
    for (const UpdateFile& file : files) {
        if (!good) break;
        good = WriteFileAt(file.target + L".new", file.data);
        if (!good) error = GetLastError(), at = file.name;
    }
    std::vector<std::pair<std::wstring, bool>> done; // and if there was an old one
    std::vector<std::wstring> waiting;
    for (size_t i = 0; good && i < files.size(); i++) {
        const std::wstring &target = files[i].target, fresh = target + L".new", next = target + L".next";
        bool had = Exists(target);
        if (had) good = CopyFileW(target.c_str(), (target + L".old").c_str(), FALSE);
        bool placed = good && MoveFileExW(fresh.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
        if (good && !placed && had && i + 1 == files.size()) {
            // VISE runs the plugin itself, not a copy. Windows doesn't replace a running file, but lets it be renamed.
            const std::wstring old = target + L".old";
            if (MoveFileExW(target.c_str(), old.c_str(), MOVEFILE_REPLACE_EXISTING)) {
                placed = MoveFileExW(fresh.c_str(), target.c_str(), MOVEFILE_WRITE_THROUGH);
                if (!placed) {
                    const DWORD why = GetLastError();
                    MoveFileExW(old.c_str(), target.c_str(), 0);
                    SetLastError(why);
                }
            }
        }
        if (placed) {
            DeleteFileW(next.c_str()); // from an update before this one
            done.push_back({target, had});
            continue;
        }
        error = GetLastError(), at = files[i].name;
        bool open = good && (error == ERROR_ACCESS_DENIED || error == ERROR_SHARING_VIOLATION || error == ERROR_USER_MAPPED_FILE);
        good = open && i + 1 < files.size() && MoveFileExW(fresh.c_str(), next.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
        if (good) waiting.push_back(next), LogLine("a", "Update: %s is in use, it is put in place at the next start.", at.c_str());
    }
    if (good) return true;
    LogLine("a", "Update: couldn't write %s (error %u). The old files are put back.", at.c_str(), (unsigned)error);
    for (auto& [target, had] : done) {
        if (had) CopyFileW((target + L".old").c_str(), target.c_str(), FALSE);
        else DeleteFileW(target.c_str());
    }
    for (const std::wstring& next : waiting) DeleteFileW(next.c_str());
    for (const UpdateFile& file : files) DeleteFileW((file.target + L".new").c_str());
    return false;
}

// What this copy of the mod is made of. The icon's files only when VISE's copy is there.
std::vector<UpdateFile> OwnFiles() {
    std::wstring own = OwnPath(), folder = own.substr(0, own.find_last_of(L"\\/") + 1);
    std::vector<UpdateFile> files;
#ifdef DYNO_TEST_UPDATE
    files.push_back({"MazeDyno.png", folder + L"MazeDyno-update-test.png"});
    files.push_back({"MazeDyno.asi", folder + L"MazeDyno-update-test.asi"});
#else
    std::vector<std::wstring> folders{folder + L"..\\scripts\\", folder + L"scripts\\"};
    const std::wstring vise = maze::ViseFolder() + L"scripts\\";
    if (vise.size() > 8 && !maze::SameFolder(folders[0], vise) && !maze::SameFolder(folders[1], vise)) folders.push_back(vise);
    for (const std::wstring& scripts : folders) {
        for (const wchar_t* name : {L"maze_dyno.png", L"maze_dyno.luau"}) {
            std::wstring file = scripts + name, plain = name;
            std::string ascii;
            for (wchar_t c : plain) ascii += (char)c;
            if (Exists(file)) files.push_back({ascii, file});
        }
    }
    files.push_back({"MazeDyno.png", PathNextToPlugin(L".png")});
    files.push_back({"MazeDyno.asi", own}); // last, so it never comes without the others
#endif
    return files;
}

#if defined(DYNO_TEST_UPDATE) || defined(DYNO_TEST_OFFER)
constexpr const char* UPDATE_FROM = "0.4.0"; // to see the offer with a release that isn't newer
#else
constexpr const char* UPDATE_FROM = MOD_VERSION;
#endif

void LookForUpdate() {
    std::vector<uint8_t> answer;
    if (!WebGet(L"api.github.com", RELEASE_PATH, 2 << 20, &answer, nullptr)) return;
    std::string json(answer.begin(), answer.end()), tag = JsonValue(json, "tag_name", 0, json.size());
    if (!IsNewer(tag, UPDATE_FROM)) {
        LogLine("a", "Update: %s is the newest release, this is " MOD_VERSION ".", tag.c_str());
        return;
    }
    char skipped[32];
    ReadIni(L"Updates", L"Skip", skipped);
    if (tag == skipped) return LogLine("a", "Update: %s is out, but you skipped it.", skipped);
    std::vector<UpdateFile> files = OwnFiles();
    if (!FindFiles(json, &files)) return LogLine("a", "Update: %s is out, but without the files for this copy.", tag.c_str());
    LogLine("a", "Update: %s is out.", tag.c_str());
    g_updateTag = tag;
    g_updateFiles = files;
    g_update = UPDATE_OFFERED;
}

// Before anything opens the files: those that an update couldn't replace while the game ran.
void FinishUpdate(const std::vector<UpdateFile>& files) {
    for (const UpdateFile& file : files) {
        std::wstring next = file.target + L".next";
        if (!Exists(next)) continue;
        bool good = MoveFileExW(next.c_str(), file.target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
        LogLine("a", "Update: %s %s.", file.name.c_str(), good ? "is in place now" : "still can't be replaced");
    }
}

bool LoadUpdate() {
    std::vector<UpdateFile> changed;
    for (UpdateFile file : g_updateFiles) {
        // What is the same already stays as it is.
        if (ReadFileAt(file.target, &file.data) && _stricmp(Sha256(file.data).c_str(), file.sha256.c_str()) == 0) {
            g_updateGot += file.size;
            continue;
        }
        std::string path = DOWNLOAD_PATH + g_updateTag + "/" + file.name; // both are plain ASCII
        if (!WebGet(L"github.com", std::wstring(path.begin(), path.end()), BIGGEST_FILE, &file.data, &g_updateGot)) return false;
        if (file.data.size() != file.size || _stricmp(Sha256(file.data).c_str(), file.sha256.c_str()) != 0) {
            LogLine("a", "Update: %s isn't the file GitHub describes. Nothing is changed.", file.name.c_str());
            return false;
        }
        changed.push_back(std::move(file));
    }
    return !g_updateStop && InstallFiles(changed);
}

// The thread keeps the plugin loaded until it ends, also when ViceHook reloads its plugins meanwhile.
DWORD WINAPI UpdateThread(void* load) {
    if (load) {
        bool good = LoadUpdate();
        LogLine("a", good ? "Update: %s is installed. It starts with the next game." : "Update: %s is not installed.", g_updateTag.c_str());
        g_update = good ? UPDATE_DONE : UPDATE_FAILED;
    } else {
        LookForUpdate();
    }
    HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&UpdateThread, &self);
    FreeLibraryAndExitThread(self, 0);
}

bool StartUpdateThread(bool load) {
    HMODULE self = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)&UpdateThread, &self)) return false;
    HANDLE thread = CreateThread(nullptr, 0, UpdateThread, load ? self : nullptr, 0, nullptr);
    if (thread) CloseHandle(thread);
    else FreeLibrary(self);
    return thread != nullptr;
}

// Off when the player turned it off here, or said no to ViceHook's own check.
void StartUpdateCheck() {
    char text[16];
    if (!ReadIni(L"Updates", L"CheckAtStart", text)) WriteIni(L"Updates", L"CheckAtStart", "1");
    if (!ReadIni(L"Updates", L"CheckAtStart", 1) || updatesState() == 0) return LogLine("a", "Update: the check is off.");
    StartUpdateThread(false);
}

// For the app's pages.
screens::Update UpdateNews() {
    screens::Update news;
    news.state = g_update; // the same order in both
    if (news.state == UPDATE_NONE) return news;
    snprintf(news.tag, sizeof(news.tag), "%s", g_updateTag.c_str() + (g_updateTag[0] == 'v'));
    snprintf(news.mine, sizeof(news.mine), "%s", UPDATE_FROM);
    size_t size = g_updateSize;
    news.share = size ? std::min(1.0f, (float)g_updateGot / size) : 0;
    return news;
}

void TakeUpdate() {
    size_t size = 0;
    for (const UpdateFile& file : g_updateFiles) size += file.size;
    g_updateGot = 0, g_updateSize = size;
    g_update = UPDATE_LOADING;
    if (!StartUpdateThread(true)) g_update = UPDATE_FAILED;
}

void SkipUpdate() {
    Later([tag = g_updateTag] { WriteIni(L"Updates", L"Skip", tag.c_str()); });
    LogLine("a", "Update: skipped.");
    g_update = UPDATE_NONE;
}
