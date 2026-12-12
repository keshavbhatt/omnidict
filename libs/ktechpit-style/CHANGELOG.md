# Changelog

## 0.2.0 (unreleased)

- Enter presses the button that has the focus on a sheet, instead of the main one.
- The icon of a status line stays on the middle of its first line where the desktop's font has low
  lines, as on Windows.
- A sheet grows to what its content needs, so nothing at its right side is cut off in a wide font,
  and comes closer to the sides of a narrow window when its buttons need the room.
- In a narrow window the list at the side of Settings takes only what its names need.
- An app can give the fill of its main buttons itself, for a colour the mood would change, such as
  a red that turns coral in Stage.
- A choice in a drop-down list can carry the Pro mark.
- About, the rail, the mark beside a toolbar and an icon tile can show the app's own icon as it is,
  for an app whose icon is a full picture.
- The keyboard shortcuts sheet is as tall as its list: no empty stretch under it, and no scroll
  bar with nothing to scroll.
- On a chosen segment the Pro mark is drawn like the label beside it; in dark it nearly vanished on the lifted piece.
- In dark, the chosen segment stands clear of its track on every surface, in a sheet too; it was close to the track and to a segment under the pointer.
- A note can show work under way, such as a download, as a progress line in place of its
  words, with its button beside it.
- A list row whose words change often, such as a download's progress, keeps its place: the
  rows under it no longer jump.
- A note that loses its Dismiss button sits as it did before it had one.
- A person icon, for an Account entry in a menu.
- A note can carry a Dismiss button, for a line shown once, such as news at the top of a page.
- A tooltip's words take the app's theme, so they stay readable when the app is light and the
  desktop dark, or the other way round.
- A link inside text is underlined, so it stands out from small or grey words around it.
- A number box is the same height as a text field beside it, so forms line up and need less
  room.
- A sheet can bring a message that just appeared under its fields into view, so a warning shown
  after pressing its button is seen even when the sheet scrolls.
- Links inside text take the new colour when the theme changes, so they stay easy to read
  after switching from dark to light or back.
- On Wayland, a drop-down list with no room under its field opens right above it, and a menu
  near the bottom of the screen right above its point, instead of a shadow's height away.
- A More apps sheet: every app from Ktechpit with its own icon, its line, and Get or
  Installed, with a search and Refresh. Only the list scrolls, never the sheet around it.
- About shows the other apps with their own icons and can link to the whole list with See all
  apps.
- A list row can show a picture of its own in place of an icon tile, such as an app's icon.
- A menu with a Pro mark is wide enough for it: the mark no longer touches the menu's edge.
- A separator in a drop-down list is a thin line, as in menus, instead of an empty row.
- The box shown when files cannot be dropped is a soft step again, not a dark block.
- Links inside note boxes are deep enough to read on every note colour, for every app colour.
- On Wayland a drop-down's list opens right under its field again, instead of a little to the
  right and below it.
- The list of pages in Settings stands apart from the sheet in the light theme too, on the
  page's grey, instead of blending into the white sheet.
- A question that stands in for a sheet and is closed in any way gives the sheet back, with
  the focus on the control that asked. A menu opened at the edge of a screen stays on that
  screen.
- A progress line puts its count under the words when both do not fit on one line, instead of
  squeezing the words into a narrow column.
- Files held over a window wash the whole of it, with the page faintly under the box, instead
  of a box that left the window's edge bare.
- A number box looks like a text field, with small up and down arrows at its end.
- A choice too long for its box ends in "..." with the whole of it in the tooltip, instead of
  running under the arrow.
- A toolbar keeps hidden what the app hid: folding and unfolding for the window's width no
  longer shows it again, it does not count toward the bar's narrowest width, and a More
  button never opens an empty menu.
- A split button: the usual action at a click, and beside it an arrow with a menu of other
  ways to do the same thing, such as "Copy text with times".
- A list of details: names and their values, one pair to a line, for the facts about one
  thing.
