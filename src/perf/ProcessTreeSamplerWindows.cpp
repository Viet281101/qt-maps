#include "ProcessTreeSampler.h"

namespace qtmaps {
namespace perf {

QHash<qint64, ProcessSnapshot> ProcessTreeSampler::readProc(QString *errorMessage)
{
    if (errorMessage)
        *errorMessage = QStringLiteral("Process-tree benchmark sampling is unavailable on Windows");
    return {};
}

QHash<qint64, ProcessSnapshot> ProcessTreeSampler::readProcForTree(qint64, QString *errorMessage)
{
    return readProc(errorMessage);
}

bool ProcessTreeSampler::readPssRollup(qint64, quint64 *, QString *errorMessage)
{
    if (errorMessage)
        *errorMessage = QStringLiteral("Linux PSS sampling is unavailable on Windows");
    return false;
}

} // namespace perf
} // namespace qtmaps
