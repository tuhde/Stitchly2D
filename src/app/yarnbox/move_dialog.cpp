#include "move_dialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

#include "yarn_picker.h"

using namespace stitchcore;

MoveYarnsDialog::MoveYarnsDialog(const YarnBoxes &boxes, int leftBox, int rightBox, QWidget *parent)
    : QDialog(parent), m_original(boxes), m_boxes(boxes)
{
    setWindowTitle(tr("Move yarns"));
    resize(720, 480);
    auto *grid = new QGridLayout;
    for (int side = 0; side < 2; ++side)
    {
        auto *combo = new QComboBox;
        combo->setObjectName(side == 0 ? QStringLiteral("leftBox") : QStringLiteral("rightBox"));
        for (int i = 0; i < m_boxes.size(); ++i) combo->addItem(m_boxes.name(i), i);
        auto *list = new QListWidget;
        list->setObjectName(side == 0 ? QStringLiteral("leftList") : QStringLiteral("rightList"));
        list->setSelectionMode(QAbstractItemView::ExtendedSelection);
        m_combos[side] = combo;
        m_lists[side] = list;
        grid->addWidget(combo, 0, side * 2);
        grid->addWidget(list, 1, side * 2);
        connect(combo, &QComboBox::currentIndexChanged, this, [this, side]() {
            fill(side);
            updateButtons();
        });
        connect(list, &QListWidget::itemSelectionChanged, this, &MoveYarnsDialog::updateButtons);
        connect(list, &QListWidget::itemDoubleClicked, this, [this, side]() { moveSelected(side); });
    }
    auto *middle = new QVBoxLayout;
    m_toRight = new QPushButton(tr("Move >"));
    m_toRight->setObjectName(QStringLiteral("moveRightButton"));
    m_toLeft = new QPushButton(tr("< Move"));
    m_toLeft->setObjectName(QStringLiteral("moveLeftButton"));
    middle->addStretch();
    middle->addWidget(m_toRight);
    middle->addWidget(m_toLeft);
    middle->addStretch();
    grid->addLayout(middle, 1, 1);
    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(2, 1);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_toRight, &QPushButton::clicked, this, &MoveYarnsDialog::moveRight);
    connect(m_toLeft, &QPushButton::clicked, this, &MoveYarnsDialog::moveLeft);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(tr("Select yarns and move them to the other box. They are saved with Save.")));
    layout->addLayout(grid, 1);
    layout->addWidget(buttons);

    setLeftBox(leftBox);
    setRightBox(rightBox);
    fill(0);
    fill(1);
    updateButtons();
}

void MoveYarnsDialog::setLeftBox(int box)
{
    m_combos[0]->setCurrentIndex(m_combos[0]->findData(box));
}

void MoveYarnsDialog::setRightBox(int box)
{
    m_combos[1]->setCurrentIndex(m_combos[1]->findData(box));
}

void MoveYarnsDialog::fill(int side)
{
    QListWidget *list = m_lists[side];
    list->clear();
    const int box = m_combos[side]->currentData().toInt();
    if (box < 0 || box >= m_boxes.size()) return;
    for (const Yarn &y : m_boxes.boxes().at(box).inventory.yarns())
    {
        auto *item = new QListWidgetItem(yarnui::yarnColorIcon(y.colorHex),
                                         y.displayName().isEmpty() ? tr("(unnamed)") : y.displayName());
        item->setData(Qt::UserRole, y.id);
        list->addItem(item);
    }
}

void MoveYarnsDialog::moveSelected(int from)
{
    const int to = 1 - from;
    const int fromBox = m_combos[from]->currentData().toInt();
    const int toBox = m_combos[to]->currentData().toInt();
    if (fromBox == toBox) return;
    const QList<QListWidgetItem *> selected = m_lists[from]->selectedItems();
    for (const QListWidgetItem *item : selected)
    {
        m_boxes.move(item->data(Qt::UserRole).toString(), toBox);
    }
    fill(0);
    fill(1);
    updateButtons();
}

void MoveYarnsDialog::moveRight()
{
    moveSelected(0);
}

void MoveYarnsDialog::moveLeft()
{
    moveSelected(1);
}

void MoveYarnsDialog::updateButtons()
{
    const bool twoBoxes = m_combos[0]->currentData() != m_combos[1]->currentData();
    m_toRight->setEnabled(twoBoxes && !m_lists[0]->selectedItems().isEmpty());
    m_toLeft->setEnabled(twoBoxes && !m_lists[1]->selectedItems().isEmpty());
}

QVector<MoveYarnsDialog::Move> MoveYarnsDialog::moves() const
{
    QVector<Move> result;
    for (int box = 0; box < m_boxes.size(); ++box)
    {
        for (const Yarn &y : m_boxes.boxes().at(box).inventory.yarns())
        {
            if (m_original.boxOf(y.id) != box) result << Move{y.id, box};
        }
    }
    return result;
}
