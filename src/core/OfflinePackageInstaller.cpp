#include "OfflinePackageInstaller.h"

#include "map/MapPackageManifest.h"
#include "map/RasterPackageManifest.h"
#include "search/PlaceSearchController.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSaveFile>
#include <QStorageInfo>
#include <QThread>
#include <QUuid>

#include <cstdio>

namespace qtmaps {
namespace core {
namespace {
QString linkPath(const QString &root, const QString &name) { return QDir(root).filePath(name); }

#ifdef Q_OS_WIN
constexpr auto kPointerSchemaVersion = "qtmaps-activation-pointer-v1";

bool parsePointerFile(const QString &path, QString *rawTarget, bool *existsOrLink)
{
    const QFileInfo entry(path);
    if (existsOrLink)
        *existsOrLink = entry.exists() || entry.isSymLink();
    if (!entry.exists() || !entry.isFile() || entry.isSymLink())
        return false;
    QFile file(path);
    bool opened = false;
    for (int attempt = 0; attempt < 25; ++attempt) {
        if (file.open(QIODevice::ReadOnly)) {
            opened = true;
            break;
        }
        QThread::msleep(1);
    }
    if (!opened || file.size() > 65536)
        return false;
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject())
        return false;
    const QJsonObject obj = doc.object();
    if (obj.value(QStringLiteral("schema_version")).toString() !=
        QLatin1String(kPointerSchemaVersion)) {
        return false;
    }
    const QString target = obj.value(QStringLiteral("target")).toString();
    if (target.isEmpty())
        return false;
    if (rawTarget)
        *rawTarget = target;
    return true;
}

bool writePointerFile(const QString &path, const QString &target, QString *error)
{
    const QJsonObject obj{{QStringLiteral("schema_version"), QLatin1String(kPointerSchemaVersion)},
                          {QStringLiteral("target"), target}};
    const QByteArray bytes = QJsonDocument(obj).toJson(QJsonDocument::Compact);
    // On NTFS, a concurrent reader's brief handle can cause MoveFileExW to fail transiently.
    for (int attempt = 0; attempt < 25; ++attempt) {
        QSaveFile file(path);
        if (file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit()) {
            return true;
        }
        QThread::msleep(1);
    }
    if (error)
        *error = QStringLiteral("Cannot replace local activation pointer: %1").arg(path);
    return false;
}
#else
bool replaceLink(const QString &target, const QString &path, QString *error)
{
    if (!QFile::link(target, path)) {
        if (error)
            *error = QStringLiteral("Cannot create local activation pointer: %1").arg(path);
        return false;
    }
    return true;
}

bool movePointer(const QString &source, const QString &destination, QString *error)
{
    const QByteArray from = QFile::encodeName(source);
    const QByteArray to = QFile::encodeName(destination);
    if (std::rename(from.constData(), to.constData()) == 0)
        return true;
    if (error)
        *error = QStringLiteral("Cannot replace local activation pointer: %1").arg(destination);
    return false;
}
#endif

bool switchPointer(const QString &activationRoot, const QString &currentName,
                   const QString &previousName, const QString &requestedTarget, bool rollback,
                   QString *error)
{
    QLockFile lock(linkPath(activationRoot, QStringLiteral(".activation.lock")));
    if (!lock.tryLock(5000)) {
        if (error)
            *error = QStringLiteral("Activation directory is busy: %1").arg(activationRoot);
        return false;
    }
    const QString current = linkPath(activationRoot, currentName);
    const QString previous = linkPath(activationRoot, previousName);
#ifdef Q_OS_WIN
    for (const QString &path : {current, previous}) {
        bool exists = false;
        const bool valid = parsePointerFile(path, nullptr, &exists);
        if (exists && !valid) {
            if (error)
                *error =
                    QStringLiteral("Activation pointer is not a valid pointer file: %1").arg(path);
            return false;
        }
    }
    const QString target =
        rollback ? OfflinePackageInstaller::resolvePointerTarget(previous) : requestedTarget;
    if (target.isEmpty()) {
        if (error)
            *error = QStringLiteral("No previous valid activation is available for rollback");
        return false;
    }
    const QString oldTarget = OfflinePackageInstaller::resolvePointerTarget(current);
    if (!oldTarget.isEmpty() && !writePointerFile(previous, oldTarget, error))
        return false;
    return writePointerFile(current, target, error);
#else
    for (const QString &path : {current, previous}) {
        const QFileInfo entry(path);
        if (entry.exists() && !entry.isSymLink()) {
            if (error)
                *error = QStringLiteral("Activation pointer is not a symlink: %1").arg(path);
            return false;
        }
    }
    const QString target = rollback ? QFileInfo(previous).canonicalFilePath() : requestedTarget;
    if (target.isEmpty()) {
        if (error)
            *error = QStringLiteral("No previous valid activation is available for rollback");
        return false;
    }
    const QString oldTarget = QFileInfo(current).canonicalFilePath();
    const QString staged =
        linkPath(activationRoot,
                 QStringLiteral(".staged-") + QUuid::createUuid().toString(QUuid::WithoutBraces));
    if (!replaceLink(target, staged, error))
        return false;
    if (!oldTarget.isEmpty()) {
        const QString stagedPrevious =
            linkPath(activationRoot, QStringLiteral(".previous-") +
                                         QUuid::createUuid().toString(QUuid::WithoutBraces));
        if (!replaceLink(oldTarget, stagedPrevious, error)) {
            QFile::remove(staged);
            return false;
        }
        if (!movePointer(stagedPrevious, previous, error)) {
            QFile::remove(stagedPrevious);
            QFile::remove(staged);
            return false;
        }
    }
    if (!movePointer(staged, current, error)) {
        QFile::remove(staged);
        return false;
    }
    return true;
#endif
}
} // namespace

QString OfflinePackageInstaller::resolvePointerTarget(const QString &pointerPath)
{
#ifdef Q_OS_WIN
    QString rawTarget;
    if (!parsePointerFile(pointerPath, &rawTarget, nullptr))
        return QString();
    return QFileInfo(rawTarget).canonicalFilePath();
#else
    return QFileInfo(pointerPath).canonicalFilePath();
#endif
}

bool OfflinePackageInstaller::validateCandidate(const QString &bundlePath,
                                                MapSearchBundleContract *contract,
                                                QString *errorMessage)
{
    MapSearchBundleContract parsed;
    if (!MapSearchBundleContract::loadAndValidate(bundlePath, &parsed, errorMessage))
        return false;
    const QDir root(QFileInfo(bundlePath).canonicalFilePath());
    QString error;
    map::MapPackageManifest vector;
    map::RasterPackageManifest raster;
    if (!map::MapPackageManifest::loadAndValidate(root.filePath(parsed.vectorPath), &vector,
                                                  &error) ||
        !map::RasterPackageManifest::loadAndValidate(root.filePath(parsed.rasterPath), &raster,
                                                     &error, root.filePath(parsed.vectorPath)) ||
        !search::PlaceSearchController::validatePackage(root.filePath(parsed.searchPath), &error)) {
        if (errorMessage)
            *errorMessage = error;
        return false;
    }
    map::RasterPackageManifest orthography;
    if (!parsed.orthographyPath.isEmpty() &&
        !map::RasterPackageManifest::loadAndValidateOrthography(
            root.filePath(parsed.orthographyPath), &orthography, &error)) {
        if (errorMessage)
            *errorMessage = error;
        return false;
    }
    *contract = parsed;
    return true;
}

bool OfflinePackageInstaller::resolveActiveBundle(const QString &activationRoot,
                                                  ActiveBundlePaths *paths, QString *errorMessage)
{
    if (!paths) {
        if (errorMessage)
            *errorMessage = QStringLiteral("Missing bundle paths output");
        return false;
    }
    *paths = ActiveBundlePaths{};
    const QString current = linkPath(activationRoot, QStringLiteral("current"));
    const QString snapshot = resolvePointerTarget(current);
    MapSearchBundleContract contract;
    if (snapshot.isEmpty() ||
        !MapSearchBundleContract::loadAndValidate(snapshot, &contract, errorMessage)) {
        if (snapshot.isEmpty() && errorMessage)
            *errorMessage = QStringLiteral("Active bundle is missing or unreadable");
        return false;
    }
    const QDir root(snapshot);
    paths->vector = root.filePath(contract.vectorPath);
    paths->raster = root.filePath(contract.rasterPath);
    paths->search = root.filePath(contract.searchPath);
    if (!contract.orthographyPath.isEmpty())
        paths->orthography = root.filePath(contract.orthographyPath);
    return true;
}

bool OfflinePackageInstaller::activateValidatedBundle(const QString &bundlePath,
                                                      const MapSearchBundleContract &contract,
                                                      const QString &activationRoot,
                                                      QString *errorMessage)
{
    const QString target = QFileInfo(bundlePath).canonicalFilePath();
    if (target.isEmpty()) {
        if (errorMessage)
            *errorMessage = QStringLiteral("Bundle directory is missing: %1").arg(bundlePath);
        return false;
    }
    QDir root;
    if (!root.mkpath(activationRoot)) {
        if (errorMessage)
            *errorMessage =
                QStringLiteral("Cannot create activation directory: %1").arg(activationRoot);
        return false;
    }
    const QStorageInfo storage(activationRoot);
    if (storage.isValid() && storage.bytesAvailable() < contract.installedSizeBytes) {
        if (errorMessage)
            *errorMessage = QStringLiteral("Insufficient storage for bundle activation");
        return false;
    }
    return switchPointer(activationRoot, QStringLiteral("current"), QStringLiteral("previous"),
                         target, false, errorMessage);
}

bool OfflinePackageInstaller::rollback(const QString &activationRoot, QString *errorMessage)
{
    return switchPointer(activationRoot, QStringLiteral("current"), QStringLiteral("previous"),
                         QString(), true, errorMessage);
}

bool OfflinePackageInstaller::validateRoutingGraph(const QString &contractPath,
                                                   RoutingGraphActivationContract *contract,
                                                   QString *errorMessage)
{
    RoutingGraphActivationContract parsed;
    if (!RoutingGraphActivationContract::loadAndValidate(contractPath, &parsed, errorMessage))
        return false;
    const QDir contractDirectory(QFileInfo(contractPath).canonicalPath());
    const QFileInfo graph(contractDirectory.filePath(parsed.graphPath));
    if (!graph.isDir() || QDir(graph.canonicalFilePath())
                              .entryList(QDir::NoDotAndDotDot | QDir::AllEntries)
                              .isEmpty()) {
        if (errorMessage)
            *errorMessage =
                QStringLiteral("Routing graph is missing or empty: %1").arg(graph.filePath());
        return false;
    }
    *contract = parsed;
    return true;
}

bool OfflinePackageInstaller::activateValidatedRoutingGraph(
    const QString &contractPath, const RoutingGraphActivationContract &contract,
    const QString &activationRoot, QString *errorMessage)
{
    Q_UNUSED(contract)
    const QString target = QFileInfo(contractPath).canonicalFilePath();
    if (target.isEmpty()) {
        if (errorMessage)
            *errorMessage =
                QStringLiteral("Routing graph contract is missing: %1").arg(contractPath);
        return false;
    }
    QDir root;
    if (!root.mkpath(activationRoot)) {
        if (errorMessage)
            *errorMessage = QStringLiteral("Cannot create routing activation directory: %1")
                                .arg(activationRoot);
        return false;
    }
    return switchPointer(activationRoot, QStringLiteral("routing-current.json"),
                         QStringLiteral("routing-previous.json"), target, false, errorMessage);
}

bool OfflinePackageInstaller::rollbackRoutingGraph(const QString &activationRoot,
                                                   QString *errorMessage)
{
    return switchPointer(activationRoot, QStringLiteral("routing-current.json"),
                         QStringLiteral("routing-previous.json"), QString(), true, errorMessage);
}

QString OfflinePackageInstaller::activeRoutingGraphPath(const QString &activationRoot,
                                                        QString *errorMessage)
{
    const QString current = linkPath(activationRoot, QStringLiteral("routing-current.json"));
    const QString snapshot = resolvePointerTarget(current);
    RoutingGraphActivationContract contract;
    if (snapshot.isEmpty() || !validateRoutingGraph(snapshot, &contract, errorMessage)) {
        if (snapshot.isEmpty() && errorMessage)
            *errorMessage = QStringLiteral("Active routing contract is missing or unreadable");
        return QString();
    }
    return QDir(QFileInfo(snapshot).canonicalPath()).filePath(contract.graphPath);
}

namespace {
bool readRoutingConfig(const QString &path, QJsonObject *config, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("Cannot read routing configuration");
        return false;
    }
    const QByteArray bytes = file.readAll();
    if (bytes.startsWith(QByteArrayLiteral("\xEF\xBB\xBF"))) {
        if (error)
            *error = QStringLiteral("Invalid routing configuration: UTF-8 BOM is not supported");
        return false;
    }
    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(bytes, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject() ||
        !document.object().value(QStringLiteral("mjolnir")).isObject()) {
        if (error)
            *error = QStringLiteral("Invalid routing configuration");
        return false;
    }
    *config = document.object();
    return true;
}
} // namespace

