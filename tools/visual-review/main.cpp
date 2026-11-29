#include <QCommandLineParser>
#include <QDir>
#include <QElapsedTimer>
#include <QGeoCoordinate>
#include <QGuiApplication>
#include <QImage>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QTimer>

#include <functional>

#include "benchmark/BenchmarkScenarioController.h"
#include "core/AppPreferences.h"
#include "core/ApplicationShutdownCoordinator.h"
#include "core/PackageReadinessController.h"
#include "map/BoundedCameraController.h"
#include "map/DirectoryTileSource.h"
#include "map/MapSourceController.h"
#include "map/MbTilesTileSource.h"
#include "perf/PerformanceMonitor.h"
#include "routing/RouteNavigationController.h"
#include "routing/RoutingController.h"
#include "search/PlaceSearchController.h"

namespace {

class VisualReviewController final : public QObject
{
public:
    VisualReviewController(QQuickWindow *window, QObject *root,
                           qtmaps::map::MapSourceController *mapSource,
                           qtmaps::routing::RoutingController *routing,
                           qtmaps::routing::RouteNavigationController *navigation,
                           const QString &outputDirectory, int settleMilliseconds, bool realRoute,
                           QObject *parent = nullptr) :
        QObject(parent), window_(window), root_(root), mapSource_(mapSource), routing_(routing),
        navigation_(navigation), outputDirectory_(outputDirectory),
        settleMilliseconds_(settleMilliseconds), realRoute_(realRoute)
    {}

    void start()
    {
        const QDir output(outputDirectory_);
        if (output.exists() &&
            !output.entryList(QDir::NoDotAndDotDot | QDir::AllEntries).isEmpty()) {
            fail(QStringLiteral("Visual-review output must be empty: %1").arg(outputDirectory_));
            return;
        }
        if (!QDir().mkpath(outputDirectory_)) {
            fail(QStringLiteral("Cannot create visual-review output: %1").arg(outputDirectory_));
            return;
        }
        waitForMap([this](QObject *map) { captureVector(map); });
    }

private:
    void waitForMap(const std::function<void(QObject *)> &next)
    {
        QObject *map = root_->findChild<QObject *>(QStringLiteral("routingMap"));
        if (map && map->property("mapReady").toBool()) {
            QTimer::singleShot(settleMilliseconds_, this, [next, map]() { next(map); });
            return;
        }
        if (++mapReadyAttempts_ > 100) {
            fail(QStringLiteral("Timed out waiting for the production map surface"));
            return;
        }
        QTimer::singleShot(50, this, [this, next]() { waitForMap(next); });
    }

    void capture(const QString &name, const std::function<void()> &next)
    {
        QTimer::singleShot(settleMilliseconds_, this, [this, name, next]() {
            const QImage image = window_->grabWindow();
            const QString output =
                outputDirectory_ + QLatin1Char('/') + name + QStringLiteral(".png");
            if (image.isNull() || !image.save(output, "PNG")) {
                fail(QStringLiteral("Cannot capture visual-review frame: %1").arg(output));
                return;
            }
            qInfo().noquote() << QStringLiteral("visual_review_capture=%1 size=%2x%3")
                                     .arg(output)
                                     .arg(image.width())
                                     .arg(image.height());
            next();
        });
    }

    void resize(const QSize &size)
    {
        window_->resize(size);
        window_->show();
    }

    void setCamera(QObject *map, const QGeoCoordinate &center, double zoom, double bearing)
    {
        map->setProperty("center", QVariant::fromValue(center));
        map->setProperty("zoomLevel", zoom);
        map->setProperty("bearing", bearing);
    }

    void captureVector(QObject *map)
    {
        resize(QSize(900, 580));
        QObject *searchInput = root_->findChild<QObject *>(QStringLiteral("placeSearchInput"));
        if (!searchInput) {
            fail(QStringLiteral("Cannot find the production place-search input"));
            return;
        }
        searchInput->setProperty("text", QStringLiteral("thái"));
        QTimer::singleShot(250, this, [this, map]() {
            capture(QStringLiteral("search-result-900x580"), [this, map]() {
                QObject *searchInput =
                    root_->findChild<QObject *>(QStringLiteral("placeSearchInput"));
                if (!searchInput) {
                    fail(QStringLiteral("Cannot clear the production place-search input"));
                    return;
                }
                searchInput->setProperty("text", QString());
                captureVectorRoute(map);
            });
        });
    }

