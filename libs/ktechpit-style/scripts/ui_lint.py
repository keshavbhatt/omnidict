#!/usr/bin/env python3
"""Lint for UI code built on ktechpit-style.

  scripts/ui_lint.py <dir or file>...

Fails on:
  - spacing written as a raw number: setSpacing(6), addSpacing(12), setContentsMargins(8, ...).
    Use the tokens (gap::, pad::, size::) or scaled(px) so the layout follows the text size.
    0 and 1 are allowed.
  - a QDialogButtonBox, whose button order follows the platform: use the sheet's foot.
  - a dialog window: a class derived from QDialog, a QDialog made in place, QMessageBox,
    QInputDialog, QProgressDialog, QErrorMessage, QWizard, QColorDialog or QFontDialog. Questions,
    forms and messages go in a sheet inside the window. The system's own dialogs for opening and
    saving files and for printing are the exception: QFileDialog, QPrintDialog,
    QPrintPreviewDialog and QPageSetupDialog pass, and so do classes derived from them.
    A line that ends in "// ui_lint: dialog allowed: <why>" passes too.

  scripts/ui_lint.py --self-test   checks the dialog rule against its own samples.
  - an em dash or en dash anywhere.
"""
import pathlib
import re
import sys

CALL = re.compile(
    r"\b(setSpacing|addSpacing|setContentsMargins|setHorizontalSpacing|setVerticalSpacing|"
    r"setFixedHeight|setFixedWidth|setMinimumHeight|setMinimumWidth)\s*\(")
NUMBER = re.compile(r"(?<![\w.])(\d+)(?![\w.])")
SOURCES = {".cpp", ".h", ".hpp"}
TEXTS = SOURCES | {".md", ".txt", ".cmake", ".py", ".sh", ".svg"}
DASHES = ("\u2014", "\u2013")
SYSTEM_DIALOGS = ("QFileDialog", "QPrintDialog", "QPrintPreviewDialog", "QPageSetupDialog")
WINDOW_DIALOGS = ("QMessageBox", "QInputDialog", "QProgressDialog", "QErrorMessage", "QWizard", "QColorDialog",
                  "QFontDialog")
DIALOG_WORD = re.compile(r"\b(" + "|".join(WINDOW_DIALOGS) + r")\b")
# QDialog itself, but not the result codes that the system dialogs return.
PLAIN_DIALOG = re.compile(r"\bQDialog\b(?!\s*::\s*(Accepted|Rejected|DialogCode)\b)")
DERIVED = re.compile(r"\b(?:class|struct)\s+(\w+)[^;{]*?:\s*(?:public|protected|private)?\s*(Q\w*Dialog|QMessageBox|QWizard)\b")
ALLOWED = "ui_lint: dialog allowed:"
SHEET = "put it in a sheet inside the window; only file and print dialogs are the system's own"


def code_of(line):
    """The line without a trailing // comment (good enough: UI code has no // inside strings here)."""
    cut = line.find("//")
    return line if cut < 0 else line[:cut]


def dialog_faults(text, where):
    faults = []
    for number, line in enumerate(text.splitlines(), 1):
        if ALLOWED in line:
            continue
        code = code_of(line)
        derived = DERIVED.search(code)
        if derived:
            if derived.group(2) not in SYSTEM_DIALOGS:
                faults.append(f"{where}:{number}: {derived.group(1)} is a {derived.group(2)}: {SHEET}")
            continue
        word = DIALOG_WORD.search(code)
        if word:
            faults.append(f"{where}:{number}: {word.group(1)}: {SHEET}")
        elif PLAIN_DIALOG.search(code):
            faults.append(f"{where}:{number}: QDialog: {SHEET}")
    return faults


SAMPLES = (
    (1, "class ExportDialog : public QDialog"),
    (1, "class Ask final : public QMessageBox {"),
    (1, "class Steps : public QWizard"),
    (1, 'QMessageBox::warning(this, tr("Oops"), text);'),
    (1, "#include <QMessageBox>"),
    (1, "#include <QDialog>"),
    (1, "auto* box = new QDialog(this);"),
    (1, "QDialog box(this);"),
    (1, 'const QString name = QInputDialog::getText(this, title, label);'),
    (1, "QProgressDialog progress(text, cancel, 0, total, this);"),
    (1, "const QColor picked = QColorDialog::getColor(colour, this);"),
    (0, "#include <QFileDialog>"),
    (0, 'const QString path = QFileDialog::getOpenFileName(this, tr("Open"));'),
    (0, "QPrintDialog dialog(&printer, this);"),
    (0, "if (dialog.exec() == QDialog::Accepted) {"),
    (0, "class SaveAs : public QFileDialog"),
    (0, "QPrintPreviewDialog preview(&printer, this);"),
    (0, "QPageSetupDialog setup(&printer, this);"),
    (0, "// QMessageBox is not used here: the question is a sheet"),
    (0, "QColorDialog::getColor(colour, this); // ui_lint: dialog allowed: the desktop's colour picker"),
    (0, "class Sheet : public QFrame"),
    (0, "auto* buttons = new QDialogButtonRow(this);"),
)


def self_test():
    wrong = 0
    for expected, sample in SAMPLES:
        found = len(dialog_faults(sample, "sample"))
        if found != expected:
            wrong += 1
            print(f"expected {expected} faults, found {found}: {sample}")
    print(f"{len(SAMPLES)} samples checked, {wrong} wrong")
    return 1 if wrong else 0


def arguments(text, start):
    depth = 1
    i = start
    while i < len(text) and depth:
        if text[i] == "(":
            depth += 1
        elif text[i] == ")":
            depth -= 1
        i += 1
    return text[start:i - 1]


def without_calls(args):
    """Drops what is inside scaled(...) and other calls: only bare numbers count."""
    out = []
    depth = 0
    for ch in args:
        if ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
        elif depth == 0:
            out.append(ch)
    return "".join(out)


def lint(path):
    faults = []
    text = path.read_text(encoding="utf-8", errors="replace")
    for number, line in enumerate(text.splitlines(), 1):
        if any(dash in line for dash in DASHES):
            faults.append(f"{path}:{number}: an em dash or en dash")
    if path.suffix not in SOURCES:
        return faults
    for match in CALL.finditer(text):
        line = text.count("\n", 0, match.start()) + 1
        bare = without_calls(arguments(text, match.end()))
        raw = [n for n in NUMBER.findall(bare) if int(n) > 1]
        if raw:
            faults.append(f"{path}:{line}: {match.group(1)} with a raw {', '.join(raw)}: use a token or scaled()")
    for number, line in enumerate(text.splitlines(), 1):
        if "QDialogButtonBox" in line:
            faults.append(f"{path}:{number}: QDialogButtonBox: use the sheet's foot (Cancel, then the main button)")
    faults += dialog_faults(text, path)
    return faults


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    if argv[1] == "--self-test":
        return self_test()
    faults = []
    count = 0
    for root in argv[1:]:
        root = pathlib.Path(root)
        files = [root] if root.is_file() else sorted(p for p in root.rglob("*") if p.is_file())
        for path in files:
            if path.suffix in TEXTS and path.name != "ui_lint.py":
                count += 1
                faults += lint(path)
    for fault in faults:
        print(fault)
    print(f"{count} files checked, {len(faults)} faults")
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
