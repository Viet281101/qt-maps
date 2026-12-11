#include "ProcessTreeSampler.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
// clang-format off
#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>
// clang-format on

namespace qtmaps {
namespace perf {
namespace {

class ScopedHandle
{
public:
    explicit ScopedHandle(HANDLE handle = nullptr) : handle_(handle) {}
    ~ScopedHandle()
    {
        if (handle_ && handle_ != INVALID_HANDLE_VALUE) {
            ::CloseHandle(handle_);
        }
    }
    ScopedHandle(const ScopedHandle &) = delete;
    ScopedHandle &operator=(const ScopedHandle &) = delete;

    HANDLE get() const { return handle_; }
    explicit operator bool() const { return handle_ && handle_ != INVALID_HANDLE_VALUE; }

private:
    HANDLE handle_ = nullptr;
};

quint64 fileTimeToUint64(const FILETIME &time)
{
    return (static_cast<quint64>(time.dwHighDateTime) << 32) |
           static_cast<quint64>(time.dwLowDateTime);
}

HANDLE openProcessForQuery(DWORD processId)
{
    HANDLE handle =
        ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, processId);
    if (handle) {
        return handle;
    }
    return ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
}

void populateProcessDetails(DWORD processId, ProcessSnapshot *snapshot)
{
    ScopedHandle handle(openProcessForQuery(processId));
    if (!handle) {
        return;
    }

    FILETIME creation{};
    FILETIME exit{};
    FILETIME kernel{};
    FILETIME user{};
    if (::GetProcessTimes(handle.get(), &creation, &exit, &kernel, &user)) {
        snapshot->startTimeTicks = fileTimeToUint64(creation);
        snapshot->cpuTicks = fileTimeToUint64(kernel) + fileTimeToUint64(user);
    }

    PROCESS_MEMORY_COUNTERS_EX memoryCounters{};
    memoryCounters.cb = sizeof(memoryCounters);
    if (::GetProcessMemoryInfo(handle.get(),
                               reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&memoryCounters),
                               sizeof(memoryCounters))) {
        snapshot->rssBytes = static_cast<quint64>(memoryCounters.WorkingSetSize);
    }

    wchar_t imagePath[4096]{};
    DWORD imageLength = static_cast<DWORD>(sizeof(imagePath) / sizeof(imagePath[0]));
    if (::QueryFullProcessImageNameW(handle.get(), 0, imagePath, &imageLength)) {
        snapshot->executablePath =
            QString::fromWCharArray(imagePath, static_cast<int>(imageLength));
    }
}

QHash<qint64, ProcessSnapshot> readProcessEntries(QString *errorMessage)
{
    QHash<qint64, ProcessSnapshot> snapshots;
    ScopedHandle toolhelp(::CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if (!toolhelp) {
        if (errorMessage) {
            *errorMessage =
                QStringLiteral("CreateToolhelp32Snapshot failed (error %1)").arg(::GetLastError());
        }
        return snapshots;
    }

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    if (::Process32FirstW(toolhelp.get(), &entry)) {
        do {
            if (entry.th32ProcessID == 0) {
                continue;
            }
            ProcessSnapshot snapshot;
            snapshot.pid = static_cast<qint64>(entry.th32ProcessID);
            snapshot.parentPid = static_cast<qint64>(entry.th32ParentProcessID);
            snapshot.threadCount = static_cast<int>(entry.cntThreads);
            snapshot.commandName = QString::fromWCharArray(entry.szExeFile);
            snapshots.insert(snapshot.pid, snapshot);
        } while (::Process32NextW(toolhelp.get(), &entry));
    } else if (errorMessage) {
        *errorMessage = QStringLiteral("Process32FirstW failed (error %1)").arg(::GetLastError());
    }

    if (snapshots.isEmpty() && errorMessage && errorMessage->isEmpty()) {
        *errorMessage = QStringLiteral("No readable Windows process entries were found");
    }
    return snapshots;
}

} // namespace

QHash<qint64, ProcessSnapshot> ProcessTreeSampler::readProc(QString *errorMessage)
{
    QHash<qint64, ProcessSnapshot> snapshots = readProcessEntries(errorMessage);
    for (auto it = snapshots.begin(); it != snapshots.end(); ++it) {
        populateProcessDetails(static_cast<DWORD>(it.key()), &it.value());
    }
    return snapshots;
}

QHash<qint64, ProcessSnapshot> ProcessTreeSampler::readProcForTree(qint64 rootPid,
                                                                   QString *errorMessage)
{
    const QHash<qint64, ProcessSnapshot> all = readProcessEntries(errorMessage);
    QHash<qint64, ProcessSnapshot> tree;
    const QList<qint64> pids = descendantPids(rootPid, all);
    for (qint64 pid : pids) {
        ProcessSnapshot snapshot = all.value(pid);
        populateProcessDetails(static_cast<DWORD>(pid), &snapshot);
        tree.insert(pid, snapshot);
    }
    if (!tree.contains(rootPid) && errorMessage && errorMessage->isEmpty()) {
        *errorMessage =
            QStringLiteral("Root process %1 not found in Windows snapshot").arg(rootPid);
    }
    return tree;
}

bool ProcessTreeSampler::readPssRollup(qint64, quint64 *, QString *errorMessage)
{
    if (errorMessage) {
        *errorMessage = QStringLiteral("Linux PSS sampling is unavailable on Windows");
    }
    return false;
}

} // namespace perf
} // namespace qtmaps
