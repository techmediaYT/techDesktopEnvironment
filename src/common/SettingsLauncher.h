#pragma once

#include <QObject>
#include <QProcess>
#include <QStandardPaths>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QString>

// Backs the "All settings.." row and the Wi-Fi/Bluetooth options links
// in ControlPanel.qml. tSettings is installed beside the top bar in the
// native build, so look beside this executable as well as on PATH.
//
// Registered as a QML singleton (see topbar/main.cpp).
class SettingsLauncher : public QObject
{
    Q_OBJECT

public:
    explicit SettingsLauncher(QObject *parent = nullptr) : QObject(parent) {}

public slots:
    // Finds tsettings on PATH or next to tde-topbar (the CMake install
    // rule puts both executables in bin), then launches it detached.
    // Missing binaries still produce an explicit UI notification.
    Q_INVOKABLE void openSettings(const QString &page = QString())
    {
        QString settingsBinary = QStandardPaths::findExecutable(QStringLiteral("tsettings"));
        if (settingsBinary.isEmpty()) {
            const QString sibling = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("tsettings"));
            if (QFileInfo::exists(sibling) && QFileInfo(sibling).isExecutable()) settingsBinary = sibling;
        }

        if (settingsBinary.isEmpty()) {
            emit notImplementedYet();
            return;
        }

        QStringList args;
        if (!page.isEmpty()) {
            // Deep-link into a specific panel, e.g. openSettings("network")
            // -> `tsettings --page network`, once tSettings actually
            // parses that flag.
            args << QStringLiteral("--page") << page;
        }

        if (!QProcess::startDetached(settingsBinary, args)) {
            emit notImplementedYet();
        }
    }

signals:
    // UI-facing signal for "tSettings isn't available on this system
    // yet" -- ControlPanel.qml listens for this to show a brief
    // "tSettings -- coming soon" state instead of doing nothing.
    void notImplementedYet();
};
