// Drives the yarn program's window on the offscreen platform: load, edit, save, and the protection of the file.
#include <QtTest>

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFile>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTranslator>

#include "../../app/yarnbox/move_dialog.h"
#include "../../app/yarnbox/yarnbox_window.h"
#include "../../libs/yarnui/yarn_inventory_widget.h"

using namespace stitchcore;

namespace
{
Yarn makeYarn(const QString &name)
{
    Yarn y;
    y.id = Yarn::newId();
    y.brand = "Woolly";
    y.name = name;
    y.metersPerSkein = 200;
    y.skeinsInStock = 2;
    return y;
}

/** Translates the built-in stitch names the way a language file would. */
class StitchNameTranslator : public QTranslator
{
public:
    QString translate(const char *context, const char *source, const char *, int) const override
    {
        if (QLatin1String(context) != QLatin1String("StitchType")) return QString();
        if (QLatin1String(source) == QLatin1String("Stockinette")) return QStringLiteral("Glatt rechts");
        if (QLatin1String(source) == QLatin1String("Garter")) return QStringLiteral("Kraus rechts");
        return QString();
    }
    bool isEmpty() const override { return false; }
};
}

class TstYarnbox : public QObject
{
    Q_OBJECT
private slots:
    void startsEmptyWithoutAFile();
    void editAndSave();
    void reloadAndUnsavedChanges();
    void changedFileIsNotOverwrittenSilently();
    void unreadableFileIsNotOverwritten();
    void invalidYarnIsNotSaved();
    void stitchNamesAreTranslatedButSavedInEnglish();
    void swatchTypeConvertsTheNumbers();
    void boxesAndMovingYarns();
    void moveDialog();
};

void TstYarnbox::startsEmptyWithoutAFile()
{
    QTemporaryDir dir;
    YarnboxWindow w(dir.filePath("sub/yarns.json"), {"Stockinette"});
    QString error;
    QVERIFY2(w.load(&error), qPrintable(error));
    QCOMPARE(w.inventory().size(), 0);
    QVERIFY(!w.isModified());
}

void TstYarnbox::editAndSave()
{
    QTemporaryDir dir;
    const QString file = dir.filePath("config/yarns.json");            // the folder does not exist yet
    YarnboxWindow w(file, {"Stockinette", "Garter"});
    QVERIFY(w.load());
    w.editor()->findChild<QPushButton *>("addYarnButton")->click();
    QVERIFY(w.isModified());
    QVERIFY(w.windowTitle().contains("yarns.json"));
    auto *name = w.editor()->findChild<QLineEdit *>("yarnName");
    name->setText(QString());
    QTest::keyClicks(name, "Soft");
    w.editor()->findChild<QDoubleSpinBox *>("yarnMeters")->setValue(150);
    QString error;
    QVERIFY2(w.save(&error), qPrintable(error));
    QVERIFY(!w.isModified());
    YarnInventory saved;
    QVERIFY2(YarnInventory::load(file, saved, &error), qPrintable(error));
    QCOMPARE(saved.size(), 1);
    QCOMPARE(saved.yarns().first().name, QString("Soft"));
    QCOMPARE(saved.yarns().first().metersPerSkein, 150.0);
    // a second window on the file sees it
    YarnboxWindow other(file, {"Stockinette"});
    QVERIFY(other.load());
    QCOMPARE(other.inventory().size(), 1);
}

void TstYarnbox::reloadAndUnsavedChanges()
{
    QTemporaryDir dir;
    const QString file = dir.filePath("yarns.json");
    YarnInventory inv;
    inv.set(makeYarn("One"));
    QVERIFY(inv.save(file));
    YarnboxWindow w(file, {"Stockinette"});
    QVERIFY(w.load());
    QCOMPARE(w.inventory().size(), 1);
    w.editor()->findChild<QPushButton *>("addYarnButton")->click();
    QCOMPARE(w.inventory().size(), 2);
    // unsaved changes: cancel keeps them, discard drops them
    YarnboxWindow::SaveChoice choice = YarnboxWindow::SaveChoice::Cancel;
    int asked = 0;
    w.setSavePrompt([&]() { ++asked; return choice; });
    w.reload();
    QCOMPARE(asked, 1);
    QCOMPARE(w.inventory().size(), 2);
    QVERIFY(w.isModified());
    choice = YarnboxWindow::SaveChoice::Discard;
    w.reload();
    QCOMPARE(w.inventory().size(), 1);
    QVERIFY(!w.isModified());
    // closing with changes: save writes the file
    w.editor()->findChild<QPushButton *>("addYarnButton")->click();
    choice = YarnboxWindow::SaveChoice::Save;
    QVERIFY(w.maybeSave());
    QVERIFY(!w.isModified());
    YarnInventory saved;
    QVERIFY(YarnInventory::load(file, saved));
    QCOMPARE(saved.size(), 2);
    // nothing changed: nothing is asked
    asked = 0;
    QVERIFY(w.maybeSave());
    QCOMPARE(asked, 0);
}

