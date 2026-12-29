// Drives the guider window on the offscreen platform: loads a sample pattern, steps through rows and pieces,
// checks the saved state and that the layout fits screens of different sizes.
#include <QtTest>

#include <QFileDialog>
#include <QListWidget>
#include <QTimer>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>

#include "../../app/guider/guide_scale.h"
#include "../../app/guider/settings_dialog.h"
#include "../../app/guider/gpio_row_counter.h"
#include "../../app/guider/guide_theme.h"
#include "../../app/guider/guide_window.h"
#include "../../app/guider/open_dialog.h"
#include "../../app/guider/row_counter.h"
#include "../../app/guider/simulated_row_counter.h"
#include "../../app/guider/step_view.h"
#include "../../app/guider/yarn_dialog.h"
#include "../../libs/stitchcore/yarn.h"
#include "../../libs/stitchcore/project.h"
#include "../../libs/stitchload/core/application_2d.h"

#undef qApp
#define qApp (static_cast<QApplication *>(QCoreApplication::instance()))

using namespace stitchcore;

namespace
{
QString shirt() { return QStringLiteral(TEST_DATA_DIR "/patterns/male_shirt.sm2d"); }

/** A project on the sample shirt: every piece knitted this way, and BackPanel with this pattern laid over it. */
QString projectFile(const QTemporaryDir &dir, stitchcore::KnitMethod method, const QString &pattern = QString(),
                    const QMap<QString, stitchcore::YarnRef> &yarns = {})
{
    using namespace stitchcore;
    Project project;
    project.patternFile = shirt();
    project.settings.size = StitchSize{5.0, 3.5};
    project.settings.shaping.method = method;
    BandSpec band;
    band.stitchType = QString::fromLatin1(kDefaultStitchName);
    if (!pattern.isEmpty()) band.overlays.append(Overlay{pattern});
    project.bands.insert(QStringLiteral("BackPanel"), {band});
    project.yarns = yarns;
    project.catalog = usedCatalog(StitchCatalog::withDefaults(), project.bands);
    const QString path = dir.path() + QStringLiteral("/test_%1.stitchly").arg(int(method));
    QString error;
    if (!saveProject(path, project, &error)) qWarning() << error;
    return path;
}
}

class TstGuider : public QObject
{
    Q_OBJECT
private slots:
    void init();
    void yarnAskedOncePerPiece();
    void yarnNotAskedWhenProjectNamesIt();
    void yarnNotAskedWithoutInventory();
    void yarnShownInTheBar();
    void yarnDeductedWhenFinished();
    void yarnDeductedInItsBox();
    void yarnMainFromOption();
    void cursorFollowsTouchScreen();
    void blockButtons();
    void opensPattern();
    void rowsAreClamped();
    void keysStepThroughRows();
    void stepsFollowTheRow();
    void pageKeysJumpByBlock();
    void piecesKeepTheirRow();
    void rowIsRememberedPerFile();
    void badFileReportsError();
    void layoutFitsScreens_data();
    void layoutFitsScreens();
    void startsOnFirstScreenByDefault();
    void savedScreenIsUsed();
    void pulsesBecomeRows();
    void pulsesBecomeRowsBackwards();
    void configIsChecked_data();
    void configIsChecked();
    void configIsSaved();
    void simulatedCounterEmitsRows();
    void windowFollowsCounter();
    void gpioFailsCleanly();
    void stepperClamps();
    void choiceAddsUnknownValue();
    void settingsDialogRoundTrip();
    void settingsDialogTestCountsPulses();
    void settingsDialogFitsSmallScreen();
    void applyConfigReplacesCounter();
    void themeNamesRoundTrip();
    void themeFollowsSystem();
    void themeChoiceIsSavedAndApplied();
    void buttonsStandOutInEveryTheme_data();
    void buttonsStandOutInEveryTheme();
    void settingsDialogChoosesTheme();
    void tubularRowTakesTwoPasses();
    void colourRowsTakeOnePassPerColour();
    void handMovesRestartThePass();
    void rowLabelShowsThePasses();
    void looksOfDialogs();
};

void TstGuider::init()
{
    QSettings(QStringLiteral("Stitchly2D"), QStringLiteral("guider")).clear();
}

namespace
{
stitchcore::Yarn testYarn(const QString &name, qreal meters, const QString &color = QStringLiteral("#c03030"))
{
    stitchcore::Yarn y;
    y.id = stitchcore::Yarn::newId();
    y.brand = QStringLiteral("Woolly");
    y.name = name;
    y.colorHex = color;
    y.metersPerSkein = meters;
    y.skeinsInStock = 1;
    y.dyeLot = QStringLiteral("L7");
    return y;
}

/** Answers the next yarn dialogs: row = entry to tap (0 = no yarn). Returns what it did, and never lets a test hang. */
struct DialogWatch
{
    int  seen = 0;
    int  row = 1;
    bool answer = true;
    QTimer timer;
    DialogWatch()
    {
        timer.setInterval(20);
        QObject::connect(&timer, &QTimer::timeout, [this]() {
            QWidget *modal = QApplication::activeModalWidget();
            if (!modal) return;
            ++seen;
            if (auto *dialog = qobject_cast<YarnDialog *>(modal))
            {
                auto *list = dialog->findChildren<QListWidget *>().first();
                if (row >= 0) list->setCurrentRow(row);        // -1: keep what the dialog preselected
                if (answer) dialog->accept(); else dialog->reject();
            }
            else
            {
                modal->close();
            }
        });
        timer.start();
    }
};
}

void TstGuider::yarnAskedOncePerPiece()
{
    stitchcore::YarnInventory inv;
    const QString a = inv.set(testYarn("A-yarn", 1000));
    inv.set(testYarn("B-yarn", 1000));
    GuideWindow w;
    w.setYarnInventory(inv);
    DialogWatch watch;
    QVERIFY(w.openFile(shirt()));
    QCOMPARE(watch.seen, 1);                                   // asked for the first piece
    QCOMPARE(w.yarnsOfPiece(w.piece()).value("main"), a);       // row 1 = the first yarn of the inventory
    w.setPiece(w.piece() + 1);
    QCOMPARE(watch.seen, 2);
    const int second = w.piece();
    w.setPiece(second - 1);
    QCOMPARE(watch.seen, 2);                                   // back to a piece that has its yarn: not asked again
    // "without yarn" leaves the slot empty and does not ask again either
    watch.answer = false;
    w.setPiece(second + 1);
    QCOMPARE(watch.seen, 3);
    QVERIFY(w.yarnsOfPiece(w.piece()).isEmpty());
    w.setPiece(second);
    QCOMPARE(watch.seen, 3);
    // the Yarn button asks again, with the last choice preselected
    watch.answer = true;
    watch.row = 2;
    w.chooseYarn();
    QCOMPARE(watch.seen, 4);
    QCOMPARE(w.yarnInventory().yarns().at(1).id, w.yarnsOfPiece(w.piece()).value("main"));
    // and the choice is remembered for the next time the file is opened
    watch.timer.stop();
    GuideWindow again;
    again.setYarnInventory(inv);
    DialogWatch second2;
    second2.row = -1;
    QVERIFY(again.openFile(shirt()));
    QCOMPARE(second2.seen, 1);
    QCOMPARE(again.yarnsOfPiece(again.piece()).value("main"), inv.yarns().at(1).id);
}

