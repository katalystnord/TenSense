// Walkthrough: the real main window, driven as a user would drive it.
//
// A walkthrough test may only do what something on screen tells it to do
// (CLAUDE.md). Before every action these cases read the banner at the top
// of the window, check it asks for exactly that, and then act on a control
// found by its visible label or text, never by an internal name. File
// dialogs are Qt's own here (MainWindow::setNativeDialogs(false)), filled
// in the way a user types a path.
//
// The Phase 2 exit criterion: open a CSV and produce a report using only
// on-screen guidance (ROADMAP). Phase 3 adds the same for a bending test,
// on a real testXpert export whose header holds the specimen's size.

#include "gui/MainWindow.h"
#include "core/Preferences.h"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QStandardItemModel>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QScrollArea>
#include <QScrollBar>
#include <QRegularExpression>
#include <QSurfaceFormat>
#include <QTabWidget>
#include <QTableWidget>
#include <QImage>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QVTKOpenGLNativeWidget.h>

#include <vtkRenderWindow.h>
#include <vtkPlot.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <unistd.h>
#include <vector>

#ifndef TS_FIXTURES
#error "TS_FIXTURES must point at tests/fixtures"
#endif

namespace {

QString fixture(const char *rel) { return QString(TS_FIXTURES) + "/" + rel; }

QString banner(QWidget *w)
{
    // The banner is the first label in the window; found by being the one
    // that starts with "Next:" or "Analysed", as the user sees it.
    for (QLabel *l : w->findChildren<QLabel *>())
        if (l->isVisible() && (l->text().startsWith("Next:") || l->text().startsWith("Analysed")))
            return l->text();
    return {};
}

// The control a visible label names (QFormLayout sets the label's buddy).
template <class T>
T *labelled(QWidget *w, const QString &label)
{
    for (QLabel *l : w->findChildren<QLabel *>())
        if (l->isVisible() && l->text() == label && l->buddy())
            return qobject_cast<T *>(l->buddy());
    return nullptr;
}

QAction *menuItem(QMainWindow *w, const QString &menu, const QString &item)
{
    for (QAction *m : w->menuBar()->actions())
        if (m->text().remove('&') == menu && m->menu())
            for (QAction *a : m->menu()->actions())
                if (a->text().remove('&') == item)
                    return a;
    return nullptr;
}

QAbstractButton *button(QWidget *w, const QString &text)
{
    for (QAbstractButton *b : w->findChildren<QAbstractButton *>())
        if (b->isVisible() && b->text() == text)
            return b;
    return nullptr;
}

// Types a path into the file dialog that is about to open, and accepts it.
void answerFileDialog(const QString &path)
{
    auto attempt = std::make_shared<std::function<void(int)>>();
    *attempt = [path, attempt](int left) {
        auto *d = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
        if (!d) {
            if (left > 0)
                QTimer::singleShot(50, [attempt, left] { (*attempt)(left - 1); });
            return;
        }
        auto *name = d->findChild<QLineEdit *>(QStringLiteral("fileNameEdit"));
        if (name) {
            name->setText(path);
            QTest::keyClick(name, Qt::Key_Return);
        } else {
            d->selectFile(path);
            QMetaObject::invokeMethod(d, "accept");
        }
    };
    QTimer::singleShot(0, [attempt] { (*attempt)(60); });
}

// Acts on the dialog titled `title` that is about to open, as a person
// would: `act` reads and sets its controls, and says whether to press OK
// (true) or Cancel (false). `seen` is set once the dialog was found.
void answerDialog(const QString &title, std::function<bool(QDialog *)> act, bool *seen)
{
    auto attempt = std::make_shared<std::function<void(int)>>();
    *attempt = [title, act, seen, attempt](int left) {
        auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!d || d->windowTitle() != title) {
            if (left > 0)
                QTimer::singleShot(50, [attempt, left] { (*attempt)(left - 1); });
            return;
        }
        *seen = true;
        const bool ok = act(d);
        auto *box = d->findChild<QDialogButtonBox *>();
        if (box && box->button(ok ? QDialogButtonBox::Ok : QDialogButtonBox::Cancel))
            box->button(ok ? QDialogButtonBox::Ok : QDialogButtonBox::Cancel)->click();
        else
            ok ? d->accept() : d->reject();
    };
    QTimer::singleShot(0, [attempt] { (*attempt)(60); });
}

// Chooses the item of a combo box whose text is `text`, as a click would.
bool chooseItem(QComboBox *c, const QString &text)
{
    const int i = c ? c->findText(text) : -1;
    if (i < 0)
        return false;
    c->setCurrentIndex(i);
    return true;
}

bool itemEnabled(QComboBox *c, const QString &text)
{
    auto *m = c ? qobject_cast<QStandardItemModel *>(c->model()) : nullptr;
    const int i = c ? c->findText(text) : -1;
    return m && i >= 0 && m->item(i)->isEnabled();
}

// With TS_WALKTHROUGH_SHOTS=<dir>, the window as the user sees it at each
// step is saved there (for a person to look at, and for the manual). It is
// never compared: a screenshot proves nothing a test can name.
void shot(QWidget *w, const char *name)
{
    const QString dir = qEnvironmentVariable("TS_WALKTHROUGH_SHOTS");
    if (dir.isEmpty())
        return;
    QDir().mkpath(dir);
    QTest::qWait(100);
    w->grab().save(dir + "/" + name + ".png");
}

void type(QLineEdit *e, const QString &text)
{
    e->clear();
    QTest::keyClicks(e, text);
}

