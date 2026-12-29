#include "instance.hpp"
#include <QProcess>
#include <QEventLoop>
#include "window.hpp"
#ifdef Q_OS_LINUX
#include "tray.hpp"
#endif
#include <QApplication>
#include <QTemporaryDir>
#include <QSettings>
#include <QDir>
#include <QClipboard>
#include <QDialog>
#include <QMessageBox>
#include <QTabWidget>
#include <QLocale>
#include <QDesktopServices>
#include <QToolButton>
#include <QUrl>

using namespace slb;

// Exercise actual link activation without launching a browser in the test.
class UrlCapture : public QObject {
    Q_OBJECT
public:
    QStringList urls;
public slots:
    void capture(const QUrl &url) { urls.append(url.toString()); }
};
#ifdef Q_OS_LINUX
int checkTray(QApplication &app);
#endif
static QPushButton *button(QWidget *parent,const QString &text) {
    if (parent) for (auto *b : parent->findChildren<QPushButton*>())
        if (b->isVisible() && b->text()==text) return b;
    qFatal("Button missing: %s",qPrintable(text));
}
int main(int argc, char **argv) {
#ifdef Q_OS_LINUX
    if (argc==2 && QByteArray(argv[1])=="--xembed-tray") return runXEmbed(argc,argv);
    const bool testTray=argc==2 && QByteArray(argv[1])=="--test-tray";
    // Only the integration test runs on a private session bus with a panel.
    if (!testTray) qputenv("DBUS_SESSION_BUS_ADDRESS","unix:path=/nonexistent/bridge-test-bus");
#endif
    QApplication app(argc,argv);
    if (app.arguments().size()==3 && app.arguments()[1]=="--activate") {
        Instance secondary(app.arguments()[2]);
        return secondary.start()==Instance::Restored ? 0 : 1;
    }
    app.setStyle("Fusion");
    QTemporaryDir tmp;
    Instance primary(tmp.path());
    if (!tmp.isValid() || primary.start()!=Instance::Primary) qFatal("Instance lock failed");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,tmp.path());
    app.setOrganizationName("test");
    QLocale::setDefault(QLocale(QLocale::Russian,QLocale::Russia));
    if (Text().lang!=0) qFatal("Default language must be English");
    QSettings().setValue("ru",true);
#ifdef Q_OS_LINUX
    if (testTray) return checkTray(app);
