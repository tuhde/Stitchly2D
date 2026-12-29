// Stitchly2D - pattern preparation for knitting. GPLv3, see LICENSE.
#ifndef STITCHCORE_YARNBOXES_H
#define STITCHCORE_YARNBOXES_H

#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QVector>

#include "yarn.h"

namespace stitchcore
{

/**
 * One yarn box: a yarn file of its own. The main box is yarns.json; the other boxes are the *.json files of the
 * folder "yarnboxes" next to it. The editor and the guider see the yarns of all boxes together.
 */
struct YarnBox
{
    QString       path;
    YarnInventory inventory;
    QDateTime     fileTime;    //!< modification time when the file was read or written; invalid = there was no file
    QString       loadError;   //!< not empty: the file could not be read; it is not overwritten without asking
    bool          modified = false;   //!< changed in memory, not saved yet (for the programs' own use)
};

/** The folder of the other boxes: "yarnboxes" next to the main yarn file. */
QString yarnBoxFolder(const QString &mainPath);
/** The main yarn file first, then the *.json files of the box folder, sorted by name. */
QStringList yarnBoxPaths(const QString &mainPath);
/** The file of a box with this name in the box folder. */
QString yarnBoxPath(const QString &mainPath, const QString &name);
/** False, with a message, if the name cannot be the name of a box file (empty, a path, or a hidden name). */
bool validYarnBoxName(const QString &name, QString *error = nullptr);

/** All yarn boxes of a main yarn file. */
class YarnBoxes
{
public:
    explicit YarnBoxes(const QString &mainPath = QString());

    QString mainPath() const { return m_mainPath; }
    const QVector<YarnBox> &boxes() const { return m_boxes; }
    QVector<YarnBox> &boxes() { return m_boxes; }
    int size() const { return m_boxes.size(); }
    /** Box 0 is the main box; it is always there, also without a file. */
    bool isMain(int box) const { return box == 0; }
    /** "Main box" for the main box, else the file name without ".json". */
    QString name(int box) const;
    /** Index of the box with this file; -1 if none. */
    int indexOf(const QString &path) const;

    /**
     * Reads every box again (boxes may have been added or removed). A box that cannot be read keeps the yarns it had
     * (none if it is new) and its error. False, with the errors, if a box could not be read.
     */
    bool load(QString *error = nullptr);
    /** True if a box file changed, appeared or disappeared since it was read or written. */
    bool changedOnDisk() const;
    bool changedOnDisk(int box) const;

    /** All yarns of all boxes, the main box first. A yarn in two boxes (an interrupted move) counts once. */
    YarnInventory combined() const;
    /** Index of the box that holds the yarn (the first one); -1 if none. */
    int boxOf(const QString &id) const;
    /**
     * Puts an edited combined inventory back: a yarn stays in its box, a new yarn goes into the main box, a removed
     * yarn leaves its box. Returns the boxes that changed (marked modified).
     */
    QVector<int> distribute(const YarnInventory &edited);
    /** Moves a yarn into another box, in memory (both boxes are marked modified). */
    bool move(const QString &id, int toBox);

    /** Adds an empty box with this name (in memory). Returns its index; -1 with a message if the name is taken or not valid. */
    int addBox(const QString &name, QString *error = nullptr);
    /** Writes one box (creates its folder). Clears its modified mark. */
    bool save(int box, QString *error = nullptr);

private:
    QString          m_mainPath;
    QVector<YarnBox> m_boxes;
};

}

#endif