QString cell(QTableWidget *t, const QString &result, int column)
{
    for (int r = 0; r < t->rowCount(); ++r)
        if (t->item(r, 0) && t->item(r, 0)->text() == result)
            return t->item(r, column) ? t->item(r, column)->text() : QString();
    return "no row " + result;
}

QTableWidget *resultsTable(QWidget *w)
{
    for (QTableWidget *t : w->findChildren<QTableWidget *>())
        if (t->isVisible() && t->horizontalHeaderItem(0)
            && t->horizontalHeaderItem(0)->text() == "Result")
            return t;
    return nullptr;
}

// The input panel's content fits its visible width: nothing is cut off at
// the right edge (it cannot be scrolled to sideways). A real export's long
// names and the bending rows once made it wider than the panel.
QString panelOverflow(QWidget *w)
{
    for (QScrollArea *a : w->findChildren<QScrollArea *>()) {
        if (!a->isVisible() || !a->widget())
            continue;
        const int need = a->widget()->minimumSizeHint().width();
        const int have = a->viewport()->width();
        if (need > have)
            return QString("the input panel needs %1 px and shows %2 px").arg(need).arg(have);
    }
    return {};
}

QByteArray bytesOf(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

// The banner asks for the procedure first; picks the one whose name holds
// every one of `words`.
void chooseProcedure(QWidget *w, const QStringList &words)
{
    QVERIFY2(banner(w).contains("Choose the procedure"), qPrintable(banner(w)));
    auto *proc = labelled<QComboBox>(w, "Procedure");
    QVERIFY(proc);
    int found = -1;
    for (int i = 0; i < proc->count(); ++i) {
        bool all = true;
        for (const QString &word : words)
            all = all && proc->itemText(i).contains(word);
        if (all)
            found = i;
    }
    QVERIFY2(found >= 0, qPrintable("no procedure named " + words.join(", ") + " offered"));
    proc->setCurrentIndex(found);
}

// Follows the banner through ISO 6892-1 on the synthetic Ramberg-Osgood
// curve: a rectangular 15.708 mm x 5 mm specimen (S0 78.54 mm2, the
// fixture's), Le 50 mm.
void followToAnalysis(ts::gui::MainWindow &w)
{
    shot(&w, "1-start");
    chooseProcedure(&w, {"ISO 6892-1"});
    if (QTest::currentTestFailed())
        return;
    QVERIFY2(banner(&w).contains("File > Open data"), qPrintable(banner(&w)));
    QAbstractButton *open = button(&w, "Open data...");
    QVERIFY(open);
    answerFileDialog(fixture("synthetic/ro-continuous.csv"));
    QTest::mouseClick(open, Qt::LeftButton);

    // Columns and units come from the file; the banner moves on to the specimen.
    QVERIFY2(banner(&w).contains("width and thickness"), qPrintable(banner(&w)));
    shot(&w, "2-opened");
    auto *width = labelled<QLineEdit>(&w, "Width (mm)");
    auto *thickness = labelled<QLineEdit>(&w, "Thickness (mm)");
    QVERIFY(width && thickness);
    type(width, "15.708");
    QVERIFY2(banner(&w).contains("thickness"), qPrintable(banner(&w)));
    type(thickness, "5");

    QVERIFY2(banner(&w).contains("gauge length Le"), qPrintable(banner(&w)));
    auto *gauge = labelled<QLineEdit>(&w, "Gauge length Le (mm)");
    QVERIFY(gauge);
    type(gauge, "50");

    QVERIFY2(banner(&w).startsWith("Analysed"), qPrintable(banner(&w)));
    shot(&w, "3-analysed");
    QVERIFY2(panelOverflow(&w).isEmpty(), qPrintable(panelOverflow(&w)));
}

} // namespace

// No case reads or writes the real preferences file: each starts with
// none, in a folder of its own.
QString prefs()
{
    static QTemporaryDir config;
    return config.filePath("preferences.json");
}