bool OfflinePackageInstaller::routingConfigSelectsGraph(const QString &configPath,
                                                        const QString &graphPath, QString *error)
{
    QJsonObject config;
    if (!readRoutingConfig(configPath, &config, error))
        return false;
    const QString tileDir = config.value(QStringLiteral("mjolnir"))
                                .toObject()
                                .value(QStringLiteral("tile_dir"))
                                .toString();
    const QString extract = config.value(QStringLiteral("mjolnir"))
                                .toObject()
                                .value(QStringLiteral("tile_extract"))
                                .toString();
    const QString selected = QFileInfo(tileDir).canonicalFilePath();
    const QString expected = QFileInfo(graphPath).canonicalFilePath();
    if (!extract.isEmpty() || selected.isEmpty() || expected.isEmpty() || selected != expected) {
        if (error)
            *error = QStringLiteral("Routing configuration does not select active graph");
        return false;
    }
    return true;
}

bool OfflinePackageInstaller::writeRoutingRuntimeConfig(const QString &source,
                                                        const QString &destination,
                                                        const QString &graphPath, quint16 port,
                                                        QString *error)
{
    QJsonObject config;
    if (!readRoutingConfig(source, &config, error))
        return false;
    const QString listen = config.value(QStringLiteral("httpd"))
                               .toObject()
                               .value(QStringLiteral("service"))
                               .toObject()
                               .value(QStringLiteral("listen"))
                               .toString();
    const QString graph = QFileInfo(graphPath).canonicalFilePath();
    const QString extract = config.value(QStringLiteral("mjolnir"))
                                .toObject()
                                .value(QStringLiteral("tile_extract"))
                                .toString();
    if (!extract.isEmpty() || listen != QStringLiteral("tcp://127.0.0.1:%1").arg(port) ||
        graph.isEmpty() || !QFileInfo(graph).isDir() ||
        QFileInfo(source).absoluteFilePath() == QFileInfo(destination).absoluteFilePath()) {
        if (error)
            *error = QStringLiteral("Unsafe routing configuration or graph path");
        return false;
    }
    QJsonObject mjolnir = config.value(QStringLiteral("mjolnir")).toObject();
    mjolnir.insert(QStringLiteral("tile_dir"), graph);
    config.insert(QStringLiteral("mjolnir"), mjolnir);
    QSaveFile file(destination);
    const QByteArray bytes = QJsonDocument(config).toJson();
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) {
        if (error)
            *error = QStringLiteral("Cannot write runtime routing configuration");
        return false;
    }
    return routingConfigSelectsGraph(destination, graph, error);
}

} // namespace core
} // namespace qtmaps
