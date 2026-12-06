#pragma once

#include <QStringList>

// Commands that need no display, for agents, scripts, and the bar widget.
// Each returns the process exit code: 0 on success, 1 on failure (with the
// reason on stderr), 2 on a usage error.
namespace Cli {

bool isCommand(const QString &name);
int run(const QString &command, QStringList arguments);
int usage(int code);

}
