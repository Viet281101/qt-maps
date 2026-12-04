#include "StartupCommands.h"

#include <QCommandLineParser>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>

#include <cstdio>

#include "core/OfflinePackageInstaller.h"
#include "map/MapPackageManifest.h"

namespace qtmaps {
namespace app {

bool runStartupCommand(const QCommandLineParser &parser, int *exitCode)
{
    // Internal, short-lived helper: the parent can cancel it even if storage I/O stalls.
    if (parser.isSet(QStringLiteral("internal-resolve-startup"))) {
        const QString bundleRoot = parser.value(QStringLiteral("bundle-activation-root"));
        const QString graphRoot = parser.value(QStringLiteral("routing-activation-root"));
        if (parser.isSet(QStringLiteral("internal-routing-only"))) {
            const QFileInfo graphPointer(
                QDir(graphRoot).filePath(QStringLiteral("routing-current.json")));
            const bool hasGraph = graphPointer.exists() || graphPointer.isSymLink();
            QString error, graph;
            if (hasGraph)
                graph = qtmaps::core::OfflinePackageInstaller::activeRoutingGraphPath(graphRoot,
                                                                                      &error);
            const QJsonObject result{
                {"hasGraph", hasGraph}, {"graph", graph}, {"graphError", error}};
            const QByteArray bytes = QJsonDocument(result).toJson(QJsonDocument::Compact);
            *exitCode = std::fwrite(bytes.constData(), 1, static_cast<size_t>(bytes.size()),
                                    stdout) == static_cast<size_t>(bytes.size())
                            ? 0
                            : 4;
            return true;
        }
        const bool vectorProvided = parser.isSet(QStringLiteral("map-package"));
        QString vectorPath = parser.value(QStringLiteral("map-package"));
        QString vectorError;
        bool vectorChecked = false;
        bool vectorOk = false;
        if (vectorProvided) {
            vectorChecked = !vectorPath.isEmpty();
            qtmaps::map::MapPackageManifest vectorManifest;
            vectorOk = vectorChecked && qtmaps::map::MapPackageManifest::loadAndValidate(
                                            vectorPath, &vectorManifest, &vectorError);
            const QJsonObject progress{{"phase", "explicit-vector"},
                                       {"vectorChecked", vectorChecked},
                                       {"vectorOk", vectorOk},
                                       {"vectorError", vectorError}};
            const QByteArray progressBytes =
                QJsonDocument(progress).toJson(QJsonDocument::Compact) + '\n';
            if (std::fwrite(progressBytes.constData(), 1, static_cast<size_t>(progressBytes.size()),
                            stdout) != static_cast<size_t>(progressBytes.size()) ||
                std::fflush(stdout) != 0) {
                *exitCode = 4;
                return true;
            }
        }
        const QFileInfo bundlePointer(QDir(bundleRoot).filePath(QStringLiteral("current")));
        const bool hasBundle = !parser.isSet(QStringLiteral("internal-skip-bundle")) &&
                               (bundlePointer.exists() || bundlePointer.isSymLink());
        qtmaps::core::ActiveBundlePaths paths;
        QString bundleError;
        const bool valid = hasBundle && qtmaps::core::OfflinePackageInstaller::resolveActiveBundle(
                                            bundleRoot, &paths, &bundleError);
        if (!vectorProvided) {
            if (hasBundle)
                vectorPath = valid ? paths.vector : QString();
            vectorChecked = !vectorPath.isEmpty();
            qtmaps::map::MapPackageManifest vectorManifest;
            vectorOk = vectorChecked && qtmaps::map::MapPackageManifest::loadAndValidate(
                                            vectorPath, &vectorManifest, &vectorError);
        }
        const QJsonObject result{{"hasBundle", hasBundle},
                                 {"bundleValid", valid},
                                 {"bundleError", bundleError},
                                 {"vector", paths.vector},
                                 {"raster", paths.raster},
                                 {"search", paths.search},
                                 {"orthography", paths.orthography},
                                 {"vectorChecked", vectorChecked},
                                 {"vectorOk", vectorOk},
                                 {"vectorError", vectorError}};
        const QByteArray bytes = QJsonDocument(result).toJson(QJsonDocument::Compact);
        *exitCode = std::fwrite(bytes.constData(), 1, static_cast<size_t>(bytes.size()), stdout) ==
                            static_cast<size_t>(bytes.size())
                        ? 0
                        : 4;
        return true;
    }

    if (parser.isSet(QStringLiteral("install-local-bundle"))) {
        qtmaps::core::MapSearchBundleContract contract;
        QString error;
        const QString path = parser.value(QStringLiteral("install-local-bundle"));
        if (!qtmaps::core::OfflinePackageInstaller::validateCandidate(path, &contract, &error) ||
            !qtmaps::core::OfflinePackageInstaller::activateValidatedBundle(
                path, contract, parser.value(QStringLiteral("bundle-activation-root")), &error)) {
            qCritical().noquote() << "Unit 12 bundle activation failed:" << error;
            *exitCode = 4;
            return true;
        }
        qInfo().noquote() << "Unit 12 bundle activated:" << contract.bundleId;
        *exitCode = 0;
        return true;
    }
    if (parser.isSet(QStringLiteral("activate-routing-graph"))) {
        qtmaps::core::RoutingGraphActivationContract contract;
        QString error;
        const QString path = parser.value(QStringLiteral("activate-routing-graph"));
        if (!qtmaps::core::OfflinePackageInstaller::validateRoutingGraph(path, &contract, &error) ||
            !qtmaps::core::OfflinePackageInstaller::activateValidatedRoutingGraph(
                path, contract, parser.value(QStringLiteral("routing-activation-root")), &error)) {
            qCritical().noquote() << "Unit 12 routing graph activation failed:" << error;
            *exitCode = 4;
            return true;
        }
        qInfo().noquote() << "Unit 12 routing graph activated:" << contract.graphId;
        *exitCode = 0;
        return true;
    }
    if (parser.isSet(QStringLiteral("rollback-local-bundle"))) {
        QString error;
        if (!qtmaps::core::OfflinePackageInstaller::rollback(
                parser.value(QStringLiteral("bundle-activation-root")), &error)) {
            qCritical().noquote() << "Unit 14A bundle rollback failed:" << error;
            *exitCode = 4;
            return true;
        }
        qInfo() << "Unit 14A bundle rollback completed";
        *exitCode = 0;
        return true;
    }
    if (parser.isSet(QStringLiteral("rollback-routing-graph"))) {
        QString error;
        if (!qtmaps::core::OfflinePackageInstaller::rollbackRoutingGraph(
                parser.value(QStringLiteral("routing-activation-root")), &error)) {
            qCritical().noquote() << "Unit 14A routing graph rollback failed:" << error;
            *exitCode = 4;
            return true;
        }
        qInfo() << "Unit 14A routing graph rollback completed";
        *exitCode = 0;
        return true;
    }

    return false;
}

} // namespace app
} // namespace qtmaps
