#pragma once

#include "core/OfflinePackageInstaller.h"

class QCommandLineParser;

namespace qtmaps {
namespace app {

void registerStartupOptions(QCommandLineParser &parser);
core::ActiveBundlePaths packagePathsFromOptions(const QCommandLineParser &parser,
                                                const core::ActiveBundlePaths &activeBundle,
                                                bool hasBundle, bool bundleValid,
                                                const QString &unavailablePackagePath);

} // namespace app
} // namespace qtmaps