    void captureVectorRoute(QObject *map)
    {
        capture(QStringLiteral("vector-route-900x580"), [this, map]() {
            if (realRoute_) {
                navigation_->start();
                navigation_->advanceBySeconds(75.0);
                QMetaObject::invokeMethod(root_, "recenterNavigation");
                capture(QStringLiteral("real-route-navigation-900x580"), [this, map]() {
                    navigation_->stop();
                    recalculateRoute(map);
                });
            } else {
                recalculateRoute(map);
            }
        });
    }

    void recalculateRoute(QObject *map)
    {
        if (!QMetaObject::invokeMethod(root_, "calculateRequestedRoute")) {
            fail(QStringLiteral("Cannot recalculate the production route"));
            return;
        }
        capture(QStringLiteral("vector-route-recalculated-900x580"),
                [this, map]() { captureLayerMenu(map); });
    }

    void captureLayerMenu(QObject *map)
    {
        QObject *tools = root_->findChild<QObject *>(QStringLiteral("demoToolsOverlay"));
        if (!tools) {
            fail(QStringLiteral("Cannot find production layer controls"));
            return;
        }
        tools->setProperty("layersOpen", true);
        capture(QStringLiteral("layers-open-900x580"), [this, map, tools]() {
            tools->setProperty("layersOpen", false);
            captureSettings(map);
        });
    }

    void captureSettings(QObject *map)
    {
        QObject *settings = root_->findChild<QObject *>(QStringLiteral("settingsOverlay"));
        if (!settings) {
            fail(QStringLiteral("Cannot find production settings panel"));
            return;
        }
        settings->setProperty("open", true);
        capture(QStringLiteral("settings-900x580"), [this, map, settings]() {
            settings->setProperty("open", false);
            captureRemainingVectorRoute(map);
        });
    }

    void captureRemainingVectorRoute(QObject *map)
    {
        resize(QSize(1366, 768));
        setCamera(map, QGeoCoordinate(21.0245, 105.8382), 15.0, 0.0);
        capture(QStringLiteral("vector-pan-zoom-1366x768"), [this, map]() {
            setCamera(map, QGeoCoordinate(21.0245, 105.8382), 15.0, 42.0);
            capture(QStringLiteral("vector-rotation-1366x768"), [this, map]() {
                QMetaObject::invokeMethod(root_, "fitRouteWithPanelPadding");
                capture(QStringLiteral("vector-route-fit-1366x768"), [this]() {
                    if (realRoute_ &&
                        navigation_->sourceLabel() != QLatin1String("Valhalla local")) {
                        fail(QStringLiteral("Expected a real Valhalla route for visual review"));
                        return;
                    }
                    navigation_->start();
                    navigation_->advanceBySeconds(75.0);
                    QMetaObject::invokeMethod(root_, "recenterNavigation");
                    if (realRoute_) {
                        QObject *banner =
                            root_->findChild<QObject *>(QStringLiteral("navigationBanner"));
                        QObject *map = root_->findChild<QObject *>(QStringLiteral("routingMap"));
                        if (!banner || !banner->property("visible").toBool() || !map ||
                            !navigation_->active()) {
                            fail(QStringLiteral("Real-route navigation UI did not become active"));
                            return;
                        }
                        qInfo().noquote() << "real_route_visual_state"
                                          << "source=" << navigation_->sourceLabel()
                                          << "maneuver=" << navigation_->currentManeuverIndex()
                                          << "map_bearing=" << map->property("bearing").toDouble()
                                          << "puck_bearing=" << navigation_->bearing();
                    }
                    capture(realRoute_ ? QStringLiteral("real-route-navigation-1366x768")
                                       : QStringLiteral("vector-navigation-recenter-1366x768"),
                            [this]() {
                                if (realRoute_)
                                    captureRealReroute();
                                else
                                    continueVector1920();
                            });
                });
            });
        });
    }

