#include "ui/download_pace.h"

#include "tk/ui/progress.h"
#include "ui/sheets.h"

using namespace Qt::StringLiterals;

namespace omnidict::ui {

namespace {
constexpr qint64 kSampleMs = 1000; // a new speed at most once a second, so the words stay readable
constexpr double kMsPerSecond = 1000.0;
constexpr double kOldWeight = 0.7; // smooths the speed over the last few seconds
} // namespace

DownloadPace::DownloadPace(services::DictionaryManager& manager, QObject* parent)
    : QObject(parent)
{
    connect(&manager, &services::DictionaryManager::downloadChanged, this, &DownloadPace::note);
}

void DownloadPace::note(const services::DownloadStatus& status)
{
    if (status.state != services::DownloadStatus::Downloading) {
        m_samples.remove(status.dictId);
        return;
    }
    Sample& sample = m_samples[status.dictId];
    if (!sample.since.isValid()) {
        sample.since.start();
        sample.received = status.received;
        return;
    }
    const qint64 elapsed = sample.since.elapsed();
    if (elapsed < kSampleMs) {
        return;
    }
    const double now =
        static_cast<double>(status.received - sample.received) * kMsPerSecond / static_cast<double>(elapsed);
    sample.perSecond =
        sample.perSecond <= 0.0 ? now : (kOldWeight * sample.perSecond) + ((1.0 - kOldWeight) * now);
    sample.received = status.received;
    sample.since.restart();
}

QString DownloadPace::words(const services::DownloadStatus& status, bool withTime) const
{
    QString words = amountText(status.received, status.total);
    const double perSecond = m_samples.value(status.dictId).perSecond;
    if (perSecond < 1.0) {
        return words;
    }
    const QString between = u" · "_s;
    words += between + tr("%1/s").arg(sizeText(static_cast<qint64>(perSecond)));
    if (const QString left = withTime ? timeLeft(status) : QString(); !left.isEmpty()) {
        words += between + left;
    }
    return words;
}

QString DownloadPace::timeLeft(const services::DownloadStatus& status) const
{
    const double perSecond = m_samples.value(status.dictId).perSecond;
    if (perSecond < 1.0 || status.total <= status.received) {
        return {};
    }
    const double seconds = static_cast<double>(status.total - status.received) / perSecond;
    return tk::ui::aboutDuration(static_cast<qint64>(seconds));
}

} // namespace omnidict::ui
