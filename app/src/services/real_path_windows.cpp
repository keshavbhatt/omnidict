#include "services/real_path.h"

#include <QDir>
#include <qt_windows.h>

#include <memory>
#include <string>
#include <type_traits>

using namespace Qt::StringLiterals;

namespace omnidict::services {

namespace {

struct HandleCloser
{
    void operator()(void* handle) const { CloseHandle(handle); }
};
using FileHandle = std::unique_ptr<std::remove_pointer_t<HANDLE>, HandleCloser>;

} // namespace

QString realPath(const QString& path)
{
    const std::wstring native = QDir::toNativeSeparators(path).toStdWString();
    // Backup semantics: a directory can be opened too.
    HANDLE opened = CreateFileW(native.c_str(), FILE_READ_ATTRIBUTES,
                                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (opened == INVALID_HANDLE_VALUE) {
        return path;
    }
    const FileHandle handle(opened);
    const DWORD size = GetFinalPathNameByHandleW(handle.get(), nullptr, 0, FILE_NAME_NORMALIZED);
    if (size == 0) {
        return path;
    }
    std::wstring found(size, L'\0');
    const DWORD length = GetFinalPathNameByHandleW(handle.get(), found.data(), size, FILE_NAME_NORMALIZED);
    if (length == 0 || length >= size) {
        return path;
    }
    QString real = QString::fromWCharArray(found.c_str(), static_cast<qsizetype>(length));
    if (real.startsWith(uR"(\\?\UNC\)"_s)) {
        real.replace(0, 8, uR"(\\)"_s);
    } else if (real.startsWith(uR"(\\?\)"_s)) {
        real.remove(0, 4);
    }
    return QDir::fromNativeSeparators(real);
}

} // namespace omnidict::services