- A Keyboard shortcuts sheet with a search, the same in every app.
- What's new can show a version as its changelog writes it: the opening line, then each
  group of changes as a plain list.
- About can carry a line under the app's name, who made it, and a Legal notices link.
- A search field in a sheet's title row has the focus when the sheet opens.
- A menu can open under its button with their right edges in line, for a menu button at the
  end of a bar.
- A note and a paragraph can hold a bold lead and links the app writes, and keep them when
  the text size or the theme changes.
- A status line can carry an icon of its own, such as a folder beside where files are saved.
- A pane in the panel colour, for the side of a split view, with hairlines on the edges
  asked for, and the padding inside a pane.
- A sheet opened just as another closes no longer crashes, and a sheet removed while it is
  open no longer leaves the window dimmed.
- A question asked from inside a sheet, such as "Add a second customer of that name?", takes
  the sheet's place, and Cancel brings the sheet back with what was typed in it.
- A sheet widens to fit long button names in its foot instead of cutting them.
- Settings can be given taller pages, for an app whose tallest page needs the room.
- A list row can sit flush, its words in line with the section around it, for rows that only
  show something.
- The field check names a number box once, not again for the text inside it.
- Icon tiles, and the app's mark with its name for an app whose toolbar carries it in place
  of a rail.

- Scroll bars reach the edge of the window, so with the window maximized the pointer pushed
  against the edge of the screen lands on them and can drag them.
- Size of text and controls: a setting of 100%, 110%, 125% or 150% that makes everything in
  the app larger, on top of the size set on the desktop. It applies at once, with no restart.
- A change of text size, from the desktop or from the app, now reaches windows that are
  already open: spacing, margins and the sizes of every part follow straight away.
- Menus, tooltips, list popups and toasts float on a soft shadow. On desktops that cannot
  show it they keep a plain edge.
- Settings, What's new, About and Report a problem are ready-made sheets that look and read
  the same in every app. Settings has a search, and an Appearance page with the theme and
  the size of text and controls.
- Dropping files: while files are held over a window it says what letting go will do, or
  that it cannot take them.
- Long or slow work can show that it is still alive, how fast it is going, and how long it
  will take in plain words such as "about 6 hours".
- Questions, forms and messages always open inside the window. Only opening and saving files
  and printing use the system's own dialogs; a check reports any other dialog window.
- Fixed: a short settings page or sheet no longer shows a scroll bar; the line beside a
  sheet's buttons sits level with them; a sheet taller than its window scrolls instead of
  squeezing its rows.

## 0.1.0 (unreleased)

First version: one shared look for Ktechpit's desktop apps.

- Two moods: Refined, calm and at home on the desktop, and Stage, the darker look for media
  apps with heavier titles and rounded buttons.
- Light and dark, following the desktop while the app runs.
- Each app brings one colour of its own; buttons, links, selection and the focus ring are
  worked out from it so text on them stays readable in both themes. Apps whose colour is red
  show errors in magenta, so an error never looks like the app's own colour.
- Text follows the size set on the desktop, and the whole layout grows with it. Body text is
  never smaller than 10 pt.
- The parts: buttons (main, quiet, flat, link, destructive, icon only, with a menu, busy),
  text fields with their label, help and error, drop-down lists, search, segmented choices,
  switches, tick boxes and radio buttons, list rows, tables, cards and number cards, badges
  and the Pro mark, progress ring and bar, empty states, status lines, paths and long names
  cut with the whole text in a tooltip, tabs, a side rail that folds to icons in a narrow
  window, a toolbar that folds into a More menu, sheets, menus, toasts with Undo, tooltips
  that show the key, and key caps.
- Every part shows where the keyboard is, and can be used with the keyboard alone.
- A gallery app that shows every part in every state, with switches for theme, mood, app
  colour and text size.
- Checks an app can run on its own screens: buttons that do nothing, icon buttons without a
  tooltip, fields without a name, text that is cut off, parts that overlap, and sheets
  without a Close button.
