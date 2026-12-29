#pragma once
#include "engine.hpp"
#include "update.hpp"
#include "power.hpp"
#include "text.hpp"
#include <QLabel>
#include <QPushButton>
#include <QComboBox>
#include <QSystemTrayIcon>
#include <QMenu>

namespace slb {
class Artwork;
class LinuxTray;
class Window : public QWidget {
    Q_OBJECT
public:
    Window();
    void render(Status value);
    void restore();
    bool canHideToTray() const;
signals:
    void enable(bool on);
    void pair();
    void cancel();
    void revoke(slb::Id id);
    void selectDevice(slb::Id id);
    void retry();
    void localTest(bool on);
protected:
    void closeEvent(QCloseEvent *event) override;
private:
    void translate();
    void updatePower();
    void updateSettingsButton();
    void feedbackDialog();
    void settingsDialog();
    void logDialog();
    void quit();
    void display(K heading, K description);
    void showError();
    Text t;
    Updates updater;
    bool locked=false;
private slots:
    void lockChanged(bool value);
private:
    Status state;
    AwakePlan plan;
    Power power;
    Power displayGuard{true};
    bool protectDesktop=false;
    qint64 grace=0;
    bool firstRun,intro,exiting=false,inTray=false;
    QTimer trayCheck;
    QSystemTrayIcon *tray;
#ifdef Q_OS_LINUX
    LinuxTray *linuxTray;
#endif
    QAction *showAction,*quitAction;
    QComboBox *language,*mode;
    QWidget *introCard,*panel;
    QLabel *title,*details,*instructions,*explanation,*vpn,*steamValue,*steamName,
           *consoleValue,*coffee,*coffeeHint,*foot,*time,*indicator;
    QPushButton *action,*forget,*journal,*test,*help,*settings,*github,*feedback;
    Artwork *art;
};
}
