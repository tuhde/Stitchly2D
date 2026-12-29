#include "yarnboxes.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

namespace stitchcore
{

namespace
{
QDateTime fileTimeOf(const QString &path)
{
    const QFileInfo info(path);
    return info.exists() ? info.lastModified() : QDateTime();
}

bool fail(QString *error, const QString &message)
{
    if (error) *error = message;
    return false;
}
}

QString yarnBoxFolder(const QString &mainPath)
{
    return QFileInfo(mainPath).absoluteDir().filePath(QStringLiteral("yarnboxes"));
}

QStringList yarnBoxPaths(const QString &mainPath)
{
    QStringList paths{mainPath};
    const QDir folder(yarnBoxFolder(mainPath));
    const QStringList files = folder.entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name | QDir::IgnoreCase);
    for (const QString &f : files) paths << folder.filePath(f);
    return paths;
}

QString yarnBoxPath(const QString &mainPath, const QString &name)
{
    return QDir(yarnBoxFolder(mainPath)).filePath(name + QStringLiteral(".json"));
}

bool validYarnBoxName(const QString &name, QString *error)
{
    if (name.trimmed().isEmpty())
    {
        return fail(error, QCoreApplication::translate("Yarn", "A box needs a name."));
    }
    if (name != name.trimmed() || name.startsWith(QLatin1Char('.')))
    {
        return fail(error, QCoreApplication::translate("Yarn", "A box name must not start with a dot or a space."));
    }
    static const QString forbidden = QStringLiteral("/\\:*?\"<>|");
    for (const QChar c : name)
    {
        if (forbidden.contains(c) || c.unicode() < 32)
        {
            return fail(error, QCoreApplication::translate("Yarn", "A box name must not contain %1").arg(forbidden));
        }
    }
    return true;
}

YarnBoxes::YarnBoxes(const QString &mainPath)
    : m_mainPath(mainPath)
{
    YarnBox main;
    main.path = mainPath;
    m_boxes << main;
}

QString YarnBoxes::name(int box) const
{
    if (box == 0) return QCoreApplication::translate("Yarn", "Main box");
    if (box < 0 || box >= m_boxes.size()) return QString();
    return QFileInfo(m_boxes.at(box).path).completeBaseName();
}

int YarnBoxes::indexOf(const QString &path) const
{
    for (int i = 0; i < m_boxes.size(); ++i)
    {
        if (m_boxes.at(i).path == path) return i;
    }
    return -1;
}

bool YarnBoxes::load(QString *error)
{
    QVector<YarnBox> fresh;
    QStringList errors;
    for (const QString &path : yarnBoxPaths(m_mainPath))
    {
        YarnBox box;
        box.path = path;
        box.fileTime = fileTimeOf(path);
        if (!YarnInventory::load(path, box.inventory, &box.loadError))
        {
            const int old = indexOf(path);
            box.inventory = old >= 0 ? m_boxes.at(old).inventory : YarnInventory();   // keep what we had
            errors << QStringLiteral("%1: %2").arg(path, box.loadError);
        }
        fresh << box;
    }
    m_boxes = fresh;
    if (!errors.isEmpty())
    {
        return fail(error, errors.join(QLatin1Char('\n')));
    }
    return true;
}

bool YarnBoxes::changedOnDisk(int box) const
{
    if (box < 0 || box >= m_boxes.size()) return false;
    const YarnBox &b = m_boxes.at(box);
    return fileTimeOf(b.path) != b.fileTime;
}

bool YarnBoxes::changedOnDisk() const
{
    for (int i = 0; i < m_boxes.size(); ++i)
    {
        if (changedOnDisk(i)) return true;          // changed, or appeared or disappeared
    }
    for (const QString &path : yarnBoxPaths(m_mainPath))
    {
        if (indexOf(path) < 0) return true;         // a new box from another program
    }
    return false;
}

YarnInventory YarnBoxes::combined() const
{
    YarnInventory all;
    for (const YarnBox &b : m_boxes)
    {
        for (const Yarn &y : b.inventory.yarns())
        {
            if (!all.find(y.id)) all.set(y);
        }
    }
    return all;
}

int YarnBoxes::boxOf(const QString &id) const
{
    for (int i = 0; i < m_boxes.size(); ++i)
    {
        if (m_boxes.at(i).inventory.find(id)) return i;
    }
    return -1;
}

QVector<int> YarnBoxes::distribute(const YarnInventory &edited)
{
    QVector<YarnInventory> next(m_boxes.size());
    for (const Yarn &y : edited.yarns())
    {
        const int box = boxOf(y.id);
        next[box < 0 ? 0 : box].set(y);
    }
    QVector<int> changed;
    for (int i = 0; i < m_boxes.size(); ++i)
    {
        if (!(next.at(i) == m_boxes.at(i).inventory))
        {
            m_boxes[i].inventory = next.at(i);
            m_boxes[i].modified = true;
            changed << i;
        }
    }
    return changed;
}

bool YarnBoxes::move(const QString &id, int toBox)
{
    const int from = boxOf(id);
    if (from < 0 || toBox < 0 || toBox >= m_boxes.size() || from == toBox)
    {
        return false;
    }
    const Yarn y = *m_boxes.at(from).inventory.find(id);
    m_boxes[toBox].inventory.set(y);
    m_boxes[from].inventory.remove(id);
    m_boxes[toBox].modified = true;
    m_boxes[from].modified = true;
    return true;
}

int YarnBoxes::addBox(const QString &name, QString *error)
{
    if (!validYarnBoxName(name, error))
    {
        return -1;
    }
    const QString path = yarnBoxPath(m_mainPath, name);
    for (int i = 0; i < m_boxes.size(); ++i)
    {
        if (i > 0 && this->name(i).compare(name, Qt::CaseInsensitive) == 0)
        {
            fail(error, QCoreApplication::translate("Yarn", "There is already a box named \"%1\".").arg(name));
            return -1;
        }
    }
    if (QFileInfo::exists(path))
    {
        fail(error, QCoreApplication::translate("Yarn", "The file %1 is already there.").arg(path));
        return -1;
    }
    YarnBox box;
    box.path = path;
    box.modified = true;
    m_boxes << box;
    return m_boxes.size() - 1;
}

bool YarnBoxes::save(int box, QString *error)
{
    if (box < 0 || box >= m_boxes.size())
    {
        return false;
    }
    YarnBox &b = m_boxes[box];
    QDir().mkpath(QFileInfo(b.path).absolutePath());
    if (!b.inventory.save(b.path, error))
    {
        return false;
    }
    b.fileTime = fileTimeOf(b.path);
    b.loadError.clear();
    b.modified = false;
    return true;
}

}
