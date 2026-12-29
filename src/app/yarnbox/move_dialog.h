// yarnbox - the yarn inventory of Stitchly2D on its own. GPLv3, see LICENSE.
#ifndef YARNBOX_MOVE_DIALOG_H
#define YARNBOX_MOVE_DIALOG_H

#include <QDialog>
#include <QVector>

#include "yarnboxes.h"

class QComboBox;
class QListWidget;
class QPushButton;

/**
 * Two yarn boxes side by side; selected yarns move from one to the other with the buttons between them (or by
 * double-click). Nothing changes before OK; moves() then says where each moved yarn went.
 */
class MoveYarnsDialog : public QDialog
{
    Q_OBJECT
public:
    MoveYarnsDialog(const stitchcore::YarnBoxes &boxes, int leftBox, int rightBox, QWidget *parent = nullptr);

    struct Move
    {
        QString yarnId;
        int     toBox = 0;
    };
    /** The yarns that are in another box than before, with their new box. */
    QVector<Move> moves() const;
    /** The boxes as they are in the dialog. */
    const stitchcore::YarnBoxes &boxes() const { return m_boxes; }

    void setLeftBox(int box);
    void setRightBox(int box);
    QListWidget *leftList() const { return m_lists[0]; }
    QListWidget *rightList() const { return m_lists[1]; }

public slots:
    void moveRight();
    void moveLeft();

private:
    void fill(int side);
    void moveSelected(int from);
    void updateButtons();

    stitchcore::YarnBoxes m_original;
    stitchcore::YarnBoxes m_boxes;
    QComboBox   *m_combos[2] = {nullptr, nullptr};
    QListWidget *m_lists[2] = {nullptr, nullptr};
    QPushButton *m_toRight = nullptr;
    QPushButton *m_toLeft = nullptr;
};

#endif
