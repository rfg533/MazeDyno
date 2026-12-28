// Work that can take a few milliseconds, such as writing files and starting sounds, away from the game's thread. One thing after
// another, in the order it was asked for.
#pragma once

std::mutex g_workLock;
std::deque<std::function<void()>> g_work;
bool g_working = false;

void CALLBACK DoWork(PTP_CALLBACK_INSTANCE, void*) {
    for (;;) {
        std::function<void()> next;
        {
            std::lock_guard<std::mutex> guard(g_workLock);
            if (g_work.empty()) {
                g_working = false;
                return;
            }
            next = std::move(g_work.front());
            g_work.pop_front();
        }
        next();
    }
}

void Later(std::function<void()> what) {
    {
        std::lock_guard<std::mutex> guard(g_workLock);
        g_work.push_back(std::move(what));
        if (g_working) return;
        g_working = true;
    }
    // Windows keeps the plugin loaded while this runs.
    TP_CALLBACK_ENVIRON about;
    InitializeThreadpoolEnvironment(&about);
    SetThreadpoolCallbackLibrary(&about, g_module);
    if (!TrySubmitThreadpoolCallback(DoWork, nullptr, &about)) DoWork(nullptr, nullptr);
}
