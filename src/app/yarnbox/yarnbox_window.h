// yarnbox - the yarn inventory of Stitchly2D on its own. GPLv3, see LICENSE.
#ifndef YARNBOX_WINDOW_H
#define YARNBOX_WINDOW_H

#include <QMainWindow>
#include <QSet>
#include <QStringList>

#include <functional>

#include "yarn.h"
#include "yarnboxes.h"

class QListWidget;
class QPushButton;
class QVBoxLayout;

namespace yarnui { class YarnInventoryWidget; }

/**
 * Window of the yarn program: the yarn boxes on the left (the main box yarns.json and the files of the "yarnboxes"
 * folder next to it), the inventory editor of the selected box on the right. Yarns move between boxes in the Move
 * dialog. Save writes every changed box; it checks that a file was not changed meanwhile (the guider takes used yarn
 * from the stock while this window may be open) and asks before overwriting such a change.
 */
class YarnboxWindow : public QMainWindow
{
    Q_OBJECT
public:
    /** yarnFile: the main box. stitchTypes: the basic stitches a gauge can be entered for. */
    YarnboxWindow(const QString &yarnFile, const QStringList &stitchTypes, QWidget *parent = nullptr);

    /** Reads every box (a missing main file is an empty box). A box that cannot be read shows no yarns and is not saved. */
    bool load(QString *error = nullptr);
    /** Writes the changed boxes; asks first if one of their files changed since it was read. */
    bool save(QString *error = nullptr);

    bool isModified() const;
    /** The yarns of the selected box. */
    const stitchcore::YarnInventory &inventory() const;
    const stitchcore::YarnBoxes &boxes() const { return m_boxes; }
    int currentBox() const { return m_current; }
    void selectBox(int box);
    yarnui::YarnInventoryWidget *editor() const { return m_editor; }
    QString yarnFile() const { return m_file; }

    /** Makes a new, empty box file. False with a message if the name is not valid or taken. */
    bool newBox(const QString &name, QString *error = nullptr);
    /** Renames the selected box and its file (not the main box). */
    bool renameBox(const QString &name, QString *error = nullptr);
    /** Deletes the selected box and its file; only an empty box, never the main box. Asks first. */
    bool deleteBox(QString *error = nullptr);
    /** Moves yarns into another box (saved with Save). */
    void moveYarns(const QStringList &ids, int toBox);

    enum class SaveChoice { Save, Discard, Cancel };
    using SavePrompt = std::function<SaveChoice()>;
    using OverwritePrompt = std::function<bool(const QString &text)>;
    using NamePrompt = std::function<QString(const QString &label, const QString &current)>;
    /** Replace the question for unsaved changes / the yes-no questions (overwriting a changed file, deleting a box) /
     *  the question for a box name (empty = cancel). The tests use these. */
    void setSavePrompt(const SavePrompt &prompt) { m_savePrompt = prompt; }
    void setOverwritePrompt(const OverwritePrompt &prompt) { m_overwritePrompt = prompt; }
    void setNamePrompt(const NamePrompt &prompt) { m_namePrompt = prompt; }

    /** Asks what to do with unsaved changes. False means "cancel". */
    bool maybeSave();

public slots:
    void saveAction();
    void reload();
    void newBoxAction();
    void renameBoxAction();
    void deleteBoxAction();
    void moveYarnsAction();

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void createEditor();
    void fillBoxList();
    void updateBoxTexts();
    void updateTitle();
    bool ask(const QString &text);
    QString askName(const QString &label, const QString &current);

    QString              m_file;
    QStringList          m_stitchTypes;
    stitchcore::YarnBoxes m_boxes;
    int                  m_current = 0;
    QSet<QString>        m_receiving;              //!< boxes that got yarns by a move: saved before the boxes they left
    QListWidget         *m_boxList = nullptr;
    QPushButton         *m_renameBox = nullptr;
    QPushButton         *m_deleteBox = nullptr;
    QVBoxLayout         *m_editorLayout = nullptr;
    yarnui::YarnInventoryWidget *m_editor = nullptr;
    SavePrompt           m_savePrompt;
    OverwritePrompt      m_overwritePrompt;
    NamePrompt           m_namePrompt;
};

#endif