    void captureRealReroute()
    {
        reroutePending_ = true;
        QObject::connect(
            routing_, &qtmaps::routing::RoutingController::rerouteSucceeded, this, [this]() {
                if (!reroutePending_)
                    return;
                reroutePending_ = false;
                if (navigation_->sourceLabel() != QLatin1String("Valhalla local") ||
                    !navigation_->running()) {
                    fail(QStringLiteral("Real Valhalla reroute did not resume replay"));
                    return;
                }
                navigation_->advanceBySeconds(30.0);
                QMetaObject::invokeMethod(root_, "recenterNavigation");
                capture(QStringLiteral("real-route-rerouted-1366x768"), [this]() {
                    navigation_->advanceBySeconds(routing_->route().durationSeconds);
                    QObject *banner =
                        root_->findChild<QObject *>(QStringLiteral("navigationBanner"));
                    if (!navigation_->arrived() || !banner ||
                        !banner->property("arrived").toBool()) {
                        fail(QStringLiteral("Real-route arrival banner did not appear"));
                        return;
                    }
                    capture(QStringLiteral("real-route-arrival-1366x768"),
                            [this]() { continueVector1920(); });
                });
            });
        navigation_->simulateDeviation();
        QTimer::singleShot(10000, this, [this]() {
            if (reroutePending_)
                fail(QStringLiteral("Timed out waiting for real Valhalla reroute"));
        });
    }

    void continueVector1920()
    {
        resize(QSize(1920, 1080));
        capture(QStringLiteral("vector-route-1920x1080"), [this]() {
            mapReadyAttempts_ = 0;
            mapSource_->activateRaster();
            waitForRaster();
        });
    }

    void waitForRaster()
    {
        if (mapSource_->layerMode() == QLatin1String("raster")) {
            mapReadyAttempts_ = 0;
            waitForMap([this](QObject *map) { captureRaster(map); });
            return;
        }
        if (mapSource_->layerMode() == QLatin1String("error") || ++mapReadyAttempts_ > 100) {
            fail(QStringLiteral("Timed out switching to the validated raster package"));
            return;
        }
        QTimer::singleShot(50, this, [this]() { waitForRaster(); });
    }

    void captureRaster(QObject *map)
    {
        navigation_->stop();
        resize(QSize(900, 580));
        QMetaObject::invokeMethod(root_, "fitRouteWithPanelPadding");
        capture(QStringLiteral("raster-route-900x580"), [this, map]() {
            resize(QSize(1366, 768));
            setCamera(map, QGeoCoordinate(21.0245, 105.8382), 15.0, 0.0);
            capture(QStringLiteral("raster-pan-zoom-1366x768"), [this, map]() {
                setCamera(map, QGeoCoordinate(21.0245, 105.8382), 15.0, 42.0);
                capture(QStringLiteral("raster-rotation-1366x768"), [this]() {
                    QMetaObject::invokeMethod(root_, "fitRouteWithPanelPadding");
                    capture(QStringLiteral("raster-route-fit-1366x768"), [this]() {
                        navigation_->start();
                        navigation_->advanceBySeconds(75.0);
                        QMetaObject::invokeMethod(root_, "recenterNavigation");
                        capture(QStringLiteral("raster-navigation-recenter-1366x768"), [this]() {
                            resize(QSize(1920, 1080));
                            capture(QStringLiteral("raster-route-1920x1080"), [this]() {
                                mapReadyAttempts_ = 0;
                                orthographySwitchTimer_.start();
                                mapSource_->activateOrthography();
                                waitForOrthography();
                            });
                        });
                    });
                });
            });
        });
    }

    void waitForOrthography()
    {
        if (mapSource_->layerMode() == QLatin1String("orthography")) {
            qInfo().noquote() << QStringLiteral("visual_review_orthography_mode_ms=%1")
                                     .arg(orthographySwitchTimer_.elapsed());
            mapReadyAttempts_ = 0;
            waitForMap([this](QObject *map) {
                qInfo().noquote() << QStringLiteral("visual_review_orthography_settled_ms=%1")
                                         .arg(orthographySwitchTimer_.elapsed());
                captureOrthography(map);
            });
            return;
        }
        if (mapSource_->layerMode() == QLatin1String("error") || ++mapReadyAttempts_ > 100) {
            fail(QStringLiteral("Timed out switching to the validated orthography package"));
            return;
        }
        QTimer::singleShot(50, this, [this]() { waitForOrthography(); });
    }

    void captureOrthography(QObject *map)
    {
        resize(QSize(900, 580));
        QMetaObject::invokeMethod(root_, "fitRouteWithPanelPadding");
        capture(QStringLiteral("orthography-route-900x580"), [this, map]() {
            resize(QSize(1366, 768));
            setCamera(map, QGeoCoordinate(21.0245, 105.8382), 15.0, 0.0);
            capture(QStringLiteral("orthography-route-1366x768"), [this, map]() {
                resize(QSize(1920, 1080));
                capture(QStringLiteral("orthography-route-1920x1080"), [this]() {
                    qInfo() << "visual_review_result=captured";
                    if (realRoute_) {
                        QObject::connect(routing_,
                                         &qtmaps::routing::RoutingController::backendStopped, this,
                                         []() { QCoreApplication::exit(0); });
                        routing_->stopBackend();
                    } else {
                        QCoreApplication::exit(0);
                    }
                });
            });
        });
    }

