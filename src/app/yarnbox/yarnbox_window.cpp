#include "yarnbox_window.h"

#include <QAction>
#include <QCloseEvent>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QListWidget>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QSplitter>
#include <QStatusBar>
#include <QVBoxLayout>

#include "move_dialog.h"
#include "yarn_inventory_widget.h"

using namespace stitchcore;

YarnboxWindow::YarnboxWindow(const QString &yarnFile, const QStringList &stitchTypes, QWidget *parent)
    : QMainWindow(parent), m_file(yarnFile), m_stitchTypes(stitchTypes), m_boxes(yarnFile)
{
    resize(1100, 680);
    QMenu *file = menuBar()->addMenu(tr("&File"));
    QAction *save = file->addAction(tr("&Save"), this, &YarnboxWindow::saveAction, QKeySequence::Save);
    save->setObjectName(QStringLiteral("saveAction"));
    QAction *again = file->addAction(tr("&Reload"), this, &YarnboxWindow::reload, QKeySequence::Refresh);
    again->setObjectName(QStringLiteral("reloadAction"));
    file->addSeparator();
    file->addAction(tr("&New box..."), this, &YarnboxWindow::newBoxAction);
    file->addAction(tr("&Move yarns..."), this, &YarnboxWindow::moveYarnsAction);
    file->addSeparator();
    file->addAction(tr("&Quit"), this, &QWidget::close, QKeySequence::Quit);

    auto *split = new QSplitter;
    auto *left = new QWidget;
    auto *leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->addWidget(new QLabel(tr("Yarn boxes")));
    m_boxList = new QListWidget;
    m_boxList->setObjectName(QStringLiteral("boxList"));
    leftLayout->addWidget(m_boxList, 1);
    auto *newBox = new QPushButton(tr("New box"));
    newBox->setObjectName(QStringLiteral("newBoxButton"));
    m_renameBox = new QPushButton(tr("Rename"));
    m_renameBox->setObjectName(QStringLiteral("renameBoxButton"));
    m_deleteBox = new QPushButton(tr("Delete"));
    m_deleteBox->setObjectName(QStringLiteral("deleteBoxButton"));
    auto *move = new QPushButton(tr("Move yarns..."));
    move->setObjectName(QStringLiteral("moveYarnsButton"));
    auto *boxButtons = new QHBoxLayout;
    boxButtons->addWidget(newBox);
    boxButtons->addWidget(m_renameBox);
    boxButtons->addWidget(m_deleteBox);
    leftLayout->addLayout(boxButtons);
    leftLayout->addWidget(move);
    split->addWidget(left);
    auto *right = new QWidget;
    m_editorLayout = new QVBoxLayout(right);
    m_editorLayout->setContentsMargins(0, 0, 0, 0);
    split->addWidget(right);
    split->setStretchFactor(1, 1);
    split->setSizes({220, 880});
    setCentralWidget(split);

    connect(m_boxList, &QListWidget::currentRowChanged, this, [this](int row) {
        if (row >= 0 && row != m_current) selectBox(row);
    });
    connect(newBox, &QPushButton::clicked, this, &YarnboxWindow::newBoxAction);
    connect(m_renameBox, &QPushButton::clicked, this, &YarnboxWindow::renameBoxAction);
    connect(m_deleteBox, &QPushButton::clicked, this, &YarnboxWindow::deleteBoxAction);
    connect(move, &QPushButton::clicked, this, &YarnboxWindow::moveYarnsAction);

    fillBoxList();
    createEditor();
}

const YarnInventory &YarnboxWindow::inventory() const
{
    return m_editor->inventory();
}

bool YarnboxWindow::isModified() const
{
    for (const YarnBox &b : m_boxes.boxes())
    {
        if (b.modified) return true;
    }
    return false;
}