class MainWindowWalkthrough : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        ts::gui::MainWindow::setNativeDialogs(false);
        ts::core::setPreferencesPathForTesting(prefs());
    }
    void init() { QFile::remove(prefs()); }

    // The CSV style is chosen once in File > Options and kept: a comma for
    // decimals moves the columns to semicolons and greys out the comma there,
    // the exported curve is written that way and the status bar says so, and
    // the next window opens with the same choice.
    void choose_the_csv_style_in_options_and_it_is_kept()
    {
        QTemporaryDir tmp;
        ts::gui::MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        followToAnalysis(w);
        if (QTest::currentTestFailed())
            return;
        QAction *options = menuItem(&w, "File", "Options...");
        QVERIFY2(options && options->isEnabled(), "no File > Options...");

        bool seen = false;
        QString said, columnsAfter;
        bool commaGreyed = false;
        answerDialog("Options", [&](QDialog *d) {
            for (QLabel *l : d->findChildren<QLabel *>())
                said += l->text() + "\n";
            QComboBox *dec = labelled<QComboBox>(d, "Decimal mark");
            QComboBox *sep = labelled<QComboBox>(d, "Between columns");
            if (!dec || !sep || sep->currentText() != "Comma")
                return false;
            chooseItem(dec, "Comma (1,5)");
            shot(d, "options-csv-style");
            columnsAfter = sep->currentText();
            commaGreyed = !itemEnabled(sep, "Comma");
            return true;
        }, &seen);
        options->trigger();
        QVERIFY2(seen, "File > Options... opened no dialog titled Options");
        QVERIFY2(said.contains("Swedish"), qPrintable(said));
        QVERIFY2(said.contains("Records"), qPrintable(said));
        QCOMPARE(columnsAfter, QStringLiteral("Semicolon"));
        QVERIFY2(commaGreyed, "a comma between columns is still offered with a decimal comma");

        answerFileDialog(tmp.path() + "/ro-curve.csv");
        menuItem(&w, "File", "Export curve as CSV...")->trigger();
        const QString table = QString::fromUtf8(bytesOf(tmp.path() + "/ro-curve.csv"));
        QVERIFY2(table.contains("\nstrain;stress_Pa;force_N;strain_percent;stress_MPa;t_source_s\n"),
                 qPrintable(table.left(900)));
        QVERIFY2(table.contains(";0,05\n"), qPrintable(table.left(900)));
        const QString status = w.statusBar()->currentMessage();
        QVERIFY2(status.contains("semicolon between columns, comma for decimals")
                     && status.contains("File > Options"),
                 qPrintable(status));

        // The next window: the same choice, read back from its own dialog.
        ts::gui::MainWindow next;
        bool seen2 = false;
        QString decimal2, columns2;
        answerDialog("Options", [&](QDialog *d) {
            decimal2 = labelled<QComboBox>(d, "Decimal mark")->currentText();
            columns2 = labelled<QComboBox>(d, "Between columns")->currentText();
            return false;
        }, &seen2);
        QVERIFY(menuItem(&next, "File", "Options..."));
        menuItem(&next, "File", "Options...")->trigger();
        QVERIFY(seen2);
        QCOMPARE(decimal2, QStringLiteral("Comma (1,5)"));
        QCOMPARE(columns2, QStringLiteral("Semicolon"));
    }

    // Cancel changes nothing: the curve keeps TenSense's own style.
    void cancelling_options_changes_nothing()
    {
        QTemporaryDir tmp;
        ts::gui::MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        followToAnalysis(w);
        if (QTest::currentTestFailed())
            return;
        bool seen = false;
        answerDialog("Options", [&](QDialog *d) {
            chooseItem(labelled<QComboBox>(d, "Between columns"), "Tab");
            return false;
        }, &seen);
        QAction *options = menuItem(&w, "File", "Options...");
        QVERIFY2(options, "no File > Options...");
        options->trigger();
        QVERIFY(seen);
        QVERIFY(!QFile::exists(prefs()));
        answerFileDialog(tmp.path() + "/c.csv");
        menuItem(&w, "File", "Export curve as CSV...")->trigger();
        QVERIFY(bytesOf(tmp.path() + "/c.csv").contains("\nstrain,stress_Pa,"));
    }

    // A preferences file TenSense cannot use is said on screen, never used
    // in silence.
    void a_damaged_preferences_file_is_said_on_screen()
    {
        QFile f(prefs());
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("{ not json");
        f.close();
        ts::gui::MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        bool said = false;
        for (QLabel *l : w.findChildren<QLabel *>())
            said = said || (l->isVisible() && l->text().contains("preferences")
                            && l->text().contains("not used"));
        QVERIFY2(said, "a damaged preferences file is not mentioned on screen");
    }

    void the_window_names_the_application_and_what_it_is()
    {
        ts::gui::MainWindow window;
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QVERIFY2(window.windowTitle().contains(QStringLiteral("TenSense")),
                 qPrintable(window.windowTitle()));
        QVERIFY2(window.windowTitle().contains(
                     QStringLiteral("open universal testing software")),
                 qPrintable(window.windowTitle()));
    }

    void the_first_screen_asks_for_the_procedure_and_says_where_results_will_appear()
    {
        ts::gui::MainWindow window;
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QVERIFY2(banner(&window).contains("Choose the procedure"), qPrintable(banner(&window)));
        QVERIFY2(banner(&window).contains("bending"), qPrintable(banner(&window)));
        QVERIFY(button(&window, "Open data..."));
        bool says = false;
        for (QLabel *l : window.findChildren<QLabel *>())
            says = says || (l->isVisible() && l->text().contains("No analysis yet"));
        QVERIFY(says);
        QVERIFY(!menuItem(&window, "File", "Export report...")->isEnabled());
    }

    void the_chart_area_renders_vtk_inside_qt()
    {
        ts::gui::MainWindow window;
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QVTKOpenGLNativeWidget *chart = window.chartWidget();
        QVERIFY(chart);
        QVERIFY(chart->isVisible());
        vtkRenderWindow *renderWindow = chart->renderWindow();
        QVERIFY(renderWindow);
        renderWindow->Render();
        // A render window that never got a GL context reports a zero size;
        // one that rendered reports the widget's.
        const int *size = renderWindow->GetSize();
        QVERIFY2(size[0] > 0 && size[1] > 0,
                 qPrintable(QStringLiteral("%1 x %2").arg(size[0]).arg(size[1])));
    }

    // The Phase 2 exit criterion.
    void open_a_csv_and_export_a_report_following_the_screen()
    {
        QTemporaryDir tmp;
        ts::gui::MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        followToAnalysis(w);
        if (QTest::currentTestFailed())
            return;

        QTableWidget *t = resultsTable(&w);
        QVERIFY(t);
        QCOMPARE(cell(t, "Rp0.2", 1), QStringLiteral("300"));
        QCOMPARE(cell(t, "Rm", 1), QStringLiteral("500"));
        bool aligned = false;
        for (QLabel *l : w.findChildren<QLabel *>())
            aligned = aligned || (l->isVisible() && l->text().contains("not to the standard"));
        QVERIFY2(aligned, "the window does not say the results are not to the standard");

        // The banner says where the report is: File > Export report.
        QVERIFY(banner(&w).contains("File > Export report"));
        QAction *report = menuItem(&w, "File", "Export report...");
        QVERIFY(report && report->isEnabled());
        const QString pdf = tmp.path() + "/RO-1.pdf";
        answerFileDialog(pdf);
        report->trigger();
        QVERIFY2(bytesOf(pdf).startsWith("%PDF"), "no PDF written");
        if (!qEnvironmentVariable("TS_WALKTHROUGH_SHOTS").isEmpty())
            QFile::copy(pdf, qEnvironmentVariable("TS_WALKTHROUGH_SHOTS") + "/report.pdf");

        const QString html = tmp.path() + "/RO-1.html";
        answerFileDialog(html);
        report->trigger();
        const QString page = QString::fromUtf8(bytesOf(html));
        QVERIFY(page.contains("<td>300</td>"));
        QVERIFY(page.contains("not to the standard"));
        QVERIFY2(page.contains("data:image/svg+xml;base64,"), "the chart is not in the report as SVG");
    }

    void a_saved_record_opens_again_with_the_same_results_and_nothing_to_report()
    {
        QTemporaryDir tmp;
        const QString dir = tmp.path() + "/RO-1";
        {
            ts::gui::MainWindow w;
            w.show();
            QVERIFY(QTest::qWaitForWindowExposed(&w));
            followToAnalysis(w);
            if (QTest::currentTestFailed())
                return;
            QAction *save = menuItem(&w, "File", "Save record...");
            QVERIFY(save && save->isEnabled());
            answerFileDialog(dir);
            save->trigger();
            QVERIFY(QFile::exists(dir + "/manifest.tsrec"));
        }
        ts::gui::MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        answerFileDialog(dir + "/manifest.tsrec");
        menuItem(&w, "File", "Open record...")->trigger();
        QVERIFY2(banner(&w).startsWith("Analysed"), qPrintable(banner(&w)));
        QCOMPARE(cell(resultsTable(&w), "Rp0.2", 1), QStringLiteral("300"));
        QCOMPARE(labelled<QLineEdit>(&w, "Width (mm)")->text(), QStringLiteral("15.708"));
        QVERIFY(!button(&w, "Add them to the record's manifest"));
    }

    void a_file_another_tool_left_in_a_record_is_offered_not_adopted()
    {
        QTemporaryDir tmp;
        const QString dir = tmp.path() + "/RO-1";
        {
            ts::gui::MainWindow w;
            w.show();
            QVERIFY(QTest::qWaitForWindowExposed(&w));
            followToAnalysis(w);
            if (QTest::currentTestFailed())
                return;
            answerFileDialog(dir);
            menuItem(&w, "File", "Save record...")->trigger();
        }
        QDir().mkpath(dir + "/analyses/fit");
        QFile f(dir + "/analyses/fit/fit.py");
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("print(1)\n");
        f.close();

        ts::gui::MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        answerFileDialog(dir + "/manifest.tsrec");
        menuItem(&w, "File", "Open record...")->trigger();
        bool said = false;
        for (QLabel *l : w.findChildren<QLabel *>())
            said = said || (l->isVisible() && l->text().contains("analyses/fit/fit.py"));
        QVERIFY2(said, "the unlisted file is not named on screen");
        QAbstractButton *add = button(&w, "Add them to the record's manifest");
        QVERIFY(add);
        QTest::mouseClick(add, Qt::LeftButton);
        QVERIFY(bytesOf(dir + "/manifest.tsrec").contains("analyses/fit/fit.py"));
        QVERIFY(!button(&w, "Add them to the record's manifest"));
    }

    void a_file_that_is_not_a_table_is_refused_on_screen_without_a_dialog()
    {
        ts::gui::MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        answerFileDialog(fixture("profiles/user-polymer.json"));
        QTest::mouseClick(button(&w, "Open data..."), Qt::LeftButton);
        bool said = false;
        for (QLabel *l : w.findChildren<QLabel *>())
            said = said || (l->isVisible() && l->text().contains("could not be opened"));
        QVERIFY(said);
        QVERIFY(!QApplication::activeModalWidget());
        // Nothing was taken in: the banner still asks for the first step.
        QVERIFY2(banner(&w).contains("Choose the procedure"), qPrintable(banner(&w)));
    }

    // The Phase 3 walkthrough: a real four-point bending export from
    // testXpert III (TU Braunschweig, CC BY 4.0), followed by the banner
    // to testXpert's own modulus, and a report.
    void bend_a_real_beam_and_export_a_report_following_the_screen()
    {
        QTemporaryDir tmp;
        ts::gui::MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        chooseProcedure(&w, {"ISO 14125", "four-point"});
        if (QTest::currentTestFailed())
            return;
        // A bend specimen is a rectangular beam: no shape to choose.
        QVERIFY(!labelled<QComboBox>(&w, "Shape"));
        QVERIFY(labelled<QLineEdit>(&w, "Support span L (mm)"));
        QVERIFY(!labelled<QLineEdit>(&w, "Gauge length Le (mm)"));

        QVERIFY2(banner(&w).contains("File > Open data"), qPrintable(banner(&w)));
        answerFileDialog(fixture(
            "braunschweig-14125/4PB_DIN14125_NFK_Osten_19122024_Hemp80_Cdry_reference_class3_1.CSV"));
        QTest::mouseClick(button(&w, "Open data..."), Qt::LeftButton);

        // testXpert writes no units; the banner asks for each.
        QVERIFY2(banner(&w).contains("unit of the force column"), qPrintable(banner(&w)));
        auto *forceUnit = labelled<QComboBox>(&w, "Force unit");
        QVERIFY(forceUnit);
        forceUnit->setCurrentIndex(forceUnit->findText("N"));
        QVERIFY2(banner(&w).contains("unit of the deflection column"), qPrintable(banner(&w)));
        auto *defUnit = labelled<QComboBox>(&w, "Deflection unit");
        QVERIFY2(defUnit, "the displacement is not called the deflection in a bend test");
        defUnit->setCurrentIndex(defUnit->findText("mm"));

        // Width, thickness and span come from the file's header, and say so.
        QCOMPARE(labelled<QLineEdit>(&w, "Width (mm)")->text(), QStringLiteral("14.85"));
        QCOMPARE(labelled<QLineEdit>(&w, "Thickness (mm)")->text(), QStringLiteral("2.52"));
        QCOMPARE(labelled<QLineEdit>(&w, "Support span L (mm)")->text(), QStringLiteral("45"));

        QVERIFY2(banner(&w).contains("loading span"), qPrintable(banner(&w)));
        type(labelled<QLineEdit>(&w, "Loading span (mm)"), "15");
        QVERIFY2(banner(&w).contains("where the deflection was measured"), qPrintable(banner(&w)));
        shot(&w, "bend-1-where");
        auto *at = labelled<QComboBox>(&w, "Deflection measured at");
        QVERIFY(at);
        at->setCurrentIndex(at->findText("Loading points (crosshead)"));

        QVERIFY2(banner(&w).startsWith("Analysed"), qPrintable(banner(&w)));
        shot(&w, "bend-2-analysed");
        QVERIFY2(panelOverflow(&w).isEmpty(), qPrintable(panelOverflow(&w)));
        QTableWidget *t = resultsTable(&w);
        QVERIFY(t);
        // testXpert III printed 8.54 GPa and 174.162 MPa for this specimen.
        QCOMPARE(cell(t, "Ef", 1), QStringLiteral("8.54"));
        QCOMPARE(cell(t, "sigma_fM", 1), QStringLiteral("174.2"));

        const QString html = tmp.path() + "/Ref_32.html";
        answerFileDialog(html);
        menuItem(&w, "File", "Export report...")->trigger();
        const QString page = QString::fromUtf8(bytesOf(html));
        QVERIFY(page.contains("Flexural test report"));
        QVERIFY(page.contains("Support span L"));
        QVERIFY(page.contains("the loading points"));
        QVERIFY(page.contains("<td>8.54</td>"));
        QVERIFY2(page.contains("loading-span-to-span"), "the fixture check is not in the report");
    }

    // Annotated figures: the regions the analysis found, labels at the
    // results, the user's own notes, a modulus window moved by typing and
    // by dragging, and the chart exported as SVG, PDF and PNG with all of
    // it; the PDF report's chart is vector.
    void annotate_the_curve_move_the_modulus_window_and_export_the_figure()
    {
        QTemporaryDir tmp;
        ts::gui::MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        followToAnalysis(w);
        if (QTest::currentTestFailed())
            return;

        // The regions are in the chart, each with its legend label.
        QStringList plots;
        for (vtkIdType i = 0; i < w.chart()->GetNumberOfPlots(); ++i)
            plots << QString::fromStdString(w.chart()->GetPlot(i)->GetLabel());
        for (const char *r : {"Modulus fit (E)", "Uniform elongation", "Necking"})
            QVERIFY2(plots.contains(r), qPrintable(plots.join(", ")));
        QTableWidget *t = resultsTable(&w);
        QVERIFY(t);
        const QString procedureE = cell(t, "E", 1);

        // Type a window, as the hint under the chart says.
        auto *from = labelled<QLineEdit>(&w, "From (%)");
        auto *to = labelled<QLineEdit>(&w, "To (%)");
        QVERIFY(from && to);
        type(from, "0.2");
        type(to, "2");
        QTest::keyClick(to, Qt::Key_Return);
        QVERIFY2(cell(t, "E", 1) != procedureE, qPrintable(cell(t, "E", 1)));
        bool said = false;
        for (QLabel *l : w.findChildren<QLabel *>())
            said = said || (l->isVisible() && l->text().contains("chosen by the user"));
        QVERIFY2(said, "the window does not say the modulus window was the user's");
        const QString typedE = cell(t, "E", 1);

        // Drag the window's end edge on the chart from 2 % to 6 %.
        QVTKOpenGLNativeWidget *chart = w.chartWidget();
        const double dpr = chart->devicePixelRatioF();
        const int hPx = chart->renderWindow()->GetSize()[1];
        auto widgetPoint = [&](double strainPct) {
            const float sx = w.chart()->sceneX(strainPct);
            const float sy = w.chart()->sceneY(250.0);
            return QPoint(int(sx / dpr + 0.5), int((hPx - sy) / dpr + 0.5));
        };
        const QPoint grab = widgetPoint(2.0), drop = widgetPoint(6.0);
        QTest::mousePress(chart, Qt::LeftButton, {}, grab);
        QMouseEvent move(QEvent::MouseMove, QPointF(drop), chart->mapToGlobal(QPointF(drop)),
                         Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(chart, &move);
        QTest::mouseRelease(chart, Qt::LeftButton, {}, drop);
        bool ok = false;
        const double dragged = to->text().toDouble(&ok);
        QVERIFY2(ok && std::fabs(dragged - 6.0) < 0.5,
                 qPrintable("To (%) after the drag: " + to->text()));
        QCOMPARE(from->text(), QStringLiteral("0.2"));
        QVERIFY2(cell(t, "E", 1) != typedE, "dragging the edge did not refit the modulus");

        // Back to the procedure's own window.
        QAbstractButton *reset = button(&w, "Use the procedure's window");
        QVERIFY(reset && reset->isEnabled());
        QTest::mouseClick(reset, Qt::LeftButton);
        QCOMPARE(cell(t, "E", 1), procedureE);

        // Notes on the curve: one at a strain, one over a span.
        auto *tabs = w.findChild<QTabWidget *>();
        QVERIFY(tabs);
        for (int i = 0; i < tabs->count(); ++i)
            if (tabs->tabText(i) == "Notes on the curve")
                tabs->setCurrentIndex(i);
        QTest::mouseClick(button(&w, "Add note"), Qt::LeftButton);
        QTableWidget *notes = nullptr;
        for (QTableWidget *nt : w.findChildren<QTableWidget *>())
            if (nt->isVisible() && nt->horizontalHeaderItem(0)
                && nt->horizontalHeaderItem(0)->text() == "At strain (%)")
                notes = nt;
        QVERIFY(notes);
        QCOMPARE(notes->rowCount(), 1);
        notes->item(0, 0)->setText("0.35");
        notes->item(0, 2)->setText("first slip");
        QTest::mouseClick(button(&w, "Add span"), Qt::LeftButton);
        QCOMPARE(notes->rowCount(), 2);
        notes->item(1, 0)->setText("34");
        notes->item(1, 1)->setText("41");
        notes->item(1, 2)->setText("necking, by eye");
        shot(&w, "4-annotated");

        // Export the chart in all three forms.
        QAction *exportChart = menuItem(&w, "File", "Export chart...");
        QVERIFY(exportChart && exportChart->isEnabled());
        const QString svg = tmp.path() + "/fig.svg";
        answerFileDialog(svg);
        exportChart->trigger();
        const QString page = QString::fromUtf8(bytesOf(svg));
        QVERIFY2(page.contains("<svg"), "no SVG written");
        for (const char *text : {"Rp0.2 = 300 MPa", "Rm = 500 MPa", "first slip",
                                 "necking, by eye", "Uniform elongation", "Modulus fit (E)"})
            QVERIFY2(page.contains(QString::fromUtf8(text)), text);
        // Readable as SVG means as browsers and Inkscape read it: no element
        // both scaled and clipped (VTK's exporter wrote that, and the curve
        // vanished outside Qt).
        QVERIFY2(!QRegularExpression(R"(<g [^>]*transform="[^"]*"[^>]*clip-path=)").match(page).hasMatch()
                     && !QRegularExpression(R"(<g [^>]*clip-path="[^"]*"[^>]*transform=)").match(page).hasMatch(),
                 "a group is both transformed and clipped: the curve is clipped away");
        QVERIFY2(page.contains("<polyline"), "the curve is not in the SVG");
        // What VTK writes that other renderers misread is rewritten: markers
        // as circles (Qt's SVG renderer skips <use> of a symbol), text
        // anchors SVG has, and no baseline attribute Qt ignores.
        QVERIFY2(!page.contains("#Circle\""), "markers are still <use> of a symbol");
        QVERIFY2(!page.contains("text-anchor=\"right\""), "text-anchor right is not SVG");
        QVERIFY2(!page.contains("alignment-baseline"), "alignment-baseline left in");
        if (!qEnvironmentVariable("TS_WALKTHROUGH_SHOTS").isEmpty())
            QFile::copy(svg, qEnvironmentVariable("TS_WALKTHROUGH_SHOTS") + "/figure.svg");

        const QString pdf = tmp.path() + "/fig.pdf";
        answerFileDialog(pdf);
        exportChart->trigger();
        QVERIFY2(bytesOf(pdf).startsWith("%PDF"), "no PDF written");
        QVERIFY2(!bytesOf(pdf).contains("/Subtype /Image"), "the PDF chart is a picture, not vectors");

        const QString png = tmp.path() + "/fig.png";
        answerFileDialog(png);
        exportChart->trigger();
        const QImage img(png);
        QVERIFY2(!img.isNull(), "no PNG written");
        QCOMPARE(img.width(), 2400);

        // The PDF report's chart is drawn from the same SVG: no raster in it.
        const QString report = tmp.path() + "/report.pdf";
        answerFileDialog(report);
        menuItem(&w, "File", "Export report...")->trigger();
        QVERIFY2(bytesOf(report).startsWith("%PDF"), "no report written");
        QVERIFY2(!bytesOf(report).contains("/Subtype /Image"), "the report's chart is a picture");
        if (!qEnvironmentVariable("TS_WALKTHROUGH_SHOTS").isEmpty())
            QFile::copy(report, qEnvironmentVariable("TS_WALKTHROUGH_SHOTS") + "/report-annotated.pdf");
    }

    // Phase 4: the material card, yield points and CalculiX block, the
    // curve as VTK and as CSV (2026-12-16), from the File menu; bending is
    // refused on screen.
    void export_for_freecad_calculix_vtk_and_csv_from_the_menu()
    {
        QTemporaryDir tmp;
        ts::gui::MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        followToAnalysis(w);
        if (QTest::currentTestFailed())
            return;
        QAction *fc = menuItem(&w, "File", "Export for FreeCAD and CalculiX...");
        QVERIFY(fc && fc->isEnabled());
        answerFileDialog(tmp.path() + "/steel.FCMat");
        fc->trigger();
        const QString card = QString::fromUtf8(bytesOf(tmp.path() + "/steel.FCMat"));
        QVERIFY2(card.contains("UltimateTensileStrength: \"500 MPa\""), qPrintable(card.left(400)));
        const QString yp = QString::fromUtf8(bytesOf(tmp.path() + "/steel-yieldpoints.txt"));
        QCOMPARE(yp.trimmed().split('\n').size(), 20);
        QVERIFY(QString::fromUtf8(bytesOf(tmp.path() + "/steel-plastic.inp")).contains("*PLASTIC"));

        QAction *vtp = menuItem(&w, "File", "Export curve as VTK (.vtp)...");
        QVERIFY(vtp && vtp->isEnabled());
        answerFileDialog(tmp.path() + "/ro.vtp");
        vtp->trigger();
        QVERIFY(bytesOf(tmp.path() + "/ro.vtp").contains("<VTKFile type=\"PolyData\""));

        // The curve for a spreadsheet; ".csv" added when the name has none.
        QAction *csv = menuItem(&w, "File", "Export curve as CSV...");
        QVERIFY(csv && csv->isEnabled());
        answerFileDialog(tmp.path() + "/ro-curve");
        csv->trigger();
        const QString table = QString::fromUtf8(bytesOf(tmp.path() + "/ro-curve.csv"));
        QVERIFY2(table.startsWith("# TenSense "), qPrintable(table.left(200)));
        QVERIFY2(table.contains("\nstrain,stress_Pa,force_N,strain_percent,stress_MPa"),
                 qPrintable(table.left(800)));

        QAction *pmd = menuItem(&w, "File", "Export for Platform MaterialDigital (JSON-LD)...");
        QVERIFY(pmd && pmd->isEnabled());
        answerFileDialog(tmp.path() + "/ro.jsonld");
        pmd->trigger();
        QVERIFY(bytesOf(tmp.path() + "/ro.jsonld").contains("https://w3id.org/pmd/tto/"));
    }

    // Phase 4: a curve digitised with PlotTracer drawn beside the test's
    // own, in the figure, and kept by the record.
    // An Instron Bluehill Universal export (tests/fixtures/instron): the
    // area comes from Bluehill's own results table, the window says the
    // header's dimensions disagree, and Bluehill's results are shown below
    // TenSense's, set apart, as Bluehill wrote them.
    void open_an_instron_export_and_see_its_own_results_set_apart()
    {
        ts::gui::MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        chooseProcedure(&w, {"ISO 527-1"});
        if (QTest::currentTestFailed())
            return;
        QVERIFY2(banner(&w).contains("File > Open data"), qPrintable(banner(&w)));
        answerFileDialog(fixture("instron/bluehill-universal-composite.csv"));
        QTest::mouseClick(button(&w, "Open data..."), Qt::LeftButton);

        QCOMPARE(labelled<QLineEdit>(&w, "Cross-section S0 (mm2)")->text(), QStringLiteral("30.42"));
        bool said = false;
        for (QLabel *l : w.findChildren<QLabel *>())
            said = said || (l->isVisible() && l->text().contains("do not match"));
        QVERIFY2(said, "the window does not say the header's dimensions disagree with the area");

        QVERIFY2(banner(&w).startsWith("Analysed"), qPrintable(banner(&w)));
        shot(&w, "instron-1-own-results");
        QTableWidget *t = resultsTable(&w);
        QVERIFY(t);
        QCOMPARE(cell(t, "Tensile stress at Tensile strength", 1), QStringLiteral("298.87"));
        QCOMPARE(cell(t, "Tensile stress at Tensile strength", 2), QStringLiteral("MPa"));
        int heading = -1, first = -1;
        for (int r = 0; r < t->rowCount(); ++r) {
            if (t->item(r, 0) && t->item(r, 0)->text().contains("from its own software"))
                heading = r;
            if (t->item(r, 0) && t->item(r, 0)->text() == "sigma_m" && first < 0)
                first = r;
        }
        QVERIFY2(heading > first && first >= 0, "the file's results are not set apart below TenSense's");
    }

    void open_a_file_of_specimens_side_by_side_and_choose_one()
    {
        ts::gui::MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        chooseProcedure(&w, {"ISO 527-1"});
        if (QTest::currentTestFailed())
            return;
        answerFileDialog(fixture("shimadzu/trapezium-side-by-side.csv"));
        QTest::mouseClick(button(&w, "Open data..."), Qt::LeftButton);

        // The banner asks which specimen, and names them; the list says them too.
        QVERIFY2(banner(&w).contains("Choose the specimen to analyse"), qPrintable(banner(&w)));
        auto *which = labelled<QComboBox>(&w, "Specimen in the file");
        QVERIFY(which && which->isVisible());
        QVERIFY2(!which->styleSheet().isEmpty(), "the specimen list is not the one outlined");
        QCOMPARE(which->findText("1- 2"), 2);
        shot(&w, "shimadzu-1-which-specimen");
        which->setCurrentIndex(which->findText("1- 2"));

        // Then the next step is about something else, and the notes say which
        // specimen this is and how many rows it has.
        QVERIFY2(!banner(&w).contains("Choose the specimen"), qPrintable(banner(&w)));
        bool said = false;
        for (QLabel *l : w.findChildren<QLabel *>())
            said = said || (l->isVisible() && l->text().contains("this is \"1- 2\", its 4579 rows"));
        QVERIFY2(said, "the window does not say which specimen it read");
        // The force list offers "Force" once (the file has it in kN and in N).
        auto *force = labelled<QComboBox>(&w, "Force column");
        QVERIFY(force);
        int forces = 0;
        for (int i = 0; i < force->count(); ++i)
            forces += force->itemData(i).toString() == "Force";
        QCOMPARE(forces, 1);
        QCOMPARE(which->currentText(), QStringLiteral("1- 2"));
    }

    void choose_the_machines_time_column_or_none_on_screen()
    {
        ts::gui::MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        chooseProcedure(&w, {"ISO 6892-1"});
        if (QTest::currentTestFailed())
            return;
        answerFileDialog(fixture("import/time-unknown-unit.csv"));
        QTest::mouseClick(button(&w, "Open data..."), Qt::LeftButton);

        // The file's "Time" is in ticks: no time is chosen, the notes say
        // why, and the banner is about something else.
        auto *time = labelled<QComboBox>(&w, "Time column");
        QVERIFY(time && time->isVisible());
        QVERIFY(time->currentData().toString().isEmpty());
        QCOMPARE(time->currentText(), QStringLiteral("None"));
        bool said = false;
        for (QLabel *l : w.findChildren<QLabel *>())
            said = said || (l->isVisible() && l->text().contains("\"ticks\""));
        QVERIFY2(said, "the window does not say why the time column was left out");
        QVERIFY2(!banner(&w).contains("time column"), qPrintable(banner(&w)));

        // Choosing it asks for its unit, and names the way out.
        time->setCurrentIndex(time->findData(QStringLiteral("Time")));
        QVERIFY2(banner(&w).contains("unit of the time column \"Time\""), qPrintable(banner(&w)));
        QVERIFY2(banner(&w).contains("no time column"), qPrintable(banner(&w)));
        auto *unit = labelled<QComboBox>(&w, "Time unit");
        QVERIFY(unit && unit->isVisible());
        unit->setCurrentIndex(unit->findText("s"));
        QVERIFY2(!banner(&w).contains("time column"), qPrintable(banner(&w)));
        shot(&w, "time-column-chosen");
    }

    void add_a_plottracer_reference_curve_and_keep_it_in_the_record()
    {
        QTemporaryDir tmp;
        const QString rec = tmp.path() + "/RO-ref";
        {
            ts::gui::MainWindow w;
            w.show();
            QVERIFY(QTest::qWaitForWindowExposed(&w));
            followToAnalysis(w);
            if (QTest::currentTestFailed())
                return;
            QAction *add = menuItem(&w, "File", "Add reference curve (PlotTracer)...");
            QVERIFY(add && add->isEnabled());
            answerFileDialog(fixture("plottracer/curve-export.json"));
            // Then the dialog: the curve and its columns are proposed; check
            // and accept them as a user would.
            QString seen;
            QTimer::singleShot(400, [&seen] {
                auto *d = QApplication::activeModalWidget();
                if (!d || d->objectName() != "referenceDialog") {
                    seen = "no reference dialog";
                    return;
                }
                auto *strain = labelled<QComboBox>(d, "Strain column");
                auto *unit = labelled<QComboBox>(d, "Stress unit");
                seen = (strain ? strain->currentText() : "-") + " | " + (unit ? unit->currentText() : "-");
                QTest::keyClick(d, Qt::Key_Return);
            });
            add->trigger();
            QCOMPARE(seen, QStringLiteral("Strain (%) | MPa"));
            QStringList plots;
            for (vtkIdType i = 0; i < w.chart()->GetNumberOfPlots(); ++i)
                plots << QString::fromStdString(w.chart()->GetPlot(i)->GetLabel());
            QVERIFY2(plots.contains("aluminium-like curve, made up for the fixture (reference)"),
                     qPrintable(plots.join(", ")));
            shot(&w, "5-reference");
            answerFileDialog(rec);
            menuItem(&w, "File", "Save record...")->trigger();
        }
        ts::gui::MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        answerFileDialog(rec + "/manifest.tsrec");
        menuItem(&w, "File", "Open record...")->trigger();
        QStringList plots;
        for (vtkIdType i = 0; i < w.chart()->GetNumberOfPlots(); ++i)
            plots << QString::fromStdString(w.chart()->GetPlot(i)->GetLabel());
        QVERIFY2(plots.contains("aluminium-like curve, made up for the fixture (reference)"),
                 qPrintable(plots.join(", ")));
        QVERIFY(!button(&w, "Add them to the record's manifest"));
    }
};

// Headless however it is started. Run straight from a shell on a Wayland
// desktop, Qt would take WAYLAND_DISPLAY and open every window on the
// user's screen (it did, 2026-11-13, during this file's own negative
// checks). So unless it is already on its private X server, the test
// restarts itself under xvfb-run with Wayland cleared and software GL.
// TS_WALKTHROUGH_ON_DESKTOP=1 is the one way to watch it on purpose.
static void ensureHeadless(char *argv[])
{
    if (qEnvironmentVariableIsSet("TS_WALKTHROUGH_XVFB")
        || qEnvironmentVariable("TS_WALKTHROUGH_ON_DESKTOP") == "1")
        return;
    qputenv("TS_WALKTHROUGH_XVFB", "1");
    qputenv("QT_QPA_PLATFORM", "xcb");
    qputenv("LIBGL_ALWAYS_SOFTWARE", "1");
    qunsetenv("WAYLAND_DISPLAY");
    std::vector<char *> args{const_cast<char *>("xvfb-run"), const_cast<char *>("-a"),
                             const_cast<char *>("-s"),
                             const_cast<char *>("-screen 0 1600x1000x24")};
    for (char **a = argv; *a; ++a)
        args.push_back(*a);
    args.push_back(nullptr);
    execvp("xvfb-run", args.data());
    // Only reached when xvfb-run cannot be started: refuse rather than
    // fall back to the desktop.
    std::perror("walkthrough: cannot start xvfb-run (install xvfb, or set "
                "TS_WALKTHROUGH_ON_DESKTOP=1 to run on your screen)");
    std::exit(2);
}

int main(int argc, char *argv[])
{
    ensureHeadless(argv);
    // As in the application: VTK's widget needs its surface format set
    // before the QApplication exists.
    QSurfaceFormat::setDefaultFormat(QVTKOpenGLNativeWidget::defaultFormat());
    QApplication app(argc, argv);
    MainWindowWalkthrough test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_main_window_walkthrough.moc"
