#pragma once

#include <QObject>
#include <QFile>
#include <QDir>
#include <QGuiApplication>
#include <QClipboard>
#include <QScreen>
#include <QStorageInfo>
#include <QSysInfo>
#include <QProcess>
#include <QDateTime>
#include <QStandardPaths>
#include <QThread>
#include <QVariantList>
#include <QVariantMap>
#include <QRegularExpression>
#include <QLocale>

// Read-only facts about this machine for the About / Display pages.
// Everything is gathered once at construction (cheap /proc and /etc
// reads) except uptime and memory use, which are re-read on demand via
// refresh().
class SystemInfo : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString osName READ osName CONSTANT)
    Q_PROPERTY(QString kernel READ kernel CONSTANT)
    Q_PROPERTY(QString hostname READ hostname CONSTANT)
    Q_PROPERTY(QString architecture READ architecture CONSTANT)
    Q_PROPERTY(QString cpu READ cpu CONSTANT)
    Q_PROPERTY(int cpuThreads READ cpuThreads CONSTANT)
    Q_PROPERTY(QString gpu READ gpu NOTIFY gpuChanged)
    Q_PROPERTY(QString memory READ memory NOTIFY refreshed)
    Q_PROPERTY(double memoryUsedFraction READ memoryUsedFraction NOTIFY refreshed)
    Q_PROPERTY(QString disk READ disk CONSTANT)
    Q_PROPERTY(double diskUsedFraction READ diskUsedFraction CONSTANT)
    Q_PROPERTY(QString uptime READ uptime NOTIFY refreshed)
    Q_PROPERTY(QString session READ session CONSTANT)
    Q_PROPERTY(QString desktop READ desktop CONSTANT)
    Q_PROPERTY(QString qtVersion READ qtVersion CONSTANT)
    Q_PROPERTY(QString userName READ userName CONSTANT)
    Q_PROPERTY(QString fullName READ fullName CONSTANT)
    Q_PROPERTY(QString screens READ screens CONSTANT)
    Q_PROPERTY(QString tdeVersion READ tdeVersion CONSTANT)
    Q_PROPERTY(QString tdeBuild READ tdeBuild CONSTANT)
    Q_PROPERTY(QVariantList screenList READ screenList CONSTANT)

public:
    explicit SystemInfo(QObject *parent = nullptr) : QObject(parent)
    {
        readMemory();
        detectGpu();
    }

    QString osName() const
    {
        const QString pretty = osRelease(QStringLiteral("PRETTY_NAME"));
        return pretty.isEmpty() ? QSysInfo::prettyProductName() : pretty;
    }
    QString kernel() const { return QSysInfo::kernelType() + QLatin1Char(' ') + QSysInfo::kernelVersion(); }
    QString hostname() const { return QSysInfo::machineHostName(); }
    QString architecture() const { return QSysInfo::currentCpuArchitecture(); }
    int cpuThreads() const { return QThread::idealThreadCount(); }

    QString cpu() const
    {
        QFile f(QStringLiteral("/proc/cpuinfo"));
        if (f.open(QIODevice::ReadOnly)) {
            const auto lines = QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'));
            for (const QString &l : lines) {
                if (l.startsWith(QLatin1String("model name")) || l.startsWith(QLatin1String("Hardware"))) {
                    return l.section(QLatin1Char(':'), 1).simplified();
                }
            }
        }
        return tr("Unknown processor");
    }

    QString gpu() const { return m_gpu; }
    QString memory() const { return m_memory; }
    double memoryUsedFraction() const { return m_memFraction; }

    QString disk() const
    {
        const QStorageInfo s = QStorageInfo::root();
        return tr("%1 free of %2").arg(size(s.bytesAvailable()), size(s.bytesTotal()));
    }
    double diskUsedFraction() const
    {
        const QStorageInfo s = QStorageInfo::root();
        return s.bytesTotal() > 0 ? 1.0 - double(s.bytesAvailable()) / double(s.bytesTotal()) : 0.0;
    }

    QString uptime() const
    {
        QFile f(QStringLiteral("/proc/uptime"));
        if (!f.open(QIODevice::ReadOnly)) return {};
        qint64 s = qint64(f.readAll().split(' ').value(0).toDouble());
        const qint64 d = s / 86400; s %= 86400;
        const qint64 h = s / 3600; s %= 3600;
        const qint64 m = s / 60;
        QStringList parts;
        if (d) parts << tr("%n day(s)", nullptr, int(d));
        if (h) parts << tr("%1 h").arg(h);
        parts << tr("%1 min").arg(m);
        return parts.join(QLatin1Char(' '));
    }

    QString session() const
    {
        const QString t = qEnvironmentVariable("XDG_SESSION_TYPE");
        if (!t.isEmpty()) return t.left(1).toUpper() + t.mid(1);
        return qEnvironmentVariableIsSet("WAYLAND_DISPLAY") ? QStringLiteral("Wayland") : QStringLiteral("Unknown");
    }
    QString desktop() const
    {
        const QString d = qEnvironmentVariable("XDG_CURRENT_DESKTOP");
        return d.isEmpty() ? QStringLiteral("tDE Moonlight") : d;
    }
    QString qtVersion() const { return QString::fromLatin1(qVersion()); }

    QString userName() const
    {
        const QString u = qEnvironmentVariable("USER");
        return u.isEmpty() ? qEnvironmentVariable("LOGNAME") : u;
    }
    QString fullName() const
    {
        QFile f(QStringLiteral("/etc/passwd"));
        if (f.open(QIODevice::ReadOnly)) {
            const auto lines = QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'));
            for (const QString &l : lines) {
                const QStringList p = l.split(QLatin1Char(':'));
                if (p.size() > 4 && p.at(0) == userName()) {
                    const QString n = p.at(4).section(QLatin1Char(','), 0, 0);
                    if (!n.isEmpty()) return n;
                }
            }
        }
        return userName();
    }

    QVariantList screenList() const
    {
        QVariantList out;
        for (QScreen *s : QGuiApplication::screens()) {
            out << QVariantMap{
                {QStringLiteral("name"), s->name()},
                {QStringLiteral("model"), (s->manufacturer() + QLatin1Char(' ') + s->model()).trimmed()},
                {QStringLiteral("width"), s->size().width()},
                {QStringLiteral("height"), s->size().height()},
                {QStringLiteral("refresh"), s->refreshRate()},
                {QStringLiteral("scale"), s->devicePixelRatio()},
                {QStringLiteral("dpi"), s->physicalDotsPerInch()},
                {QStringLiteral("mmWidth"), s->physicalSize().width()},
                {QStringLiteral("mmHeight"), s->physicalSize().height()}};
        }
        return out;
    }
    QString screens() const
    {
        QStringList parts;
        for (const QVariant &v : screenList()) {
            const QVariantMap m = v.toMap();
            parts << QStringLiteral("%1×%2 @ %3 Hz").arg(m[QStringLiteral("width")].toInt())
                         .arg(m[QStringLiteral("height")].toInt())
                         .arg(m[QStringLiteral("refresh")].toDouble(), 0, 'f', 0);
        }
        return parts.join(QStringLiteral(", "));
    }

    QString tdeVersion() const
    {
#ifdef TDE_VERSION_STRING
        return QStringLiteral(TDE_VERSION_STRING);
#else
        return QStringLiteral("dev");
#endif
    }
    QString tdeBuild() const
    {
#ifdef TDE_BUILD_INFO
        return QStringLiteral(TDE_BUILD_INFO);
#else
        return QStringLiteral("unknown");
#endif
    }

    Q_INVOKABLE void refresh()
    {
        readMemory();
        emit refreshed();
    }

    Q_INVOKABLE void copyToClipboard(const QString &text)
    {
        QGuiApplication::clipboard()->setText(text);
    }

    // "Key: value" lines for the About page's copy button.
    Q_INVOKABLE QString summaryText() const
    {
        return QStringLiteral("tDE Moonlight %1 (%2)\nOS: %3\nKernel: %4\nHost: %5\nCPU: %6 (%7 threads)\n"
                              "GPU: %8\nMemory: %9\nDisk: %10\nDisplay: %11\nSession: %12 / %13\nQt: %14\n")
            .arg(tdeVersion(), tdeBuild(), osName(), kernel(), hostname(), cpu())
            .arg(cpuThreads()).arg(gpu(), memory(), disk(), screens(), session(), desktop(), qtVersion());
    }

