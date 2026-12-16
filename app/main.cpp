#include <QCommandLineParser>
#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QGeoServiceProvider>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQuickView>
#include <QQuickWindow>
#include <QScreen>
#include <QStringList>
#include <QSysInfo>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <QVariantMap>

#include <algorithm>
#include <functional>
#include <memory>

#if defined(__GLIBC__)
#include <malloc.h>
#endif

#include "StartupCommands.h"
#include "StartupOptions.h"
#include "benchmark/BenchmarkScenarioController.h"
#include "core/AppPreferences.h"
#include "core/ApplicationShutdownCoordinator.h"
#include "core/OfflinePackageInstaller.h"
#include "core/PackageReadinessController.h"
#include "diagnostics/CameraProbeController.h"
#include "diagnostics/SimulatedNavigationController.h"
#include "map/BoundedCameraController.h"
#include "map/DirectoryTileSource.h"
#include "map/MapSourceController.h"
#include "map/MbTilesTileSource.h"
#include "perf/PerformanceMonitor.h"
#include "routing/RouteNavigationController.h"
#include "routing/RoutingController.h"
#include "search/PlaceSearchController.h"

#ifndef QTMAPS_BUILD_ID
#define QTMAPS_BUILD_ID "unknown"
#endif

namespace {

void probeProvider(const QString &providerName)
{
    QGeoServiceProvider provider(providerName, QVariantMap(), true);
    const auto *mappingManager = provider.mappingManager();

    qInfo().noquote() << QStringLiteral("provider=%1 constructed=true mappingManager=%2 error=%3 "
                                        "errorString=%4 mappingError=%5 mappingErrorString=%6")
                             .arg(providerName,
                                  mappingManager != nullptr ? QStringLiteral("loaded")
                                                            : QStringLiteral("null"),
                                  QString::number(static_cast<int>(provider.error())),
                                  provider.errorString().isEmpty() ? QStringLiteral("<empty>")
                                                                   : provider.errorString(),
                                  QString::number(static_cast<int>(provider.mappingError())),
                                  provider.mappingErrorString().isEmpty()
                                      ? QStringLiteral("<empty>")
                                      : provider.mappingErrorString());
}

QPair<qint64, qint64> processMemoryKiB()
{
    QFile rollup(QStringLiteral("/proc/%1/smaps_rollup").arg(QCoreApplication::applicationPid()));
    if (!rollup.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return {-1, -1};
    }
    qint64 pssKiB = -1;
    qint64 rssKiB = -1;
    while (true) {
        const QByteArray line = rollup.readLine();
        if (line.isEmpty()) {
            break;
        }
        if (line.startsWith("Pss:")) {
            pssKiB = line.simplified().split(' ').value(1).toLongLong();
        } else if (line.startsWith("Rss:")) {
            rssKiB = line.simplified().split(' ').value(1).toLongLong();
        }
    }
    return {pssKiB, rssKiB};
}

std::unique_ptr<QQuickView> makeStartupView()
{
    auto view = std::unique_ptr<QQuickView>(new QQuickView);
    view->setTitle(QStringLiteral("QtMaps — đang kiểm tra dữ liệu cục bộ"));
    view->setResizeMode(QQuickView::SizeRootObjectToView);
    auto *component = new QQmlComponent(view->engine(), view.get());
    component->setData(
        "import QtQuick 2.12\nRectangle { width: 460; height: 120; color: '#1c2936'; "
        "Text { anchors.centerIn: parent; color: 'white'; font.pixelSize: 16; "
        "text: 'Đang kiểm tra dữ liệu cục bộ…' } }",
        QUrl());
    if (QObject *item = component->create())
        view->setContent(QUrl(), component, item);
    return view;
}

struct StartupResolution
{
    qtmaps::core::ActiveBundlePaths bundle;
    QString bundleError, graph, graphError, vectorError;
    bool hasBundle = false, hasGraph = false, bundleValid = false, cancelled = false;
    bool startupFailed = false, vectorChecked = false, vectorOk = false;
    bool graphUnverified = false;
};

StartupResolution resolveStartup(const QString &bundleRoot, const QString &graphRoot,
                                 const QString &explicitVector, bool vectorProvided,
                                 bool skipBundle, bool checkGraph, int exitAfterSeconds)
{
    StartupResolution result;
    QProcess bundleResolver;
    bundleResolver.setProgram(QCoreApplication::applicationFilePath());
    bundleResolver.setArguments({QStringLiteral("--internal-resolve-startup"),
                                 QStringLiteral("--bundle-activation-root"), bundleRoot});
    if (vectorProvided)
        bundleResolver.setArguments(bundleResolver.arguments() +
                                    QStringList{QStringLiteral("--map-package"), explicitVector});
    if (skipBundle)
        bundleResolver.setArguments(bundleResolver.arguments() +
                                    QStringList{QStringLiteral("--internal-skip-bundle")});
    QProcess graphResolver;
    if (checkGraph) {
        graphResolver.setProgram(QCoreApplication::applicationFilePath());
        graphResolver.setArguments({QStringLiteral("--internal-resolve-startup"),
                                    QStringLiteral("--internal-routing-only"),
                                    QStringLiteral("--routing-activation-root"), graphRoot});
    }

    QEventLoop loop;
    QTimer timeout;
    timeout.setSingleShot(true);
    bool timedOut = false, cancelled = false, displayed = false;
    auto startupView = makeStartupView();
    auto finished = [&]() {
        if (bundleResolver.state() == QProcess::NotRunning &&
            (!checkGraph || graphResolver.state() == QProcess::NotRunning))
            loop.quit();
    };
    QObject::connect(startupView.get(), &QWindow::visibleChanged, &loop, [&](bool visible) {
        if (!visible && displayed && loop.isRunning()) {
            cancelled = true;
            loop.quit();
        }
    });
    QObject::connect(&bundleResolver, qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
                     &loop, finished);
    QObject::connect(&bundleResolver, &QProcess::errorOccurred, &loop, finished);
    if (checkGraph) {
        QObject::connect(&graphResolver, qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
                         &loop, finished);
        QObject::connect(&graphResolver, &QProcess::errorOccurred, &loop, finished);
    }
    QObject::connect(&timeout, &QTimer::timeout, &loop, [&]() {
        timedOut = true;
        loop.quit();
    });
    if (exitAfterSeconds > 0) {
        QTimer::singleShot(exitAfterSeconds * 1000, &loop, [&]() {
            cancelled = true;
            loop.quit();
        });
    }
    QTimer::singleShot(150, &loop, [&]() {
        if ((bundleResolver.state() != QProcess::NotRunning ||
             (checkGraph && graphResolver.state() != QProcess::NotRunning)) &&
            startupView->rootObject()) {
            displayed = true;
            startupView->show();
        }
    });
    bundleResolver.start();
    if (checkGraph)
        graphResolver.start();
    QTimer::singleShot(0, &loop, finished);
    timeout.start(10000);
    loop.exec();
    timeout.stop();
    startupView->hide();
    const bool bundleDone = bundleResolver.state() == QProcess::NotRunning &&
                            bundleResolver.exitStatus() == QProcess::NormalExit &&
                            bundleResolver.exitCode() == 0;
    const bool graphDone = checkGraph && graphResolver.state() == QProcess::NotRunning &&
                           graphResolver.exitStatus() == QProcess::NormalExit &&
                           graphResolver.exitCode() == 0;
    for (QProcess *process : {&bundleResolver, &graphResolver}) {
        if (process->state() != QProcess::NotRunning) {
            process->kill();
            process->waitForFinished(1000);
        }
    }
    if (cancelled) {
        result.cancelled = true;
        return result;
    }

    QJsonObject bundleObject, vectorProgress;
    for (const QByteArray &line : bundleResolver.readAllStandardOutput().split('\n')) {
        const QJsonDocument document = QJsonDocument::fromJson(line);
        if (!document.isObject())
            continue;
        const QJsonObject object = document.object();
        if (object.value(QStringLiteral("phase")) == QStringLiteral("explicit-vector"))
            vectorProgress = object;
        else
            bundleObject = object;
    }
    if (bundleDone && !bundleObject.isEmpty()) {
        result.hasBundle = bundleObject.value("hasBundle").toBool();
        result.bundleValid = bundleObject.value("bundleValid").toBool();
        result.bundleError = bundleObject.value("bundleError").toString();
        result.bundle.vector = bundleObject.value("vector").toString();
        result.bundle.raster = bundleObject.value("raster").toString();
        result.bundle.search = bundleObject.value("search").toString();
        result.bundle.orthography = bundleObject.value("orthography").toString();
        result.vectorChecked = bundleObject.value("vectorChecked").toBool();
        result.vectorOk = bundleObject.value("vectorOk").toBool();
        result.vectorError = bundleObject.value("vectorError").toString();
    } else {
        result.startupFailed = true;
        result.hasBundle = true;
        result.bundleError = timedOut ? QStringLiteral("Startup data check timed out")
                                      : QStringLiteral("Startup data check failed");
        if (vectorProvided && !vectorProgress.isEmpty()) {
            result.vectorChecked = vectorProgress.value("vectorChecked").toBool();
            result.vectorOk = vectorProgress.value("vectorOk").toBool();
            result.vectorError = vectorProgress.value("vectorError").toString();
        }
    }
    if (checkGraph) {
        const QJsonDocument graphDocument =
            QJsonDocument::fromJson(graphResolver.readAllStandardOutput());
        if (graphDone && graphDocument.isObject()) {
            const QJsonObject graph = graphDocument.object();
            result.hasGraph = graph.value("hasGraph").toBool();
            result.graph = graph.value("graph").toString();
            result.graphError = graph.value("graphError").toString();
        } else {
            result.hasGraph = true;
            result.graphUnverified = true;
            result.graphError = timedOut ? QStringLiteral("Routing data check timed out")
                                         : QStringLiteral("Routing data check failed");
        }
    }
    return result;
}

} // namespace