void YarnboxWindow::createEditor()
{
    delete m_editor;                          // at once, so that findChild never sees the old one
    m_editor = new yarnui::YarnInventoryWidget(m_boxes.boxes().at(m_current).inventory, m_stitchTypes);
    connect(m_editor, &yarnui::YarnInventoryWidget::changed, this, [this]() {
        YarnBox &box = m_boxes.boxes()[m_current];
        box.inventory = m_editor->inventory();
        box.modified = true;
        updateBoxTexts();
        updateTitle();
    });
    m_editorLayout->addWidget(m_editor);
    const bool main = m_boxes.isMain(m_current);
    m_renameBox->setEnabled(!main);
    m_deleteBox->setEnabled(!main);
    updateTitle();
}

void YarnboxWindow::fillBoxList()
{
    const QSignalBlocker block(m_boxList);
    m_boxList->clear();
    for (int i = 0; i < m_boxes.size(); ++i) m_boxList->addItem(QString());
    updateBoxTexts();
    m_boxList->setCurrentRow(m_current);
}

void YarnboxWindow::updateBoxTexts()
{
    for (int i = 0; i < m_boxes.size() && i < m_boxList->count(); ++i)
    {
        const YarnBox &b = m_boxes.boxes().at(i);
        QString text = tr("%1 (%2)").arg(m_boxes.name(i)).arg(b.inventory.size());
        if (b.modified) text += QStringLiteral(" *");
        if (!b.loadError.isEmpty()) text += tr(" - could not be read");
        QListWidgetItem *item = m_boxList->item(i);
        item->setText(text);
        item->setToolTip(b.loadError.isEmpty() ? b.path : tr("%1\n%2").arg(b.path, b.loadError));
    }
}

void YarnboxWindow::updateTitle()
{
    setWindowTitle(tr("Yarnbox - %1[*]").arg(QFileInfo(m_boxes.boxes().at(m_current).path).fileName()));
    setWindowModified(isModified());
}

void YarnboxWindow::selectBox(int box)
{
    if (box < 0 || box >= m_boxes.size())
    {
        return;
    }
    m_current = box;
    {
        const QSignalBlocker block(m_boxList);
        m_boxList->setCurrentRow(box);
    }
    createEditor();
}

bool YarnboxWindow::load(QString *error)
{
    m_boxes = YarnBoxes(m_file);
    QString message;
    const bool ok = m_boxes.load(&message);
    m_receiving.clear();
    m_current = 0;
    fillBoxList();
    createEditor();
    if (!ok)
    {
        if (error) *error = message;
        statusBar()->showMessage(tr("Could not be read: %1").arg(message));
        return false;
    }
    int yarns = 0;
    for (const YarnBox &b : m_boxes.boxes()) yarns += b.inventory.size();
    statusBar()->showMessage(tr("%1 yarns in %2 boxes").arg(yarns).arg(m_boxes.size()), 5000);
    return true;
}

bool YarnboxWindow::save(QString *error)
{
    auto fail = [error](const QString &message) {
        if (error) *error = message;
        return false;
    };
    QString problem;
    if (!m_editor->validate(&problem))
    {
        return fail(problem);
    }
    QVector<int> changed;
    for (int i = 0; i < m_boxes.size(); ++i)
    {
        const YarnBox &b = m_boxes.boxes().at(i);
        if (!b.modified) continue;
        for (const Yarn &y : b.inventory.yarns())
        {
            if (y.brand.isEmpty() && y.name.isEmpty())
            {
                return fail(tr("Every yarn needs a brand or a name (box %1).").arg(m_boxes.name(i)));
            }
        }
        if (!b.loadError.isEmpty())
        {
            return fail(tr("%1 could not be read, so it is not overwritten. Fix or remove it, then choose Reload.").arg(b.path));
        }
        // a box that got yarns is written before the box they came from: an interruption leaves a copy, not a loss
        if (m_receiving.contains(b.path)) changed.prepend(i);
        else changed.append(i);
    }
    QStringList changedFiles;
    for (int i : changed)
    {
        if (m_boxes.changedOnDisk(i)) changedFiles << m_boxes.boxes().at(i).path;
    }
    if (!changedFiles.isEmpty())
    {
        const QString text = tr("%1 was changed after it was read (the guider may have taken used yarn from the stock). "
                                "Overwrite it with what you see here? Choose No, then Reload to see the new stock.")
                                 .arg(changedFiles.join(QStringLiteral(", ")));
        if (!ask(text))
        {
            return fail(tr("Not saved: the file changed."));
        }
    }
    for (int i : changed)
    {
        QString message;
        if (!m_boxes.save(i, &message))
        {
            updateBoxTexts();
            updateTitle();
            return fail(tr("%1: %2").arg(m_boxes.boxes().at(i).path, message));
        }
        m_receiving.remove(m_boxes.boxes().at(i).path);
    }
    updateBoxTexts();
    updateTitle();
    statusBar()->showMessage(changed.isEmpty() ? tr("Nothing to save") : tr("Saved %1 boxes").arg(changed.size()), 5000);
    return true;
}

