#include "StartupOptions.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QStringList>

namespace qtmaps {
namespace app {

void registerStartupOptions(QCommandLineParser &parser)
{
    parser.setApplicationDescription(QStringLiteral("QtMaps Qt 5.15 diagnostic application"));
    QCommandLineOption resolveStartupOption(QStringLiteral("internal-resolve-startup"));
    resolveStartupOption.setFlags(QCommandLineOption::HiddenFromHelp);
    parser.addOption(resolveStartupOption);
    QCommandLineOption skipBundleOption(QStringLiteral("internal-skip-bundle"));
    skipBundleOption.setFlags(QCommandLineOption::HiddenFromHelp);
    parser.addOption(skipBundleOption);
    QCommandLineOption routingOnlyOption(QStringLiteral("internal-routing-only"));
    routingOnlyOption.setFlags(QCommandLineOption::HiddenFromHelp);
    parser.addOption(routingOnlyOption);
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption({QStringLiteral("mapboxgl-probe"),
                      QStringLiteral("Run the Mapbox GL local-resource probe")});
    parser.addOption({QStringLiteral("maplibre-probe"),
                      QStringLiteral("Run the MapLibre local-resource probe")});
    parser.addOption({QStringLiteral("vector-style-url"), QStringLiteral("Local vector style URL"),
                      QStringLiteral("url"), QStringLiteral("http://127.0.0.1:8766/style.json")});
    parser.addOption(
        {QStringLiteral("real-vector-data"),
         QStringLiteral("Label the vector probe as real OSM-derived data with attribution")});
    parser.addOption({QStringLiteral("unit03-local-map"),
                      QStringLiteral("Run the checksummed Unit 03 local map package")});
    parser.addOption({QStringLiteral("map-package"),
                      QStringLiteral("Unit 03 map package directory or current pointer"),
                      QStringLiteral("path"), QStringLiteral("data/packages/current")});
    parser.addOption(
        {QStringLiteral("raster-package"),
         QStringLiteral("Unit 07C offline raster package directory or current pointer"),
         QStringLiteral("path"), QStringLiteral("data/raster-packages/current")});
    parser.addOption(
        {QStringLiteral("orthography-package"),
         QStringLiteral("Unit 10 local orthography package directory or current pointer"),
         QStringLiteral("path"), QStringLiteral("data/orthography-packages/current")});
    parser.addOption({QStringLiteral("search-package"),
                      QStringLiteral("Unit 09 offline search package directory or current pointer"),
                      QStringLiteral("path"), QStringLiteral("data/search-packages/current")});
    parser.addOption({QStringLiteral("routing-activation-root"),
                      QStringLiteral("Unit 12 local routing graph activation directory"),
                      QStringLiteral("path"), QStringLiteral("data/routing-activation")});
    parser.addOption({QStringLiteral("bundle-activation-root"),
                      QStringLiteral("Unit 12 local map/search bundle activation directory"),
                      QStringLiteral("path"), QStringLiteral("data/package-activation")});
    parser.addOption(
        {QStringLiteral("install-local-bundle"),
         QStringLiteral("Validate and atomically activate an owner-provided local bundle"),
         QStringLiteral("path")});
    parser.addOption(
        {QStringLiteral("activate-routing-graph"),
         QStringLiteral("Validate and atomically activate a local routing graph contract"),
         QStringLiteral("path")});
    parser.addOption({QStringLiteral("rollback-local-bundle"),
                      QStringLiteral("Restore the previous validated map/search bundle")});
    parser.addOption({QStringLiteral("rollback-routing-graph"),
                      QStringLiteral("Restore the previous routing graph activation")});
    parser.addOption({QStringLiteral("diagnostic-raster-root"),
                      QStringLiteral("Local diagnostic raster fallback directory"),
                      QStringLiteral("path"), QStringLiteral("generated/diagnostic-tiles")});
    parser.addOption({QStringLiteral("force-vector-failure"),
                      QStringLiteral("Force Unit 03 diagnostic raster fallback")});
    parser.addOption({QStringLiteral("review-raster-toggle-cycles"),
                      QStringLiteral("Review-only raster/vector lifecycle probe"),
                      QStringLiteral("cycles")});
    parser.addOption({QStringLiteral("review-window-size"),
                      QStringLiteral("Review-only window size WIDTHxHEIGHT"),
                      QStringLiteral("size")});
    parser.addOption({QStringLiteral("navigation-benchmark"),
                      QStringLiteral("Run continuous simulated camera-follow navigation")});
    parser.addOption({QStringLiteral("routing-demo"),
                      QStringLiteral("Run the Unit 04 fixture-first routing UI")});
    parser.addOption(
        {QStringLiteral("routing-fixture-only"),
         QStringLiteral("Do not start Valhalla; keep the routing UI on its recorded fixture")});
    parser.addOption(
        {QStringLiteral("smoke-valhalla-route"),
         QStringLiteral(
             "Verify Valhalla readiness and serve one synthetic fixture route, then exit")});
    parser.addOption({QStringLiteral("valhalla-service"),
                      QStringLiteral("Native valhalla_service executable"), QStringLiteral("path"),
                      QStringLiteral("generated/unit-04/valhalla-venv/lib/python3.12/site-packages/"
                                     "valhalla/bin/valhalla_service")});
    parser.addOption({QStringLiteral("valhalla-config"),
                      QStringLiteral("Generated loopback-only Valhalla config"),
                      QStringLiteral("path"),
                      QStringLiteral("generated/unit-04/valhalla/valhalla.json")});
    parser.addOption({QStringLiteral("valhalla-port"),
                      QStringLiteral("Configured Valhalla loopback port"), QStringLiteral("port"),
                      QStringLiteral("18002")});
    parser.addOption(
        {QStringLiteral("blank-probe"), QStringLiteral("Run the blank-window performance probe")});
    parser.addOption({QStringLiteral("disable-instrumentation"),
                      QStringLiteral("Disable frame and process instrumentation")});
    parser.addOption({QStringLiteral("automated-pan-zoom"),
                      QStringLiteral("Run the deterministic raster pan/zoom sequence")});
    parser.addOption({QStringLiteral("benchmark-output"),
                      QStringLiteral("Record benchmark CSV to PATH"), QStringLiteral("path")});
    parser.addOption({QStringLiteral("benchmark"),
                      QStringLiteral("Run a Unit 06 benchmark scenario and exit"),
                      QStringLiteral("scenario")});
    parser.addOption({QStringList{QStringLiteral("benchmark-duration"), QStringLiteral("duration")},
                      QStringLiteral("Recorded duration after warm-up in seconds"),
                      QStringLiteral("seconds"), QStringLiteral("15")});
    parser.addOption({QStringLiteral("benchmark-warmup"),
                      QStringLiteral("Warm-up excluded from CSV and summaries in seconds"),
                      QStringLiteral("seconds"), QStringLiteral("3")});
    parser.addOption({QStringLiteral("benchmark-interval"),
                      QStringLiteral("Sampling interval in milliseconds"),
                      QStringLiteral("milliseconds"), QStringLiteral("500")});
    parser.addOption({QStringLiteral("benchmark-pss-interval"),
                      QStringLiteral("PSS smaps_rollup interval in milliseconds"),
                      QStringLiteral("milliseconds"), QStringLiteral("2000")});
    parser.addOption({QStringLiteral("exit-after"),
                      QStringLiteral("Exit after N seconds (useful for instrumentation-off runs)"),
                      QStringLiteral("seconds")});
    parser.addOption({QStringLiteral("scenario"), QStringLiteral("Benchmark scenario name"),
                      QStringLiteral("name"), QStringLiteral("diagnostic-raster")});
    parser.addOption({QStringLiteral("benchmark-run-id"),
                      QStringLiteral("Stable identifier for this benchmark run"),
                      QStringLiteral("id")});
    parser.addOption({QStringLiteral("network-mode"), QStringLiteral("Recorded network mode"),
                      QStringLiteral("mode"), QStringLiteral("localhost-offline-fixture")});
    parser.addOption({QStringLiteral("dataset-id"), QStringLiteral("Recorded dataset identifier"),
                      QStringLiteral("id"), QStringLiteral("unit01-diagnostic-v1")});
    parser.addOption({QStringLiteral("dataset-coverage"),
                      QStringLiteral("Recorded dataset coverage"), QStringLiteral("coverage"),
                      QStringLiteral("non-geographic Hanoi XYZ grid z10-z14")});
}

core::ActiveBundlePaths packagePathsFromOptions(const QCommandLineParser &parser,
                                                const core::ActiveBundlePaths &activeBundle,
                                                bool hasBundle, bool bundleValid,
                                                const QString &unavailablePackagePath)
{
    const auto packagePath = [&](const QString &option, const QString &resolved) {
        if (parser.isSet(option) || !hasBundle)
            return parser.value(option);
        // Do not fall back to an unrelated legacy package when activation is invalid.
        return bundleValid ? resolved : unavailablePackagePath;
    };
    return {packagePath(QStringLiteral("map-package"), activeBundle.vector),
            packagePath(QStringLiteral("raster-package"), activeBundle.raster),
            packagePath(QStringLiteral("search-package"), activeBundle.search),
            packagePath(QStringLiteral("orthography-package"), activeBundle.orthography)};
}

} // namespace app
} // namespace qtmaps
