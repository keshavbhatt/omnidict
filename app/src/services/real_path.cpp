#include "services/real_path.h"

namespace omnidict::services {

#ifndef Q_OS_WIN
QString realPath(const QString& path)
{
    return path;
}
#endif

} // namespace omnidict::services