void TstGuider::yarnNotAskedWhenProjectNamesIt()
{
    QTemporaryDir dir;
    stitchcore::YarnInventory inv;
    const stitchcore::Yarn y = testYarn("Named", 100000);
    inv.set(y);
    inv.set(testYarn("Other", 100000));
    GuideWindow w;
    w.setYarnInventory(inv);
    DialogWatch watch;
    const QString file = projectFile(dir, stitchcore::KnitMethod::Flat, QString(),
                                     {{QStringLiteral("main"), stitchcore::YarnRef{y.id, y.displayName(), y.colorHex}}});
    QVERIFY(w.openFile(file));
    QCOMPARE(watch.seen, 0);
    QCOMPARE(w.yarnsOfPiece(w.piece()).value("main"), y.id);
    // a project may name a yarn this computer does not have: the stored name is shown, nothing is asked
    GuideWindow other;
    DialogWatch watch2;
    QVERIFY(other.openFile(file));
    QCOMPARE(watch2.seen, 0);
    auto *label = other.findChild<QLabel *>("yarnLabel");
    QVERIFY(label->isVisible() || !label->text().isEmpty());
    QVERIFY2(label->text().contains("Woolly Named"), qPrintable(label->text()));
}

void TstGuider::yarnNotAskedWithoutInventory()
{
    GuideWindow w;
    DialogWatch watch;
    QVERIFY(w.openFile(shirt()));
    QCOMPARE(watch.seen, 0);
    QVERIFY(w.findChild<QPushButton *>("yarnButton")->isHidden());
    QVERIFY(w.findChild<QLabel *>("yarnLabel")->isHidden());
    w.setYarnInventory([] { stitchcore::YarnInventory i; i.set(testYarn("x", 10)); return i; }());
    w.setAskForYarn(false);
    w.setPiece(w.piece() + 1);
    QCOMPARE(watch.seen, 0);                                   // asking switched off (screenshots)
}

void TstGuider::yarnShownInTheBar()
{
    QTemporaryDir dir;
    stitchcore::YarnInventory inv;
    const stitchcore::Yarn a = testYarn("Alpha", 100000, "#ff0000");
    const stitchcore::Yarn b = testYarn("Beta", 100000, "#0000ff");
    inv.set(a);
    inv.set(b);
    GuideWindow w;
    w.setYarnInventory(inv);
    DialogWatch watch;
    const QString file = projectFile(dir, stitchcore::KnitMethod::Flat, QStringLiteral("Stripes 2 rows"),
                                     {{QStringLiteral("A"), {a.id, a.displayName(), a.colorHex}},
                                      {QStringLiteral("B"), {b.id, b.displayName(), b.colorHex}}});
    QVERIFY(w.openFile(file));
    int back = -1;
    for (int i = 0; i < w.job().pieces.size(); ++i) if (w.job().pieces.at(i).name == "BackPanel") back = i;
    QVERIFY(back >= 0);
    QCOMPARE(w.yarnSlots(back), QStringList({"A", "B"}));      // the stripes cover the whole piece: no main yarn
    watch.seen = 0;
    w.setPiece(back);
    QCOMPARE(watch.seen, 0);                                   // both colors are named by the project
    auto *label = w.findChild<QLabel *>("yarnLabel");
    w.setRow(1);
    QVERIFY(label->text().contains("Woolly Alpha") && !label->text().contains("Woolly Beta"));
    QVERIFY(label->text().contains("#ff0000"));
    QVERIFY(label->text().contains("lot L7"));
    w.setRow(3);
    QVERIFY(label->text().contains("Woolly Beta") && !label->text().contains("Woolly Alpha"));
    // the estimate follows the yarns
    const QMap<QString, qreal> need = w.yarnNeeded(back);
    QVERIFY(need.value("A") > 0 && need.value("B") > 0);
}

void TstGuider::yarnDeductedWhenFinished()
{
    QTemporaryDir dir;
    const QString yarnFile = dir.filePath("yarns.json");
    stitchcore::YarnInventory inv;
    const stitchcore::Yarn y = testYarn("Used", 100000);
    inv.set(y);
    QVERIFY(inv.save(yarnFile));
    GuideWindow w;
    QString error;
    QVERIFY2(w.loadYarns(yarnFile, &error), qPrintable(error));
    DialogWatch watch;
    QStringList prompts;
    bool answer = true;
    w.setDeductPrompt([&](const QString &text) { prompts << text; return answer; });
    const QString file = projectFile(dir, stitchcore::KnitMethod::Flat, QString(),
                                     {{QStringLiteral("main"), {y.id, y.displayName(), y.colorHex}}});
    QVERIFY(w.openFile(file));
    const QString piece = w.job().pieces.at(w.piece()).name;
    const qreal need = w.yarnNeeded(w.piece()).value("main");
    QVERIFY(need > 0);
    w.setRow(w.rowCount());
    QVERIFY(prompts.isEmpty());                                // not finished yet
    w.setRow(w.rowCount() + 1);                                // the bind-off
    QCOMPARE(prompts.size(), 1);
    QVERIFY(prompts.first().contains(piece));
    stitchcore::YarnInventory saved;
    QVERIFY(stitchcore::YarnInventory::load(yarnFile, saved, &error));
    QVERIFY(qAbs(saved.find(y.id)->stockMeters() - (100000 - need)) < 1e-6);
    w.setRow(w.rowCount());
    w.setRow(w.rowCount() + 1);
    QCOMPARE(prompts.size(), 1);                               // once per piece
    // knitted again from the start: asked again; "no" leaves the stock alone
    answer = false;
    w.setRow(0);
    w.setRow(w.rowCount() + 1);
    QCOMPARE(prompts.size(), 2);
    QVERIFY(stitchcore::YarnInventory::load(yarnFile, saved, &error));
    QVERIFY(qAbs(saved.find(y.id)->stockMeters() - (100000 - need)) < 1e-6);
    // an unreadable yarn file is not used and not overwritten
    QFile bad(dir.filePath("bad.json"));
    QVERIFY(bad.open(QIODevice::WriteOnly));
    bad.write("not json");
    bad.close();
    GuideWindow w2;
    QVERIFY(!w2.loadYarns(bad.fileName(), &error));
    QVERIFY(w2.yarnInventory().yarns().isEmpty());
}

void TstGuider::yarnDeductedInItsBox()
{
    QTemporaryDir dir;
    const QString mainFile = dir.filePath("yarns.json");
    stitchcore::YarnInventory main, attic;
    main.set(testYarn("Other", 500));
    const stitchcore::Yarn y = testYarn("Boxed", 100000);
    attic.set(y);
    QVERIFY(main.save(mainFile));
    QVERIFY(QDir().mkpath(stitchcore::yarnBoxFolder(mainFile)));
    const QString atticFile = stitchcore::yarnBoxPath(mainFile, "Attic");
    QVERIFY(attic.save(atticFile));
    const QDateTime mainTime = QFileInfo(mainFile).lastModified();
    QTest::qSleep(1100);
    GuideWindow w;
    QString error;
    QVERIFY2(w.loadYarns(mainFile, &error), qPrintable(error));
    QCOMPARE(w.yarnInventory().size(), 2);                     // the yarns of all boxes
    DialogWatch watch;
    w.setDeductPrompt([](const QString &) { return true; });
    const QString file = projectFile(dir, stitchcore::KnitMethod::Flat, QString(),
                                     {{QStringLiteral("main"), {y.id, y.displayName(), y.colorHex}}});
    QVERIFY(w.openFile(file));
    const qreal need = w.yarnNeeded(w.piece()).value("main");
    w.setRow(w.rowCount() + 1);                                // the bind-off
    stitchcore::YarnInventory saved;
    QVERIFY(stitchcore::YarnInventory::load(atticFile, saved, &error));
    QVERIFY(qAbs(saved.find(y.id)->stockMeters() - (100000 - need)) < 1e-6);
    QCOMPARE(QFileInfo(mainFile).lastModified(), mainTime);    // the main box was not touched
}