int main(int argc, char *argv[])
{
    QElapsedTimer launchTimer;
    launchTimer.start();
    QGuiApplication application(argc, argv);
    application.setQuitOnLastWindowClosed(false);
    QCoreApplication::setApplicationName(QStringLiteral("QtMaps"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.2.0"));

    QCommandLineParser parser;
    qtmaps::app::registerStartupOptions(parser);
    parser.process(application);

    int commandExitCode = 0;
    if (qtmaps::app::runStartupCommand(parser, &commandExitCode))
        return commandExitCode;

    const bool useMapboxGlProbe = parser.isSet(QStringLiteral("mapboxgl-probe"));
    const bool useMapLibreProbe = parser.isSet(QStringLiteral("maplibre-probe"));
    const bool useVectorProbe = useMapboxGlProbe || useMapLibreProbe;
    const QString benchmarkScenario = parser.value(QStringLiteral("benchmark"));
    const bool useBenchmarkScenario = !benchmarkScenario.isEmpty();
    const bool useUnit03LocalMap =
        parser.isSet(QStringLiteral("unit03-local-map")) || useBenchmarkScenario;
    const bool useNavigationBenchmark = parser.isSet(QStringLiteral("navigation-benchmark"));
    const bool useRoutingDemo =
        parser.isSet(QStringLiteral("routing-demo")) || useBenchmarkScenario;
    const bool useBlankProbe = parser.isSet(QStringLiteral("blank-probe"));
    const bool instrumentationEnabled = !parser.isSet(QStringLiteral("disable-instrumentation"));
    if (qEnvironmentVariableIsSet("QTMAPS_ASSERT_SOFTWARE_BACKEND")) {
        const QString quickBackend = qEnvironmentVariable("QT_QUICK_BACKEND");
        qInfo().noquote()
            << QStringLiteral("QTMAPS_CTEST_BACKEND QT_QUICK_BACKEND=%1").arg(quickBackend);
        if (quickBackend != QStringLiteral("software")) {
            qCritical() << "QTMAPS_ASSERT_SOFTWARE_BACKEND requires QT_QUICK_BACKEND=software";
            return 2;
        }
    }

    const QStringList providers = QGeoServiceProvider::availableServiceProviders();
    qInfo().noquote() << "availableServiceProviders=" << providers.join(QLatin1Char(','));
    if (useVectorProbe || useUnit03LocalMap) {
        qInfo() << "providerConstructionProbe=skipped for localhost-only vector mode";
    } else {
        probeProvider(QStringLiteral("osm"));
        probeProvider(QStringLiteral("mapboxgl"));
    }

    qtmaps::core::ActiveBundlePaths activeBundle;
    QString bundleError, activeGraph, graphError;
    const QString bundleRoot = parser.value(QStringLiteral("bundle-activation-root"));
    const QString graphRoot = parser.value(QStringLiteral("routing-activation-root"));
    bool hasBundle = false, hasGraph = false, bundleValid = false;
    bool startupFailed = false, vectorChecked = false, vectorOk = false;
    bool graphUnverified = false;
    QString vectorError;
    if (useUnit03LocalMap) {
        const int exitAfter = parser.isSet(QStringLiteral("exit-after"))
                                  ? std::max(1, parser.value(QStringLiteral("exit-after")).toInt())
                                  : 0;
        const bool allComponentsProvided = parser.isSet(QStringLiteral("map-package")) &&
                                           parser.isSet(QStringLiteral("raster-package")) &&
                                           parser.isSet(QStringLiteral("search-package")) &&
                                           parser.isSet(QStringLiteral("orthography-package"));
        const StartupResolution resolved = resolveStartup(
            bundleRoot, graphRoot, parser.value(QStringLiteral("map-package")),
            parser.isSet(QStringLiteral("map-package")), allComponentsProvided,
            useRoutingDemo && !parser.isSet(QStringLiteral("routing-fixture-only")), exitAfter);
        if (resolved.cancelled)
            return 0;
        activeBundle = resolved.bundle;
        bundleError = resolved.bundleError;
        activeGraph = resolved.graph;
        graphError = resolved.graphError;
        graphUnverified = resolved.graphUnverified;
        hasBundle = resolved.hasBundle;
        hasGraph = resolved.hasGraph;
        bundleValid = resolved.bundleValid;
        startupFailed = resolved.startupFailed;
        vectorChecked = resolved.vectorChecked;
        vectorOk = resolved.vectorOk;
        vectorError = resolved.vectorError;
    }
    if (hasBundle && !bundleValid)
        qWarning().noquote() << "Active bundle is invalid:" << bundleError;
    if (hasGraph && activeGraph.isEmpty())
        qWarning().noquote() << (graphUnverified ? "Routing graph check unavailable:"
                                                 : "Active routing graph is invalid:")
                             << graphError;
    std::unique_ptr<QTemporaryDir> unavailableBundle;
    if ((hasBundle && !bundleValid) || startupFailed || (vectorChecked && !vectorOk))
        unavailableBundle.reset(new QTemporaryDir);
    const QString unavailablePackagePath =
        unavailableBundle && unavailableBundle->isValid() ? unavailableBundle->path() : QString();
    const auto packages = qtmaps::app::packagePathsFromOptions(parser, activeBundle, hasBundle,
                                                               bundleValid, unavailablePackagePath);
    if (hasBundle)
        qInfo().noquote() << "Runtime packages: vector=" << packages.vector
                          << "raster=" << packages.raster << "search=" << packages.search
                          << "orthography="
                          << (packages.orthography.isEmpty() ? "<none>" : packages.orthography);
    qtmaps::diagnostics::CameraProbeController cameraProbeController;
    qtmaps::map::BoundedCameraController boundedCameraController;
    qtmaps::map::MbTilesTileSource vectorTileSource;
    qtmaps::map::DirectoryTileSource diagnosticRasterSource;
    qtmaps::map::MapSourceController mapSourceController(&vectorTileSource,
                                                         &diagnosticRasterSource);
    mapSourceController.setRasterPackagePath(packages.raster);
    mapSourceController.setOrthographyPackagePath(packages.orthography);
    qtmaps::diagnostics::SimulatedNavigationController navigationController;
    qtmaps::routing::RoutingController routingController;
    qtmaps::search::PlaceSearchController placeSearchController(packages.search);
    qtmaps::routing::RouteNavigationController routeNavigationController;
    qtmaps::core::ApplicationShutdownCoordinator shutdownCoordinator(&routingController);
    qtmaps::perf::PerformanceMonitor performanceMonitor;
    qtmaps::benchmark::BenchmarkScenarioController benchmarkScenarioController(
        &performanceMonitor, &routingController, &routeNavigationController,
        launchTimer.msecsSinceReference());
    QQmlApplicationEngine engine;
    qtmaps::core::AppPreferences appPreferences(&engine);
    qtmaps::core::PackageReadinessController packageReadiness(
        packages.vector, packages.raster, packages.search, packages.orthography, nullptr,
        QString()); // Routing state comes from the isolated startup resolver.

    const bool verifiedVectorOverride =
        parser.isSet(QStringLiteral("map-package")) && vectorChecked && vectorOk;
    const QString vectorStartupPackage =
        ((startupFailed && !verifiedVectorOverride) || (vectorChecked && !vectorOk))
            ? unavailablePackagePath
            : packages.vector;
    if (vectorChecked && !vectorOk)
        qWarning().noquote() << "Vector package is invalid:" << vectorError;
    if (useUnit03LocalMap) {
        auto startupView = makeStartupView();
        QTimer::singleShot(150, startupView.get(), [&]() {
            if (startupView->rootObject())
                startupView->show();
        });
        const bool started = mapSourceController.start(
            vectorStartupPackage, parser.value(QStringLiteral("diagnostic-raster-root")),
            parser.isSet(QStringLiteral("force-vector-failure")));
        startupView->hide();
        if (!started) {
            qCritical().noquote() << "Unit 03 map startup failed:"
                                  << mapSourceController.fallbackReason();
            return 3;
        }
    }
    QVariantMap metadata;
    metadata.insert(QStringLiteral("scenario"), useBenchmarkScenario
                                                    ? benchmarkScenario
                                                    : parser.value(QStringLiteral("scenario")));
    metadata.insert(QStringLiteral("run_id"), parser.value(QStringLiteral("benchmark-run-id")));
    metadata.insert(QStringLiteral("build_id"), QStringLiteral(QTMAPS_BUILD_ID));
    metadata.insert(QStringLiteral("build_type"), QStringLiteral("Release"));
    metadata.insert(QStringLiteral("qt_version"), QString::fromLatin1(qVersion()));
    const QString renderLoop = qEnvironmentVariable("QSG_RENDER_LOOP", QStringLiteral("default"));
    metadata.insert(QStringLiteral("renderer"),
                    QStringLiteral("Qt Quick %1 render loop").arg(renderLoop));
    const QString quickBackend = qEnvironmentVariable("QT_QUICK_BACKEND");
    const QString initialDriver =
        quickBackend == QLatin1String("software")
            ? QStringLiteral("Qt Quick software renderer (%1)").arg(QSysInfo::prettyProductName())
            : QStringLiteral("OpenGL (%1)").arg(QSysInfo::prettyProductName());
    metadata.insert(QStringLiteral("driver"), initialDriver);
    metadata.insert(QStringLiteral("network_mode"), parser.value(QStringLiteral("network-mode")));
    metadata.insert(QStringLiteral("dataset_id"), parser.value(QStringLiteral("dataset-id")));
    metadata.insert(QStringLiteral("dataset_coverage"),
                    parser.value(QStringLiteral("dataset-coverage")));
    performanceMonitor.setMetadata(metadata);
    performanceMonitor.setSamplingInterval(
        parser.value(QStringLiteral("benchmark-interval")).toInt());
    performanceMonitor.setPssSamplingInterval(
        parser.value(QStringLiteral("benchmark-pss-interval")).toInt());
    performanceMonitor.setWarmupSeconds(parser.value(QStringLiteral("benchmark-warmup")).toInt());
    engine.rootContext()->setContextProperty(QStringLiteral("performanceMonitor"),
                                             &performanceMonitor);
    engine.rootContext()->setContextProperty(QStringLiteral("appPreferences"), &appPreferences);
    engine.rootContext()->setContextProperty(QStringLiteral("packageReadiness"), &packageReadiness);
    engine.rootContext()->setContextProperty(QStringLiteral("cameraProbeController"),
                                             &cameraProbeController);
    engine.rootContext()->setContextProperty(QStringLiteral("boundedCameraController"),
                                             &boundedCameraController);
    engine.rootContext()->setContextProperty(QStringLiteral("navigationController"),
                                             &navigationController);
    engine.rootContext()->setContextProperty(QStringLiteral("routingController"),
                                             &routingController);
    engine.rootContext()->setContextProperty(QStringLiteral("placeSearchController"),
                                             &placeSearchController);
    engine.rootContext()->setContextProperty(QStringLiteral("mapSourceController"),
                                             &mapSourceController);
    engine.rootContext()->setContextProperty(QStringLiteral("routeNavigationController"),
                                             &routeNavigationController);
    engine.rootContext()->setContextProperty(QStringLiteral("shutdownCoordinator"),
                                             &shutdownCoordinator);
    engine.rootContext()->setContextProperty(QStringLiteral("benchmarkScenarioController"),
                                             &benchmarkScenarioController);
    engine.rootContext()->setContextProperty(QStringLiteral("routingFixtureOnly"),
                                             parser.isSet(QStringLiteral("routing-fixture-only")));
    QObject::connect(&routingController, &qtmaps::routing::RoutingController::routeChanged,
                     &routeNavigationController,
                     [&routingController, &routeNavigationController]() {
                         if (routingController.routeAvailable()) {
                             routeNavigationController.setRoute(routingController.route(),
                                                                routingController.sourceLabel());
                         } else {
                             routeNavigationController.clearRoute();
                         }
                     });
    QObject::connect(&routeNavigationController,
                     &qtmaps::routing::RouteNavigationController::deviationDetected,
                     &routingController, &qtmaps::routing::RoutingController::requestReroute);
    QObject::connect(&routingController, &qtmaps::routing::RoutingController::rerouteSucceeded,
                     &routeNavigationController,
                     &qtmaps::routing::RouteNavigationController::start);
    engine.rootContext()->setContextProperty(QStringLiteral("instrumentationEnabled"),
                                             instrumentationEnabled);
    engine.rootContext()->setContextProperty(QStringLiteral("benchmarkAutomation"),
                                             parser.isSet(QStringLiteral("automated-pan-zoom")));
    const QString vectorStyleUrl = useUnit03LocalMap
                                       ? mapSourceController.activeStyleUrl()
                                       : parser.value(QStringLiteral("vector-style-url"));
    engine.rootContext()->setContextProperty(QStringLiteral("vectorStyleUrl"), vectorStyleUrl);
    engine.rootContext()->setContextProperty(QStringLiteral("rasterTileBaseUrl"),
                                             useUnit03LocalMap
                                                 ? mapSourceController.rasterBaseUrl()
                                                 : QStringLiteral("http://127.0.0.1:8765/"));
    engine.rootContext()->setContextProperty(QStringLiteral("fallbackReason"),
                                             mapSourceController.fallbackReason());
    engine.rootContext()->setContextProperty(QStringLiteral("vectorPluginName"),
                                             useMapLibreProbe || useUnit03LocalMap
                                                 ? QStringLiteral("maplibre")
                                                 : QStringLiteral("mapboxgl"));
    engine.rootContext()->setContextProperty(
        QStringLiteral("vectorStyleParameterName"),
        useMapLibreProbe || useUnit03LocalMap
            ? QStringLiteral("maplibre.map.styles")
            : QStringLiteral("mapboxgl.mapping.additional_style_urls"));
    engine.rootContext()->setContextProperty(QStringLiteral("datasetLabel"),
                                             parser.value(QStringLiteral("dataset-id")));
    engine.rootContext()->setContextProperty(QStringLiteral("vectorDataReal"),
                                             useUnit03LocalMap ||
                                                 parser.isSet(QStringLiteral("real-vector-data")));
    const int interactionMilliseconds =
        (std::max(0, parser.value(QStringLiteral("benchmark-warmup")).toInt()) +
         std::max(1, parser.value(QStringLiteral("benchmark-duration")).toInt())) *
        1000;
    engine.rootContext()->setContextProperty(QStringLiteral("navigationInteractionMilliseconds"),
                                             interactionMilliseconds);

    const bool unit03Vector = useUnit03LocalMap && !mapSourceController.usingRasterFallback();
    const QString initialLayerMode = mapSourceController.layerMode();
    const bool productionRaster =
        useUnit03LocalMap && (initialLayerMode == QLatin1String("raster-loading") ||
                              initialLayerMode == QLatin1String("raster"));
    const bool unit03ProductMap = unit03Vector || productionRaster;
    bool valhallaPortOk = false;
    const int valhallaPort = parser.value(QStringLiteral("valhalla-port")).toInt(&valhallaPortOk);
    if (unit03ProductMap && useRoutingDemo &&
        !parser.isSet(QStringLiteral("routing-fixture-only")) &&
        (!valhallaPortOk || valhallaPort < 1 || valhallaPort > 65535)) {
        qCritical() << "--valhalla-port must be between 1 and 65535";
        return 4;
    }
    const QString benchmarkOutput = parser.value(QStringLiteral("benchmark-output"));
    if ((!benchmarkOutput.isEmpty() || useBenchmarkScenario) && !instrumentationEnabled) {
        qCritical() << "Benchmark recording cannot be used with --disable-instrumentation";
        return 2;
    }
    QString benchmarkConfigurationError;
    if (!benchmarkScenarioController.configure(
            benchmarkScenario, parser.value(QStringLiteral("benchmark-duration")).toInt(),
            parser.value(QStringLiteral("benchmark-warmup")).toInt(),
            parser.isSet(QStringLiteral("routing-fixture-only")), &benchmarkConfigurationError)) {
        qCritical().noquote() << benchmarkConfigurationError;
        return 5;
    }
    const QUrl qmlUrl(
        unit03ProductMap && useRoutingDemo ? QStringLiteral("qrc:/qml/Main.qml")
        : unit03Vector && useNavigationBenchmark
            ? QStringLiteral("qrc:/qml/probes/NavigationProbe.qml")
        : useVectorProbe || unit03Vector ? QStringLiteral("qrc:/qml/probes/MapboxGlProbe.qml")
        : useBlankProbe                  ? QStringLiteral("qrc:/qml/probes/BlankProbe.qml")
                        : QStringLiteral("qrc:/qml/probes/DiagnosticRasterProbe.qml"));
    engine.load(qmlUrl);
    if (engine.rootObjects().isEmpty()) {
        qCritical() << "Failed to load" << qmlUrl;
        return 1;
    }
    QTemporaryDir runtimeRoutingDirectory;
    const QString originalConfig =
        QDir::current().absoluteFilePath(parser.value(QStringLiteral("valhalla-config")));
    QString selectedConfig = originalConfig;
    bool graphSelected = false;
    QString routingState = graphUnverified         ? QStringLiteral("unverified")
                           : !hasGraph             ? QStringLiteral("missing")
                           : activeGraph.isEmpty() ? QStringLiteral("invalid")
                                                   : QStringLiteral("installed");
    const bool launchValhalla =
        unit03ProductMap && useRoutingDemo && !parser.isSet(QStringLiteral("routing-fixture-only"));
    bool canLaunch = launchValhalla;
    if (launchValhalla && !activeGraph.isEmpty()) {
        if (parser.isSet(QStringLiteral("valhalla-config"))) {
            graphSelected = qtmaps::core::OfflinePackageInstaller::routingConfigSelectsGraph(
                originalConfig, activeGraph, &graphError);
        } else if (runtimeRoutingDirectory.isValid()) {
            selectedConfig = runtimeRoutingDirectory.filePath(QStringLiteral("valhalla.json"));
            graphSelected = qtmaps::core::OfflinePackageInstaller::writeRoutingRuntimeConfig(
                originalConfig, selectedConfig, activeGraph, static_cast<quint16>(valhallaPort),
                &graphError);
            canLaunch = graphSelected;
        } else {
            graphError = QStringLiteral("Cannot create private runtime configuration directory");
            canLaunch = false;
        }
        if (!graphSelected)
            qWarning().noquote() << "Routing graph installed but not selected:" << graphError;
        else
            routingState = QStringLiteral("unavailable");
    } else if (launchValhalla && hasGraph && activeGraph.isEmpty() &&
               !parser.isSet(QStringLiteral("valhalla-config"))) {
        canLaunch = false;
    }
    if (launchValhalla)
        packageReadiness.setRoutingState(routingState);
    QObject::connect(&routingController, &qtmaps::routing::RoutingController::stateChanged,
                     &packageReadiness, [&]() {
                         if (!graphSelected)
                             return;
                         const bool ready = routingController.backendState() ==
                                            qtmaps::routing::ValhallaServiceManager::State::Ready;
                         packageReadiness.setRoutingState(ready ? QStringLiteral("selected")
                                                                : QStringLiteral("unavailable"));
                     });
    if (canLaunch) {
        const QDir workingDirectory = QDir::current();
        qInfo().noquote() << "Routing runtime config:" << selectedConfig
                          << "active graph:" << (activeGraph.isEmpty() ? "<none>" : activeGraph)
                          << "selected:" << graphSelected;
        routingController.startBackend(
            workingDirectory.absoluteFilePath(parser.value(QStringLiteral("valhalla-service"))),
            selectedConfig, static_cast<quint16>(valhallaPort));
    }
    QObject::connect(&application, &QGuiApplication::lastWindowClosed, &shutdownCoordinator,
                     &qtmaps::core::ApplicationShutdownCoordinator::requestQuit);
    QObject::connect(&shutdownCoordinator,
                     &qtmaps::core::ApplicationShutdownCoordinator::shutdownReady, &application,
                     &QCoreApplication::quit);
    qInfo().noquote() << "probeMode="
                      << (unit03ProductMap && useRoutingDemo
                              ? (parser.isSet(QStringLiteral("routing-fixture-only"))
                                     ? (productionRaster ? "unit07c-raster-routing-fixture"
                                                         : "unit04-routing-fixture")
                                     : (productionRaster ? "unit07c-raster-routing-valhalla"
                                                         : "unit04-routing-valhalla"))
                          : unit03Vector && useNavigationBenchmark ? "unit03-navigation"
                          : unit03Vector                           ? "unit03-vector-package"
                          : useUnit03LocalMap ? "unit03-diagnostic-raster-fallback"
                          : useMapLibreProbe  ? "maplibre-local-resources"
                          : useMapboxGlProbe  ? "mapboxgl-local-resources"
                          : useBlankProbe     ? "blank-performance"
                                              : "osm-diagnostic-raster");
    QQuickWindow *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    if (window && parser.isSet(QStringLiteral("review-window-size"))) {
        const QStringList dimensions =
            parser.value(QStringLiteral("review-window-size")).split(QLatin1Char('x'));
        bool widthOk = false;
        bool heightOk = false;
        int width = dimensions.value(0).toInt(&widthOk);
        int height = dimensions.value(1).toInt(&heightOk);
        if (dimensions.size() != 2 || !widthOk || !heightOk || width < 1 || height < 1) {
            qCritical() << "--review-window-size must use WIDTHxHEIGHT";
            return 6;
        }
        if (QScreen *screen = window->screen()) {
            const QSize available = screen->availableGeometry().size();
            if (available.width() >= 900 && available.height() >= 580) {
                width = std::min(width, available.width());
                height = std::min(height, available.height());
            }
        }
        window->resize(width, height);
    }
    if (instrumentationEnabled) {
        performanceMonitor.attachWindow(window);
        if (window) {
            QObject::connect(
                window, &QQuickWindow::sceneGraphInitialized, window,
                [&performanceMonitor]() {
                    if (QOpenGLContext *ctx = QOpenGLContext::currentContext()) {
                        if (QOpenGLFunctions *funcs = ctx->functions()) {
                            const char *renderer =
                                reinterpret_cast<const char *>(funcs->glGetString(GL_RENDERER));
                            const char *version =
                                reinterpret_cast<const char *>(funcs->glGetString(GL_VERSION));
                            const QString glRenderer =
                                renderer ? QString::fromUtf8(renderer).trimmed() : QString();
                            const QString glVersion =
                                version ? QString::fromUtf8(version).trimmed() : QString();
                            if (!glRenderer.isEmpty()) {
                                const QString driverLabel =
                                    glVersion.isEmpty()
                                        ? glRenderer
                                        : QStringLiteral("%1 (%2)").arg(glRenderer, glVersion);
                                QMetaObject::invokeMethod(
                                    &performanceMonitor,
                                    [&performanceMonitor, driverLabel]() {
                                        performanceMonitor.setMetadataValue(
                                            QStringLiteral("driver"), driverLabel);
                                    },
                                    Qt::QueuedConnection);
                            }
                        }
                    }
                },
                Qt::DirectConnection);
        }
    }
    if (useBenchmarkScenario) {
        performanceMonitor.startBenchmark(benchmarkOutput);
    }
    benchmarkScenarioController.attachWindow(window);
    QObject::connect(&mapSourceController, &qtmaps::map::MapSourceController::stateChanged, &engine,
                     [&engine, &mapSourceController]() {
                         if (mapSourceController.loading() ||
                             (mapSourceController.layerMode() != QLatin1String("vector") &&
                              mapSourceController.layerMode() != QLatin1String("raster"))) {
                             return;
                         }
                         QTimer::singleShot(750, &engine, [&engine]() {
                             engine.collectGarbage();
#if defined(__GLIBC__)
                             malloc_trim(0);
#endif
                         });
                     });

    int exitCode = 0;
    bool benchmarkCompletionPending = false;
    QObject::connect(&benchmarkScenarioController,
                     &qtmaps::benchmark::BenchmarkScenarioController::completed, &application,
                     [&benchmarkCompletionPending, &exitCode, &performanceMonitor,
                      &shutdownCoordinator](bool success) {
                         if (!success) {
                             exitCode = 1;
                         }
                         benchmarkCompletionPending = true;
                         performanceMonitor.stopBenchmark();
                         if (!performanceMonitor.recording()) {
                             shutdownCoordinator.requestQuit();
                         }
                     });
    if (parser.isSet(QStringLiteral("smoke-valhalla-route"))) {
        if (!canLaunch) {
            qCritical() << "QTMAPS_VALHALLA_SMOKE_ROUTE_FAILED: Valhalla backend cannot launch";
            return 7;
        }
        auto smokeDone = std::make_shared<bool>(false);
        auto routeRequested = std::make_shared<bool>(false);
        auto finishSmoke = [&exitCode, &shutdownCoordinator, smokeDone](bool ok,
                                                                        const QString &msg) {
            if (*smokeDone) {
                return;
            }
            *smokeDone = true;
            if (ok) {
                qInfo().noquote() << msg;
            } else {
                qCritical().noquote() << msg;
                exitCode = 7;
            }
            shutdownCoordinator.requestQuit();
        };
        QObject::connect(
            &routingController, &qtmaps::routing::RoutingController::backendReady, &application,
            [&routingController, routeRequested, finishSmoke]() {
                if (*routeRequested) {
                    return;
                }
                if (!routingController.setOriginInput(QStringLiteral("21.025, 105.845")) ||
                    !routingController.setDestinationInput(QStringLiteral("21.025, 105.855"))) {
                    finishSmoke(false, QStringLiteral("QTMAPS_VALHALLA_SMOKE_ROUTE_FAILED: "
                                                      "invalid smoke coordinates"));
                    return;
                }
                *routeRequested = true;
                routingController.calculateRoute();
            });
        auto checkSmokeState = [&routingController, routeRequested, finishSmoke]() {
            QTimer::singleShot(
                0, &routingController, [&routingController, routeRequested, finishSmoke]() {
                    if (routingController.backendState() ==
                        qtmaps::routing::ValhallaServiceManager::State::Error) {
                        finishSmoke(false, QStringLiteral("QTMAPS_VALHALLA_SMOKE_ROUTE_FAILED: %1")
                                               .arg(routingController.statusMessage()));
                        return;
                    }
                    if (!*routeRequested || routingController.loading()) {
                        return;
                    }
                    if (routingController.routeAvailable() &&
                        routingController.sourceLabel() == QLatin1String("Valhalla local") &&
                        routingController.distanceMeters() > 0.0) {
                        finishSmoke(true,
                                    QStringLiteral("QTMAPS_VALHALLA_SMOKE_ROUTE_OK distance_m=%1")
                                        .arg(routingController.distanceMeters()));
                    } else {
                        finishSmoke(false, QStringLiteral("QTMAPS_VALHALLA_SMOKE_ROUTE_FAILED: %1")
                                               .arg(routingController.statusMessage()));
                    }
                });
        };
        QObject::connect(&routingController, &qtmaps::routing::RoutingController::stateChanged,
                         &application, checkSmokeState);
        QObject::connect(&routingController, &qtmaps::routing::RoutingController::routeChanged,
                         &application, checkSmokeState);
        QTimer::singleShot(15000, &application, [finishSmoke]() {
            finishSmoke(false,
                        QStringLiteral("QTMAPS_VALHALLA_SMOKE_ROUTE_FAILED: timeout after 15s"));
        });
    }
    QObject::connect(&performanceMonitor, &qtmaps::perf::PerformanceMonitor::recordingChanged,
                     &application,
                     [&benchmarkCompletionPending, &performanceMonitor, &shutdownCoordinator]() {
                         if (benchmarkCompletionPending && !performanceMonitor.recording()) {
                             shutdownCoordinator.requestQuit();
                         }
                     });

    if (!useBenchmarkScenario && !benchmarkOutput.isEmpty()) {
        const int warmupSeconds =
            std::max(0, parser.value(QStringLiteral("benchmark-warmup")).toInt());
        const int durationSeconds =
            std::max(1, parser.value(QStringLiteral("benchmark-duration")).toInt());
        QTimer::singleShot(250, [&performanceMonitor, benchmarkOutput]() {
            performanceMonitor.startBenchmark(benchmarkOutput);
        });
        const int intervalMilliseconds =
            std::max(100, parser.value(QStringLiteral("benchmark-interval")).toInt());
        QTimer::singleShot((warmupSeconds + durationSeconds) * 1000 + intervalMilliseconds,
                           &performanceMonitor, &qtmaps::perf::PerformanceMonitor::stopBenchmark);
        QTimer::singleShot((warmupSeconds + durationSeconds) * 1000 + intervalMilliseconds + 500,
                           &shutdownCoordinator,
                           &qtmaps::core::ApplicationShutdownCoordinator::requestQuit);
    } else if (parser.isSet(QStringLiteral("exit-after"))) {
        const int exitSeconds = std::max(1, parser.value(QStringLiteral("exit-after")).toInt());
        QTimer::singleShot(exitSeconds * 1000, &shutdownCoordinator,
                           &qtmaps::core::ApplicationShutdownCoordinator::requestQuit);
    }

    if (parser.isSet(QStringLiteral("review-raster-toggle-cycles"))) {
        const int requestedCycles =
            std::max(1, parser.value(QStringLiteral("review-raster-toggle-cycles")).toInt());
        auto cycle = std::make_shared<int>(0);
        auto rasterPhase = std::make_shared<bool>(true);
        auto step = std::make_shared<std::function<void()>>();
        *step = [&application, &mapSourceController, &shutdownCoordinator, requestedCycles, cycle,
                 rasterPhase, step]() {
            if (*cycle >= requestedCycles) {
                shutdownCoordinator.requestQuit();
                return;
            }
            if (*rasterPhase) {
                mapSourceController.activateRaster();
                QTimer::singleShot(
                    2500, &application, [&mapSourceController, cycle, rasterPhase, step]() {
                        const auto memory = processMemoryKiB();
                        qInfo().noquote()
                            << QStringLiteral("QTMAPS_RASTER_TOGGLE cycle=%1 "
                                              "phase=raster layer=%2 pss_kib=%3 "
                                              "rss_kib=%4 resources=%5")
                                   .arg(*cycle + 1)
                                   .arg(mapSourceController.layerMode())
                                   .arg(memory.first)
                                   .arg(memory.second)
                                   .arg(mapSourceController.rasterResourcesAllocated());
                        *rasterPhase = false;
                        (*step)();
                    });
                return;
            }
            mapSourceController.activateVector();
            QTimer::singleShot(
                3000, &application, [&mapSourceController, cycle, rasterPhase, step]() {
                    const auto memory = processMemoryKiB();
                    qInfo().noquote()
                        << QStringLiteral("QTMAPS_RASTER_TOGGLE cycle=%1 phase=vector "
                                          "layer=%2 pss_kib=%3 rss_kib=%4 "
                                          "resources=%5")
                               .arg(*cycle + 1)
                               .arg(mapSourceController.layerMode())
                               .arg(memory.first)
                               .arg(memory.second)
                               .arg(mapSourceController.rasterResourcesAllocated());
                    ++(*cycle);
                    *rasterPhase = true;
                    (*step)();
                });
        };
        QTimer::singleShot(1000, &application, [&mapSourceController, step]() {
            const auto memory = processMemoryKiB();
            qInfo().noquote() << QStringLiteral(
                                     "QTMAPS_RASTER_TOGGLE cycle=0 phase=baseline-vector layer=%1 "
                                     "pss_kib=%2 rss_kib=%3 resources=%4")
                                     .arg(mapSourceController.layerMode())
                                     .arg(memory.first)
                                     .arg(memory.second)
                                     .arg(mapSourceController.rasterResourcesAllocated());
            (*step)();
        });
    }

    const int appResult = application.exec();
    return appResult != 0 ? appResult : exitCode;
}
