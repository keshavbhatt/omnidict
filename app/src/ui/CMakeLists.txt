# ui: widgets. Built in code (no .ui files); nothing links to this except app.

qt_add_library(omnidict_ui STATIC
    about_sheet.cpp
    about_sheet.h
    account_sheet.cpp
    account_sheet.h
    available_page.cpp
    available_page.h
    diagnostics.cpp
    diagnostics.h
    dictionaries_sheet.cpp
    dictionaries_sheet.h
    download_pace.cpp
    download_pace.h
    entry_pane.cpp
    entry_pane.h
    entry_view.cpp
    entry_view.h
    first_run_panel.cpp
    first_run_panel.h
    free_limit.cpp
    free_limit.h
    installed_page.cpp
    installed_page.h
    key_recorder.cpp
    key_recorder.h
    logging.cpp
    logging.h
    main_bar.cpp
    main_bar.h
    main_window.cpp
    main_window.h
    main_window_sheets.cpp
    pro_notice.cpp
    pro_notice.h
    pro_prompt.cpp
    pro_prompt.h
    quick_lookup.cpp
    quick_lookup.h
    quick_lookup_key.cpp
    quick_lookup_key.h
    report_sheet.cpp
    report_sheet.h
    results_delegate.cpp
    results_delegate.h
    settings_sheet.cpp
    settings_sheet.h
    scroll_body.h
    sheets.cpp
    sheets.h
    shortcut_list.cpp
    shortcut_list.h
    state_pane.cpp
    state_pane.h
    theme.cpp
    theme.h
    tray.cpp
    tray.h
    what_pro_adds_sheet.cpp
    what_pro_adds_sheet.h
    whats_new_sheet.cpp
    whats_new_sheet.h
)
omnidict_set_warnings(omnidict_ui)

target_include_directories(omnidict_ui PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(omnidict_ui
    PUBLIC
        omnidict_models
        omnidict_services
        Qt6::Svg
        Qt6::Widgets
        ktechpit_apps
        ktechpit_style
)

# The app icon.
set(OMNIDICT_ICON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../resources/icons")
qt_add_resources(omnidict_ui "icons"
    PREFIX "/icons"
    BASE "${OMNIDICT_ICON_DIR}"
    FILES
        "${OMNIDICT_ICON_DIR}/hicolor/16x16/apps/com.ktechpit.omnidict.png"
        "${OMNIDICT_ICON_DIR}/hicolor/24x24/apps/com.ktechpit.omnidict.png"
        "${OMNIDICT_ICON_DIR}/hicolor/32x32/apps/com.ktechpit.omnidict.png"
        "${OMNIDICT_ICON_DIR}/hicolor/48x48/apps/com.ktechpit.omnidict.png"
        "${OMNIDICT_ICON_DIR}/hicolor/64x64/apps/com.ktechpit.omnidict.png"
        "${OMNIDICT_ICON_DIR}/hicolor/128x128/apps/com.ktechpit.omnidict.png"
        "${OMNIDICT_ICON_DIR}/hicolor/256x256/apps/com.ktechpit.omnidict.png"
        "${OMNIDICT_ICON_DIR}/hicolor/scalable/apps/com.ktechpit.omnidict.svg"
)

# Glyphs beside ktechpit-style's own (Lucide), found under the same names as its icons. The
# module tints `currentColor`; the two favourite stars carry their own colour.
file(GLOB OMNIDICT_UI_ICONS CONFIGURE_DEPENDS "${OMNIDICT_ICON_DIR}/ui/*.svg")
qt_add_resources(omnidict_ui "glyphs"
    PREFIX "/tk/icons"
    BASE "${OMNIDICT_ICON_DIR}/ui"
    FILES ${OMNIDICT_UI_ICONS}
)

# The changelog feeds the What's new sheet (:/text/CHANGELOG.md).
get_filename_component(OMNIDICT_REPO_DIR "${PROJECT_SOURCE_DIR}/.." ABSOLUTE)
qt_add_resources(omnidict_ui "text"
    PREFIX "/text"
    BASE "${OMNIDICT_REPO_DIR}"
    FILES "${OMNIDICT_REPO_DIR}/CHANGELOG.md"
)
