#include "window.hpp"
#include "desktop.hpp"
#include "storage.hpp"
#include <QCheckBox>
#include <QFileInfo>
#include <QTimeEdit>
#include <QTabWidget>
#include <QToolButton>
#ifdef Q_OS_LINUX
#include "tray.hpp"
#include <QDBusPendingReply>
#include <QDBusPendingCallWatcher>
#endif
#include <QBoxLayout>
#include <QClipboard>
#include <QGuiApplication>
#include <QPlainTextEdit>
#include <QDialog>
#include <QGridLayout>
#include <QFontDatabase>
#include <QApplication>
#include <QCloseEvent>
#include <QDateTime>
#include <QDesktopServices>
#include <QMessageBox>
#include <QUrl>
#include <QResizeEvent>
#include <QPainter>
#include <algorithm>
#include <QSettings>
#include <QLocale>

namespace slb {
class Artwork : public QWidget {
public:
    Status s;
    Artwork() {
        setObjectName("artwork");
        setMinimumHeight(156);
        setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.translate(width()/2.,height()/2.);
        const auto scale=std::min({width()/460.,height()/156.,s.code.isEmpty()?3.6:1.6});
        p.scale(scale,scale);
        if (!s.code.isEmpty()) {
            p.setPen(QColor("#7894cc"));
            p.setBrush(QColor("#19243a"));
            p.drawRoundedRect(-215,-57,430,114,16,16);
            QFont font=QFontDatabase::systemFont(QFontDatabase::FixedFont);
            font.setPixelSize(24);
            font.setBold(true);
            p.setFont(font);
            p.setPen(QColor("#89efd9"));
            for (int row=0;row<2;row++) {
                QStringList groups;
                for (int col=0;col<4;col++) groups<<s.code.mid(row*16+col*4,4);
                p.drawText(QRect(-215,-45+row*43,430,46),Qt::AlignCenter,groups.join("  "));
            }
            return;
        }
        const QColor mint("#6ce7ca"), blue("#8faaff");
        p.save();
        p.scale(1,.68);
        for (int x : {-111,111}) {
            QRadialGradient glow(x,0,110);
            glow.setColorAt(0,x<0 ? QColor(50,110,240,100) : QColor(52,204,186,76));
            glow.setColorAt(1,QColor(12,18,32,0));
            p.fillRect(x-110,-110,220,220,glow);
        }
        p.restore();
        for (int x=-215;x<=215;x+=10)
            for (int y=-55;y<=55;y+=10) {
                p.setPen(QColor(151,189,255,40));
                p.drawPoint(x,y);
            }
        QLinearGradient route(-57,0,52,0);
        route.setColorAt(0,blue); route.setColorAt(1,mint);
        p.setPen(QPen(QBrush(route),2,s.opened?Qt::SolidLine:Qt::DotLine,Qt::RoundCap));
        p.drawLine(-55,0,55,0);
        p.setBrush(QColor("#172338"));
        p.setPen(QPen(s.opened?mint:QColor("#485c7b"),1.5));
        p.drawEllipse(QPoint(0,0),17,17);
        p.setPen(QPen(s.opened?mint:QColor("#b7c8e9"),1.2));
        p.drawEllipse(QPoint(0,0),9,9);
        p.drawEllipse(QPoint(0,0),4,9);
        p.drawLine(-9,0,9,0);

        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#0b1120"));
        p.drawRoundedRect(-169,-35,116,78,9,9);
        p.setBrush(QColor("#869dd8"));
        p.drawRoundedRect(-118,22,14,20,2,2);
        p.drawRoundedRect(-137,40,52,5,2,2);
        p.setBrush(QColor("#152448"));
        p.setPen(QPen(QColor("#b7caff"),2));
        p.drawRoundedRect(-169,-42,116,74,7,7);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#0a1528"));
        p.drawRoundedRect(49,-28,132,66,16,16);
        p.setBrush(QColor("#82a2ff"));
        p.drawRoundedRect(49,-32,48,64,16,16);
        p.setBrush(mint);
        p.drawRoundedRect(133,-32,48,64,16,16);
        p.setBrush(QColor("#0d1a2e"));
        p.drawRect(69,-32,92,64);
        for (QPoint c : {QPoint(60,-10),QPoint(170,9)}) p.drawEllipse(c,6,6);
        for (int i : {-4,4}) {
            p.drawEllipse(QPoint(60+i,10),2,2);
            p.drawEllipse(QPoint(60,10+i),2,2);
            p.drawEllipse(QPoint(170+i,-10),2,2);
            p.drawEllipse(QPoint(170,-10+i),2,2);
        }
        // The same landscape on the two screens.
        for (int i=0;i<2;i++) {
            p.save();
            p.translate(i ? 115 : -111,i ? 0 : -6);
            if (i) p.scale(.79,.79);
            p.setClipRect(-52,-31,104,62);
            QLinearGradient sky(0,-31,0,31);
            sky.setColorAt(0,QColor("#344fba"));
            sky.setColorAt(1,QColor("#8feae2"));
            p.fillRect(-52,-31,104,62,sky);
            p.setBrush(QColor("#f1facf"));
            p.drawEllipse(QPoint(21,-10),12,12);
            p.setBrush(QColor("#5466bf"));
            p.drawPolygon(QPolygon{{-55,15},{-31,-11},{-3,10},{14,3},{55,19},{55,33},{-55,33}});
            p.setBrush(QColor("#253978"));
            p.drawPolygon(QPolygon{{-55,3},{-12,24},{14,14},{55,-3},{55,33},{-55,33}});
            p.restore();
        }
    }
};

namespace {
class Combo : public QComboBox {
public:
    Combo() {
        setCursor(Qt::PointingHandCursor);
        setMinimumHeight(34);
        setMaxVisibleItems(12);
    }
    void paintEvent(QPaintEvent *e) override {
        QComboBox::paintEvent(e);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(QColor("#a6bcde"),1.6,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        p.translate(width()-16,height()/2);
        p.drawPolyline(QPolygon{{-4,-2},{0,2},{4,-2}});
    }
};
class WrappingLabel : public QLabel {
public:
    using QLabel::QLabel;
    void resizeEvent(QResizeEvent *event) override {
        QLabel::resizeEvent(event);
        if (wordWrap() && width()>0) {
            const int lines=heightForWidth(width());
            const int required=std::max(lines,objectName()=="muted" ? 44 : 0);
            if (minimumHeight()!=required) setMinimumHeight(required);
        }
    }
};
QLabel *label(QString text={},QString name={}) {
    auto *l=new WrappingLabel(text);
    l->setObjectName(name);
    l->setTextFormat(Qt::PlainText);
    return l;
}
QPushButton *button(QString name={}) {
    auto *b=new QPushButton;
    b->setObjectName(name);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}
QIcon symbol(K key) {
    QPixmap image(72,72);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(3,3);
    p.setPen(QPen(QColor("#bcd1f4"),1.8,Qt::SolidLine,Qt::RoundCap));
    if (key==K::Help) {
        p.drawEllipse(QPointF(12,12),9,9);
        p.drawLine(12,11,12,16);
        p.drawPoint(12,7);
    } else {
        p.translate(12,12);
        QPolygonF gear;
        QTransform turn;
        for (int i=0;i<8;++i) {
            for (auto point : {QPointF(-2.3,-7),QPointF(-1.5,-10),QPointF(1.5,-10),QPointF(2.3,-7)})
                gear << turn.map(point);
            turn.rotate(45);
        }
        p.setPen(QPen(QColor("#80e2cc"),1.8,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        p.drawPolygon(gear);
        p.drawEllipse(QPointF(0,0),3.3,3.3);
    }
    return QIcon(image);
}
void color(QLabel *l,QString c) {
    auto style="color:"+c;
    if (l->styleSheet()!=style) l->setStyleSheet(style);
}
}

Window::Window() {
    firstRun=!QSettings().value("welcomed",false).toBool();
    intro=firstRun;
    setWindowTitle("SwitchLink Bridge " BRIDGE_VERSION);
    setWindowIcon(QIcon(":/assets/icon.png"));
    setMinimumWidth(542);
    setStyleSheet(R"(
        QWidget { background:#101623; color:#eff4ff; font-size:14px; }
        QLabel { background:transparent; }
        QLabel#brand { font-size:18px; font-weight:700; }
        QLabel#title { font-size:25px; font-weight:700; }
        QLabel#muted { color:#b6c5de; }
        QLabel#foot { color:#99acc8; font-size:12px; }
        QLabel#step { color:#81e6cf; font-weight:700; font-size:13px; }
        QFrame#panel { background:#192334; border:1px solid #2a394f; border-radius:16px; }
        QPushButton { background:#76e5ce; color:#0b2927; border:none; border-radius:11px;
                       font-weight:600; padding:12px 15px; }
        QPushButton:hover { background:#9af2de; }
        QPushButton:pressed { background:#50c7ad; }
        QPushButton:focus, QComboBox:focus { outline:1px solid #a1c6f9; }
        QPushButton#secondary, QPushButton#tool, QComboBox { background:#222f45; color:#d3dff3; }
        QPushButton#tool { padding:7px 10px; font-size:13px; border-radius:9px; }
        QPushButton#secondary:hover, QPushButton#tool:hover, QComboBox:hover { background:#304563; }
        QPushButton#link { background:transparent; color:#9dbfff; font-size:13px; padding:7px; }
        QPushButton#link:hover { color:#91edd9; }
        QComboBox { border:0; border-radius:9px; padding:0 26px 0 12px; font-size:13px; }
        QComboBox::drop-down { width:0px; border:none; }
        QComboBox:disabled { color:#899bb5; }
        QAbstractItemView, QMenu { color:#e2eeff; padding:5px; background:#192438;
                     border:1px solid #334360; selection-background-color:#354e70; outline:none; }
        QAbstractItemView::item, QMenu::item { min-height:25px; padding:4px 12px; }
        QMenu::item:selected { background:#354e70; }
        QPlainTextEdit { padding:10px; border:1px solid #36475d; border-radius:9px; }
    )");
    auto *layout=new QVBoxLayout(this);
    layout->setContentsMargins(26,19,26,16);
    layout->setSpacing(0);
    auto *header=new QHBoxLayout;
    header->setSpacing(8);
    auto *icon=label();
    icon->setPixmap(QPixmap(":/assets/icon.png").scaled(36,36,Qt::KeepAspectRatio,Qt::SmoothTransformation));
    header->addWidget(icon);
    header->addWidget(label("SwitchLink Bridge","brand"));
    header->addStretch();
    header->addWidget(help=button("tool"));
    help->setStyleSheet("padding:0px;");
    help->setIcon(symbol(K::Help));
    help->setIconSize({21,21});
    help->setFixedSize(35,35);
    header->addWidget(settings=button("tool"));
    settings->setIcon(symbol(K::Settings));
    settings->setIconSize({19,19});
    settings->setFixedHeight(35);
    header->addWidget(language=new Combo);
    language->setObjectName("language");
    language->addItems(Text::languages);
    language->setCurrentIndex(t.lang);
    language->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Fixed);
    layout->addLayout(header);
    layout->addSpacing(6);
    layout->addWidget(art=new Artwork,1);
    auto *body=new QWidget;
    body->setMaximumWidth(680);
    body->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);
    auto *center=new QHBoxLayout;
    center->setSpacing(0);
    center->addStretch(1);
    center->addWidget(body,500);
    center->addStretch(1);
    layout->addLayout(center);
    auto *content=new QVBoxLayout(body);
    content->setContentsMargins(0,0,0,0);
    content->setSpacing(0);
    content->addWidget(title=label({},"title"));
    title->setAlignment(Qt::AlignCenter);
    title->setWordWrap(true);
    content->addSpacing(7);
    content->addWidget(details=label({},"muted"));
    details->setAlignment(Qt::AlignCenter);
    details->setWordWrap(true);
    details->setMinimumHeight(44);
    content->addSpacing(15);
    auto card=[&]() {
        auto *frame=new QFrame;
        frame->setObjectName("panel");
        content->addWidget(frame);
        auto *grid=new QGridLayout(frame);
        grid->setContentsMargins(18,13,18,13);
        grid->setVerticalSpacing(10);
        grid->setHorizontalSpacing(10);
        return frame;
    };
    introCard=card();
    auto *steps=static_cast<QGridLayout*>(introCard->layout());
    instructions=label(); explanation=label(); vpn=label();
    int row=0;
    for (auto *l : {instructions,explanation,vpn}) {
        l->setWordWrap(true);
        steps->addWidget(label("0"+QString::number(row+1),"step"),row,0,Qt::AlignTop);
        steps->addWidget(l,row,1);
        ++row;
    }
    steps->setColumnStretch(1,1);
    panel=card();
    auto *grid=static_cast<QGridLayout*>(panel->layout());
    grid->setColumnStretch(1,1);
    for (int i : {1,3}) {
        auto *line=new QFrame;
        line->setFixedHeight(1);
        line->setStyleSheet("background:#2c394f");
        grid->addWidget(line,i,0,1,3);
    }
    grid->addWidget(label("Steam Remote Play","muted"),0,0);
    auto *hostRow=new QHBoxLayout;
    hostRow->addStretch();
    hostRow->setSpacing(14);
    hostRow->addWidget(steamName=label({},"foot"));
    hostRow->addWidget(steamValue=label({},"steam"));
    grid->addLayout(hostRow,0,1,1,2);
    grid->addWidget(label("Nintendo Switch","muted"),2,0);
    grid->addWidget(consoleValue=label(),2,1,1,2,Qt::AlignRight);
    grid->addWidget(coffee=label({},"muted"),4,0);
    grid->addWidget(indicator=label({},"foot"),4,1,Qt::AlignRight);
    grid->addWidget(mode=new Combo,4,2,Qt::AlignRight);
    mode->setObjectName("caffeine");
    mode->setMinimumWidth(164);
    coffeeHint=label({},"foot");
    coffeeHint->setObjectName("caffeineHint");
    coffeeHint->setStyleSheet("color:#99acc8;font-size:12px;");
    coffeeHint->setWordWrap(true);
    grid->addWidget(coffeeHint,5,0,1,3);
    const bool automatic=QSettings().value("autoAwake",true).toBool();
    QSettings preferences;
    const int saved=preferences.value("awakeMode",automatic ? 1 : 0).toInt();
    plan.mode=AwakePlan::Mode(qBound(0,saved,4));
    plan.until=preferences.value("awakeUntil").toLongLong();
    if ((saved==2 || saved==3) && plan.until<=QDateTime::currentSecsSinceEpoch()) plan.choose(AwakePlan::Session,0);
    protectDesktop=preferences.value("protectDesktop",false).toBool();
    content->addSpacing(16);
    auto *actions=new QHBoxLayout;
    actions->setSpacing(10);
    actions->addWidget(action=button(),1);
    actions->addWidget(forget=button("secondary"));
    content->addLayout(actions);
    content->addSpacing(9);
    content->addWidget(foot=label({},"foot"));
    foot->setWordWrap(true);
    foot->setContentsMargins(0,0,0,8);
    auto *bottom=new QHBoxLayout;
    bottom->setSpacing(6);
    bottom->addWidget(feedback=button("tool"));
    bottom->addStretch();
    bottom->addWidget(time=label({},"foot"));
    bottom->addWidget(test=button("tool"));
    bottom->addWidget(journal=button("tool"));
    bottom->addWidget(github=button("link"));
    github->setText("SwitchLink  ·  GitHub  ↗");
    content->addLayout(bottom);
    QIcon smallIcon;
    const QPixmap logo(":/assets/icon.png");
    for (int size : {16,22,24,32,48,64})
        smallIcon.addPixmap(logo.scaled(size,size,Qt::KeepAspectRatio,Qt::SmoothTransformation));
    tray=new QSystemTrayIcon(smallIcon,this);
    auto *menu=new QMenu(this);
    showAction=menu->addAction("",this,&Window::restore);
    quitAction=menu->addAction("",this,&Window::quit);
    tray->setContextMenu(menu);
#ifdef Q_OS_LINUX
    linuxTray=new LinuxTray(tray,logo.toImage());
#endif
    connect(tray,&QSystemTrayIcon::activated,this,[this](auto reason) {
        if (reason==QSystemTrayIcon::Trigger || reason==QSystemTrayIcon::DoubleClick) restore();
    });
    connect(&trayCheck,&QTimer::timeout,this,[this] {
        if (inTray && !canHideToTray()) restore();
    });
    connect(feedback,&QPushButton::clicked,this,&Window::feedbackDialog);
    connect(github,&QPushButton::clicked,this,[]{
        QDesktopServices::openUrl(QUrl("https://github.com/Onizuk0/switchlink"));
    });
    connect(help,&QPushButton::clicked,this,[this]{ intro=!intro; render(state); });
    connect(test,&QPushButton::clicked,this,[this]{ emit localTest(true); });
    connect(settings,&QPushButton::clicked,this,&Window::settingsDialog);
    connect(journal,&QPushButton::clicked,this,&Window::logDialog);
    connect(language,&QComboBox::currentIndexChanged,this,[this](int index) {
        t.select(index);
        translate();
        render(state);
    });
    connect(mode,&QComboBox::activated,this,[this](int index){
        plan.choose(AwakePlan::Mode(index),QDateTime::currentSecsSinceEpoch());
        QSettings prefs;
        prefs.setValue("awakeMode",int(plan.mode));
        prefs.setValue("awakeUntil",plan.until);
        updatePower();
    });
    connect(action,&QPushButton::clicked,this,[this] {
        if (intro) {
            intro=false;
            render(state);
            if (firstRun) {
                firstRun=false;
                QSettings().setValue("welcomed",true);
                feedbackDialog();
            }
        } else if (state.localTest) emit localTest(false);
        else if (!state.enabled) emit enable(true);
        else if (!state.code.isEmpty()) emit cancel();
        else if (state.device) emit enable(false);
        else if (state.host) emit pair();
        else emit retry();
    });
    connect(forget,&QPushButton::clicked,this,[this] {
        const auto selectedDevice=state.device;
        if (!selectedDevice) return;
        QMessageBox confirm(QMessageBox::Question,t(K::Revoke),t(K::RevokeBody),QMessageBox::NoButton,this);
        auto *yes=confirm.addButton(t(K::Revoke),QMessageBox::DestructiveRole);
        confirm.setDefaultButton(confirm.addButton(t(K::Cancel),QMessageBox::RejectRole));
        confirm.exec();
        if (confirm.clickedButton()==yes) emit revoke(selectedDevice);
    });
    translate();
    Status initial;
    initial.enabled=!preferences.value("paused",false).toBool();
    initial.outside=!Schedule::load().now();
    render(initial);
#ifndef Q_OS_LINUX
    if (QSystemTrayIcon::isSystemTrayAvailable()) tray->show();
#endif
    connect(&updater,&Updates::downloaded,this,&Window::updateSettingsButton);
    auto *daily=new QTimer(this);
    connect(daily,&QTimer::timeout,this,[this]{ if (!state.opened && !state.connecting) updater.check(); });
    daily->start(86400000);
    if (!QCoreApplication::arguments().contains("--self-test")) QTimer::singleShot(2500,this,[this]{updater.check();});
#ifdef Q_OS_LINUX
    auto bus=QDBusConnection::sessionBus();
    if (bus.isConnected()) {
        for (const auto &service : {QString("org.gnome.ScreenSaver"),QString("org.freedesktop.ScreenSaver")}) {
            const auto path="/"+QString(service).replace('.','/');
            bus.connect(service,path,service,"ActiveChanged",this,SLOT(lockChanged(bool)));
            auto query=QDBusMessage::createMethodCall(service,path,service,"GetActive");
            query.setAutoStartService(false);
            auto *pending=new QDBusPendingCallWatcher(bus.asyncCall(query,1500),this);
            connect(pending,&QDBusPendingCallWatcher::finished,this,[this](QDBusPendingCallWatcher *w){
                QDBusPendingReply<bool> reply=*w;
                if (reply.isValid() && reply.value()) lockChanged(true);
                w->deleteLater();
            });
        }
    }
#endif
    action->setFocus();
    resize(568,intro ? 656 : 612);
}
void Window::lockChanged(bool value) {
    locked=value;
    updatePower();
}
void Window::updateSettingsButton() {
    settings->setText(t(K::Settings));
    settings->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Comma));
    QString tip=t(K::Settings)+" ("+settings->shortcut().toString(QKeySequence::NativeText)+")";
    if (!updater.path.isEmpty()) {
        tip+="\n"+t(K::Install)+" · "+QFileInfo(updater.path).fileName();
        settings->setStyleSheet("border:1px solid #79e7cd");
    }
    settings->setToolTip(tip);
}
void Window::translate() {
    language->setAccessibleName(t(K::Lang));
    help->setAccessibleName(t(K::Help));
    help->setToolTip(t(K::Help));
    updateSettingsButton();
    showAction->setText(t(K::Show));
    quitAction->setText(t(K::Quit));
    feedback->setText(t(K::Feedback));
    test->setText(t(K::Test));
    journal->setText(t(K::Log));
    forget->setText(t(K::Revoke));
    instructions->setText(t(K::IntroPair));
    explanation->setText(t(K::IntroLink));
    vpn->setText(t(K::IntroVpn));
    for (auto *l:{instructions,explanation,vpn}) l->setMinimumHeight(l->heightForWidth(420));
    coffee->setText(t(K::Caffeine));
    mode->setAccessibleName(t(K::Caffeine));
    coffeeHint->setText(t(K::CaffeineHint));
    const auto powerTip=t(K::CaffeineHint)+"\n"+t(K::CaffeineModesHint);
    coffee->setToolTip(powerTip);
    coffeeHint->setToolTip(powerTip);
    mode->setToolTip(powerTip);
    test->setToolTip(t(K::LanTestHint));
    journal->setToolTip(t(K::LogHint));
    forget->setToolTip(t(K::RevokeBody));
    mode->clear();
    for (K k:{K::Off,K::Session,K::Two,K::Eight,K::UntilPause}) mode->addItem(t(k));
    mode->setCurrentIndex(plan.mode);
}

bool Window::canHideToTray() const {
#ifdef Q_OS_LINUX
    return linuxTray->available();
#else
    return tray->isVisible() && !tray->icon().isNull() && QSystemTrayIcon::isSystemTrayAvailable();
#endif
}

void Window::restore() {
    if (exiting) return;
    inTray=false;
    trayCheck.stop();
    if (isMinimized()) setWindowState(windowState() & ~Qt::WindowMinimized);
    show();
    QWidget *target=QApplication::activeModalWidget();
    if (!target) target=this;
    target->raise();
    target->activateWindow();
}

void Window::quit() {
    exiting=true;
    tray->hide();
    power.request(false);
    qApp->quit();
}

void Window::closeEvent(QCloseEvent *e) {
    if (exiting
#if QT_CONFIG(sessionmanager)
        || qApp->isSavingSession()
#endif
    ) { e->accept(); return; }
    e->ignore();
#ifndef Q_OS_LINUX
    if (!tray->isVisible() && QSystemTrayIcon::isSystemTrayAvailable()) tray->show();
#endif
    QMessageBox ask(QMessageBox::Question,t(K::CloseTitle),t(K::CloseBody),QMessageBox::NoButton,this);
    auto *keep=ask.addButton(t(canHideToTray() ? K::Tray : K::Minimize),QMessageBox::AcceptRole);
#ifdef Q_OS_LINUX
    auto updateChoice=[this,keep,&ask] {
        const bool available=canHideToTray();
        keep->setText(t(available ? K::Tray : K::Minimize));
        ask.setInformativeText(available ? QString() : t(K::NoTray));
    };
    updateChoice();
    connect(linuxTray,&LinuxTray::availabilityChanged,&ask,updateChoice);
#endif
    auto *exit=ask.addButton(t(K::Quit),QMessageBox::DestructiveRole);
    ask.addButton(t(K::Cancel),QMessageBox::RejectRole);
    ask.setDefaultButton(keep);
    ask.exec();
    if (ask.clickedButton()==exit) {
        exiting=true;
        power.request(false);
        e->accept();
    } else if (ask.clickedButton()==keep) {
        if (canHideToTray()) {
            inTray=true;
            trayCheck.start(3000);
            hide();
        } else {
            showMinimized();
        }
    }
}

void Window::feedbackDialog() {
    auto *dialog=new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(windowTitle());
    dialog->setFixedWidth(508);
    auto *box=new QVBoxLayout(dialog);
    box->setContentsMargins(26,24,26,24);
    box->setSpacing(16);
    auto *heading=label(t(K::Testing),"title");
    heading->setAlignment(Qt::AlignCenter);
    box->addWidget(heading);
    auto *body=label(t(K::TestingBody),"muted");
    body->setAlignment(Qt::AlignCenter);
    body->setWordWrap(true);
    body->setMinimumHeight(body->heightForWidth(456));
    box->addWidget(body);

    auto *links=new QHBoxLayout;
    links->setSpacing(16);
    auto addLink=[&](const QString &name,const QPixmap &qr,const QUrl &url) {
        auto *link=new QToolButton;
        link->setText(name+"  ↗");
        link->setAccessibleName(name);
        link->setToolTip(url.toString());
        link->setCursor(Qt::PointingHandCursor);
        link->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        link->setIcon(QIcon(qr));
        link->setIconSize({185,185});
        link->setFixedSize(220,232);
        link->setStyleSheet(R"(
            QToolButton { background:white; color:#192334; border:3px solid white;
                          border-radius:14px; font-size:15px; font-weight:600; }
            QToolButton:hover, QToolButton:focus { border-color:#76e5ce; color:#086454; }
            QToolButton:pressed { border-color:#50c7ad; }
        )");
        connect(link,&QToolButton::clicked,dialog,[dialog,name,url]{
            if (!QDesktopServices::openUrl(url)) {
                QMessageBox message(QMessageBox::Warning,name,url.toString(),QMessageBox::Ok,dialog);
                message.setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
                message.exec();
            }
        });
        links->addWidget(link);
    };
    // Telegram exports a portrait card. Keep the square code and its white margin.
    addLink("Telegram",QPixmap(":/assets/tg_qr.png").copy(308,273,944,944),
            QUrl("https://t.me/truesigma15"));
    addLink("GitHub Issues",QPixmap(":/assets/github_issues_qr.png"),
            QUrl("https://github.com/Onizuk0/switchlink/issues"));
    box->addLayout(links);
    auto *next=button();
    next->setText(t(K::Continue));
    box->addWidget(next);
    next->setDefault(true);
    next->setFocus();
    connect(next,&QPushButton::clicked,dialog,&QDialog::accept);
    dialog->open();
}

void Window::settingsDialog() {
    QDialog dialog(this);
    dialog.setWindowTitle(t(K::Settings));
    auto *box=new QVBoxLayout(&dialog);
    box->setContentsMargins(22,22,22,22);
    box->setSpacing(14);
    auto *tabs=new QTabWidget;
    tabs->setStyleSheet("QTabWidget::pane{border:0} QTabBar::tab{border:0;padding:9px;color:#b6c5de} QTabBar::tab:selected{color:#79e7cd;border-bottom:2px solid #79e7cd} QCheckBox::indicator{width:15px;height:15px;border:1px solid #60728e;border-radius:5px;} QCheckBox::indicator:checked{background:#79e7cd;border:3px solid #31495a;} QTimeEdit{padding:7px;background:#222f45;border-radius:7px}");
    box->addWidget(tabs);
    auto page=[&](QString title){
        auto *widget=new QWidget;
        tabs->addTab(widget,title);
        auto *layout=new QVBoxLayout(widget);
        layout->setSpacing(12);
        return layout;
    };
    auto *access=page(t(K::Access));
    auto addHint=[&](K key){
        auto *l=label(t(key),"muted");
        l->setWordWrap(true);
        access->addWidget(l);
    };
    const auto schedule=Schedule::load();
    auto *hours=new QCheckBox(t(K::Schedule));
    hours->setChecked(schedule.enabled);
    hours->setToolTip(t(K::HoursHint));
    auto *row=new QHBoxLayout;
    row->addWidget(hours,1);
    auto timeField=[&](int minute) {
        auto *edit=new QTimeEdit(QTime(minute/60,minute%60));
        edit->setDisplayFormat("HH:mm");
        edit->setButtonSymbols(QAbstractSpinBox::NoButtons);
        edit->setEnabled(hours->isChecked());
        connect(hours,&QCheckBox::toggled,edit,&QTimeEdit::setEnabled);
        row->addWidget(edit);
        return edit;
    };
    auto *from=timeField(schedule.start);
    row->addWidget(label("–"));
    auto *until=timeField(schedule.end);
    access->addLayout(row);
    addHint(K::HoursHint);
    auto *guard=new QCheckBox(t(K::Guard));
    guard->setChecked(protectDesktop);
    guard->setToolTip(t(K::GuardHint));
    access->addWidget(guard);
    addHint(K::GuardHint);
    auto *startup=new QCheckBox(t(K::Startup));
    startup->setChecked(autostartEnabled());
    startup->setToolTip(t(K::StartupHint));
    access->addWidget(startup);
    auto *updates=new QCheckBox(t(K::Updates));
    updates->setChecked(QSettings().value("updates",false).toBool());
    updates->setToolTip(t(K::UpdatesHint));
    access->addWidget(updates);
    addHint(K::UpdatesHint);
    if (!updater.path.isEmpty()) {
        auto *open=button("tool");
        open->setText(t(K::Install)+" · "+QFileInfo(updater.path).fileName());
        connect(open,&QPushButton::clicked,&dialog,[this]{
            QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(updater.path).absolutePath()));
        });
        access->addWidget(open);
    }
    access->addStretch();
    auto *clients=page(t(K::Devices));
    auto *devices=new Combo;
    for (auto id:state.devices) devices->addItem("Switch  ·  "+QString::number(id,16).right(8).toUpper(),id);
    devices->setCurrentIndex(devices->findData(state.device));
    devices->setEnabled(!state.connecting && !state.opened);
    clients->addWidget(devices);
    auto *add=button();
    add->setText(t(K::AddDevice));
    add->setToolTip(t(K::AddDeviceHint));
    add->setEnabled(state.host && (!state.device || state.host==state.linkedHost) && state.enabled &&
                    !state.opened && !state.connecting && state.devices.size()<maxDevices && state.code.isEmpty());
    connect(add,&QPushButton::clicked,&dialog,[&]{dialog.reject(); intro=false; emit pair();});
    clients->addWidget(add);
    auto *remove=button("secondary");
    remove->setText(t(K::Revoke));
    remove->setToolTip(t(K::RevokeBody));
    remove->setEnabled(devices->count()>0);
    connect(remove,&QPushButton::clicked,&dialog,[&]{
        auto id=devices->currentData().toULongLong();
        if (QMessageBox::question(&dialog,t(K::Revoke),devices->currentText()+"\n"+t(K::RevokeBody),
                QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)==QMessageBox::Yes) {
            dialog.reject();
            emit revoke(id);
        }
    });
    clients->addWidget(remove);
    clients->addStretch();
    auto *net=page(t(K::Network));
    net->addWidget(label(t(K::Adapter),"brand"));
    auto *adapter=new Combo;
    adapter->setObjectName("adapter");
    adapter->setToolTip(t(K::AdapterHint));
    adapter->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    adapter->addItem(t(K::System),QString());
    for (const auto &iface:QNetworkInterface::allInterfaces()) {
        const auto ip=adapterAddress(iface);
        if (ip.isNull()) continue;
        adapter->addItem(iface.humanReadableName()+"  ·  "+ip.toString(),iface.name());
    }
    auto name=QSettings().value("adapter").toString();
    if (!name.isEmpty() && adapter->findData(name)<0)
        adapter->addItem(t(K::Missing)+"  ·  "+name,name);
    adapter->setCurrentIndex(std::max(0,adapter->findData(name)));
    net->addWidget(adapter);
    auto *hint=label(t(K::AdapterHint),"muted");
    hint->setWordWrap(true);
    net->addWidget(hint);
    net->addStretch();
    auto *buttons=new QHBoxLayout;
    auto *back=button("secondary"),*save=button();
    back->setText(t(K::Cancel)); save->setText(t(K::Save));
    buttons->addWidget(back); buttons->addWidget(save);
    box->addLayout(buttons);
    connect(back,&QPushButton::clicked,&dialog,&QDialog::reject);
    connect(save,&QPushButton::clicked,&dialog,&QDialog::accept);
    dialog.setFixedWidth(560);
    if (dialog.exec()==QDialog::Accepted) {
        QSettings().setValue("adapter",adapter->currentData().toString());
        QSettings prefs;
        prefs.setValue("schedule",hours->isChecked());
        prefs.setValue("fromMinute",from->time().msecsSinceStartOfDay()/60000);
        prefs.setValue("untilMinute",until->time().msecsSinceStartOfDay()/60000);
        protectDesktop=guard->isChecked();
        prefs.setValue("protectDesktop",protectDesktop);
        const bool checkNow=updates->isChecked() && !prefs.value("updates",false).toBool();
        prefs.setValue("updates",updates->isChecked());
        if (checkNow) updater.check();
        prefs.sync();
        if (startup->isChecked()!=autostartEnabled() && !setAutostart(startup->isChecked()))
            QMessageBox::warning(this,t(K::Startup),t(K::Storage));
        if (devices->currentIndex()>=0) emit selectDevice(devices->currentData().toULongLong());
        emit retry();
    }
}

void Window::logDialog() {
    QDialog dialog(this);
    dialog.setWindowTitle(t(K::Log));
    auto *box=new QVBoxLayout(&dialog);
    auto *log=new QPlainTextEdit;
    log->setReadOnly(true);
    log->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    box->addWidget(log);
    auto *copy=button();
    copy->setText(t(K::Copy));
    box->addWidget(copy);
    auto refresh=[this,log] {
        auto lines=state.log;
        if (QSettings().value("updates",false).toBool()) lines.append("updates="+updater.state);
        if (locked && lines.isEmpty()) lines.append("desktop=locked");
#ifdef Q_OS_LINUX
        if (state.log.size()) lines.append(QString("desktop=%1").arg(locked ? "locked" : "active"));
        lines.append(linuxTray->diagnostic());
#endif
        const auto text=lines.join('\n');
        if (text!=log->toPlainText()) log->setPlainText(text);
    };
    refresh();
    QTimer timer;
    connect(&timer,&QTimer::timeout,&dialog,refresh);
    timer.start(500);
    connect(copy,&QPushButton::clicked,&dialog,[&] {
        refresh();
        QGuiApplication::clipboard()->setText(log->toPlainText());
        dialog.accept();
    });
    dialog.resize(540,360);
    dialog.exec();
}

void Window::updatePower() {
    const auto now=QDateTime::currentSecsSinceEpoch();
    const bool busy=state.opened || state.connecting;
    if (busy) grace=now+90;
    const auto old=plan.mode;
    const bool hold=plan.update(state.enabled,busy || now<grace,now);
    if (plan.mode!=old) {
        QSettings().setValue("awakeMode",int(plan.mode));
        QSettings().remove("awakeUntil");
    }
    power.request(hold);
    displayGuard.request(hold && protectDesktop);
    mode->setEnabled(state.enabled);
    if (mode->currentIndex()!=plan.mode) mode->setCurrentIndex(plan.mode);
    QString remaining;
    if (plan.until) {
        const auto left=plan.until-now;
        remaining=QString("%1:%2:%3").arg(left/3600).arg((left/60)%60,2,10,QChar('0')).arg(left%60,2,10,QChar('0'));
    }
    indicator->setText(power.failed() ? "!" : power.active() ? "●  "+remaining : "");
    color(indicator,power.failed()?"#ffb381":"#79e7cd");
    foot->setText(power.failed() ? t(K::PowerError) : power.active() ? t(K::Awake) :
                  state.enabled && plan.mode!=AwakePlan::Off ? t(K::PowerHint) : QString());
    if (displayGuard.failed()) foot->setText(t(K::GuardError));
    if (locked) foot->setText(t(K::Locked));
    else if (!updater.path.isEmpty() && !state.opened) foot->setText(t(K::Install)+" · GitHub");
    const bool countdown=(state.localTest && !state.opened) || !state.code.isEmpty();
    time->setVisible(!intro && countdown);
    foot->setVisible(!intro && (!countdown || power.failed()) && !foot->text().isEmpty());
    color(foot,power.failed()?"#ffb381":"#99acc8");
    const auto tip=QString("SwitchLink Bridge · Steam %1").arg(t(state.host ? K::Online : K::Missing))+
        (power.active() ? "\n"+t(K::Awake)+" "+remaining : power.failed() ? "\n"+t(K::PowerError) : QString());
    if (tip!=tray->toolTip()) {
        tray->setToolTip(tip);
#ifdef Q_OS_LINUX
        linuxTray->tooltipChanged();
#endif
    }
}

void Window::display(K heading,K description) {
    title->setText(t(heading));
    details->setText(t(description));
}

void Window::showError() {
    const auto &v=state;
    title->setText(t(K::Failed));
    auto reason=K::NoUdp;
    using Stage=Tunnel::Stage;
    switch (v.error) {
    case Error::Storage: reason=K::Storage; break;
    case Error::PairPort:
    case Error::PlayPort: details->setText(t(K::Port).arg(v.error==Error::PairPort?27048:27049)); return;
    case Error::Crypto: reason=K::Crypto; break;
    case Error::Socket: reason=K::Socket; break;
    case Error::Candidate: reason=K::Candidate; break;
    case Error::Adapter: reason=K::RouteFail; break;
    case Error::Reply:
        reason=v.replyCode==429 ? K::Limit : v.replyError==QNetworkReply::SslHandshakeFailedError ? K::Certificate : K::Reply;
        break;
    case Error::CodeExpired: reason=K::CodeExpired; break;
    case Error::TestExpired: reason=K::LanExpired; break;
    case Error::HostLost: reason=K::SteamLost; break;
    case Error::Timeout:
        if (v.progress.stage>=Stage::Grant) reason=K::Media;
        else if (v.progress.stage>=Stage::Launch) reason=K::Launch;
        else if (v.progress.stage>=Stage::Ready || v.progress.socketError!=-1) reason=K::SteamLost;
        else if (v.progress.stage>=Stage::Secure || v.progress.rejectedOpen) reason=K::OpenFailed;
        else if (v.progress.stage>=Stage::Hello) reason=K::Tls;
        else if (v.sharedIp && v.posted) reason=K::Loopback;
        break;
    case Error::None: break;
    }
    details->setText(t(reason));
}

void Window::render(Status v) {
    state=v;
    // Hide the outgoing panel before showing the other one. Otherwise the
    // layout briefly reserves both heights and expands the window.
    if (intro) panel->hide();
    introCard->setVisible(intro);
    github->setVisible(intro);
    feedback->setVisible(!intro);
    help->setVisible(!intro);
    if (!intro) panel->show();
    updatePower();
    time->setText(t(K::Remaining)+" "+QString("%1:%2").arg(v.left/60).arg(v.left%60,2,10,QChar('0')));
    test->setVisible(!intro && v.code.isEmpty() && v.enabled && v.device && v.host && v.linkedHost==v.host && !v.connecting && !v.opened);
#ifndef Q_OS_LINUX
    journal->setVisible(!intro && !v.log.isEmpty());
#endif
    forget->setVisible(!intro && (v.device || v.error==Error::Storage) && v.code.isEmpty());
    const auto code=intro?QString():v.code;
    if (art->s.code!=code || art->s.opened!=v.opened) {
        art->s.code=code;
        art->s.opened=v.opened;
        art->update();
    }
    steamName->setText(v.host ? steamName->fontMetrics().elidedText(v.pc,Qt::ElideMiddle,132):QString());
    steamValue->setText("●  "+t(v.host ? K::Online : K::Missing));
    color(steamValue,v.host?"#79e7cd":"#ffbd86");
    consoleValue->setText(v.opened ? t(K::Connected) : v.device ?
        t(K::Paired)+"  ·  "+QString::number(v.device,16).right(4).toUpper() :
        t(v.code.isEmpty()?K::Unpaired:K::WaitingCode));
    color(consoleValue,v.device?"#79e7cd":"#c9d3e5");
    action->setText(t(intro?K::Start:v.localTest?K::StopTest:!v.enabled?K::Enable:
        !v.code.isEmpty()?K::Cancel:v.device?K::Pause:v.host?K::GetCode:K::Retry));
    if (intro) display(K::Intro,K::IntroBody);
    else if (!v.enabled) display(K::Paused,K::PausedBody);
    else if (!v.code.isEmpty()) display(K::PairCode,K::PairHelp);
    else if (v.outside && !v.opened && !v.connecting) display(K::Scheduled,K::ScheduledHelp);
    else if (v.error!=Error::None) showError();
    else if (!v.host) display(K::Find,K::FindHelp);
    else if (!v.device) display(K::Pair,K::PairBody);
    else if (v.host!=v.linkedHost) display(K::Mismatch,K::MismatchHelp);
    else if (v.streaming) {
        title->setText(t(K::Streaming));
        details->setText(QLocale(Text::codes[t.lang]).toString(v.mbps,'f',1)+" "+t(K::Rate)+
            (v.localTest?"  ·  LAN":v.mapped?"  ·  NAT-PMP":"  ·  STUN"));
    } else if (v.opened) display(K::Connected,K::GameWait);
    else if (v.localTest) display(K::Test,K::LanHelp);
    else if (v.connecting) display(K::Connecting,K::Direct);
    else if (!v.listening) display(K::Subscribe,v.serviceCode==429 ? K::Limit :
        v.serviceError==QNetworkReply::SslHandshakeFailedError ? K::Certificate : K::Service);
    else display(K::Ready,K::ReadyHelp);
    if (details->width()>100) details->setMinimumHeight(std::max(44,details->heightForWidth(details->width())));
    if (foot->width()>80 && foot->isVisible()) foot->setMinimumHeight(std::max(0,foot->heightForWidth(foot->width())));
}
}
