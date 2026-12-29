#pragma once

#include <QAbstractListModel>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFileSystemWatcher>
#include <QLocale>
#include <QStandardPaths>
#include <QUrl>
#include <QVariantMap>

// One directory listing for tFiles. Deleting always means "move to Trash".
class FileModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString path READ path NOTIFY pathChanged)
    Q_PROPERTY(bool canGoBack READ canGoBack NOTIFY pathChanged)
    Q_PROPERTY(bool showHidden READ showHidden WRITE setShowHidden NOTIFY showHiddenChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QVariantList places READ places CONSTANT)

public:
    enum Roles { NameRole = Qt::UserRole + 1, IsDirRole, DetailRole };

    explicit FileModel(const QString &start, QObject *parent = nullptr) : QAbstractListModel(parent)
    {
        connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { reload(); });
        load(QDir(start).exists() ? QDir(start).absolutePath() : QDir::homePath());
    }

    QString path() const { return m_path; }
    bool canGoBack() const { return !m_history.isEmpty(); }
    bool showHidden() const { return m_hidden; }
    QString error() const { return m_error; }
    void setShowHidden(bool on)
    {
        if (on == m_hidden) return;
        m_hidden = on;
        emit showHiddenChanged();
        reload();
    }

    QVariantList places() const
    {
        QVariantList out;
        auto add = [&out](const QString &name, const QString &dir) {
            if (!dir.isEmpty() && QDir(dir).exists())
                out << QVariantMap{{"name", name}, {"path", dir}};
        };
        add(tr("Home"), QDir::homePath());
        for (auto type : {QStandardPaths::DesktopLocation, QStandardPaths::DocumentsLocation,
                          QStandardPaths::DownloadLocation, QStandardPaths::PicturesLocation,
                          QStandardPaths::MusicLocation, QStandardPaths::MoviesLocation}) {
            const QString dir = QStandardPaths::writableLocation(type);
            if (dir != QDir::homePath()) add(QDir(dir).dirName(), dir);
        }
        add(tr("Computer"), QStringLiteral("/"));
        return out;
    }

    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : m_entries.size(); }
    QHash<int, QByteArray> roleNames() const override
    {
        return {{NameRole, "name"}, {IsDirRole, "isDir"}, {DetailRole, "detail"}};
    }
    QVariant data(const QModelIndex &index, int role) const override
    {
        if (index.row() < 0 || index.row() >= m_entries.size()) return {};
        const QFileInfo &f = m_entries.at(index.row());
        if (role == NameRole) return f.fileName();
        if (role == IsDirRole) return f.isDir();
        if (role == DetailRole)
            return (f.isDir() ? tr("Folder") : QLocale().formattedDataSize(f.size()))
                   + QStringLiteral("  ·  ") + QLocale().toString(f.lastModified(), QLocale::ShortFormat);
        return {};
    }

    Q_INVOKABLE void go(const QString &dir)
    {
        const QString next = QDir::cleanPath(dir);
        if (next == m_path || !check(next)) return;
        m_history << m_path;
        load(next);
    }
    Q_INVOKABLE void back() { if (!m_history.isEmpty()) load(m_history.takeLast()); }
    Q_INVOKABLE void up() { QDir d(m_path); if (d.cdUp()) go(d.absolutePath()); }
    Q_INVOKABLE void open(const QString &name)
    {
        const QString target = QDir(m_path).filePath(name);
        if (QFileInfo(target).isDir()) go(target);
        else if (!QDesktopServices::openUrl(QUrl::fromLocalFile(target)))
            fail(tr("Nothing can open %1").arg(name));
    }
    Q_INVOKABLE void newFolder(const QString &name)
    {
        if (valid(name) && !QDir(m_path).mkdir(name)) fail(tr("Could not create %1").arg(name));
        reload();
    }
    Q_INVOKABLE void rename(const QString &from, const QString &to)
    {
        if (from == to || !valid(to)) return;
        QDir d(m_path);
        // rename() would silently replace an existing file on Linux.
        if (QFileInfo::exists(d.filePath(to))) fail(tr("%1 already exists").arg(to));
        else if (!d.rename(from, to)) fail(tr("Could not rename %1").arg(from));
        reload();
    }
    Q_INVOKABLE void trash(const QString &name)
    {
        if (!QFile::moveToTrash(QDir(m_path).filePath(name)))
            fail(tr("Could not move %1 to the Trash").arg(name));
        reload();
    }

signals:
    void pathChanged();
    void showHiddenChanged();
    void errorChanged();

private:
    void fail(const QString &message) { m_error = message; emit errorChanged(); }
    bool valid(const QString &name)
    {
        const bool ok = !name.isEmpty() && name != "." && name != ".." && !name.contains('/');
        if (!ok) fail(tr("That name is not allowed"));
        return ok;
    }
    bool check(const QString &dir)
    {
        const QFileInfo info(dir);
        if (info.isDir() && info.isReadable()) return true;
        fail(tr("Cannot open %1").arg(dir));
        return false;
    }
    void load(const QString &dir)
    {
        if (!m_path.isEmpty()) m_watcher.removePath(m_path);
        m_path = dir;
        m_watcher.addPath(m_path);
        fail(QString());
        reload();
        emit pathChanged();
    }
    void reload()
    {
        QDir::Filters filters = QDir::AllEntries | QDir::NoDotAndDotDot | QDir::System;
        if (m_hidden) filters |= QDir::Hidden;
        beginResetModel();
        m_entries = QDir(m_path).entryInfoList(filters, QDir::DirsFirst | QDir::Name | QDir::IgnoreCase);
        endResetModel();
    }

    QString m_path, m_error;
    QStringList m_history;
    QFileInfoList m_entries;
    QFileSystemWatcher m_watcher;
    bool m_hidden = false;
};
