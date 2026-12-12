#pragma once

#include <QString>

namespace omnidict::services {

/// Where `path` really is, for a file manager. Windows keeps what a Microsoft Store app writes
/// under AppData in the package's own folder, and only the app itself sees it at the path it
/// used. `path` unchanged when it does not exist, and on every other system.
[[nodiscard]] QString realPath(const QString& path);

} // namespace omnidict::services