bool YarnboxWindow::newBox(const QString &name, QString *error)
{
    const int box = m_boxes.addBox(name, error);
    if (box < 0)
    {
        return false;
    }
    if (!m_boxes.save(box, error))                // the file is there at once, empty
    {
        m_boxes.boxes().removeLast();
        return false;
    }
    m_current = box;
    fillBoxList();
    createEditor();
    statusBar()->showMessage(tr("New box %1").arg(m_boxes.boxes().at(box).path), 5000);
    return true;
}

bool YarnboxWindow::renameBox(const QString &name, QString *error)
{
    auto fail = [error](const QString &message) {
        if (error) *error = message;
        return false;
    };
    if (m_boxes.isMain(m_current))
    {
        return fail(tr("The main box cannot be renamed."));
    }
    if (!validYarnBoxName(name, error))
    {
        return false;
    }
    for (int i = 1; i < m_boxes.size(); ++i)
    {
        if (i != m_current && m_boxes.name(i).compare(name, Qt::CaseInsensitive) == 0)
        {
            return fail(tr("There is already a box named \"%1\".").arg(name));
        }
    }
    YarnBox &box = m_boxes.boxes()[m_current];
    const QString path = yarnBoxPath(m_file, name);
    if (path == box.path)
    {
        return true;
    }
    if (QFileInfo::exists(path) && path.compare(box.path, Qt::CaseInsensitive) != 0)
    {
        return fail(tr("The file %1 is already there.").arg(path));
    }
    if (QFileInfo::exists(box.path) && !QFile::rename(box.path, path))
    {
        return fail(tr("%1 could not be renamed.").arg(box.path));
    }
    if (m_receiving.remove(box.path)) m_receiving.insert(path);
    box.path = path;
    updateBoxTexts();
    updateTitle();
    return true;
}

bool YarnboxWindow::deleteBox(QString *error)
{
    auto fail = [error](const QString &message) {
        if (error) *error = message;
        return false;
    };
    if (m_boxes.isMain(m_current))
    {
        return fail(tr("The main box cannot be deleted."));
    }
    const YarnBox box = m_boxes.boxes().at(m_current);
    if (box.inventory.size() > 0)
    {
        return fail(tr("The box %1 is not empty. Move its yarns to another box first.").arg(m_boxes.name(m_current)));
    }
    if (m_boxes.changedOnDisk(m_current) || !box.loadError.isEmpty())
    {
        return fail(tr("%1 changed or could not be read. Choose Reload first.").arg(box.path));
    }
    if (!ask(tr("Delete the empty box %1?").arg(m_boxes.name(m_current))))
    {
        return fail(QString());
    }
    if (QFileInfo::exists(box.path) && !QFile::remove(box.path))
    {
        return fail(tr("%1 could not be deleted.").arg(box.path));
    }
    m_receiving.remove(box.path);
    m_boxes.boxes().removeAt(m_current);
    m_current = 0;
    fillBoxList();
    createEditor();
    return true;
}

