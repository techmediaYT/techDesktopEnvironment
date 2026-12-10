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

    // A settings model can be destroyed while a system probe is still
    // running (for example kscreen-doctor during application shutdown).
    // QProcess warns and kills the child from its destructor in that case.
    // Stop it explicitly while the owner is emitting destroyed(), and
    // disconnect completion callbacks first so they cannot touch an owner
    // that is already being torn down.
    QObject::connect(owner, &QObject::destroyed, p, [p] {
        QObject::disconnect(p, nullptr, p, nullptr);
        if (p->state() == QProcess::NotRunning) return;
        p->terminate();
        if (!p->waitForFinished(300)) {
            p->kill();
            p->waitForFinished(1000);
        }
    });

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