#endif
    if (Text().lang!=1) qFatal("Settings migration failed");
    QSettings().setValue("language","de");
    if (Text().lang!=7) qFatal("Explicit language preference lost");
    QSettings().remove("language");
    UrlCapture links;
    QDesktopServices::setUrlHandler("https",&links,"capture");
    for (int i=0;i<8;i++) {
        QSettings().setValue("welcomed",false);
        QSettings().setValue("autoAwake",true);
        QSettings().remove("awakeMode");
        QSettings().remove("adapter");
        Window w;
        if (!w.windowTitle().contains(BRIDGE_VERSION)) qFatal("Missing build version");
        QObject::connect(&primary,&Instance::showRequested,&w,&Window::restore);
        w.show();
        auto *tray=w.findChild<QSystemTrayIcon*>();
        if (!tray || tray->icon().isNull()) qFatal("Tray not initialized");
#ifndef Q_OS_LINUX
        if (QSystemTrayIcon::isSystemTrayAvailable() && !tray->isVisible()) qFatal("Tray not visible");
#endif
        auto *language=w.findChild<QComboBox*>("language");
        if (!language || language->count()!=8) qFatal("Missing languages");
        language->setCurrentIndex(i);
        Text t;
        if (t.lang!=i) qFatal("Wrong language");
        for (int k=0;k<int(K::Count);++k)
            if (t(K(k)).isEmpty()) qFatal("Missing text");
        Status state;
        auto check=[&](QString name){
            w.render(state);
            app.processEvents();
            app.processEvents();
            auto *settings=button(&w,t(K::Settings));
            if (!settings->isEnabled() || settings->icon().isNull() ||
                settings->shortcut()!=QKeySequence(Qt::CTRL | Qt::Key_Comma) ||
                settings->width()<settings->sizeHint().width() ||
                !w.rect().contains(settings->geometry()) || settings->geometry().intersects(language->geometry()))
                qFatal("Settings button clipped or disabled: %s",qPrintable(Text::codes[i]));
            if (name!="intro") {
                auto *report=button(&w,t(K::Feedback));
                if (!report->isEnabled() || report->width()<report->sizeHint().width() ||
                    !w.rect().contains(QRect(report->mapTo(&w,QPoint()),report->size())))
                    qFatal("Feedback button unavailable in %s",qPrintable(name));
            }
            for (auto *l:w.findChildren<QLabel*>()) {
                if (l->isVisible() && l->wordWrap() && !l->text().isEmpty() && l->height()+1<l->heightForWidth(l->width()))
                    qFatal("Clipped %s %s %d / %d %s",qPrintable(Text::codes[i]),qPrintable(name),l->height(),l->heightForWidth(l->width()),qPrintable(l->text().left(28)));
                if (name=="wide" && l->objectName()=="title" && std::abs(l->mapTo(&w,l->rect().center()).x()-w.width()/2)>5)
                    qFatal("Layout is not centered");
            }
            if (argc>1) w.grab().save(QDir(argv[1]).filePath(name+"-"+Text::codes[i]+".png"));
            if (name!="wide" && (w.width()>620 || w.height()>710))
                qFatal("Unexpected size %dx%d %s",w.width(),w.height(),qPrintable(name));
        };
        check("intro");
        QTimer::singleShot(0,&w,[&]{
            auto *dialog=app.activeModalWidget();
            if (!dialog || dialog->windowTitle()!=t(K::Settings)) qFatal("Missing settings on welcome screen");
            button(dialog,t(K::Cancel))->click();
        });
        button(&w,t(K::Settings))->click();
#ifdef Q_OS_LINUX
        QTimer::singleShot(0,&w,[&]{ button(app.activeModalWidget(),t(K::Copy))->click(); });
        button(&w,t(K::Log))->click();
        if (!app.clipboard()->text().startsWith("tray=")) qFatal("Missing startup tray diagnostics");
#endif
        w.resize(568,602);
        app.processEvents();
        button(&w,t(K::Start))->click();
        if (!QSettings().value("welcomed").toBool()) qFatal("Missing welcome preference");
        app.processEvents();
        auto *notice=qobject_cast<QDialog*>(app.activeModalWidget());
        if (!notice || notice->findChild<QLabel*>("title")->text()!=t(K::Testing))
            qFatal("First launch did not open testing notice");
        if (argc>1) notice->grab().save(QDir(argv[1]).filePath("feedback-"+Text::codes[i]+".png"));
        for (auto *l:notice->findChildren<QLabel*>())
            if (l->wordWrap() && l->height()+1<l->heightForWidth(l->width()))
                qFatal("Clipped feedback text");
        links.urls.clear();
        for (auto *link:notice->findChildren<QToolButton*>()) {
            if (link->icon().isNull() || !link->isVisible()) qFatal("Missing QR code");
            link->click();
        }
        if (links.urls!=QStringList{"https://t.me/truesigma15","https://github.com/Onizuk0/switchlink/issues"})
            qFatal("Wrong feedback links");
        button(notice,t(K::Continue))->click();
        check("waiting");
        button(&w,t(K::Feedback))->click();
        auto *reopened=qobject_cast<QDialog*>(app.activeModalWidget());
        if (!reopened || reopened->findChildren<QToolButton*>().size()!=2)
            qFatal("Cannot reopen QR codes from the main screen");
        reopened->reject();
        for (auto *b:w.findChildren<QPushButton*>())
            if (b->isVisible() && b->accessibleName()==t(K::Help)) b->click();
        button(&w,t(K::Start))->click();
        app.processEvents();
        if (app.activeModalWidget()) qFatal("Repeated testing notice after help");
        {
            Window again;
            again.show();
            app.processEvents();
            if (app.activeModalWidget() || !again.findChild<QComboBox*>("caffeine")->isVisible())
                qFatal("Welcome flow repeated on second launch");
            button(&again,t(K::Feedback));
        }
#ifdef Q_OS_LINUX
        button(&w,t(K::Log));
#endif
        QTimer::singleShot(0,&w,[&]{
            auto *dialog=app.activeModalWidget();
            auto *tabs=dialog ? dialog->findChild<QTabWidget*>() : nullptr;
            if (!tabs || tabs->count()!=3 || tabs->tabText(0)!=t(K::Access) ||
                tabs->tabText(1)!=t(K::Devices) || tabs->tabText(2)!=t(K::Network))
                qFatal("Missing settings tabs");
            bool updateHint=false;
            for (auto *l:dialog->findChildren<QLabel*>())
                if (l->isVisible() && l->text()==t(K::UpdatesHint)) updateHint=true;
            if (!updateHint) qFatal("Missing update explanation");
            if (argc>1) dialog->grab().save(QDir(argv[1]).filePath("settings-"+Text::codes[i]+".png"));
            tabs->setCurrentIndex(1);
            button(dialog,t(K::AddDevice));
            tabs->setCurrentIndex(2);
            auto *adapter=tabs->findChild<QComboBox*>("adapter");
            if (!adapter || !adapter->isVisible()) qFatal("No network choice");
            button(dialog,t(K::Save))->click();
        });
        button(&w,t(K::Settings))->click();
        if (!QSettings().contains("adapter")) qFatal("Adapter choice not saved");
        state.host=42;
        state.pc="Gaming-PC";
        check("ready");
        if (!w.findChild<QLabel*>("steam")->text().contains(t(K::Online))) qFatal("Missing Steam status");
        state.code="0123456789abcdef0123456789abcdef";
        state.left=179;
        check("code");
        state.code.clear();
        state.device=13371337;
        state.linkedHost=42;
        state.listening=true;
        check("paired");
        auto *m=w.findChild<QComboBox*>("caffeine");
        auto *hint=w.findChild<QLabel*>("caffeineHint");
        if (!hint || !hint->isVisible() || hint->text()!=t(K::CaffeineHint) ||
            !m || !m->toolTip().contains(t(K::CaffeineModesHint)) ||
            button(&w,t(K::Test))->toolTip()!=t(K::LanTestHint))
            qFatal("Missing localized function hints");
        m->setCurrentIndex(0);
        emit m->activated(0);
        state.opened=state.streaming=true;
        state.mbps=8.5;
        check("playing");
        if (i==1) {
            w.resize(1440,900);
            check("wide");
            w.resize(568,602);
        }
        state.opened=state.streaming=false;
        state.error=Error::Timeout;
        state.log={"test"};
        state.sharedIp=state.posted=true;
        check("timeout");
        state.sharedIp=false;
        check("vpn");
        for (int error=int(Error::Storage);error<=int(Error::HostLost);++error) {
            state.error=Error(error);
            check("failure");
        }
        QTimer::singleShot(0,&w,[&]{
            button(app.activeModalWidget(),t(K::Copy))->click();
        });
        button(&w,t(K::Log))->click();
        auto expectedLog=state.log;
#ifdef Q_OS_LINUX
        expectedLog.append("desktop=active");
        expectedLog.append("tray=no-session-bus platform="+app.platformName());
#endif
        if (app.clipboard()->text()!=expectedLog.join('\n')) qFatal("Wrong log");
        bool local=false;
        QObject::connect(&w,&Window::localTest,&w,[&](bool v){ local=v; });
        button(&w,t(K::Test))->click();
        if (!local) qFatal("Failed to start local test");
        state.error=Error::None;
        state.localTest=state.connecting=true;
        state.left=120;
        check("test");
        button(&w,t(K::StopTest))->click();
        if (local) qFatal("Failed to cancel local test");
        QTimer::singleShot(0,&w,[&]{
            auto *dialog=app.activeModalWidget();
            if (argc>1) dialog->grab().save(QDir(argv[1]).filePath("close-"+Text::codes[i]+".png"));
            button(dialog,t(K::Cancel))->click();
        });
        if (w.close() || !w.isVisible()) qFatal("Cancel closed the window");
        QTimer::singleShot(0,&w,[&]{
            button(app.activeModalWidget(),t(w.canHideToTray()?K::Tray:K::Minimize))->click();
        });
        w.close();
        app.processEvents();
        if (w.isVisible() && !w.isMinimized()) qFatal("Window did not minimize");
        if (!w.canHideToTray() && !w.isVisible()) qFatal("Window vanished without a tray");
        if (i==0) {
            // Simulate a panel that accepted the item but never displayed it.
            w.hide();
            QEventLoop loop;
            QProcess second;
            QObject::connect(&second,&QProcess::finished,&loop,&QEventLoop::quit);
            QTimer::singleShot(4500,&loop,&QEventLoop::quit);
            second.start(app.applicationFilePath(),{"--activate",tmp.path()});
            loop.exec();
            if (second.state()!=QProcess::NotRunning || second.exitStatus()!=QProcess::NormalExit || second.exitCode()!=0 ||
                !w.isVisible() || w.isMinimized()) qFatal("Second launch failed to restore hidden window");
        } else {
            const bool registered=tray->isVisible();
            tray->contextMenu()->actions().first()->trigger();
            if (!w.isVisible() || w.isMinimized() || registered!=tray->isVisible()) qFatal("Tray restore failed");
        }
        QTimer::singleShot(0,&w,[&]{ button(app.activeModalWidget(),t(K::Quit))->click(); });
        if (!w.close()) qFatal("Quit cancelled");
    }
    QDesktopServices::unsetUrlHandler("https");
}

#include "ui.moc"
