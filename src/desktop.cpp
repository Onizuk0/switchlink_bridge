#include "desktop.hpp"
#include <QCoreApplication>
#include <QDir>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
namespace slb {
QString launchPath() {
#ifdef Q_OS_LINUX
    const auto image=qEnvironmentVariable("APPIMAGE");
    if (QDir::isAbsolutePath(image) && QFileInfo(image).isExecutable()) return image;
#endif
    return QCoreApplication::applicationFilePath();
}
#ifdef Q_OS_WIN
static const auto runKey=QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run");
bool autostartEnabled() { return QSettings(runKey,QSettings::NativeFormat).contains("SwitchLinkBridge"); }
bool setAutostart(bool on) {
    QSettings s(runKey,QSettings::NativeFormat);
    if (on) s.setValue("SwitchLinkBridge",QString("\"%1\" --login").arg(QDir::toNativeSeparators(launchPath())));
    else s.remove("SwitchLinkBridge");
    s.sync();
    return s.status()==QSettings::NoError;
}
#else
static QString startupFile() {
#ifdef Q_OS_MACOS
    return QDir::homePath()+"/Library/LaunchAgents/org.switchlink.bridge.plist";
#else
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)+"/autostart/switchlink-bridge.desktop";
#endif
}
bool autostartEnabled() { return QFile::exists(startupFile()); }
bool setAutostart(bool on) {
    const auto file=startupFile();
    if (!on) return !QFile::exists(file) || QFile::remove(file);
    if (!QDir().mkpath(QFileInfo(file).absolutePath())) return false;
    QString exe=launchPath();
#ifdef Q_OS_MACOS
    QString data="<plist version=\"1.0\"><dict><key>Label</key><string>org.switchlink.bridge</string>"
        "<key>ProgramArguments</key><array><string>"+exe.toHtmlEscaped()+"</string><string>--login</string></array>"
        "<key>RunAtLoad</key><true/></dict></plist>";
#else
    if (exe.contains('\n') || exe.contains('\r')) return false;
    exe.replace("\\","\\\\\\\\").replace("\"","\\\\\"").replace("$","\\\\$").replace("`","\\\\`").replace("%","%%");
    QString data="[Desktop Entry]\nType=Application\nName=SwitchLink Bridge\nExec=\""+exe+"\" --login\nIcon=switchlink-bridge\n";
#endif
    QSaveFile out(file);
    auto bytes=data.toUtf8();
    return out.open(QIODevice::WriteOnly) && out.write(bytes)==bytes.size() && out.commit();
}
#endif
}
