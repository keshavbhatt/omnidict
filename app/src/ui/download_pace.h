#pragma once

#include "services/dictionary_manager.h"

#include <QElapsedTimer>
#include <QHash>
#include <QObject>

namespace omnidict::ui {

/// How fast each download runs, from what has arrived since it was first seen, for the words
/// beside its progress: "21 of 34 MB · 1.2 MB/s · about 10 seconds".
class DownloadPace : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(DownloadPace)

public:
    explicit DownloadPace(services::DictionaryManager& manager, QObject* parent = nullptr);
    ~DownloadPace() override = default;

    /// The amount, then the speed once it is known, then the time left when `withTime`.
    [[nodiscard]] QString words(const services::DownloadStatus& status, bool withTime) const;
    /// "about 10 seconds"; empty until the speed is known.
    [[nodiscard]] QString timeLeft(const services::DownloadStatus& status) const;

private:
    struct Sample
    {
        QElapsedTimer since;
        qint64 received = 0;
        double perSecond = 0.0; ///< 0 until there is enough to say
    };
    void note(const services::DownloadStatus& status);

    QHash<QString, Sample> m_samples;
};

} // namespace omnidict::ui