    void fail(const QString &message)
    {
        qCritical().noquote() << message;
        QCoreApplication::exit(1);
    }

    QQuickWindow *window_ = nullptr;
    QObject *root_ = nullptr;
    qtmaps::map::MapSourceController *mapSource_ = nullptr;
    qtmaps::routing::RoutingController *routing_ = nullptr;
    qtmaps::routing::RouteNavigationController *navigation_ = nullptr;
    QString outputDirectory_;
    int settleMilliseconds_ = 500;
    int mapReadyAttempts_ = 0;
    bool realRoute_ = false;
    bool reroutePending_ = false;
    QElapsedTimer orthographySwitchTimer_;
};

} // namespace

int main(int argc, char *argv[])
{
    QGuiApplication application(argc, argv);
    application.setQuitOnLastWindowClosed(false);
    QCoreApplication::setApplicationName(QStringLiteral("QtMaps visual review"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Local-only QtMaps GPU visual-review capture"));
    parser.addHelpOption();
    parser.addOption({QStringLiteral("map-package"), QStringLiteral("Validated vector package"),
                      QStringLiteral("path"), QStringLiteral("data/packages/current")});
    parser.addOption({QStringLiteral("raster-package"), QStringLiteral("Validated raster package"),
                      QStringLiteral("path"), QStringLiteral("data/raster-packages/current")});
    parser.addOption({QStringLiteral("search-package"), QStringLiteral("Validated search package"),
                      QStringLiteral("path"), QStringLiteral("data/search-packages/current")});
    parser.addOption({QStringLiteral("orthography-package"),
                      QStringLiteral("Validated orthography package"), QStringLiteral("path"),
                      QStringLiteral("data/orthography-packages/current")});
    parser.addOption({QStringLiteral("output"), QStringLiteral("Empty PNG output directory"),
                      QStringLiteral("path")});
    parser.addOption({QStringLiteral("settle-ms"),
                      QStringLiteral("Render settle interval before each capture"),
                      QStringLiteral("milliseconds"), QStringLiteral("2500")});
    parser.addOption({QStringLiteral("real-route-service"),
                      QStringLiteral("Native Valhalla executable for local real-route review"),
                      QStringLiteral("path")});
    parser.addOption({QStringLiteral("real-route-config"),
                      QStringLiteral("Local Valhalla config selecting the approved graph"),
                      QStringLiteral("path")});
    parser.addOption({QStringLiteral("real-route-port"),
                      QStringLiteral("Matching loopback Valhalla port"), QStringLiteral("port"),
                      QStringLiteral("18012")});
    parser.process(application);

    const QString outputDirectory = parser.value(QStringLiteral("output"));
    const bool realRoute = parser.isSet(QStringLiteral("real-route-service")) &&
                           parser.isSet(QStringLiteral("real-route-config"));
    if (parser.isSet(QStringLiteral("real-route-service")) !=
        parser.isSet(QStringLiteral("real-route-config"))) {
        qCritical() << "Real-route review needs both service and config";
        return 2;
    }
    bool settleOk = false;
    const int settleMilliseconds = parser.value(QStringLiteral("settle-ms")).toInt(&settleOk);
    if (outputDirectory.isEmpty() || !settleOk || settleMilliseconds < 250 ||
        settleMilliseconds > 5000) {
        qCritical() << "--output is required and --settle-ms must be between 250 and 5000";
        return 2;
    }

    qtmaps::map::MbTilesTileSource vectorTileSource;
    qtmaps::map::DirectoryTileSource diagnosticRasterSource;
    qtmaps::map::MapSourceController mapSource(&vectorTileSource, &diagnosticRasterSource);
    mapSource.setRasterPackagePath(parser.value(QStringLiteral("raster-package")));
    mapSource.setOrthographyPackagePath(parser.value(QStringLiteral("orthography-package")));
    if (!mapSource.start(parser.value(QStringLiteral("map-package")), QString())) {
        qCritical().noquote() << mapSource.fallbackReason();
        return 3;
    }

    qtmaps::routing::RoutingController routing;
    qtmaps::search::PlaceSearchController placeSearch(
        parser.value(QStringLiteral("search-package")));
    qtmaps::routing::RouteNavigationController navigation;
    qtmaps::core::ApplicationShutdownCoordinator shutdown(&routing);
    qtmaps::perf::PerformanceMonitor performance;
    qtmaps::map::BoundedCameraController boundedCamera;
    qtmaps::benchmark::BenchmarkScenarioController benchmark(&performance, &routing, &navigation,
                                                             0);
    QString benchmarkError;
    if (!benchmark.configure(QString(), 1, 0, true, &benchmarkError)) {
        qCritical().noquote() << benchmarkError;
        return 4;
    }
    QObject::connect(&routing, &qtmaps::routing::RoutingController::routeChanged, &navigation,
                     [&routing, &navigation]() {
                         if (routing.routeAvailable()) {
                             navigation.setRoute(routing.route(), routing.sourceLabel());
                         } else {
                             navigation.clearRoute();
                         }
                     });
    if (realRoute) {
        QObject::connect(&navigation,
                         &qtmaps::routing::RouteNavigationController::deviationDetected, &routing,
                         &qtmaps::routing::RoutingController::requestReroute);
        QObject::connect(&routing, &qtmaps::routing::RoutingController::rerouteSucceeded,
                         &navigation, &qtmaps::routing::RouteNavigationController::start);
    }

    QQmlApplicationEngine engine;
    qtmaps::core::AppPreferences appPreferences(&engine);
    qtmaps::core::PackageReadinessController packageReadiness(
        parser.value(QStringLiteral("map-package")), parser.value(QStringLiteral("raster-package")),
        parser.value(QStringLiteral("search-package")),
        parser.value(QStringLiteral("orthography-package")));
    engine.rootContext()->setContextProperty(QStringLiteral("performanceMonitor"), &performance);
    engine.rootContext()->setContextProperty(QStringLiteral("appPreferences"), &appPreferences);
    engine.rootContext()->setContextProperty(QStringLiteral("packageReadiness"), &packageReadiness);
    engine.rootContext()->setContextProperty(QStringLiteral("boundedCameraController"),
                                             &boundedCamera);
    engine.rootContext()->setContextProperty(QStringLiteral("routingController"), &routing);
    engine.rootContext()->setContextProperty(QStringLiteral("placeSearchController"), &placeSearch);
    engine.rootContext()->setContextProperty(QStringLiteral("mapSourceController"), &mapSource);
    engine.rootContext()->setContextProperty(QStringLiteral("routeNavigationController"),
                                             &navigation);
    engine.rootContext()->setContextProperty(QStringLiteral("shutdownCoordinator"), &shutdown);
    engine.rootContext()->setContextProperty(QStringLiteral("benchmarkScenarioController"),
                                             &benchmark);
    engine.rootContext()->setContextProperty(QStringLiteral("routingFixtureOnly"), !realRoute);
    engine.rootContext()->setContextProperty(QStringLiteral("instrumentationEnabled"), false);
    engine.rootContext()->setContextProperty(QStringLiteral("vectorStyleUrl"),
                                             mapSource.activeStyleUrl());
    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        return 5;
    }

    QQuickWindow *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    if (!window) {
        return 5;
    }
    benchmark.attachWindow(window);
    if (!realRoute && !routing.routeAvailable()) {
        routing.calculateFixtureRoute();
    }

    VisualReviewController review(window, engine.rootObjects().constFirst(), &mapSource, &routing,
                                  &navigation, QDir::cleanPath(outputDirectory), settleMilliseconds,
                                  realRoute, &application);
    bool reviewStarted = false;
    if (realRoute) {
        QObject::connect(&routing, &qtmaps::routing::RoutingController::routeChanged, &review,
                         [&routing, &review, &reviewStarted]() {
                             if (!reviewStarted && routing.routeAvailable() &&
                                 routing.sourceLabel() == QLatin1String("Valhalla local")) {
                                 reviewStarted = true;
                                 review.start();
                             }
                         });
        routing.startBackend(
            parser.value(QStringLiteral("real-route-service")),
            parser.value(QStringLiteral("real-route-config")),
            static_cast<quint16>(parser.value(QStringLiteral("real-route-port")).toUShort()));
    } else {
        QTimer::singleShot(0, &review, [&review]() { review.start(); });
    }
    return application.exec();
}
