#pragma once

// Optional startup timing for diagnosing delays. Enable only when requested with
// MAGEBROS_STARTUP_LOG=1; the output contains timestamps and fixed labels only.
#ifdef MAGEBROS_ANALYSIS_TEST
namespace startup_diagnostics { inline void Mark(const char*) {} }
#else
#include "recovered_application.hpp"
#include <cstdio>
#include <mutex>

namespace startup_diagnostics {
struct Trace {
    FILE* file = nullptr;
    DWORD start = 0;
    DWORD last = 0;
    std::mutex mutex;

    Trace() {
        char enabled[2]{};
        if (GetEnvironmentVariableA("MAGEBROS_STARTUP_LOG", enabled,
                                    sizeof(enabled)) != 1 || enabled[0] != '1')
            return;
        char directory[MAX_PATH]{};
        const DWORD count = GetTempPathA(MAX_PATH, directory);
        if (count == 0 || count >= MAX_PATH) return;
        char path[MAX_PATH + 40]{};
        const int length = std::snprintf(path, sizeof(path), "%sMageBros_startup.log", directory);
        if (length < 0 || static_cast<size_t>(length) >= sizeof(path)) return;
#ifdef _MSC_VER
        if (fopen_s(&file, path, "w") != 0) file = nullptr;
#else
        file = std::fopen(path, "w");
#endif
        start = last = timeGetTime();
    }
    ~Trace() { if (file) std::fclose(file); }
};

inline void Mark(const char* name) {
    static Trace trace;
    if (!trace.file) return;
    std::lock_guard<std::mutex> lock(trace.mutex);
    const DWORD now = timeGetTime();
    std::fprintf(trace.file, "%10lu ms total  %10lu ms step  %s\n",
                 static_cast<unsigned long>(now - trace.start),
                 static_cast<unsigned long>(now - trace.last), name);
    std::fflush(trace.file);
    trace.last = now;
}
} // namespace startup_diagnostics
#endif