void TstYarnbox::changedFileIsNotOverwrittenSilently()
{
    QTemporaryDir dir;
    const QString file = dir.filePath("yarns.json");
    YarnInventory inv;
    const QString id = inv.set(makeYarn("Stock"));
    QVERIFY(inv.save(file));
    YarnboxWindow w(file, {"Stockinette"});
    QVERIFY(w.load());
    // the guider takes yarn from the stock meanwhile
    QTest::qSleep(1100);                                        // file times may have a resolution of a second
    Yarn *y = inv.find(id);
    QVERIFY(consumeYarn(*y, 300));
    QVERIFY(inv.save(file));
    w.editor()->findChild<QPushButton *>("addYarnButton")->click();
    bool overwrite = false;
    int asked = 0;
    w.setOverwritePrompt([&](const QString &) { ++asked; return overwrite; });
    QString error;
    QVERIFY(!w.save(&error));
    QCOMPARE(asked, 1);
    QVERIFY(w.isModified());
    YarnInventory onDisk;
    QVERIFY(YarnInventory::load(file, onDisk));
    QCOMPARE(onDisk.size(), 1);                                 // untouched
    QCOMPARE(onDisk.find(id)->stockMeters(), 100.0);
    overwrite = true;
    QVERIFY(w.save(&error));
    QVERIFY(YarnInventory::load(file, onDisk));
    QCOMPARE(onDisk.size(), 2);
    // after saving, the next save does not ask again
    QVERIFY(w.save());
    QCOMPARE(asked, 2);
}

void TstYarnbox::unreadableFileIsNotOverwritten()
{
    QTemporaryDir dir;
    const QString file = dir.filePath("yarns.json");
    QFile f(file);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("{ not valid");
    f.close();
    YarnboxWindow w(file, {"Stockinette"});
    QString error;
    QVERIFY(!w.load(&error));
    QVERIFY(!error.isEmpty());
    w.editor()->findChild<QPushButton *>("addYarnButton")->click();
    QVERIFY(!w.save(&error));
    QVERIFY(error.contains("not overwritten"));
    QFile again(file);
    QVERIFY(again.open(QIODevice::ReadOnly));
    QCOMPARE(again.readAll(), QByteArray("{ not valid"));
}

void TstYarnbox::invalidYarnIsNotSaved()
{
    QTemporaryDir dir;
    const QString file = dir.filePath("yarns.json");
    YarnboxWindow w(file, {"Stockinette"});
    QVERIFY(w.load());
    w.editor()->findChild<QPushButton *>("addYarnButton")->click();
    auto *name = w.editor()->findChild<QLineEdit *>("yarnName");
    name->setText("x");
    QTest::keyClick(name, Qt::Key_Backspace);                   // neither brand nor name
    QString error;
    QVERIFY(!w.save(&error));
    QVERIFY(!error.isEmpty());
    QVERIFY(!QFile::exists(file));
}

void TstYarnbox::stitchNamesAreTranslatedButSavedInEnglish()
{
    StitchNameTranslator translator;
    QCoreApplication::installTranslator(&translator);
    QTemporaryDir dir;
    const QString file = dir.filePath("yarns.json");
    YarnboxWindow w(file, {"Stockinette", "Garter", "My own stitch"});
    QVERIFY(w.load());
    w.editor()->findChild<QPushButton *>("addYarnButton")->click();
    w.editor()->findChild<QLineEdit *>("yarnName")->setText("Soft");
    w.editor()->findChild<QPushButton *>("addGaugeButton")->click();
    auto *gauges = w.editor()->findChild<QTableWidget *>("yarnGauges");
    QVERIFY(gauges->rowCount() > 0);
    auto *type = qobject_cast<QComboBox *>(gauges->cellWidget(gauges->rowCount() - 1, 0));
    QVERIFY(type);
    QCOMPARE(type->itemText(0), QString("Glatt rechts"));
    QCOMPARE(type->itemText(1), QString("Kraus rechts"));
    QCOMPARE(type->itemText(2), QString("My own stitch"));     // a user's name stays as it is
    type->setCurrentIndex(1);
    QString error;
    QVERIFY2(w.save(&error), qPrintable(error));
    QCoreApplication::removeTranslator(&translator);
    YarnInventory saved;
    QVERIFY2(YarnInventory::load(file, saved, &error), qPrintable(error));
    QVERIFY(saved.yarns().first().gaugeFor("Garter"));
    QVERIFY(!saved.yarns().first().gaugeFor("Kraus rechts"));
}

