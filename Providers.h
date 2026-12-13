#pragma once
// One job per provider. Only the host chooses executables. Providers write atomic snapshots,
// never UI instructions, credentials or command lines. Bound resource use even on shutdown.
struct Provider {
    const wchar_t *entry;
    unsigned timeout = 90000;
    HANDLE job = nullptr, process = nullptr;
    ULONGLONG deadline = 0;
    bool queued = false;
    int selection = -1;
    inline static int active = 0;
    static constexpr int limit = 2;
    explicit Provider(const wchar_t *script, unsigned ms = 90000) : entry(script), timeout(ms) {}
    Provider(const Provider &) = delete;
    ~Provider() { stop(); }
    void stop() {
        if (job)
            CloseHandle(job);
        job = nullptr;
        if (process) {
            CloseHandle(process);
            process = nullptr;
            --active;
        }
        queued = false;
    }
    bool start(const fs::path &interpreter, const fs::path &dir) {
        if (process || queued)
            return false;
        if (active >= limit) {
            queued = true;
            return true;
        }
        wstring line = L"\"" + interpreter.wstring() + L"\" -B \"" + (dir / entry).wstring() + L"\"";
        line += L" " + to_wstring(GetCurrentProcessId()) + L" " + to_wstring(selection);
        STARTUPINFO si = {sizeof(si)};
        PROCESS_INFORMATION pi = {};
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION guard = {};
        guard.BasicLimitInformation.LimitFlags =
            JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_ACTIVE_PROCESS;
        guard.BasicLimitInformation.ActiveProcessLimit = 4;
        job = CreateJobObject(nullptr, nullptr);
        if (!job || !SetInformationJobObject(job, JobObjectExtendedLimitInformation, &guard, sizeof(guard)) ||
            !CreateProcessW(interpreter.c_str(), line.data(), nullptr, nullptr, FALSE,
                            CREATE_SUSPENDED | CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS, nullptr,
                            dir.c_str(), &si, &pi)) {
            stop();
            return false;
        }
        bool started = AssignProcessToJobObject(job, pi.hProcess) && ResumeThread(pi.hThread) != DWORD(-1);
        CloseHandle(pi.hThread);
        if (!started) {
            TerminateProcess(pi.hProcess, 1);
            CloseHandle(pi.hProcess);
            stop();
            return false;
        }
        process = pi.hProcess;
        deadline = GetTickCount64() + timeout;
        ++active;
        return true;
    }
    enum Result { Running, Done, Error };
    Result poll(const fs::path &interpreter, const fs::path &dir) {
        if (queued) {
            if (active >= limit)
                return Running;
            queued = false;
            return start(interpreter, dir) ? Running : Error;
        }
        if (!process)
            return Error;
        auto status = WaitForSingleObject(process, 0);
        if (status == WAIT_TIMEOUT && GetTickCount64() < deadline)
            return Running;
        DWORD code = 1;
        if (status == WAIT_OBJECT_0)
            GetExitCodeProcess(process, &code);
        stop();
        return code == 0 ? Done : Error;
    }
};
