#pragma once

class QCommandLineParser;

namespace qtmaps {
namespace app {

// Returns true when a short-lived CLI command handled this invocation.
bool runStartupCommand(const QCommandLineParser &parser, int *exitCode);

} // namespace app
} // namespace qtmaps