void TstYarnbox::swatchTypeConvertsTheNumbers()
{
    QTemporaryDir dir;
    const QString file = dir.filePath("yarns.json");
    YarnboxWindow w(file, {"Stockinette", "Garter"});
    QVERIFY(w.load());
    w.editor()->findChild<QPushButton *>("addYarnButton")->click();
    w.editor()->findChild<QLineEdit *>("yarnName")->setText("Soft");
    w.editor()->findChild<QPushButton *>("addGaugeButton")->click();
    auto *gauges = w.editor()->findChild<QTableWidget *>("yarnGauges");
    const int row = gauges->rowCount() - 1;
    auto *swatch = qobject_cast<QComboBox *>(gauges->cellWidget(row, 1));
    auto *stitches = qobject_cast<QDoubleSpinBox *>(gauges->cellWidget(row, 2));
    auto *rows = qobject_cast<QDoubleSpinBox *>(gauges->cellWidget(row, 3));
    QVERIFY(swatch && stitches && rows);
    QCOMPARE(swatch->count(), 4);

    // a German swatch of 20 stitches and 25 rows on 10 cm
    swatch->setCurrentIndex(swatch->findData(static_cast<int>(SwatchType::German)));
    stitches->setValue(20);
    rows->setValue(25);
    // the same swatch in mm per stitch and row
    swatch->setCurrentIndex(swatch->findData(static_cast<int>(SwatchType::Internal)));
    QCOMPARE(stitches->value(), 5.0);
    QCOMPARE(rows->value(), 4.0);
    QVERIFY(stitches->suffix().contains("mm"));
    // and on 4 in
    swatch->setCurrentIndex(swatch->findData(static_cast<int>(SwatchType::US)));
    QCOMPARE(stitches->value(), 20.3);
    QCOMPARE(rows->value(), 25.4);
    // back to per 10 cm: no rounding drift, the stored size is still exact
    swatch->setCurrentIndex(swatch->findData(static_cast<int>(SwatchType::UK)));
    QCOMPARE(stitches->value(), 20.0);
    QCOMPARE(rows->value(), 25.0);

    QString error;
    QVERIFY2(w.save(&error), qPrintable(error));
    YarnInventory saved;
    QVERIFY2(YarnInventory::load(file, saved, &error), qPrintable(error));
    const YarnGauge &g = saved.yarns().first().gauges.last();
    QCOMPARE(g.swatch, SwatchType::UK);
    QCOMPARE(g.size.stitchWidthMm, 5.0);
    QCOMPARE(g.size.rowHeightMm, 4.0);
    // a reopened file shows the gauge in its own units
    YarnboxWindow other(file, {"Stockinette", "Garter"});
    QVERIFY(other.load());
    auto *table = other.editor()->findChild<QTableWidget *>("yarnGauges");
    QCOMPARE(qobject_cast<QComboBox *>(table->cellWidget(row, 1))->currentData().toInt(), static_cast<int>(SwatchType::UK));
    QCOMPARE(qobject_cast<QDoubleSpinBox *>(table->cellWidget(row, 2))->value(), 20.0);
}

