// EawAccess core: loaded and swapped by the loader (hot reload). CoreStart / CoreStop are its
// only exports. Game-thread jobs go through the window message the loader routes to runJobs.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <deque>
#include <memory>
#include <mutex>
#include "core.h"
#include "../lang.h"
#include "gameaddr.h"
#include "menu.h"
#include "scanner.h"
#include "galaxy.h"
#include "orders.h"
#include "../log.h"

const LoaderApi* g_api = nullptr;

namespace {

struct Job {
    std::function<void()> fn;
    HANDLE done = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    volatile LONG state = 0;  // 0 waiting, 1 taken by the game thread, 2 dropped by the caller
    ~Job() {
        if (done) CloseHandle(done);
    }
};
std::mutex g_jobLock;
volatile bool g_stopping = false;  // CoreStop has begun: no new jobs
std::deque<std::shared_ptr<Job>> g_jobs;

bool RunGuarded(const std::function<void()>& fn) {
    __try {
        fn();
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool __cdecl CoreKey(UINT msg, WPARAM wp, LPARAM lp) {
    if (DevModeKey(msg, wp)) return true;
    if (HelpHandleKey(msg, wp, lp)) return true;
    if (TrainingHandleKey(msg, wp, lp)) return true;
    if (MenuHandleKey(msg, wp, lp)) return true;
    if (ReserveHandleKey(msg, wp, lp)) return true;
    if (AbilitiesHandleKey(msg, wp, lp)) return true;
    if (HelperHandleKey(msg, wp, lp)) return true;
    if (SubtitlesHandleKey(msg, wp, lp)) return true;
    if (ObjectivesHandleKey(msg, wp, lp)) return true;
    if (OrdersHandleKey(msg, wp, lp)) return true;
    if (GalaxyHandleKey(msg, wp, lp)) return true;
    return ScannerHandleKey(msg, wp, lp);
}

// Every advisor / story / notice text the game shows (loader v3 hook of Add_Advisor_Text).
void __cdecl AdvisorText(const wchar_t* text) { SubtitleLine(text); }

void __cdecl RunJobs() {
    for (;;) {
        std::shared_ptr<Job> job;
        {
            std::lock_guard<std::mutex> l(g_jobLock);
            if (g_jobs.empty()) return;
            job = g_jobs.front();
            g_jobs.pop_front();
        }
        if (InterlockedCompareExchange(&job->state, 1, 0) != 0) continue;  // the caller gave up
        if (!RunGuarded(job->fn)) LogLine(L"core: a game-thread job faulted (caught)");
        SetEvent(job->done);
    }
}

}  // namespace

std::wstring* g_sayCapture = nullptr;  // dev server "nav": what the keys made the mod say

void Say(const std::wstring& text, bool interrupt) {
    if (g_sayCapture) *g_sayCapture += L"  says: " + text + L"\n";
    if (DevModeOn()) {  // quiet: the log only
        LogLine(L"speak [quiet] \"" + text + L"\"");
        return;
    }
    if (g_api && g_api->speak) g_api->speak(text.c_str(), interrupt);
}

void CoreDrainJobs() { RunJobs(); }

bool RunOnGameThread(const std::function<void()>& fn, DWORD timeoutMs) {
    if (g_stopping && GetCurrentThreadId() != g_api->windowThread) return false;
    if (GetCurrentThreadId() == g_api->windowThread) {
        fn();
        return true;
    }
    auto job = std::make_shared<Job>();
    job->fn = fn;
    {
        std::lock_guard<std::mutex> l(g_jobLock);
        g_jobs.push_back(job);
    }
    PostMessageW(g_api->window, kRunJobsMessage, 0, 0);
    if (WaitForSingleObject(job->done, timeoutMs) == WAIT_OBJECT_0) return true;
    if (InterlockedCompareExchange(&job->state, 2, 0) == 0) return false;  // dropped before it ran
    WaitForSingleObject(job->done, INFINITE);  // it is running now: wait for its end
    return true;
}

extern "C" __declspec(dllexport) bool __cdecl CoreStart(const LoaderApi* api) {
    if (!api || api->version < 1 || api->version > kLoaderApiVersion) return false;  // v1: no key callback
    g_api = api;
    LogInit(api->logPath);
    LangInit(api->modDir);
    LogLine(L"core: start, generation " + std::to_wstring(api->generation) + L", build " + api->build +
            L", core built " + _CRT_WIDE(__DATE__) L" " _CRT_WIDE(__TIME__) + L", lua hooks " +
            (api->luaHooks ? L"on" : L"off"));
    // the per-build address table (gameaddr.h): an unknown exe gets no hooks and no threads
    if (!GameAddrsSelect(api->gameBase)) {
        LogLine(L"core: unknown StarWarsG.exe build, the mod stays off");
        Say(T(P::AccessibilityModThisGameVersionIs));
        return false;
    }
    LogLine(std::wstring(L"core: game table ") + G->name);
    api->callbacks->runJobs = RunJobs;
    DevModeLoad();
    MenuStart();
    OrdersStart();
    if (api->version >= 2) api->callbacks->key = CoreKey;  // a v1 loader has no such field
    if (api->version >= 3) api->callbacks->advisorText = AdvisorText;
#ifdef EAW_DEV
    DevServerStart();
#endif
    if (api->generation == 1)
        Say(T(P::AccessibilityModLoaded));
    else
        Say(T(P::ModReloadedGeneration) + std::to_wstring(api->generation) + L".");
    return true;
}

extern "C" __declspec(dllexport) void __cdecl CoreStop() {
    g_stopping = true;
    RunJobs();  // a thread waiting on a job gets its answer now
    MenuStop();
    OrdersStop();
#ifdef EAW_DEV
    DevServerStop();
#endif
    {
        std::lock_guard<std::mutex> l(g_jobLock);
        g_jobs.clear();
    }
    LogLine(L"core: stopped");
}
