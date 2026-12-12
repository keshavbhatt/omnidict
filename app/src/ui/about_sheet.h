#pragma once

#include "services/lookup_service.h"
#include "tk/ui/shared.h"

#include <QList>
#include <QUrl>

namespace omnidict::ui {

/// The donation page: About's Donate button, the main menu's Donate item and the metainfo's
/// donation link.
[[nodiscard]] QUrl donateUrl();

/// About (mocks/about.html): the version with its Copy button, the links, the ways to What's new,
/// Report a problem and Keyboard shortcuts, two of the developer's other apps, and at the foot
/// Credits and licences. The caller connects what the sheet asks for; Credits and licences is the
/// button with the object name "creditsButton".
[[nodiscard]] tk::ui::AboutSheet* makeAboutSheet(const QList<services::DictionaryInfo>& dictionaries,
                                                 QWidget* parent);

/// Credits and licences: where each installed dictionary comes from, with its licence (the
/// content licences ask for this), and the parts Omnidict is made with.
[[nodiscard]] tk::ui::Sheet* makeCreditsSheet(const QList<services::DictionaryInfo>& dictionaries,
                                              QWidget* parent);
/// One dictionary's credit as markup: attribution, licence and source, with their links. Pure, tested.
[[nodiscard]] QString creditHtml(const services::DictionaryInfo& dictionary);

/// Every app from Ktechpit, opened from `place` ("menu", "about").
[[nodiscard]] tk::ui::MoreAppsSheet* makeMoreAppsSheet(const QString& place, QWidget* parent);

} // namespace omnidict::ui