void YarnboxWindow::moveYarns(const QStringList &ids, int toBox)
{
    bool moved = false;
    for (const QString &id : ids)
    {
        if (m_boxes.move(id, toBox)) moved = true;
    }
    if (!moved)
    {
        return;
    }
    m_receiving.insert(m_boxes.boxes().at(toBox).path);
    createEditor();
    updateBoxTexts();
    updateTitle();
}

void YarnboxWindow::saveAction()
{
    QString error;
    if (!save(&error))
    {
        QMessageBox::warning(this, tr("Yarnbox"), error);
    }
}

void YarnboxWindow::reload()
{
    if (!maybeSave())
    {
        return;
    }
    QString error;
    if (!load(&error))
    {
        QMessageBox::warning(this, tr("Yarnbox"), error);
    }
}

void YarnboxWindow::newBoxAction()
{
    const QString name = askName(tr("Name of the new box:"), QString());
    if (name.isEmpty())
    {
        return;
    }
    QString error;
    if (!newBox(name, &error))
    {
        QMessageBox::warning(this, tr("Yarnbox"), error);
    }
}

void YarnboxWindow::renameBoxAction()
{
    if (m_boxes.isMain(m_current))
    {
        return;
    }
    const QString name = askName(tr("New name of the box:"), m_boxes.name(m_current));
    if (name.isEmpty())
    {
        return;
    }
    QString error;
    if (!renameBox(name, &error))
    {
        QMessageBox::warning(this, tr("Yarnbox"), error);
    }
}

void YarnboxWindow::deleteBoxAction()
{
    QString error;
    if (!deleteBox(&error) && !error.isEmpty())
    {
        QMessageBox::warning(this, tr("Yarnbox"), error);
    }
}

void YarnboxWindow::moveYarnsAction()
{
    if (m_boxes.size() < 2)
    {
        QMessageBox::information(this, tr("Yarnbox"), tr("Make a second box first (New box)."));
        return;
    }
    const int other = m_current == 0 ? 1 : 0;
    MoveYarnsDialog dialog(m_boxes, m_current, other, this);
    if (dialog.exec() != QDialog::Accepted)
    {
        return;
    }
    for (const MoveYarnsDialog::Move &m : dialog.moves())
    {
        moveYarns({m.yarnId}, m.toBox);
    }
}

bool YarnboxWindow::ask(const QString &text)
{
    return m_overwritePrompt ? m_overwritePrompt(text)
                             : QMessageBox::question(this, tr("Yarnbox"), text) == QMessageBox::Yes;
}

QString YarnboxWindow::askName(const QString &label, const QString &current)
{
    if (m_namePrompt)
    {
        return m_namePrompt(label, current).trimmed();
    }
    return QInputDialog::getText(this, tr("Yarnbox"), label, QLineEdit::Normal, current).trimmed();
}

bool YarnboxWindow::maybeSave()
{
    if (!isModified())
    {
        return true;
    }
    SaveChoice choice;
    if (m_savePrompt)
    {
        choice = m_savePrompt();
    }
    else
    {
        QMessageBox box(QMessageBox::Question, tr("Yarnbox"), tr("The yarns have unsaved changes."),
                        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, this);
        const int answer = box.exec();
        choice = answer == QMessageBox::Save ? SaveChoice::Save : answer == QMessageBox::Discard ? SaveChoice::Discard : SaveChoice::Cancel;
    }
    if (choice == SaveChoice::Cancel)
    {
        return false;
    }
    if (choice == SaveChoice::Save)
    {
        QString error;
        if (!save(&error))
        {
            QMessageBox::warning(this, tr("Yarnbox"), error);
            return false;
        }
    }
    return true;
}

void YarnboxWindow::closeEvent(QCloseEvent *event)
{
    if (maybeSave()) event->accept();
    else event->ignore();
}