void TstGuider::yarnMainFromOption()
{
    stitchcore::YarnInventory inv;
    inv.set(testYarn("Merino", 1000));
    const QString id = inv.set(testYarn("Cotton", 1000));
    GuideWindow w;
    w.setYarnInventory(inv);
    QString error;
    QVERIFY(!w.setMainYarn("silk", &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(!w.setMainYarn("woolly", &error));                 // matches both
    QVERIFY(w.setMainYarn("cotton", &error));
    DialogWatch watch;
    QVERIFY(w.openFile(shirt()));
    QCOMPARE(watch.seen, 0);                                   // the main yarn is settled
    QCOMPARE(w.yarnsOfPiece(w.piece()).value("main"), id);
}

void TstGuider::opensPattern()
{
    GuideWindow w;
    QString error;
    QVERIFY2(w.openFile(shirt(), &error), qPrintable(error));
    QCOMPARE(w.job().pieces.size(), 17);
    QVERIFY(w.rowCount() > 0);
    QCOMPARE(w.row(), 0);
    QVERIFY(w.recentFiles().contains(w.job().input));
}

void TstGuider::rowsAreClamped()
{
    GuideWindow w;
    QVERIFY(w.openFile(shirt()));
    w.setRow(-5);
    QCOMPARE(w.row(), 0);
    w.setRow(1000000);
    QCOMPARE(w.row(), w.rowCount() + 1);          // after the last row: bind off
    w.nextRow();
    QCOMPARE(w.row(), w.rowCount() + 1);
    w.setRow(0);
    w.previousRow();
    QCOMPARE(w.row(), 0);
}

void TstGuider::keysStepThroughRows()
{
    GuideWindow w;
    QVERIFY(w.openFile(shirt()));
    w.show();
    QTest::keyClick(&w, Qt::Key_Right);
    QTest::keyClick(&w, Qt::Key_Space);
    QCOMPARE(w.row(), 2);
    QTest::keyClick(&w, Qt::Key_Left);
    QCOMPARE(w.row(), 1);
    QTest::keyClick(&w, Qt::Key_Home);
    QCOMPARE(w.row(), 0);
    // The buttons do the same
    const auto buttons = w.findChildren<QPushButton *>();
    QPushButton *next = nullptr;
    for (QPushButton *b : buttons) if (b->text().startsWith(QLatin1String("Next"))) next = b;
    QVERIFY(next);
    next->click();
    QCOMPARE(w.row(), 1);
}

void TstGuider::stepsFollowTheRow()
{
    GuideWindow w;
    QVERIFY(w.openFile(shirt()));
    const KnitPiece &p = w.job().pieces.at(w.piece());
    for (int row : {0, 1, w.rowCount() / 2, w.rowCount(), w.rowCount() + 1})
    {
        w.setRow(row);
        QVERIFY2(!stepsForRow(p.steps, row).isEmpty(), qPrintable(QStringLiteral("no step for row %1").arg(row)));
    }
}

void TstGuider::pageKeysJumpByBlock()
{
    GuideWindow w;
    QVERIFY(w.openFile(shirt()));
    w.show();
    const auto &steps = w.job().pieces.at(w.piece()).steps;
    // Page Down visits the start of every block in turn, up to the bind-off line
    QVector<int> starts;
    for (const auto &s : steps) if (!starts.contains(s.firstRow)) starts << s.firstRow;
    std::sort(starts.begin(), starts.end());
    QVERIFY(starts.size() > 3);
    QCOMPARE(w.row(), 0);
    for (int i = 1; i < starts.size(); ++i)
    {
        QTest::keyClick(&w, Qt::Key_PageDown);
        QCOMPARE(w.row(), starts.at(i));
    }
    QCOMPARE(w.row(), w.rowCount() + 1);
    QTest::keyClick(&w, Qt::Key_PageDown);            // stays at the end
    QCOMPARE(w.row(), w.rowCount() + 1);
    // Page Up goes back the same way
    for (int i = starts.size() - 2; i >= 0; --i)
    {
        QTest::keyClick(&w, Qt::Key_PageUp);
        QCOMPARE(w.row(), starts.at(i));
    }
    QTest::keyClick(&w, Qt::Key_PageUp);
    QCOMPARE(w.row(), 0);
    // From the middle of a block ("Rows 1-2: work even" on the sample): Page Down to the next block, Page Up to the
    // start of this one
    w.setRow(2);
    QTest::keyClick(&w, Qt::Key_PageUp);
    QCOMPARE(w.row(), 1);
    w.setRow(2);
    QTest::keyClick(&w, Qt::Key_PageDown);
    QVERIFY(w.row() > 2);
    // End jumps to the bind-off block, Home back to the cast-on
    w.setRow(5);
    QTest::keyClick(&w, Qt::Key_End);
    QCOMPARE(w.row(), w.rowCount() + 1);
    QVERIFY(stitchcore::stepsForRow(steps, w.row()).contains(steps.size() - 1));
    QTest::keyClick(&w, Qt::Key_End);                 // already there
    QCOMPARE(w.row(), w.rowCount() + 1);
    QTest::keyClick(&w, Qt::Key_Home);
    QCOMPARE(w.row(), 0);
    // The arrow keys still move by one row
    w.setRow(0);
    QTest::keyClick(&w, Qt::Key_Down);
    QCOMPARE(w.row(), 1);
}

void TstGuider::piecesKeepTheirRow()
{
    GuideWindow w;
    QVERIFY(w.openFile(shirt()));
    const int first = w.piece();
    w.setRow(7);
    int other = -1;
    for (int i = 0; i < w.job().pieces.size() && other < 0; ++i)
        if (i != first && w.job().pieces.at(i).rowCount > 8) other = i;
    QVERIFY(other >= 0);
    w.setPiece(other);
    QCOMPARE(w.row(), 0);
    w.setRow(3);
    w.setPiece(first);
    QCOMPARE(w.row(), 7);
    w.setPiece(other);
    QCOMPARE(w.row(), 3);
}

void TstGuider::rowIsRememberedPerFile()
{
    int piece = 0;
    {
        GuideWindow w;
        QVERIFY(w.openFile(shirt()));
        w.setRow(5);
        piece = w.piece();
    }
    GuideWindow again;
    QVERIFY(again.openFile(shirt()));
    QCOMPARE(again.piece(), piece);
    QCOMPARE(again.row(), 5);
}

void TstGuider::badFileReportsError()
{
    GuideWindow w;
    QString error;
    QVERIFY(!w.openFile(QStringLiteral("/nonexistent/none.sm2d"), &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(w.job().pieces.isEmpty());
    // A failed open leaves a working window
    w.nextRow();
    QCOMPARE(w.row(), 0);
}

void TstGuider::layoutFitsScreens_data()
{
    QTest::addColumn<QSize>("size");
    QTest::addColumn<int>("unit");
    QTest::newRow("Full HD") << QSize(1920, 1080) << 20;
    QTest::newRow("HD ready") << QSize(1280, 720) << 13;
    QTest::newRow("small 800x480") << QSize(800, 480) << 9;
    QTest::newRow("portrait") << QSize(600, 1024) << 19;
}

void TstGuider::layoutFitsScreens()
{
    QFETCH(QSize, size);
    QFETCH(int, unit);
    qputenv("GUIDER_UNIT", QByteArray::number(unit));
    applyGuideStyle(*qApp);          // the touch sizes, as main() sets them
    GuideWindow w;
    QVERIFY(w.openFile(shirt()));
    w.resize(size);
    w.show();
    w.setRow(3);
    QVERIFY(QTest::qWaitForWindowExposed(&w));

    // Every button is completely inside the window and a finger can hit it
    const auto buttons = w.findChildren<QPushButton *>();
    QVERIFY(buttons.size() >= 5);
    for (QPushButton *b : buttons)
    {
        const QRect r(b->mapTo(&w, QPoint()), b->size());
        QVERIFY2(w.rect().contains(r), qPrintable(b->text()));
        QVERIFY2(r.height() >= unit * 2, qPrintable(b->text()));
    }
    auto *view = w.findChild<StepView *>();
    QVERIFY(view);
    QVERIFY(view->height() > size.height() / 3);
    QVERIFY(view->width() > size.width() * 0.8);
    // The current step is painted in the view: its highlight color is somewhere in the picture
    const QImage image = view->grab().toImage();
    bool highlight = false;
    for (int y = 0; y < image.height() && !highlight; y += 4)
        for (int x = 0; x < image.width() && !highlight; x += 4)
            highlight = image.pixelColor(x, y) == guideTheme().stepBackground;
    QVERIFY(highlight);
    qunsetenv("GUIDER_UNIT");
}

void TstGuider::startsOnFirstScreenByDefault()
{
    QVERIFY(guideScreen() == QGuiApplication::screens().first());
}

void TstGuider::savedScreenIsUsed()
{
    QScreen *screen = QGuiApplication::screens().first();
    saveGuideScreen(screen);
    QVERIFY(guideScreen() == screen);
    QSettings(QStringLiteral("Stitchly2D"), QStringLiteral("guider")).setValue(QStringLiteral("screen"), QStringLiteral("gone"));
    QVERIFY(guideScreen() == QGuiApplication::screens().first());     // an unplugged monitor falls back to monitor 0
    GuideWindow w;
    w.showOnSavedScreen(false);
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.screen() == screen);
    w.close();
    QCOMPARE(QSettings(QStringLiteral("Stitchly2D"), QStringLiteral("guider")).value(QStringLiteral("screen")).toString(),
             screen->name());
}

void TstGuider::pulsesBecomeRows()
{
    PulseCounter c(3);
    QCOMPARE(c.add(), 0);
    QCOMPARE(c.add(), 0);
    QCOMPARE(c.add(), 1);
    QCOMPARE(c.pending(), 0);
    QCOMPARE(c.add(7), 2);                 // 7 pulses = 2 rows and 1 left over
    QCOMPARE(c.pending(), 1);
    PulseCounter one(0);                   // nonsense is treated as 1
    QCOMPARE(one.pulsesPerPass(), 1);
    QCOMPARE(one.add(), 1);
}

void TstGuider::pulsesBecomeRowsBackwards()
{
    PulseCounter c(4);
    c.add(2);
    QCOMPARE(c.add(-2), 0);                // turning round takes back what was counted
    QCOMPARE(c.pending(), 0);
    QCOMPARE(c.add(-4), -1);
    QCOMPARE(c.add(-3), 0);
    QCOMPARE(c.add(-1), -1);
}

void TstGuider::configIsChecked_data()
{
    QTest::addColumn<QString>("kind");
    QTest::addColumn<int>("line");
    QTest::addColumn<QString>("edge");
    QTest::addColumn<int>("pulses");
    QTest::addColumn<bool>("valid");
    QTest::newRow("buttons") << "manual" << -1 << "falling" << 1 << true;
    QTest::newRow("gpio ok") << "gpio" << 17 << "falling" << 1 << true;
    QTest::newRow("gpio both edges") << "gpio" << 4 << "both" << 2 << true;
    QTest::newRow("gpio without line") << "gpio" << -1 << "falling" << 1 << false;
    QTest::newRow("gpio bad edge") << "gpio" << 17 << "sideways" << 1 << false;
    QTest::newRow("no pulses per row") << "gpio" << 17 << "rising" << 0 << false;
    QTest::newRow("unknown kind") << "usb" << 17 << "rising" << 1 << false;
    QTest::newRow("simulated") << "simulated" << -1 << "falling" << 1 << true;
}

void TstGuider::configIsChecked()
{
    QFETCH(QString, kind); QFETCH(int, line); QFETCH(QString, edge); QFETCH(int, pulses); QFETCH(bool, valid);
    RowCounterConfig c;
    c.kind = kind; c.line = line; c.edge = edge; c.pulsesPerPass = pulses;
    QCOMPARE(c.problem().isEmpty(), valid);
    QString error;
    RowCounterSource *source = createRowCounter(c, &error);
    QCOMPARE(error.isEmpty(), valid);
    QCOMPARE(source != nullptr, valid && kind != QLatin1String("manual"));
    delete source;
}

void TstGuider::configIsSaved()
{
    RowCounterConfig c;
    c.kind = QStringLiteral("gpio"); c.chip = QStringLiteral("gpiochip4"); c.line = 23; c.edge = QStringLiteral("both");
    c.pull = QStringLiteral("down"); c.debounceMs = 12; c.pulsesPerPass = 6;
    QSettings s(QStringLiteral("Stitchly2D"), QStringLiteral("guider"));
    c.save(s);
    RowCounterConfig back;
    back.load(s);
    QCOMPARE(back.kind, c.kind);
    QCOMPARE(back.chip, c.chip);
    QCOMPARE(back.line, 23);
    QCOMPARE(back.edge, c.edge);
    QCOMPARE(back.pull, c.pull);
    QCOMPARE(back.debounceMs, 12);
    QCOMPARE(back.pulsesPerPass, 6);
    RowCounterConfig fresh;
    s.clear();
    fresh.load(s);
    QCOMPARE(fresh.kind, QStringLiteral("manual"));        // nothing saved: buttons only
}

void TstGuider::simulatedCounterEmitsRows()
{
    SimulatedRowCounter c(0, 2);
    QSignalSpy rows(&c, &RowCounterSource::passStepped);
    c.injectPulse();                                       // not running yet: ignored
    QVERIFY(c.start());
    QCOMPARE(c.state(), RowCounterSource::State::Running);
    c.injectPulse();
    QCOMPARE(rows.count(), 0);
    c.injectPulse();
    QCOMPARE(rows.count(), 1);
    QCOMPARE(rows.first().first().toInt(), 1);
    c.injectPulse(-1);
    c.injectPulse(-1);
    QCOMPARE(rows.last().first().toInt(), -1);
    c.stop();
    QCOMPARE(c.state(), RowCounterSource::State::Stopped);

    SimulatedRowCounter timed(5, 1);                       // by itself, every 5 ms
    QSignalSpy timedRows(&timed, &RowCounterSource::passStepped);
    QVERIFY(timed.start());
    QTRY_VERIFY_WITH_TIMEOUT(timedRows.count() >= 3, 2000);
}

void TstGuider::windowFollowsCounter()
{
    GuideWindow w;
    auto *counter = new SimulatedRowCounter(0, 1);
    w.setRowCounter(counter);                              // before a pattern is open: nothing to move
    QVERIFY(counter->start());
    counter->injectPulse();
    QCOMPARE(w.row(), 0);
    QVERIFY(w.openFile(shirt()));
    counter->injectPulse();
    counter->injectPulse();
    QCOMPARE(w.row(), 2);
    counter->injectPulse(-1);
    QCOMPARE(w.row(), 1);
    w.nextRow();                                           // the buttons still work and the counter carries on from there
    counter->injectPulse();
    QCOMPARE(w.row(), 3);
    for (int i = 0; i < 5; ++i) counter->injectPulse(-1);  // never below the cast-on
    QCOMPARE(w.row(), 0);
    w.setRowCounter(nullptr);
    QVERIFY(!w.rowCounter());
}

void TstGuider::gpioFailsCleanly()
{
    RowCounterConfig c;
    c.kind = QStringLiteral("gpio");
    c.chip = QStringLiteral("/nonexistent/gpiochip99");
    c.line = 17;
    QString error;
    RowCounterSource *source = createRowCounter(c, &error);
    QVERIFY(source);
    QSignalSpy states(source, &RowCounterSource::stateChanged);
    QVERIFY(!source->start(&error));
    QVERIFY(!error.isEmpty());
    QCOMPARE(source->state(), RowCounterSource::State::Error);
    QCOMPARE(states.count(), 1);
    // The window shows the problem and keeps working
    GuideWindow w;
    w.setRowCounter(source);
    QVERIFY(w.openFile(shirt()));
    w.nextRow();
    QCOMPARE(w.row(), 1);
    qInfo() << "GPIO support in this build:" << GpioRowCounter::available();
}

void TstGuider::stepperClamps()
{
    StepperRow r(QStringLiteral("x"), 1, 10, 3);
    QSignalSpy changed(&r, &StepperRow::changed);
    QCOMPARE(r.value(), 1);
    r.setValue(100);
    QCOMPARE(r.value(), 10);
    r.setValue(-4);
    QCOMPARE(r.value(), 1);
    QCOMPARE(changed.count(), 2);
    r.setValue(1);                         // no change, no signal
    QCOMPARE(changed.count(), 2);
    const auto buttons = r.findChildren<QPushButton *>();
    QCOMPARE(buttons.size(), 2);
    buttons.last()->click();               // plus = one step
    QCOMPARE(r.value(), 4);
    buttons.first()->click();
    buttons.first()->click();
    QCOMPARE(r.value(), 1);                // never below the minimum
}

void TstGuider::choiceAddsUnknownValue()
{
    ChoiceRow c(QStringLiteral("x"));
    c.addChoice(QStringLiteral("A"), QStringLiteral("a"));
    c.addChoice(QStringLiteral("B"), QStringLiteral("b"));
    QCOMPARE(c.value(), QStringLiteral("a"));
    c.setValue(QStringLiteral("b"));
    QCOMPARE(c.value(), QStringLiteral("b"));
    c.setValue(QStringLiteral("gpiochip9"));       // e.g. a chip that is not plugged in now
    QCOMPARE(c.value(), QStringLiteral("gpiochip9"));
    QCOMPARE(c.findChildren<QPushButton *>().size(), 3);
}

void TstGuider::settingsDialogRoundTrip()
{
    RowCounterConfig in;
    in.kind = GpioRowCounter::available() ? QStringLiteral("gpio") : QStringLiteral("simulated");
    in.chip = QStringLiteral("gpiochip4"); in.line = 23; in.edge = QStringLiteral("both"); in.pull = QStringLiteral("down");
    in.debounceMs = 12; in.pulsesPerPass = 6; in.simulatedPeriodMs = 300;
    SettingsDialog dialog(in);
    const RowCounterConfig out = dialog.config();
    QCOMPARE(out.kind, in.kind);
    QCOMPARE(out.chip, in.chip);
    QCOMPARE(out.line, 23);
    QCOMPARE(out.edge, in.edge);
    QCOMPARE(out.pull, in.pull);
    QCOMPARE(out.debounceMs, 12);
    QCOMPARE(out.pulsesPerPass, 6);
    QCOMPARE(out.simulatedPeriodMs, 300);
    QVERIFY(out.problem().isEmpty());
    // Defaults of a fresh config give a usable dialog: buttons only, and a GPIO pin is preset
    SettingsDialog fresh{RowCounterConfig()};
    QCOMPARE(fresh.config().kind, QStringLiteral("manual"));
    QVERIFY(fresh.config().line >= 0);
}

void TstGuider::settingsDialogTestCountsPulses()
{
    RowCounterConfig c;
    c.kind = QStringLiteral("simulated"); c.simulatedPeriodMs = 5; c.pulsesPerPass = 2;
    SettingsDialog dialog(c);
    dialog.show();
    QPushButton *test = nullptr;
    for (QPushButton *b : dialog.findChildren<QPushButton *>()) if (b->text() == QLatin1String("Test")) test = b;
    QVERIFY(test);
    QVERIFY(test->isVisible());
    test->click();
    QCOMPARE(test->text(), QStringLiteral("Stop test"));
    bool counted = false;
    QTRY_VERIFY_WITH_TIMEOUT(([&] {
        for (QLabel *l : dialog.findChildren<QLabel *>())
            if (l->text().startsWith(QLatin1String("Listening:"))) {
                const QStringList w = l->text().split(' ');         // "Listening: N pulses, M rows"
                counted = w.value(1).toInt() >= 4 && w.value(3).toInt() >= 2;
            }
        return counted;
    }()), 3000);
    test->click();
    QCOMPARE(test->text(), QStringLiteral("Test"));
    // A test that cannot start shows why and stays stopped
    RowCounterConfig bad;
    bad.kind = QStringLiteral("gpio"); bad.chip = QStringLiteral("/nonexistent/gpiochip99"); bad.line = 5;
    if (GpioRowCounter::available())
    {
        SettingsDialog d2(bad);
        d2.show();
        QPushButton *t2 = nullptr;
        for (QPushButton *b : d2.findChildren<QPushButton *>()) if (b->text() == QLatin1String("Test")) t2 = b;
        QVERIFY(t2);
        t2->click();
        QCOMPARE(t2->text(), QStringLiteral("Test"));
        bool shown = false;
        for (QLabel *l : d2.findChildren<QLabel *>()) shown = shown || l->text().contains(QLatin1String("/nonexistent/gpiochip99"));
        QVERIFY(shown);
    }
}

void TstGuider::settingsDialogFitsSmallScreen()
{
    qputenv("GUIDER_UNIT", "9");
    applyGuideStyle(*qApp);
    RowCounterConfig c;
    c.kind = GpioRowCounter::available() ? QStringLiteral("gpio") : QStringLiteral("simulated");
    SettingsDialog dialog(c);
    dialog.resize(800, 480);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    // OK and Cancel are always reachable, whatever the page holds
    int reachable = 0;
    for (QPushButton *b : dialog.findChildren<QPushButton *>())
    {
        if ((b->text() == QLatin1String("OK") || b->text() == QLatin1String("Cancel")))
        {
            const QRect r(b->mapTo(&dialog, QPoint()), b->size());
            QVERIFY(dialog.rect().contains(r));
            QVERIFY(r.height() >= 9 * 2);
            ++reachable;
        }
    }
    QCOMPARE(reachable, 2);
    // GUIDER_TEST_SHOTS=dir saves a picture of the dialog, for a look by eye
    if (qEnvironmentVariableIsSet("GUIDER_TEST_SHOTS"))
        dialog.grab().save(qEnvironmentVariable("GUIDER_TEST_SHOTS") + QStringLiteral("/settings_800x480.png"));
    qunsetenv("GUIDER_UNIT");
}

void TstGuider::applyConfigReplacesCounter()
{
    GuideWindow w;
    QVERIFY(w.openFile(shirt()));
    QVERIFY(!w.rowCounter());
    RowCounterConfig sim;
    sim.kind = QStringLiteral("simulated"); sim.simulatedPeriodMs = 0;
    QString error;
    QVERIFY2(w.applyCounterConfig(sim, true, &error), qPrintable(error));
    auto *counter = qobject_cast<SimulatedRowCounter *>(w.rowCounter());
    QVERIFY(counter);
    QCOMPARE(counter->state(), RowCounterSource::State::Running);
    counter->injectPulse();
    QCOMPARE(w.row(), 1);
    // Saved for the next start
    RowCounterConfig back;
    QSettings s(QStringLiteral("Stitchly2D"), QStringLiteral("guider"));
    back.load(s);
    QCOMPARE(back.kind, QStringLiteral("simulated"));
    // A wrong config is refused and changes nothing
    RowCounterConfig bad;
    bad.kind = QStringLiteral("gpio");          // no line
    QVERIFY(!w.applyCounterConfig(bad, true, &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(w.rowCounter() == counter);
    back.load(s);
    QCOMPARE(back.kind, QStringLiteral("simulated"));
    // Buttons only removes the counter
    QVERIFY(w.applyCounterConfig(RowCounterConfig(), false, &error));
    QVERIFY(!w.rowCounter());
    QCOMPARE(w.counterConfig().kind, QStringLiteral("manual"));
}

void TstGuider::themeNamesRoundTrip()
{
    for (ThemeChoice c : {ThemeChoice::System, ThemeChoice::Light, ThemeChoice::Dark})
        QCOMPARE(themeChoiceFromName(themeChoiceName(c)), c);
    QCOMPARE(themeChoiceFromName(QStringLiteral("nonsense")), ThemeChoice::System);
    QCOMPARE(themeChoiceFromName(QString()), ThemeChoice::System);
    const QColor mid = blendColors(Qt::black, Qt::white, 0.5);
    QVERIFY(qAbs(mid.red() - 128) <= 1);
    QCOMPARE(blendColors(Qt::red, Qt::blue, 0.0), QColor(Qt::red));
    QCOMPARE(blendColors(Qt::red, Qt::blue, 1.0), QColor(Qt::blue));
}

void TstGuider::themeFollowsSystem()
{
    QCOMPARE(guideThemeChoice(), ThemeChoice::System);         // the default
    QVERIFY(guideThemeIsDark());                               // the system says nothing: dark, the look guider always had
    QSignalSpy changed(GuideThemeNotifier::instance(), &GuideThemeNotifier::changed);
    pretendSystemColorScheme(Qt::ColorScheme::Light);
    QVERIFY(!guideThemeIsDark());
    QCOMPARE(guideTheme().window, lightGuideTheme().window);
    QVERIFY(changed.count() >= 1);                              // following: restyled when the system switched
    changed.clear();
    pretendSystemColorScheme(Qt::ColorScheme::Dark);
    QVERIFY(guideThemeIsDark());
    QCOMPARE(guideTheme().window, darkGuideTheme().window);
    QVERIFY(changed.count() >= 1);
    // A fixed choice ignores the system and is not restyled by it
    setGuideThemeChoice(ThemeChoice::Light);
    changed.clear();
    pretendSystemColorScheme(Qt::ColorScheme::Dark);
    QVERIFY(!guideThemeIsDark());
    QCOMPARE(changed.count(), 0);
    setGuideThemeChoice(ThemeChoice::System);
    QVERIFY(guideThemeIsDark());                                // back to following: the pretended dark
    pretendSystemColorScheme(Qt::ColorScheme::Unknown, false);
}

void TstGuider::themeChoiceIsSavedAndApplied()
{
    qputenv("GUIDER_UNIT", "20");
    setGuideThemeChoice(ThemeChoice::Dark);
    QCOMPARE(guideThemeChoice(), ThemeChoice::Dark);
    QCOMPARE(QSettings(QStringLiteral("Stitchly2D"), QStringLiteral("guider")).value(QStringLiteral("theme")).toString(), QStringLiteral("dark"));
    QVERIFY(qApp->styleSheet().contains(darkGuideTheme().window.name()));
    setGuideThemeChoice(ThemeChoice::Light);
    QVERIFY(qApp->styleSheet().contains(lightGuideTheme().window.name()));
    QVERIFY(!qApp->styleSheet().contains(darkGuideTheme().window.name()));
    // The rolling text repaints in the new colors
    GuideWindow w;
    QVERIFY(w.openFile(shirt()));
    w.resize(1000, 600);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto *view = w.findChild<StepView *>();
    QCOMPARE(view->grab().toImage().pixelColor(2, view->height() - 2), lightGuideTheme().view);
    setGuideThemeChoice(ThemeChoice::Dark);
    QCOMPARE(view->grab().toImage().pixelColor(2, view->height() - 2), darkGuideTheme().view);
    setGuideThemeChoice(ThemeChoice::System);
    qunsetenv("GUIDER_UNIT");
}

void TstGuider::buttonsStandOutInEveryTheme_data()
{
    QTest::addColumn<int>("choice");
    QTest::newRow("dark") << int(ThemeChoice::Dark);
    QTest::newRow("light") << int(ThemeChoice::Light);
}

void TstGuider::buttonsStandOutInEveryTheme()
{
    QFETCH(int, choice);
    qputenv("GUIDER_UNIT", "20");
    setGuideThemeChoice(ThemeChoice(choice));
    // A button must be easy to tell from the window around it: contrast of the button and its border against the dialog
    auto luminance = [](const QColor &c) { return 0.2126 * c.redF() + 0.7152 * c.greenF() + 0.0722 * c.blueF(); };
    const GuideTheme t = guideTheme();
    QVERIFY2(qAbs(luminance(t.button) - luminance(t.window)) >= 0.06, "button color too close to the window");
    QVERIFY2(qAbs(luminance(t.border) - luminance(t.window)) >= 0.3, "button border too faint");
    QVERIFY2(qAbs(luminance(t.text) - luminance(t.window)) >= 0.6, "text contrast");
    QVERIFY2(qAbs(luminance(t.text) - luminance(t.button)) >= 0.5, "button text contrast");
    QVERIFY2(qAbs(luminance(t.accentText) - luminance(t.accent)) >= 0.4, "chosen choice contrast");
    // and it is really painted that way: the Browse button in the open dialog differs from the dialog background
    OpenDialog open({}, QString());
    open.show();
    QVERIFY(QTest::qWaitForWindowExposed(&open));
    QPushButton *browse = nullptr;
    for (QPushButton *b : open.findChildren<QPushButton *>()) if (b->text().startsWith(QLatin1String("Browse"))) browse = b;
    QVERIFY(browse);
    const QImage image = open.grab().toImage();
    const QPoint inside = browse->mapTo(&open, QPoint(browse->width() / 2, browse->height() - 6));
    QCOMPARE(image.pixelColor(inside), t.button);
    QCOMPARE(image.pixelColor(QPoint(2, inside.y())), t.window);                // the margin left of the button
    qunsetenv("GUIDER_UNIT");
    setGuideThemeChoice(ThemeChoice::System);
}

void TstGuider::settingsDialogChoosesTheme()
{
    setGuideThemeChoice(ThemeChoice::Light);
    SettingsDialog dialog{RowCounterConfig()};
    QCOMPARE(dialog.themeChoice(), ThemeChoice::Light);         // shows what is set now
    dialog.show();
    QPushButton *dark = nullptr;
    for (QPushButton *b : dialog.findChildren<QPushButton *>()) if (b->text() == QLatin1String("Dark")) dark = b;
    QVERIFY(dark);
    dark->click();
    QCOMPARE(dialog.themeChoice(), ThemeChoice::Dark);
    QCOMPARE(guideThemeChoice(), ThemeChoice::Light);           // only OK applies it
    setGuideThemeChoice(ThemeChoice::System);
}

void TstGuider::tubularRowTakesTwoPasses()
{
    QTemporaryDir dir;
    GuideWindow w;
    QString error;
    QVERIFY2(w.openFile(projectFile(dir, stitchcore::KnitMethod::DoubleBedMachine), &error), qPrintable(error));
    QCOMPARE(w.job().pieces.at(w.piece()).name, QStringLiteral("BackPanel"));
    QCOMPARE(w.passesInRow(0), 1);                    // cast on
    QCOMPARE(w.passesInRow(1), 2);                    // front bed, rear bed
    QCOMPARE(w.passesInRow(w.rowCount() + 1), 1);     // bind off
    RowCounterConfig sim;
    sim.kind = QStringLiteral("simulated"); sim.simulatedPeriodMs = 0;
    QVERIFY(w.applyCounterConfig(sim, false));
    auto *counter = qobject_cast<SimulatedRowCounter *>(w.rowCounter());
    QVERIFY(counter);
    auto at = [&](int row, int pass) { return w.row() == row && w.pass() == pass; };
    QVERIFY(at(0, 0));
    counter->injectPulse();                           // cast on done
    QVERIFY2(at(1, 0), qPrintable(QStringLiteral("%1/%2").arg(w.row()).arg(w.pass())));
    counter->injectPulse();                           // front bed pass
    QVERIFY(at(1, 1));
    counter->injectPulse();                           // rear bed pass: the row is finished
    QVERIFY(at(2, 0));
    counter->injectPulse(-1);                         // and back, pass by pass
    QVERIFY(at(1, 1));
    counter->injectPulse(-1);
    QVERIFY(at(1, 0));
    counter->injectPulse(-1);
    QVERIFY(at(0, 0));
    counter->injectPulse(-1);                         // nothing before the cast on
    QVERIFY(at(0, 0));
    // to the end: 1 + 2 * rows passes get to the bind-off, and no further
    for (int i = 0; i < 1 + 2 * w.rowCount(); ++i) counter->injectPulse();
    QVERIFY(at(w.rowCount() + 1, 0));
    counter->injectPulse();
    QVERIFY(at(w.rowCount() + 1, 0));
}

void TstGuider::colourRowsTakeOnePassPerColour()
{
    QTemporaryDir dir;
    {   // flat double-bed, two colours in every row: two passes
        GuideWindow w;
        QVERIFY(w.openFile(projectFile(dir, stitchcore::KnitMethod::DoubleBedFlat, QStringLiteral("Checks 2x2"))));
        QCOMPARE(w.passesInRow(1), 2);
        QCOMPARE(w.passesInRow(2), 2);
        QCOMPARE(w.passesInRow(0), 1);
    }
    {   // flat double-bed, plain: one pass
        GuideWindow w;
        QVERIFY(w.openFile(projectFile(dir, stitchcore::KnitMethod::DoubleBedFlat)));
        QCOMPARE(w.passesInRow(1), 1);
    }
    {   // by hand: the colours are worked within one pass
        GuideWindow w;
        QVERIFY(w.openFile(projectFile(dir, stitchcore::KnitMethod::Flat, QStringLiteral("Checks 2x2"))));
        QCOMPARE(w.passesInRow(1), 1);
    }
    {   // tubular double-bed with two colours: colours x beds
        GuideWindow w;
        QVERIFY(w.openFile(projectFile(dir, stitchcore::KnitMethod::DoubleBedMachine, QStringLiteral("Checks 2x2"))));
        QCOMPARE(w.passesInRow(1), 4);
    }
}

void TstGuider::handMovesRestartThePass()
{
    QTemporaryDir dir;
    GuideWindow w;
    QVERIFY(w.openFile(projectFile(dir, stitchcore::KnitMethod::DoubleBedMachine)));
    RowCounterConfig sim;
    sim.kind = QStringLiteral("simulated"); sim.simulatedPeriodMs = 0; sim.pulsesPerPass = 2;
    QVERIFY(w.applyCounterConfig(sim, false));
    auto *counter = qobject_cast<SimulatedRowCounter *>(w.rowCounter());
    counter->injectPulse(); counter->injectPulse();   // 2 pulses = the cast-on pass
    QCOMPARE(w.row(), 1);
    counter->injectPulse(); counter->injectPulse();   // front pass
    QCOMPARE(w.pass(), 1);
    w.nextRow();                                      // by hand: row 2, first pass
    QCOMPARE(w.row(), 2);
    QCOMPARE(w.pass(), 0);
    counter->injectPulse();                           // one pulse is not a pass yet ...
    QCOMPARE(w.pass(), 0);
    w.nextRow();                                      // ... and a hand move forgets it
    counter->injectPulse();
    QCOMPARE(w.pass(), 0);
    counter->injectPulse();
    QCOMPARE(w.pass(), 1);
    // jumping to the same row again also starts at its first pass
    w.setRow(w.row());
    QCOMPARE(w.pass(), 0);
}

void TstGuider::rowLabelShowsThePasses()
{
    QTemporaryDir dir;
    auto rowLabel = [](GuideWindow &w) {
        for (QLabel *l : w.findChildren<QLabel *>()) if (l->text().contains(QLatin1String("Row")) || l->text().contains(QLatin1String("Cast on")) || l->text().contains(QLatin1String("Bind off"))) return l;
        return static_cast<QLabel *>(nullptr);
    };
    GuideWindow tube;
    QVERIFY(tube.openFile(projectFile(dir, stitchcore::KnitMethod::DoubleBedMachine)));
    QLabel *label = rowLabel(tube);
    QVERIFY(label);
    QVERIFY(!label->text().contains('['));            // cast on: one plain pass, nothing to show
    tube.setRow(13);
    const QString n = QString::number(tube.rowCount());
    QVERIFY2(label->text().contains(QStringLiteral("[<b><u>front</u></b>/rear]")), qPrintable(label->text()));
    QVERIFY(label->text().contains(QStringLiteral("Round 13 / ") + n));       // a tube is knitted in rounds
    RowCounterConfig sim;
    sim.kind = QStringLiteral("simulated"); sim.simulatedPeriodMs = 0;
    QVERIFY(tube.applyCounterConfig(sim, false));
    qobject_cast<SimulatedRowCounter *>(tube.rowCounter())->injectPulse();    // the front pass is done
    QVERIFY2(label->text().contains(QStringLiteral("[front/<b><u>rear</u></b>]")), qPrintable(label->text()));
    QVERIFY(label->text().indexOf("[") < label->text().indexOf("Round 13"));

    GuideWindow colours;
    QVERIFY(colours.openFile(projectFile(dir, stitchcore::KnitMethod::DoubleBedFlat, QStringLiteral("Checks 2x2"))));
    QLabel *colourLabel = rowLabel(colours);
    colours.setRow(16);
    QVERIFY2(colourLabel->text().contains(QStringLiteral("[<b><u>A</u></b>,B]")), qPrintable(colourLabel->text()));
    QVERIFY(colourLabel->text().contains(QStringLiteral("Row 16 / ") + QString::number(colours.rowCount())));
    QVERIFY(colours.applyCounterConfig(sim, false));
    qobject_cast<SimulatedRowCounter *>(colours.rowCounter())->injectPulse();
    QVERIFY2(colourLabel->text().contains(QStringLiteral("[A,<b><u>B</u></b>]")), qPrintable(colourLabel->text()));

    GuideWindow plain;                                // a plain hand-knitted row has no bracket at all
    QVERIFY(plain.openFile(shirt()));
    plain.setRow(5);
    QVERIFY(!rowLabel(plain)->text().contains('['));
}

void TstGuider::looksOfDialogs()
{
    // Pictures for a look by eye: GUIDER_TEST_SHOTS=dir
    if (!qEnvironmentVariableIsSet("GUIDER_TEST_SHOTS"))
        QSKIP("set GUIDER_TEST_SHOTS to a directory to save pictures");
    const QString dir = qEnvironmentVariable("GUIDER_TEST_SHOTS");
    qputenv("GUIDER_UNIT", "20");
    QFile::copy(shirt(), dir + QStringLiteral("/recent.sm2d"));
    for (ThemeChoice choice : {ThemeChoice::Dark, ThemeChoice::Light})
    {
        setGuideThemeChoice(choice);
        const QString name = themeChoiceName(choice);
        OpenDialog open({dir + QStringLiteral("/recent.sm2d"), shirt()}, dir);
        open.show();
        QVERIFY(QTest::qWaitForWindowExposed(&open));
        open.grab().save(dir + QStringLiteral("/open_") + name + QStringLiteral(".png"));
        GuideWindow w;
        QVERIFY(w.openFile(shirt()));
        RowCounterConfig sim;
        sim.kind = QStringLiteral("simulated"); sim.simulatedPeriodMs = 0;
        w.applyCounterConfig(sim, false);
        w.setRow(3);
        w.resize(1280, 720);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.grab().save(dir + QStringLiteral("/window_") + name + QStringLiteral(".png"));
        QFileDialog files(nullptr, QStringLiteral("Open"), dir);
        files.setOption(QFileDialog::DontUseNativeDialog);
        files.resize(900, 600);
        files.show();
        QVERIFY(QTest::qWaitForWindowExposed(&files));
        files.grab().save(dir + QStringLiteral("/files_") + name + QStringLiteral(".png"));
        files.close();
        SettingsDialog settings{RowCounterConfig()};
        settings.show();
        QVERIFY(QTest::qWaitForWindowExposed(&settings));
        settings.grab().save(dir + QStringLiteral("/settings_") + name + QStringLiteral(".png"));
    }
    {   // the widest top bar: tubular double-bed with two colours, on a small screen
        QTemporaryDir tmp;
        for (int unit : {20, 9})
        {
            qputenv("GUIDER_UNIT", QByteArray::number(unit));
            setGuideThemeChoice(ThemeChoice::Dark);
            GuideWindow w;
            QVERIFY(w.openFile(projectFile(tmp, stitchcore::KnitMethod::DoubleBedMachine, QStringLiteral("Checks 2x2"))));
            RowCounterConfig sim;
            sim.kind = QStringLiteral("simulated"); sim.simulatedPeriodMs = 0;
            w.applyCounterConfig(sim, false);
            w.setRow(13);
            qobject_cast<SimulatedRowCounter *>(w.rowCounter())->injectPulse();
            qobject_cast<SimulatedRowCounter *>(w.rowCounter())->injectPulse();
            w.resize(unit == 20 ? QSize(1920, 1080) : QSize(800, 480));
            w.show();
            QVERIFY(QTest::qWaitForWindowExposed(&w));
            w.grab().save(dir + QStringLiteral("/passes_%1.png").arg(unit));
        }
    }
    setGuideThemeChoice(ThemeChoice::System);
    qunsetenv("GUIDER_UNIT");
}

void TstGuider::cursorFollowsTouchScreen()
{
    GuideWindow w;
    w.updateCursor();
    QCOMPARE(w.cursor().shape() == Qt::BlankCursor, GuideWindow::hasTouchScreen());
}

void TstGuider::blockButtons()
{
    GuideWindow w;
    QVERIFY(w.openFile(shirt()));
    w.show();
    auto *nextBlock = w.findChild<QPushButton *>("nextBlockButton");
    auto *prevBlock = w.findChild<QPushButton *>("previousBlockButton");
    QVERIFY(nextBlock && prevBlock);
    QVERIFY(!prevBlock->isEnabled());                 // at the start
    nextBlock->click();
    const int first = w.row();
    QVERIFY(first > 0);
    nextBlock->click();
    QVERIFY(w.row() > first);
    prevBlock->click();
    QCOMPARE(w.row(), first);                         // the same as Page Up
    w.setRow(w.rowCount() + 1);
    QVERIFY(!nextBlock->isEnabled());                 // after the bind-off
    QVERIFY(prevBlock->isEnabled());
}

int main(int argc, char *argv[])
{
    Q_INIT_RESOURCE(schema);
    Q_INIT_RESOURCE(icon);
    Q_INIT_RESOURCE(theme);
    Q_INIT_RESOURCE(flags);
    Q_INIT_RESOURCE(sounds);
    Q_INIT_RESOURCE(diagrams);
    qputenv("QT_QPA_PLATFORM", "offscreen");
    // The tests must not touch the user's settings or catalog.
    QTemporaryDir isolated;
    qputenv("XDG_CONFIG_HOME", (isolated.path() + QStringLiteral("/config")).toUtf8());
    Application2D app(argc, argv);
    TstGuider test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_guider.moc"
