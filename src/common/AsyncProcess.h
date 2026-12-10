#pragma once

#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <functional>

// Non-blocking command runner shared by every model that talks to a
// system tool (wpctl, nmcli, powerprofilesctl, ...). Replaces
// QProcess::waitForFinished / QProcess::execute, which stall the GUI
// thread (a slow or hung tool froze the whole UI for up to seconds).
//
// The callback runs on the owner's thread. If `owner` is destroyed first
// the process is torn down with it and the callback never fires, so
// capturing `this` is safe. A process that outlives `timeoutMs` is killed
// and reported as failed.
namespace tde {

using ProcessCallback = std::function<void(bool ok, const QString &output)>;

inline void run(QObject *owner, const QString &program, const QStringList &args,
                ProcessCallback done = {}, int timeoutMs = 4000)
{
    auto *p = new QProcess(owner);
    p->setProcessChannelMode(QProcess::SeparateChannels);
    auto *timer = new QTimer(p);
    timer->setSingleShot(true);
    QObject::connect(timer, &QTimer::timeout, p, [p] { p->kill(); });
    QObject::connect(p, &QProcess::errorOccurred, p, [p, done](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) {
            if (done) done(false, QString());
            p->deleteLater();
        }
    });
    QObject::connect(p, &QProcess::finished, p, [p, done](int code, QProcess::ExitStatus st) {
        const bool ok = st == QProcess::NormalExit && code == 0;
        const QString out = QString::fromUtf8(p->readAllStandardOutput());
        if (done) done(ok, out);
        p->deleteLater();
    });
    p->start(program, args);
    timer->start(timeoutMs);
}

} // namespace tde
