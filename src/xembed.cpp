#include "tray.hpp"
#include <QApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMenu>
#include <QSocketNotifier>
#include <QSystemTrayIcon>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <unistd.h>
#include <xcb/xcb.h>

namespace slb {
namespace {
void sendAction(const char *action) {
    std::puts(action);
    std::fflush(stdout);
}

// A Qt tray widget has valid geometry even if the manager has ignored its
// docking request. An XEmbed host reparents the icon into its own window.
bool docked(QMenu &menu) {
#if QT_CONFIG(xcb)
    auto *x11=qApp->nativeInterface<QNativeInterface::QX11Application>();
    if (!x11 || !QSystemTrayIcon::isSystemTrayAvailable()) return false;
    auto *connection=x11->connection();
    for (auto *widget : QApplication::topLevelWidgets()) {
        // The icon and the popup are the only windows in this process.
        if (widget==&menu || !widget->internalWinId() || !widget->isVisible() ||
            widget->windowType()==Qt::ToolTip) continue;
        const auto request=xcb_query_tree(connection,widget->internalWinId());
        auto *tree=xcb_query_tree_reply(connection,request,nullptr);
        if (!tree) continue;
        const bool embedded=tree->parent!=XCB_NONE && tree->parent!=tree->root;
        std::free(tree);
        if (embedded) return true;
    }
#endif
    return false;
}
}

// Qt can only use one platform plugin per process. Keep the Bridge window
// on its original platform and run only the legacy icon/menu on X11.
int runXEmbed(int argc,char **argv) {
    qputenv("QT_QPA_PLATFORM","xcb");
    qputenv("QT_QPA_PLATFORMTHEME","generic");
    qputenv("QT_XCB_GL_INTEGRATION","none");
    // Otherwise Qt can select the same broken SNI watcher on X11 as well.
    qputenv("DBUS_SESSION_BUS_ADDRESS","disabled:");
    qunsetenv("SESSION_MANAGER");
    QApplication app(argc,argv);
    app.setQuitOnLastWindowClosed(false);
    app.setApplicationDisplayName("SwitchLink Bridge");
    app.setDesktopFileName("switchlink-bridge");
    QMenu menu;
    auto *open=menu.addAction("Show Bridge",[]{ sendAction("show"); });
    auto *quit=menu.addAction("Quit",[]{ sendAction("quit"); });
    QSystemTrayIcon tray(QIcon(":/assets/icon.png"));
    tray.setContextMenu(&menu);
    QObject::connect(&tray,&QSystemTrayIcon::activated,&app,[](auto reason) {
        if (reason==QSystemTrayIcon::Trigger || reason==QSystemTrayIcon::DoubleClick ||
            reason==QSystemTrayIcon::MiddleClick) sendAction("show");
    });
    QByteArray input;
    QSocketNotifier pipe(STDIN_FILENO,QSocketNotifier::Read);
    QObject::connect(&pipe,&QSocketNotifier::activated,&app,[&] {
        char data[4096];
        const auto size=::read(STDIN_FILENO,data,sizeof(data));
        if (size<0 && errno==EINTR) return;
        if (size<=0) { app.quit(); return; } // Parent exited or switched back to SNI.
        input.append(data,size);
        while (input.contains('\n')) {
            const auto end=input.indexOf('\n');
            const auto labels=QJsonDocument::fromJson(input.first(end)).array();
            input.remove(0,end+1);
            if (labels.size()!=3) continue;
            open->setText(labels[0].toString());
            quit->setText(labels[1].toString());
            tray.setToolTip(labels[2].toString());
        }
    });
    tray.show();
    QTimer check;
    bool embedded=false;
    QObject::connect(&check,&QTimer::timeout,&app,[&] {
        const bool now=docked(menu);
        if (now==embedded) {
            if (!now && !QSystemTrayIcon::isSystemTrayAvailable()) check.setInterval(1500);
            return;
        }
        embedded=now;
        sendAction(now ? "ready" : "lost");
        check.setInterval(1000);
    });
    check.start(250);
    return app.exec();
}
}