signals:
    void refreshed();
    void gpuChanged();

private:
    static QString size(qint64 bytes)
    {
        return QLocale().formattedDataSize(bytes, 1, QLocale::DataSizeTraditionalFormat);
    }

    static QString osRelease(const QString &key)
    {
        QFile f(QStringLiteral("/etc/os-release"));
        if (!f.open(QIODevice::ReadOnly)) return {};
        const auto lines = QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'));
        for (const QString &l : lines) {
            if (l.startsWith(key + QLatin1Char('='))) {
                QString v = l.mid(key.size() + 1).trimmed();
                if (v.size() >= 2 && v.startsWith(QLatin1Char('"')) && v.endsWith(QLatin1Char('"'))) {
                    v = v.mid(1, v.size() - 2);
                }
                return v;
            }
        }
        return {};
    }

    void readMemory()
    {
        QFile f(QStringLiteral("/proc/meminfo"));
        if (!f.open(QIODevice::ReadOnly)) return;
        qint64 total = 0, avail = 0;
        const auto lines = QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'));
        for (const QString &l : lines) {
            if (l.startsWith(QLatin1String("MemTotal:"))) total = l.split(QRegularExpression(QStringLiteral("\\s+"))).value(1).toLongLong() * 1024;
            else if (l.startsWith(QLatin1String("MemAvailable:"))) avail = l.split(QRegularExpression(QStringLiteral("\\s+"))).value(1).toLongLong() * 1024;
        }
        if (total > 0) {
            m_memFraction = 1.0 - double(avail) / double(total);
            m_memory = tr("%1 used of %2").arg(size(total - avail), size(total));
        }
    }

    // GPU name via lspci if present (async so the window never waits).
    void detectGpu()
    {
        m_gpu = tr("Unknown graphics");
        if (QStandardPaths::findExecutable(QStringLiteral("lspci")).isEmpty()) return;
        auto *p = new QProcess(this);
        connect(p, &QProcess::finished, this, [this, p] {
            const auto lines = QString::fromUtf8(p->readAllStandardOutput()).split(QLatin1Char('\n'));
            for (const QString &l : lines) {
                if (l.contains(QLatin1String("VGA compatible")) || l.contains(QLatin1String("3D controller"))
                    || l.contains(QLatin1String("Display controller"))) {
                    QString name = l.section(QLatin1String(": "), 1).simplified();
                    name.remove(QRegularExpression(QStringLiteral("\\s*\\(rev [0-9a-f]+\\)$")));
                    if (!name.isEmpty()) { m_gpu = name; emit gpuChanged(); break; }
                }
            }
            p->deleteLater();
        });
        p->start(QStringLiteral("lspci"), {});
    }

    QString m_gpu, m_memory = QStringLiteral("—");
    double m_memFraction = 0;
};
