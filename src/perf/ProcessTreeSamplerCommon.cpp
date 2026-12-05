#include "ProcessTreeSampler.h"

#include <QFileInfo>
#include <QSet>

#include <algorithm>

namespace qtmaps {
namespace perf {
namespace {

bool isValhallaProcess(const ProcessSnapshot &snapshot)
{
    const QString executableName = QFileInfo(snapshot.executablePath).fileName();
    return snapshot.commandName == QLatin1String("valhalla_service") ||
           snapshot.commandName == QLatin1String("valhalla_service.exe") ||
           executableName == QLatin1String("valhalla_service") ||
           executableName == QLatin1String("valhalla_service.exe");
}

} // namespace

QList<qint64> ProcessTreeSampler::descendantPids(qint64 rootPid,
                                                 const QHash<qint64, ProcessSnapshot> &snapshots)
{
    QList<qint64> result;
    if (!snapshots.contains(rootPid)) {
        return result;
    }
    QSet<qint64> included;
    included.insert(rootPid);
    result.append(rootPid);
    bool changed = true;
    while (changed) {
        changed = false;
        for (auto iterator = snapshots.constBegin(); iterator != snapshots.constEnd(); ++iterator) {
            if (!included.contains(iterator.key()) && included.contains(iterator->parentPid)) {
                included.insert(iterator.key());
                result.append(iterator.key());
                changed = true;
            }
        }
    }
    return result;
}

QString ProcessTreeSampler::classifyRole(qint64 pid, qint64 rootPid,
                                         const QHash<qint64, ProcessSnapshot> &snapshots)
{
    if (pid == rootPid) {
        return QStringLiteral("app");
    }
    QSet<qint64> visited;
    qint64 currentPid = pid;
    while (snapshots.contains(currentPid) && !visited.contains(currentPid)) {
        visited.insert(currentPid);
        const ProcessSnapshot snapshot = snapshots.value(currentPid);
        if (isValhallaProcess(snapshot)) {
            return QStringLiteral("valhalla");
        }
        if (currentPid == rootPid) {
            break;
        }
        currentPid = snapshot.parentPid;
    }
    return QStringLiteral("other");
}

ProcessTreeSample ProcessTreeSampler::aggregate(qint64 rootPid,
                                                const QHash<qint64, ProcessSnapshot> &current,
                                                const QHash<qint64, ProcessSnapshot> &previous,
                                                long clockTicksPerSecond, double elapsedSeconds,
                                                int logicalCpuCount)
{
    ProcessTreeSample sample;
    sample.logicalCpuCount = std::max(1, logicalCpuCount);
    const QList<qint64> pids = descendantPids(rootPid, current);
    sample.processCount = pids.size();
    sample.childCount = std::max(0, sample.processCount - 1);
    for (qint64 pid : pids) {
        const ProcessSnapshot snapshot = current.value(pid);
        sample.rssBytes += snapshot.rssBytes;
        sample.threadCount += snapshot.threadCount;
        if (snapshot.pssAvailable) {
            sample.pssBytes += snapshot.pssBytes;
            ++sample.pssProcessCount;
        }
        quint64 tickDelta = 0;
        if (previous.contains(pid)) {
            const ProcessSnapshot previousSnapshot = previous.value(pid);
            if (snapshot.startTimeTicks == previousSnapshot.startTimeTicks &&
                snapshot.cpuTicks >= previousSnapshot.cpuTicks) {
                tickDelta = snapshot.cpuTicks - previousSnapshot.cpuTicks;
            }
        }
        ProcessMetric metric;
        metric.snapshot = snapshot;
        metric.role = classifyRole(pid, rootPid, current);
        if (clockTicksPerSecond > 0 && elapsedSeconds > 0.0) {
            metric.cpuPercentOneCore = tickDelta * 100.0 / clockTicksPerSecond / elapsedSeconds;
            metric.cpuPercentAllCores = metric.cpuPercentOneCore / sample.logicalCpuCount;
        }
        sample.cpuPercent += metric.cpuPercentOneCore;
        sample.processes.append(metric);
    }
    sample.cpuPercentAllCores = sample.cpuPercent / sample.logicalCpuCount;
    std::sort(sample.processes.begin(), sample.processes.end(),
              [](const ProcessMetric &left, const ProcessMetric &right) {
                  return left.snapshot.pid < right.snapshot.pid;
              });
    return sample;
}

} // namespace perf
} // namespace qtmaps