void TstYarnbox::boxesAndMovingYarns()
{
    QTemporaryDir dir;
    const QString file = dir.filePath("yarns.json");
    YarnInventory inv;
    const QString id1 = inv.set(makeYarn("One"));
    const QString id2 = inv.set(makeYarn("Two"));
    QVERIFY(inv.save(file));
    YarnboxWindow w(file, {"Stockinette"});
    QVERIFY(w.load());
    QCOMPARE(w.boxes().size(), 1);
    auto *list = w.findChild<QListWidget *>("boxList");
    QCOMPARE(list->count(), 1);
    QVERIFY(!w.findChild<QPushButton *>("renameBoxButton")->isEnabled());   // not the main box

    // a new box is a file at once, and selected
    QString error;
    QVERIFY(!w.newBox("a/b", &error));
    QVERIFY2(w.newBox("Attic", &error), qPrintable(error));
    const QString attic = yarnBoxPath(file, "Attic");
    QVERIFY(QFile::exists(attic));
    QCOMPARE(w.currentBox(), 1);
    QCOMPARE(list->count(), 2);
    QCOMPARE(w.inventory().size(), 0);
    QVERIFY(!w.newBox("attic", &error));                       // taken
    // the box button asks for the name
    w.setNamePrompt([](const QString &, const QString &) { return QString("Sock yarn"); });
    w.findChild<QPushButton *>("newBoxButton")->click();
    QCOMPARE(w.boxes().size(), 3);
    QCOMPARE(w.boxes().name(2), QString("Sock yarn"));

    // move a yarn from the main box into the attic; Save writes both files
    w.moveYarns({id2}, 1);
    QVERIFY(w.isModified());
    QCOMPARE(w.boxes().boxOf(id2), 1);
    w.selectBox(1);
    QCOMPARE(w.inventory().size(), 1);
    QVERIFY2(w.save(&error), qPrintable(error));
    QVERIFY(!w.isModified());
    YarnInventory onDisk;
    QVERIFY(YarnInventory::load(file, onDisk));
    QVERIFY(onDisk.find(id1) && !onDisk.find(id2));
    QVERIFY(YarnInventory::load(attic, onDisk));
    QVERIFY(onDisk.find(id2));

    // a box that is not empty is not deleted; rename keeps the yarns
    int asked = 0;
    w.setOverwritePrompt([&](const QString &) { ++asked; return true; });
    QVERIFY(!w.deleteBox(&error));
    QVERIFY(QFile::exists(attic));
    QVERIFY2(w.renameBox("Cellar", &error), qPrintable(error));
    QVERIFY(!QFile::exists(attic));
    const QString cellar = yarnBoxPath(file, "Cellar");
    QVERIFY(YarnInventory::load(cellar, onDisk));
    QVERIFY(onDisk.find(id2));
    QVERIFY(w.windowTitle().contains("Cellar.json"));
    // the editor of the box edits it; saved into its file
    w.editor()->findChild<QPushButton *>("addYarnButton")->click();
    QVERIFY(w.save(&error));
    QVERIFY(YarnInventory::load(cellar, onDisk));
    QCOMPARE(onDisk.size(), 2);

    // an empty box is deleted after asking
    w.selectBox(2);
    QVERIFY(w.deleteBox(&error));
    QCOMPARE(asked, 1);
    QVERIFY(!QFile::exists(yarnBoxPath(file, "Sock yarn")));
    QCOMPARE(w.boxes().size(), 2);
    QCOMPARE(w.currentBox(), 0);

    // a second window sees the boxes
    YarnboxWindow other(file, {"Stockinette"});
    QVERIFY(other.load());
    QCOMPARE(other.boxes().size(), 2);
    QCOMPARE(other.boxes().combined().size(), 3);
}

void TstYarnbox::moveDialog()
{
    QTemporaryDir dir;
    const QString file = dir.filePath("yarns.json");
    YarnInventory main, attic;
    const QString id1 = main.set(makeYarn("One"));
    const QString id2 = main.set(makeYarn("Two"));
    const QString id3 = attic.set(makeYarn("Three"));
    QVERIFY(main.save(file));
    QVERIFY(QDir().mkpath(yarnBoxFolder(file)));
    QVERIFY(attic.save(yarnBoxPath(file, "Attic")));
    YarnBoxes boxes(file);
    QVERIFY(boxes.load());
    MoveYarnsDialog dialog(boxes, 0, 1);
    QCOMPARE(dialog.leftList()->count(), 2);
    QCOMPARE(dialog.rightList()->count(), 1);
    auto *toRight = dialog.findChild<QPushButton *>("moveRightButton");
    QVERIFY(!toRight->isEnabled());                             // nothing selected
    dialog.leftList()->selectAll();
    QVERIFY(toRight->isEnabled());
    toRight->click();
    QCOMPARE(dialog.leftList()->count(), 0);
    QCOMPARE(dialog.rightList()->count(), 3);
    // and one back
    for (int i = 0; i < dialog.rightList()->count(); ++i)
    {
        QListWidgetItem *item = dialog.rightList()->item(i);
        item->setSelected(item->data(Qt::UserRole).toString() == id1);
    }
    dialog.findChild<QPushButton *>("moveLeftButton")->click();
    QCOMPARE(dialog.leftList()->count(), 1);
    const QVector<MoveYarnsDialog::Move> moves = dialog.moves();
    QCOMPARE(moves.size(), 1);                                  // only the yarn that ends in another box
    QCOMPARE(moves.first().yarnId, id2);
    QCOMPARE(moves.first().toBox, 1);
    QCOMPARE(dialog.boxes().boxOf(id3), 1);
    // the same box on both sides: nothing to move
    dialog.setRightBox(0);
    dialog.leftList()->selectAll();
    QVERIFY(!toRight->isEnabled());
}

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    TstYarnbox test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_yarnbox.moc"
