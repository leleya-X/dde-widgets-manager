// SPDX-FileCopyrightText: 2019 - 2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "mainwindow.h"
#include "droptarget.h"
#include "displaymanager.h"
#include "constants.h"
#include "widgetinstance.h"
#include "desktopedittoolbar.h"
#include "plugininstaller.h"
#include "componentpackage.h"
#include "widgetconfigdialog.h"

#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QKeyEvent>
#include <QKeySequence>
#include <QScrollBar>
#include <QScreen>
#include <QScopeGuard>
#include <QShortcut>
#include <QGuiApplication>
#include <QPropertyAnimation>
#include <QSequentialAnimationGroup>
#include <QProcess>
#include <QProcessEnvironment>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QHash>
#include <QSet>
#include <QFileDialog>
#include <QMessageBox>
#include <QScopeGuard>
#include <QStandardPaths>

#include <DFontSizeManager>
#include <DGuiApplicationHelper>
#include <DPlatformTheme>
#include <DIcon>
#include <DDciIcon>
#include <DConfig>
#include <DFloatingMessage>
#include <DDialog>

#include "itemwidget.h"

#define DOCK_TOP        0
#define DOCK_RIGHT      1
#define DOCK_BOTTOM     2
#define DOCK_LEFT       3

#define MONITOR_SERVICE "org.deepin.dde.XEventMonitor1"

const QString AppearanceService = QStringLiteral("org.deepin.dde.Appearance1");
const QString AppearancePath = QStringLiteral("/org/deepin/dde/Appearance1");
const QString AppearanceInterface = QStringLiteral("org.deepin.dde.Appearance1");

static QColor outerBorderColor = QColor(0, 0, 0, static_cast<int>(0.15 * 255));
static QColor innerBorderColor = QColor(255, 255, 255, static_cast<int>(0.2 * 255));
#define ALPHA_OFFSET 10

namespace {
constexpr auto kWidgetServicePrefix = "dde-widget-";
constexpr auto kWidgetServiceSuffix = ".service";

QString widgetUnitBase(const QString &instanceId)
{
    return QStringLiteral("dde-widget-%1").arg(instanceId);
}

QString widgetUnitService(const QString &instanceId)
{
    return widgetUnitBase(instanceId) + QLatin1String(kWidgetServiceSuffix);
}

bool runControlCommand(const QString &program,
                       const QStringList &arguments,
                       QByteArray *standardOutput = nullptr,
                       QByteArray *standardError = nullptr)
{
    QProcess process;
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));
    process.setProcessEnvironment(environment);
    process.start(program, arguments);
    if (!process.waitForStarted(5000)) {
        if (standardError)
            *standardError = process.errorString().toLocal8Bit();
        return false;
    }
    if (!process.waitForFinished(15000)) {
        process.kill();
        process.waitForFinished(2000);
        if (standardError)
            *standardError = QByteArrayLiteral("command timed out");
        return false;
    }
    if (standardOutput)
        *standardOutput = process.readAllStandardOutput();
    if (standardError)
        *standardError = process.readAllStandardError();
    return process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
}

bool runSystemctl(const QStringList &arguments,
                  QByteArray *standardOutput = nullptr,
                  QByteArray *standardError = nullptr)
{
    return runControlCommand(QStringLiteral("/usr/bin/systemctl"),
                             QStringList{QStringLiteral("--user")} + arguments,
                             standardOutput,
                             standardError);
}

QHash<QString, QString> listWidgetUnits()
{
    QByteArray output;
    QByteArray error;
    if (!runSystemctl({QStringLiteral("list-units"),
                       QStringLiteral("--type=service"),
                       QStringLiteral("--all"),
                       QStringLiteral("--no-legend"),
                       QStringLiteral("--plain")},
                      &output,
                      &error)) {
        qWarning().noquote() << "cannot list systemd widget services:"
                             << QString::fromLocal8Bit(error).trimmed();
        return {};
    }

    QHash<QString, QString> result;
    const QString prefix = QLatin1String(kWidgetServicePrefix);
    const QString suffix = QLatin1String(kWidgetServiceSuffix);
    const QList<QByteArray> lines = output.split('\n');
    for (const QByteArray &raw : lines) {
        const QString line = QString::fromLocal8Bit(raw).simplified();
        if (line.isEmpty())
            continue;
        const QStringList fields = line.split(QLatin1Char(' '));
        if (fields.size() < 3)
            continue;
        const QString unit = fields.at(0);
        if (!unit.startsWith(prefix) || !unit.endsWith(suffix))
            continue;
        const QString instanceId = unit.mid(prefix.size(), unit.size() - prefix.size() - suffix.size());
        result.insert(instanceId, fields.at(2));
    }
    return result;
}

void startWidgetService(const WidgetInstance &instance)
{
    QStringList arguments;
    arguments << QStringLiteral("--user")
              << QStringLiteral("--unit=%1").arg(widgetUnitBase(instance.id))
              << QStringLiteral("--collect")
              << QStringLiteral("--description=DDE widget %1").arg(instance.pluginId)
              << QStringLiteral("--setenv=QML_XHR_ALLOW_FILE_READ=1")
              << QStringLiteral("--setenv=DSG_APP_ID=org.deepin.dde.shell");

    const QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    const QStringList forwardedEnvironment = {
        QStringLiteral("WAYLAND_DISPLAY"),
        QStringLiteral("DISPLAY"),
        QStringLiteral("XDG_RUNTIME_DIR"),
        QStringLiteral("DBUS_SESSION_BUS_ADDRESS"),
        QStringLiteral("XDG_CURRENT_DESKTOP"),
        QStringLiteral("XDG_SESSION_TYPE"),
        QStringLiteral("XDG_SESSION_DESKTOP"),
        QStringLiteral("DESKTOP_SESSION"),
        QStringLiteral("XDG_DATA_DIRS"),
        QStringLiteral("XDG_CONFIG_DIRS"),
        QStringLiteral("LANG"),
        QStringLiteral("LANGUAGE"),
        QStringLiteral("QT_QPA_PLATFORM"),
        QStringLiteral("QT_WAYLAND_DISPLAY"),
        QStringLiteral("QT_SCALE_FACTOR"),
        QStringLiteral("QT_ENABLE_HIGHDPI_SCALING"),
        QStringLiteral("HOME"),
        QStringLiteral("PATH"),
        QStringLiteral("USER"),
        QStringLiteral("LOGNAME"),
    };
    for (const QString &name : forwardedEnvironment) {
        const QString value = environment.value(name);
        if (!value.isEmpty())
            arguments << QStringLiteral("--setenv=%1=%2").arg(name, value);
    }

    arguments << QStringLiteral("--")
              << QStringLiteral("/usr/bin/dde-shell")
              << QStringLiteral("-p")
              << instance.pluginId
              << WidgetInstances::processArgument(instance);

    // 失败单元会保留同名 unit 名，先清理；后续 systemd-run 才能重新创建。
    runSystemctl({QStringLiteral("reset-failed"), widgetUnitService(instance.id)});

    QByteArray error;
    if (!runControlCommand(QStringLiteral("/usr/bin/systemd-run"), arguments, nullptr, &error)) {
        qWarning().noquote() << "failed to start widget service"
                             << widgetUnitService(instance.id)
                             << QString::fromLocal8Bit(error).trimmed();
        return;
    }
    qInfo() << "started widget service" << widgetUnitService(instance.id) << instance.pluginId;
}

void stopWidgetService(const QString &instanceId)
{
    runSystemctl({QStringLiteral("stop"), widgetUnitService(instanceId)});
    runSystemctl({QStringLiteral("reset-failed"), widgetUnitService(instanceId)});
}
} // namespace

MainWindow::MainWindow(QWidget *parent)
    : DBlurEffectWidget(parent)
    , m_displayInter(new DBusDisplay("org.deepin.dde.Display1", "/org/deepin/dde/Display1", QDBusConnection::sessionBus(), this))
    , m_daemonDockInter(new DBusDaemonDock("org.deepin.dde.daemon.Dock1", "/org/deepin/dde/daemon/Dock1", QDBusConnection::sessionBus(), this))
    , m_appearanceInter(new DDBusInterface(AppearanceService, AppearancePath, AppearanceInterface, QDBusConnection::sessionBus(), this))
    , m_regionMonitor(nullptr)
    , m_content(new DWidget(parent))
    , m_listview(new ListView(this))
    , m_model(new PluginModel(m_listview))
    , m_itemDelegate(new ItemDelegate(m_listview))
    , m_placeholderWidget(new DWidget(this))
    , m_placeholderIcon(new DIconButton(this))
    , m_placeholderLabel(new DLabel(this))
    , m_tipsWidget(nullptr)
    , m_xAni(new QPropertyAnimation(this))
    , m_widthAni(new QPropertyAnimation(this))
    , m_aniGroup(new QSequentialAnimationGroup(this))
    , m_wmHelper(DWindowManagerHelper::instance())
    , m_trickTimer(new QTimer)
    , m_windowHandle(new DPlatformWindowHandle(this, this))
    , m_isWayland(qGuiApp->platformName() == QStringLiteral("wayland"))
    , m_currentMargins(WindowMargin, WindowMargin, WindowMargin, WindowMargin)
{
    initConfig();
    initUI();
    initAni();
    initConnect();

    geometryChanged();
    CompositeChanged();
    registerMonitor();

    installEventFilter(this);
    QTimer::singleShot(0, this, [this]() {
        migrateLegacyPlacements();
        syncInstanceServices();
    });
}

MainWindow::~MainWindow()
{
    for (DesktopEditOverlay *overlay : m_editOverlays)
        delete overlay;
    m_editOverlays.clear();
    for (DesktopEditToolbar *toolbar : m_editToolbars)
        delete toolbar;
    m_editToolbars.clear();
}

double MainWindow::opacity()
{
    return qvariant_cast<double>(m_appearanceInter->property("Opacity"));
}

void MainWindow::Toggle()
{
    if (m_aniGroup->state() == QAbstractAnimation::Running)
        return;

    if (isVisible()) {
        hideAni();
    } else {
        showAni();
    }
}

void MainWindow::geometryChanged()
{
    // Wayland layer-shell implementation
    auto layerShellWnd = ds::DLayerShellWindow::get(windowHandle());
    QMargins margins(WindowMargin, WindowMargin, WindowMargin, WindowMargin);
    auto dockGeometry = m_daemonDockInter->frontendWindowRect();
    // frontendWindowRect is physical screen rect, we need to convert it to logical screen rect.
    dockGeometry = QRect(
        dockGeometry.x() / qApp->devicePixelRatio(),
        dockGeometry.y() / qApp->devicePixelRatio(),
        dockGeometry.width() / qApp->devicePixelRatio(),
        dockGeometry.height() / qApp->devicePixelRatio()
    );

    // dock not hide and in current screen
    if (!m_isWayland && m_daemonDockInter->hideState() != 2 && (window() && window()->screen()->geometry().contains(dockGeometry))) {
        switch (m_daemonDockInter->position()) {
            case DOCK_TOP: margins.setTop(dockGeometry.height() + WindowMargin); break;
            case DOCK_BOTTOM: margins.setBottom(dockGeometry.height() + WindowMargin); break;
            case DOCK_LEFT: break;
            case DOCK_RIGHT: margins.setRight(dockGeometry.width() + WindowMargin); break;
        }
    }

    layerShellWnd->setRightMargin(margins.right());
    layerShellWnd->setBottomMargin(margins.bottom());
    layerShellWnd->setTopMargin(margins.top());

    // FIXME: Legacy animation?
    //init animation by 'm_rect'
    m_xAni->setStartValue(WindowMargin);
    m_xAni->setEndValue(0);

    m_widthAni->setStartValue(m_rect.width());
    m_widthAni->setEndValue(0);
}

void MainWindow::onFrontendWindowRectChanged(const QRect &rect)
{
    if (!window() || !window()->screen()) {
        return;
    }

    // Check if dock has moved to a different screen
    QScreen *currentScreen = window()->screen();
    QScreen *targetScreen = screenForDockCenter(rect);

    int dockFullSize = m_daemonDockInter->displayMode() == 0
        ? m_daemonDockInter->windowSizeFashion()
        : m_daemonDockInter->windowSizeEfficient();
    
    // If dock has moved to a different screen, update the window screen
    if (targetScreen != currentScreen) {
        // Determine whether the dock has moved to another screen. 
        // Only when the dock has moved to another screen, should 
        // the clipboard window be set to the other screen.
        QPoint dockCenter = rect.center() / qApp->devicePixelRatio();
        QRect currentGeo = currentScreen->geometry();
        int dist = 0;
        switch (m_daemonDockInter->position()) {
            case DOCK_TOP:    dist = currentGeo.top() - dockCenter.y(); break;
            case DOCK_BOTTOM: dist = dockCenter.y() - currentGeo.bottom(); break;
            case DOCK_LEFT:   dist = currentGeo.left() - dockCenter.x(); break;
            case DOCK_RIGHT:  dist = dockCenter.x() - currentGeo.right(); break;
        }
        if (dist >= dockFullSize)
            window()->setScreen(targetScreen);
    }

    QRect dockGeometry = QRect(
        rect.x() / qApp->devicePixelRatio(),
        rect.y() / qApp->devicePixelRatio(),
        rect.width() / qApp->devicePixelRatio(),
        rect.height() / qApp->devicePixelRatio()
    );

    QRect screenGeometry = window()->screen()->geometry();
    QMargins newMargins(WindowMargin, WindowMargin, WindowMargin, WindowMargin);
    
    if (!m_isWayland && dockGeometry.width() > 0 && dockGeometry.height() > 0) {
        switch (m_daemonDockInter->position()) {
            case DOCK_TOP: {
                int visibleHeight = qMax(0, dockGeometry.y() + dockGeometry.height() - screenGeometry.top());
                newMargins.setTop(visibleHeight + WindowMargin);
                break;
            }
            case DOCK_BOTTOM: {
                int visibleHeight = qMax(0, screenGeometry.bottom() + 1 - dockGeometry.y());
                newMargins.setBottom(visibleHeight + WindowMargin);
                break;
            }
            case DOCK_LEFT: {
                break;
            }
            case DOCK_RIGHT: {
                int visibleWidth = qMax(0, screenGeometry.right() + 1 - dockGeometry.x());
                newMargins.setRight(visibleWidth + WindowMargin);
                break;
            }
        }
    }


    if (newMargins != m_currentMargins) {
        m_currentMargins = newMargins;
        
        auto layerShellWnd = ds::DLayerShellWindow::get(windowHandle());
        layerShellWnd->setLeftMargin(newMargins.left());
        layerShellWnd->setRightMargin(newMargins.right());
        layerShellWnd->setBottomMargin(newMargins.bottom());
        layerShellWnd->setTopMargin(newMargins.top());
    }

    m_xAni->setStartValue(WindowMargin);
    m_xAni->setEndValue(0);

    m_widthAni->setStartValue(m_rect.width());
    m_widthAni->setEndValue(0);
}

void MainWindow::showAni()
{
    if (m_trickTimer->isActive()) {
        return;
    }
    m_trickTimer->start();

    if (!m_hasComposite) {
        show();
        return;
    }

    move(m_rect.x(), m_rect.y());
    // setFixedWidth(0); // FIXME: Remove legacy animation. This line is commented out because it interferes with layershell anchoring

    show();
    m_aniGroup->setDirection(QAbstractAnimation::Backward);
    m_aniGroup->start();
}

void MainWindow::hideAni()
{
    if (m_trickTimer->isActive()) {
        return;
    }
    m_trickTimer->start();

    if (m_alwaysShow) {
        return;
    }
    if (!m_hasComposite) {
        hide();
        return;
    }
    m_aniGroup->setDirection(QAbstractAnimation::Forward);
    m_aniGroup->start();

    QTimer::singleShot(m_aniGroup->duration(), this, [ = ] {setVisible(false);});
}

void MainWindow::Show()
{
    if (m_aniGroup->state() == QAbstractAnimation::Running)
        return;

    if (!isVisible()) {
        showAni();
    }
}

void MainWindow::Hide()
{
    if (m_alwaysShow) {
        return;
    }
    if (m_aniGroup->state() == QAbstractAnimation::Running)
        return;

    if (isVisible()) {
        hideAni();
    }
}

void MainWindow::setX(int x)
{
    move(m_rect.x() + x, m_rect.y());
}

void MainWindow::CompositeChanged()
{
    // 屏蔽应用自己的动画，默认使用窗管窗口显示动画
    m_hasComposite = false;
}

void MainWindow::registerMonitor()
{
    if (m_regionMonitor) {
        delete m_regionMonitor;
        m_regionMonitor = nullptr;
    }
    m_regionMonitor = new DRegionMonitor(this);
    m_regionMonitor->registerRegion(QRegion(QRect()));
    connect(m_regionMonitor, &DRegionMonitor::buttonRelease, this, [ = ](const QPoint &p, const int flag) {
        Q_UNUSED(flag);
        if (m_draggingItem) {
            ItemData *item = m_draggingItem;
            m_draggingItem.clear();
            placeWidgetAt(item, p);
            return;
        }
        if (cardDragGuardActive() || m_dialogActive) {
            // 卡片拖放结束的释放事件，以及文件对话框期间的点击，不要自动收起栏位
            return;
        }
        if (!geometry().contains(p))
            if (!isHidden()) {
                hideAni();
            }
    });
}

void MainWindow::updatePrimaryScreen()
{
    if (!window())
        return;

    // Get the screen where dock is located instead of always using primary screen
    QRect dockRect = m_daemonDockInter->frontendWindowRect();
    QScreen *targetScreen = screenForDockCenter(dockRect);

    window()->setScreen(targetScreen);
    updateGeometry();
}

void MainWindow::initUI()
{
    setWindowFlags(Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground);

    QVBoxLayout *mainLayout = new QVBoxLayout();
    mainLayout->setContentsMargins(0, 0, 0, 10);
    mainLayout->setSpacing(0);

    QWidget *titleWidget = new QWidget;
    QHBoxLayout *titleLayout = new QHBoxLayout(titleWidget);
    titleLayout->setContentsMargins(20, 0, 10, 0);
    titleLayout->setAlignment(Qt::AlignVCenter);

    QLabel *titleLabel = new QLabel(tr("小组件"), this);
    DFontSizeManager::instance()->bind(titleLabel, DFontSizeManager::T3);

    // F1 打开 Deepin 帮助中的《小组件管理器》手册；没有安装手册时不弹窗。
    auto *helpShortcut = new QShortcut(QKeySequence(Qt::Key_F1), this);
    connect(helpShortcut, &QShortcut::activated, this, []() {
        DGuiApplicationHelper::instance()->handleHelpAction();
    });

    m_editButton = new IconButton(tr("编辑模式"), this);
    connect(m_editButton, &IconButton::clicked, this, [this]() { setEditMode(!m_editMode); });
    m_editButton->setObjectName("EditButton");

    m_newPluginButton = new IconButton(tr("新插件"), this);
    connect(m_newPluginButton, &IconButton::clicked, this, &MainWindow::installNewPlugin);
    m_newPluginButton->setObjectName("NewPluginButton");
    m_newPluginButton->setToolTip(tr("安装标准插件包"));

    titleLayout->addWidget(titleLabel);
    titleLayout->addStretch();
    titleLayout->addWidget(m_newPluginButton);
    titleLayout->addWidget(m_editButton);
    for (IconButton *btn : {m_newPluginButton, m_editButton}) {
        btn->setFixedHeight(36);
        btn->setBackOpacity(200);
        btn->setRadius(8);
        btn->setFocusPolicy(Qt::StrongFocus);
        btn->setVisible(false);
    }
    m_newPluginButton->installEventFilter(this);
    titleWidget->setFixedSize(WindowWidth, WindowTitleHeight);

    // Tips widget shows when data is copied, supports closing
    if (m_tipsWidget) {
        m_tipsWidget->setFixedSize(TipWidgetWidth, TipWidgetHeight);
        m_tipsWidget->setVisible(false);
        connect(m_tipsWidget, &TipsWidget::closeTips, [ = ] {
            m_showTipsWidget = false;
            // Create temporary config to save the value
            Dtk::Core::DConfig *config = Dtk::Core::DConfig::create("org.deepin.dde.clipboard", "org.deepin.dde.clipboard", QString(), nullptr);
            if (config && config->isValid()) {
                config->setValue(ShowTipsWidget, false);
                config->deleteLater();
            }
            // Immediately hide tips
            m_tipsWidget->setVisible(false);
        });
    }

    m_listview->setModel(m_model);
    m_listview->setItemDelegate(m_itemDelegate);
    m_listview->setFixedWidth(WindowWidth);//需固定，否则动画会变形
    DFontSizeManager::instance()->bind(m_listview, DFontSizeManager::T8);

    m_listview->setObjectName("Listview");

    // 初始化占位符组件
    m_placeholderIcon->setFlat(true);
    m_placeholderIcon->setFocusPolicy(Qt::NoFocus);
    m_placeholderIcon->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_placeholderIcon->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_placeholderIcon->setIconSize(QSize(128, 128));
    m_placeholderIcon->setIcon(DDciIcon::fromTheme("none"));
    m_placeholderIcon->setObjectName("PlaceholderIcon");

    m_placeholderLabel->setText(tr("暂无插件"));
    m_placeholderLabel->setAlignment(Qt::AlignHCenter);
    DFontSizeManager::instance()->bind(m_placeholderLabel, DFontSizeManager::T8);

    QVBoxLayout *placeholderLayout = new QVBoxLayout(m_placeholderWidget);
    placeholderLayout->setAlignment(Qt::AlignCenter);
    placeholderLayout->setContentsMargins(0, 0, 0, 0);
    placeholderLayout->setSpacing(10);
    placeholderLayout->addWidget(m_placeholderIcon, 0, Qt::AlignHCenter);
    placeholderLayout->addWidget(m_placeholderLabel);

    bool hasInitialData = m_model->data().size() != 0;
    m_placeholderWidget->setVisible(!hasInitialData);
    m_listview->setVisible(hasInitialData);
    m_newPluginButton->setVisible(true);
    m_editButton->setVisible(hasInitialData);

    mainLayout->addWidget(titleWidget);
    if (m_tipsWidget) {
        mainLayout->addWidget(m_tipsWidget, 0, Qt::AlignHCenter);
        mainLayout->addSpacing(5);
    }
    mainLayout->addWidget(m_listview);
    mainLayout->addWidget(m_placeholderWidget);

    m_content->setLayout(mainLayout);

    QHBoxLayout *layout = new QHBoxLayout(this);
    layout->setSpacing(0);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_content);

    setMaskAlpha(static_cast<int>(this->opacity() * 255));
    setFocusPolicy(Qt::NoFocus);
    
    m_trickTimer->setInterval(300);
    m_trickTimer->setSingleShot(true);

    // 从应用主题获取圆角值并设置到窗口
    DPlatformTheme *theme = DGuiApplicationHelper::instance()->applicationTheme();
    m_cornerRadius = theme->windowRadius();
    m_windowHandle->setWindowRadius(m_cornerRadius);

    m_themeType= DGuiApplicationHelper::instance()->themeType();
    m_windowHandle->setBorderWidth(1);

    // LayerShell-implemented anchoring
    auto layerShellWnd = ds::DLayerShellWindow::get(windowHandle());

    layerShellWnd->setAnchors({ ds::DLayerShellWindow::AnchorRight,
                                ds::DLayerShellWindow::AnchorBottom,
                                ds::DLayerShellWindow::AnchorTop });
    layerShellWnd->setLayer(ds::DLayerShellWindow::LayerOverlay);
    // Let the compositor avoid dock exclusive zones on Wayland; X11 emulation already uses 0.
    layerShellWnd->setExclusiveZone(0);
    layerShellWnd->setKeyboardInteractivity(ds::DLayerShellWindow::KeyboardInteractivityOnDemand);
    // Initial size
    setFixedWidth(WindowWidth);

    updatePrimaryScreen();
}

void MainWindow::initAni()
{
    m_xAni->setEasingCurve(QEasingCurve::Linear);
    m_xAni->setPropertyName("x");
    m_xAni->setTargetObject(this);
    m_xAni->setDuration(AnimationTime / 2);

    m_widthAni->setEasingCurve(QEasingCurve::Linear);
    m_widthAni->setPropertyName("width");
    m_widthAni->setTargetObject(this);
    m_widthAni->setDuration(AnimationTime);

    m_aniGroup->addAnimation(m_xAni);
    m_aniGroup->addAnimation(m_widthAni);
}

void MainWindow::initConfig()
{
    // 小组件管理器固定显示提示条（对应剪切板 TipsWidget）
    m_showTipsWidget = true;
    m_tipsWidget = new TipsWidget(this);
}

void MainWindow::updateTipsVisibility()
{
    if (!m_tipsWidget) {
        return;
    }

    bool hasData = m_model->data().size() != 0;
    m_tipsWidget->setVisible(hasData && m_showTipsWidget);
}

void MainWindow::initConnect()
{
    connect(qApp, &QGuiApplication::primaryScreenChanged, this, &MainWindow::updatePrimaryScreen, Qt::UniqueConnection);
    connect(DisplayManager::instance(), &DisplayManager::screenInfoChanged, this, &MainWindow::geometryChanged, Qt::QueuedConnection);
    connect(m_displayInter, &DBusDisplay::PrimaryRectChanged, this, &MainWindow::geometryChanged, Qt::QueuedConnection);

    connect(m_model, &PluginModel::dataChanged, this, [ = ] {
        bool hasData = m_model->data().size() != 0;
        m_newPluginButton->setVisible(true);
        m_editButton->setVisible(hasData);
        m_listview->setVisible(hasData);
        m_placeholderWidget->setVisible(!hasData);
        
        updateTipsVisibility();
        if (m_editMode)
            refreshEditOverlay();
    });

    connect(m_itemDelegate, &ItemDelegate::hideWindow, this, [ = ] {
        hideAni();
    });

    // 从卡片开始拖出桌面小组件时先收起右侧栏位；拖放结束（放下或取消）后再展开。
    connect(m_itemDelegate, &ItemDelegate::widgetDragStarted, this, [this]() {
        m_cardDragActive = true;
        // 延迟到 QDrag 自己的事件循环启动后再收起，避免拖拽源窗口先隐藏导致拖拽起不来
        QTimer::singleShot(0, this, [this]() {
            if (!m_cardDragActive)
                return;
            if (m_trickTimer->isActive())
                m_trickTimer->stop();
            hideAni();
        });
    });
    connect(m_itemDelegate, &ItemDelegate::widgetDragFinished, this, [this]() {
        m_cardDragActive = false;
        m_lastCardDragFinished.restart();
        if (m_trickTimer->isActive())
            m_trickTimer->stop();
        showAni();
    });
    connect(m_itemDelegate, &ItemDelegate::uninstallRequested, this,
            [this](const QString &pluginId) { uninstallPlugin(pluginId); },
            Qt::QueuedConnection);

    // 对照文件管理器画布 drop：DropTarget 收到 dropEvent 后按 drop 的 MIME 查找插件并放置
    connect(DropTarget::instance(), &DropTarget::widgetDropped, this,
            [this](const QString &pluginId, const QPoint &pos) {
                const auto items = m_model->data();
                for (ItemData *item : items) {
                    if (item->id == pluginId) {
                        placeWidgetAt(item, pos);
                        break;
                    }
                }
            });

    connect(m_itemDelegate, &ItemDelegate::focusEscapeRequested, this, [this](bool forward) {
        QModelIndex currentIdx = m_listview->currentIndex();
        int rowCount = m_model->data().size();

        if (forward) {
            // Tab: 尝试跳到下一个 item，如果是最后一个则跳到新插件按钮
            int nextRow = currentIdx.isValid() ? currentIdx.row() + 1 : 0;
            if (nextRow < rowCount) {
                setFocusToItem(nextRow);
            } else {
                m_newPluginButton->setFocus();
            }
        } else {
            // Backtab: 尝试跳到上一个 item 的关闭按钮，如果是第一个则跳到新插件按钮
            int prevRow = currentIdx.isValid() ? currentIdx.row() - 1 : rowCount - 1;
            if (prevRow >= 0) {
                setFocusToItem(prevRow, true);
            } else {
                m_newPluginButton->setFocus();
            }
        }
    });

    connect(m_daemonDockInter, &DBusDaemonDock::FrontendWindowRectChanged, this, &MainWindow::onFrontendWindowRectChanged,  Qt::UniqueConnection);
    connect(m_daemonDockInter, &DBusDaemonDock::PositionChanged, this, &MainWindow::geometryChanged);

    connect(m_wmHelper, &DWindowManagerHelper::hasCompositeChanged, this, &MainWindow::CompositeChanged, Qt::QueuedConnection);

    connect(m_widthAni, &QVariantAnimation::valueChanged, this, [ = ](QVariant value) {
        int width = value.toInt();
        m_content->move(width - 300, m_content->pos().y());
    });

    QDBusServiceWatcher *m_watcher = new QDBusServiceWatcher(MONITOR_SERVICE, QDBusConnection::sessionBus());
    connect(m_watcher, &QDBusServiceWatcher::serviceRegistered, this, [ = ](const QString &service){
        if (MONITOR_SERVICE != service)
            return;
        registerMonitor();
    });

    connect(m_watcher, &QDBusServiceWatcher::serviceUnregistered, this, [ = ](const QString &service){
        if (MONITOR_SERVICE != service)
            return;
        disconnect(m_regionMonitor);
    });

    connect(this, &MainWindow::OpacityChanged, this, [this](double alpha) {
        setMaskAlpha(static_cast<int>(alpha * 255));
    });

    auto setOuterBorderColor = [this]() {
        auto outerBorderNewColor = outerBorderColor;
        if (m_themeType == DGuiApplicationHelper::ColorType::DarkType) {
            outerBorderNewColor.setAlpha(maskAlpha() + ALPHA_OFFSET * 2);
        }

        m_windowHandle->setBorderColor(outerBorderNewColor);
    };

    connect(this, &DBlurEffectWidget::maskAlphaChanged, [this, setOuterBorderColor]() {
        setOuterBorderColor();
        update();
    });

    connect(m_windowHandle, &DPlatformWindowHandle::windowRadiusChanged, this, [this](){
        if (m_cornerRadius == m_windowHandle->windowRadius())
            return;

        m_cornerRadius = m_windowHandle->windowRadius();
        update();
    });

    // 监听应用主题圆角变化
    DPlatformTheme *theme = DGuiApplicationHelper::instance()->applicationTheme();
    connect(theme, &DPlatformTheme::windowRadiusChanged, this, [this](int newRadius){
        if (m_cornerRadius == newRadius)
            return;
        m_cornerRadius = newRadius;
        m_windowHandle->setWindowRadius(m_cornerRadius);
        update();
    });

    connect(DGuiApplicationHelper::instance(), &DGuiApplicationHelper::themeTypeChanged, this, [this, setOuterBorderColor](DGuiApplicationHelper::ColorType type){
        if (!m_windowHandle || type == m_themeType)
            return;

        m_themeType = type;
        setOuterBorderColor();
        update();
    });

    setOuterBorderColor();
}

void MainWindow::adjustPosition()
{
    // 屏幕尺寸
    QRect rect = getDisplayScreen();
    rect.setWidth(WindowWidth);
    rect.setHeight(int(std::round(qreal(rect.height()))));

    QRect dockRect = m_daemonDockInter->frontendWindowRect();
    dockRect.setWidth(int(std::round(qreal(dockRect.width()))));
    dockRect.setHeight(int(std::round(qreal(dockRect.height()))));

    // 初始化剪切板位置
    switch (m_daemonDockInter->position()) {
    case DOCK_TOP:
        rect.moveTop(rect.top() + dockRect.height());
        rect.setHeight(rect.height() - dockRect.height());
        break;
    case DOCK_BOTTOM:
        rect.setHeight(rect.height() - dockRect.height());
        break;
    case DOCK_LEFT:
        rect.moveLeft(rect.left() + dockRect.width());
        break;
    default:;
    }

    // 左上下部分预留的间隙
    rect -= QMargins(0, WindowMargin, 0, WindowMargin);

    // 针对时尚模式的特殊处理
    // 只有任务栏显示的时候, 才额外偏移
    if(m_daemonDockInter->displayMode() == 0 && dockRect.width() * dockRect.height() > 0) {
        switch (m_daemonDockInter->position()) {
        case DOCK_TOP:
            rect -= QMargins(0, WindowMargin, 0, 0);
            break;
        case DOCK_BOTTOM:
            rect -= QMargins(0, 0, 0, WindowMargin);
            break;
        case DOCK_LEFT:
            rect -= QMargins(WindowMargin, 0, 0, 0);
            break;
        default:;
        }
    }

    setGeometry(rect);
    m_rect = rect;
    setFixedSize(rect.size());
    m_content->setFixedSize(rect.size());
}

QRect MainWindow::getDisplayScreen()
{
    QRect dockRect = m_daemonDockInter->frontendWindowRect();
    QScreen *targetScreen = screenForDockCenter(dockRect);
    
    return targetScreen->geometry();
}

void MainWindow::mouseMoveEvent(QMouseEvent *event)
{
    //禁止窗口被拖动
    Q_UNUSED(event);
    return;
}

void MainWindow::paintEvent(QPaintEvent *e)
{
    DBlurEffectWidget::paintEvent(e);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QPen pen;
    pen.setWidth(1);

    auto innerBorderNewColor = innerBorderColor;
    if (m_themeType != DGuiApplicationHelper::DarkType) {
        innerBorderNewColor.setAlpha(maskAlpha()+ ALPHA_OFFSET);
    }

    pen.setColor(innerBorderNewColor);
    p.setPen(pen);
    p.drawRoundedRect(rect(), m_cornerRadius, m_cornerRadius);
}

void MainWindow::showEvent(QShowEvent *event)
{
    Q_EMIT clipboardVisibleChanged(true);
    DBlurEffectWidget::showEvent(event);

    static bool firstShow = true;
    if (firstShow) {
        firstShow = false;
        m_windowHandle->setEnableBlurWindow(false);
        m_windowHandle->setEnableBlurWindow(true);
    }

    activateWindow();
}

void MainWindow::hideEvent(QHideEvent *event)
{
    Q_EMIT clipboardVisibleChanged(false);
    DBlurEffectWidget::hideEvent(event);
}

QScreen *MainWindow::screenForDockCenter(const QRect &dockRectInDevicePixels) const
{
    if (dockRectInDevicePixels.isEmpty()) {
        return qApp->primaryScreen();
    }

    const qreal dpr = qApp->devicePixelRatio();
    
    // Convert dock center to logical coordinates
    QPoint dockCenterPoint = dockRectInDevicePixels.center() / dpr;
    
    // Find the screen containing the dock center point
    // Screen geometry is already in logical coordinates, no conversion needed
    for (auto s : qApp->screens()) {
        if (s->geometry().contains(dockCenterPoint)) {
            return s;
        }
    }
    
    // Fall back to primary screen if dock screen not found
    return qApp->primaryScreen();
}

bool MainWindow::event(QEvent *event)
{
    if (event->type() == QEvent::WindowDeactivate) {
        if (!cardDragGuardActive() && !m_dialogActive)
            hideAni();
    }

    return DBlurEffectWidget::event(event);
}

void MainWindow::SetEditMode(bool on)
{
    setEditMode(on);
}

void MainWindow::AddInstance(const QString &pluginId, int x, int y)
{
    ItemData *item = itemForPlugin(pluginId);
    if (!item) {
        qWarning() << "AddInstance: unknown plugin" << pluginId;
        return;
    }
    addInstanceAt(item, QPoint(x, y));
}

void MainWindow::RemoveInstance(const QString &instanceId)
{
    removeInstance(instanceId);
}

void MainWindow::placeWidgetAt(ItemData *item, const QPoint &pos)
{
    qInfo() << "placeWidgetAt" << (item ? item->id : QString()) << pos;
    if (!addInstanceAt(item, pos))
        qWarning() << "failed to place widget instance for" << (item ? item->id : QString());
}

bool MainWindow::cardDragGuardActive() const
{
    return m_cardDragActive
            || (m_lastCardDragFinished.isValid()
                && m_lastCardDragFinished.elapsed() < CardDragReleaseGuardMs);
}

void MainWindow::installNewPlugin()
{
    if (m_dialogActive)
        return;

    m_dialogActive = true;
    auto cleanup = qScopeGuard([this]() {
        m_dialogActive = false;
        // 对话框期间暂时抑制失焦隐藏；关闭时若管理器仍没有焦点，就按
        // “主界面失焦即隐藏”的规则收起，而不是让未聚焦的面板留在桌面上。
        if (!isActiveWindow()) {
            if (m_trickTimer->isActive())
                m_trickTimer->stop();
            hideAni();
        }
    });

    QString startDir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (startDir.isEmpty() || !QDir(startDir).exists())
        startDir = QDir::homePath();

    const QString selected = QFileDialog::getOpenFileName(
                this,
                tr("安装新插件"),
                startDir,
                tr("标准插件包 (*.tar.gz *.tgz *.tar *.tar.xz *.tar.bz2 *.zip);;"
                   "已解包的插件 (*.json *.qml);;所有文件 (*)"));
    if (selected.isEmpty())
        return;

    PluginInstallPlan plan;
    QString error;
    if (!PluginInstaller::inspect(selected, &plan, &error)) {
        QMessageBox::warning(this, tr("安装插件失败"),
                             error.isEmpty() ? tr("无法读取所选插件包") : error);
        return;
    }

    QStringList existingTargets;
    for (const PluginComponent &component : plan.components) {
        const QString target = PluginInstaller::targetDir(component.id);
        if (!QFileInfo::exists(target))
            continue;
        const QString sourceCanonical = QFileInfo(component.sourceDir).canonicalFilePath();
        const QString targetCanonical = QFileInfo(target).canonicalFilePath();
        if (sourceCanonical != targetCanonical)
            existingTargets.append(component.id);
    }
    if (!existingTargets.isEmpty()) {
        const auto answer = QMessageBox::question(
                    this,
                    tr("覆盖已安装插件"),
                    tr("以下插件已安装，继续将覆盖它们：\n\n%1\n\n是否继续？")
                        .arg(existingTargets.join(QStringLiteral("\n"))),
                    QMessageBox::Yes | QMessageBox::No,
                    QMessageBox::No);
        if (answer != QMessageBox::Yes)
            return;
    }

    if (!PluginInstaller::install(plan, !existingTargets.isEmpty(), &error)) {
        QMessageBox::warning(this, tr("安装插件失败"), error);
        return;
    }

    QStringList componentIds;
    for (const PluginComponent &component : plan.components)
        componentIds.append(component.id);

    if (plan.isComponentPackage()) {
        if (!ComponentPackages::assign(plan.packageName, componentIds, &error)) {
            QMessageBox::warning(this, tr("安装插件失败"),
                                 tr("插件已安装，但无法记录组件包信息：%1").arg(error));
        }
    }

    bool hasInstances = false;
    for (const WidgetInstance &instance : WidgetInstances::loadAll()) {
        if (componentIds.contains(instance.pluginId)) {
            hasInstances = true;
            break;
        }
    }

    // 更新已安装插件时，让该插件正在运行的实例用新 QML 重新加载
    if (hasInstances) {
        for (const WidgetInstance &instance : WidgetInstances::loadAll()) {
            if (componentIds.contains(instance.pluginId))
                stopWidgetService(instance.id);
        }
    }

    m_model->reload();
    if (hasInstances) {
        QTimer::singleShot(500, this, [this]() {
            syncInstanceServices();
        });
    }
    qInfo() << "installed" << componentIds.size() << "plugin component(s) from" << selected;
}

void MainWindow::uninstallPlugin(const QString &pluginId)
{
    if (m_dialogActive)
        return;
    ItemData *clickedItem = itemForPlugin(pluginId);
    if (!clickedItem) {
        qWarning() << "uninstall requested for unknown plugin" << pluginId;
        return;
    }

    m_dialogActive = true;
    auto cleanup = qScopeGuard([this]() {
        m_dialogActive = false;
        if (!isActiveWindow()) {
            if (m_trickTimer->isActive())
                m_trickTimer->stop();
            hideAni();
        }
    });

    if (clickedItem->source != QLatin1String("user")) {
        QMessageBox::information(this, tr("无法卸载"),
                                 tr("这个插件由软件包提供，请删除软件包。"));
        return;
    }

    ComponentPackage package;
    const bool inPackage = ComponentPackages::findByComponent(pluginId, &package);
    QStringList pluginIds{ pluginId };
    if (inPackage && package.components.size() > 1) {
        QStringList others;
        for (const QString &componentId : package.components) {
            if (componentId == pluginId)
                continue;
            ItemData *item = itemForPlugin(componentId);
            if (item)
                others.append(item->title() == componentId
                              ? QStringLiteral("- %1").arg(componentId)
                              : QStringLiteral("- %1（%2）").arg(item->title(), componentId));
            else
                others.append(QStringLiteral("- %1").arg(componentId));
        }
        const QString packageName = package.name.isEmpty() ? package.id : package.name;
        const auto answer = QMessageBox::question(
                    this,
                    tr("卸载组件包"),
                    tr("这个小组件属于“%1”组件包，删除该组件还会删除如下组件：\n\n%2\n\n"
                       "确认后，将同时删除该组件包以及桌面上所有相关小组件。")
                        .arg(packageName, others.join(QStringLiteral("\n"))),
                    QMessageBox::Yes | QMessageBox::No,
                    QMessageBox::No);
        if (answer != QMessageBox::Yes)
            return;
        pluginIds = package.components;
    }

    const QString userRoot = QFileInfo(PluginInstaller::userPluginRoot()).canonicalFilePath();
    if (userRoot.isEmpty()) {
        QMessageBox::warning(this, tr("无法卸载"), tr("无法找到用户插件目录。"));
        return;
    }

    // 只删除当前用户安装的插件，避免误动系统目录
    for (const QString &id : pluginIds) {
        ItemData *item = itemForPlugin(id);
        if (!item)
            continue;
        const QString itemPath = QFileInfo(item->path).canonicalFilePath();
        if (item->source != QLatin1String("user")
                || itemPath.isEmpty()
                || !itemPath.startsWith(userRoot + QDir::separator())) {
            QMessageBox::warning(this, tr("无法卸载"),
                                 tr("插件“%1”不在用户插件目录中，无法卸载。").arg(item->title()));
            return;
        }
    }

    QString failedTarget;
    for (const QString &id : pluginIds) {
        const QString target = PluginInstaller::targetDir(id);
        if (!QFileInfo::exists(target))
            continue;
        const QString canonicalTarget = QFileInfo(target).canonicalFilePath();
        if (canonicalTarget.isEmpty()
                || !canonicalTarget.startsWith(userRoot + QDir::separator())) {
            QMessageBox::warning(this, tr("无法卸载"),
                                 tr("插件目录不在用户插件目录中，无法卸载：%1").arg(target));
            return;
        }
        if (!QDir(target).removeRecursively()) {
            failedTarget = target;
            break;
        }
    }

    ComponentPackages::removeContaining(pluginIds);
    for (const WidgetInstance &instance : WidgetInstances::loadAll()) {
        if (pluginIds.contains(instance.pluginId))
            WidgetInstances::remove(instance);
    }
    syncInstanceServices();
    m_model->reload();

    if (!failedTarget.isEmpty()) {
        QMessageBox::warning(this, tr("卸载插件失败"),
                             tr("无法删除插件目录：%1").arg(failedTarget));
    }
    qInfo() << "uninstalled plugins" << pluginIds;
}

ItemData *MainWindow::itemForPlugin(const QString &pluginId) const
{
    for (ItemData *item : m_model->data()) {
        if (item->id == pluginId)
            return item;
    }
    return nullptr;
}

bool MainWindow::addInstanceAt(ItemData *item, const QPoint &center)
{
    if (!item)
        return false;

    // 每次拖放都新建一个实例，而不是移动/覆盖已有实例（KDE 允许重复添加同一插件）
    const WidgetInstance instance = WidgetInstances::create(
                item->id, center, QSize(item->widgetWidth, item->widgetHeight));
    if (instance.id.isEmpty())
        return false;

    qInfo() << "added widget instance" << instance.id << item->id << center;
    startWidgetService(instance);
    if (m_editMode)
        refreshEditOverlay();
    return true;
}

void MainWindow::removeInstance(const QString &instanceId)
{
    bool removed = false;
    for (const WidgetInstance &instance : WidgetInstances::loadAll()) {
        if (instance.id != instanceId)
            continue;
        if (!WidgetInstances::remove(instance)) {
            qWarning() << "cannot remove widget instance state:" << instance.stateFile;
            return;
        }
        removed = true;
        break;
    }
    if (!removed) {
        qWarning() << "RemoveInstance: unknown instance" << instanceId;
        return;
    }

    qInfo() << "removed widget instance" << instanceId;
    syncInstanceServices(); // 停掉该实例的 systemd 服务，并补齐其他缺失实例
    if (m_editMode)
        refreshEditOverlay();
}

void MainWindow::openWidgetConfig(const QString &instanceId, QWidget *parentOverlay)
{
    WidgetInstance instance;
    bool found = false;
    for (const WidgetInstance &candidate : WidgetInstances::loadAll()) {
        if (candidate.id == instanceId) {
            instance = candidate;
            found = true;
            break;
        }
    }
    if (!found) {
        qWarning() << "configure requested for unknown widget instance" << instanceId;
        return;
    }

    ItemData *item = itemForPlugin(instance.pluginId);
    if (!item) {
        qWarning() << "configure requested for unknown plugin" << instance.pluginId;
        return;
    }

    const QString title = tr("配置%1").arg(item->title());
    const QString settingsFile = QDir(item->path).absoluteFilePath(QStringLiteral("settings.json"));

    // 配置窗口是普通顶层窗口；编辑模式的“完成”工具条在 LayerOverlay 层，
    // 会一直压在普通窗口上方。打开配置期间先收起工具条，关闭后恢复。
    for (DesktopEditToolbar *toolbar : m_editToolbars)
        toolbar->hide();
    auto restoreToolbars = qScopeGuard([this]() {
        if (!m_editMode)
            return;
        for (DesktopEditToolbar *toolbar : m_editToolbars)
            toolbar->show();
    });

    if (!QFileInfo::exists(settingsFile)) {
        DDialog dialog(parentOverlay);
        dialog.setTitle(title);
        dialog.setMessage(tr("这个组件没有可配置项"));
        dialog.addButton(tr("确定"), true);
        dialog.exec();
        return;
    }

    QString error;
    if (!WidgetConfigDialog::open(parentOverlay, title, settingsFile, instance.stateFile, &error)) {
        DDialog dialog(parentOverlay);
        dialog.setTitle(title);
        dialog.setMessage(error.isEmpty() ? tr("无法打开组件设置") : error);
        dialog.addButton(tr("确定"), true);
        dialog.exec();
    }
}

void MainWindow::migrateLegacyPlacements()
{
    for (ItemData *item : m_model->data()) {
        const QString legacyFile = QDir(item->path).absoluteFilePath(QStringLiteral("placement.json"));
        if (!QFileInfo::exists(legacyFile))
            continue;

        const int width = item->widgetWidth;
        const int height = item->widgetHeight;
        QPoint center;
        bool parsed = false;
        QFile file(legacyFile);
        if (file.open(QIODevice::ReadOnly)) {
            const QJsonObject obj = QJsonDocument::fromJson(file.readAll()).object();
            file.close();
            if (obj.value(QStringLiteral("x")).isDouble()
                    && obj.value(QStringLiteral("y")).isDouble()) {
                center = QPoint(qRound(obj.value(QStringLiteral("x")).toDouble()),
                                qRound(obj.value(QStringLiteral("y")).toDouble()));
                parsed = true;
            }
        }
        if (!parsed) {
            // 旧协议缺省停靠位置：屏幕左下角（left 40 / bottom 96）
            QScreen *primary = QGuiApplication::primaryScreen();
            const QRect screen = primary ? primary->geometry() : QRect(0, 0, 1920, 1080);
            center = QPoint(screen.x() + 40 + width / 2,
                            screen.y() + screen.height() - 96 - height + height / 2);
        }

        const WidgetInstance instance = WidgetInstances::create(item->id, center, QSize(width, height));
        if (instance.id.isEmpty())
            continue;

        // 迁移后改名，避免下次启动又创建一份
        const QString migratedFile = legacyFile + QStringLiteral(".migrated");
        if (!QFile::rename(legacyFile, migratedFile)) {
            if (!QFile::remove(legacyFile))
                qWarning() << "cannot retire legacy placement file:" << legacyFile;
        }
        qInfo() << "migrated legacy placement" << item->id << "->" << instance.id;
    }
}

void MainWindow::syncInstanceServices()
{
    const QList<WidgetInstance> instances = WidgetInstances::loadAll();
    QHash<QString, WidgetInstance> instanceById;
    for (const WidgetInstance &instance : instances)
        instanceById.insert(instance.id, instance);

    const QHash<QString, QString> units = listWidgetUnits();
    for (auto it = units.cbegin(); it != units.cend(); ++it) {
        const QString instanceId = it.key();
        const auto instanceIt = instanceById.constFind(instanceId);
        const bool validInstance = instanceIt != instanceById.cend()
                && itemForPlugin(instanceIt->pluginId);
        if (!validInstance) {
            qWarning() << "stopping stale widget service" << widgetUnitService(instanceId);
            stopWidgetService(instanceId);
        }
    }

    for (const WidgetInstance &instance : instances) {
        if (!itemForPlugin(instance.pluginId))
            continue;
        const QString state = units.value(instance.id);
        if (state == QLatin1String("active") || state == QLatin1String("activating"))
            continue;
        startWidgetService(instance);
    }
}

void MainWindow::setEditMode(bool on)
{
    if (m_editMode == on)
        return;
    m_editMode = on;
    m_editButton->setText(on ? tr("退出编辑") : tr("编辑模式"));

    if (on) {
        syncInstanceServices();
        createEditOverlays();
        hideAni(); // 收起管理器，露出桌面编辑层（与 KDE 桌面编辑模式一致）
    } else {
        destroyEditOverlays();
        if (!isVisible())
            showAni();
    }
}

void MainWindow::createEditOverlays()
{
    destroyEditOverlays();

    const int maskAlpha = qBound(0, qRound(opacity() * 255.0), 255);
    for (QScreen *screen : QGuiApplication::screens()) {
        auto *overlay = new DesktopEditOverlay(screen);
        overlay->setPanelStyle(static_cast<quint8>(maskAlpha), m_cornerRadius);
        connect(overlay, &DesktopEditOverlay::exitRequested, this, [this]() {
            setEditMode(false);
        });
        connect(overlay, &DesktopEditOverlay::removeRequested, this, [this](const QString &id) {
            removeInstance(id);
        });
        connect(overlay, &DesktopEditOverlay::configureRequested, this,
                [this, overlay](const QString &id) {
                    openWidgetConfig(id, overlay);
                });
        overlay->setWidgets(editWidgetsForScreen(screen));
        overlay->show();
        m_editOverlays.append(overlay);
    }

    // 顶部“完成”确认条是独立的 DBlurEffectWidget 小窗口；“配置”入口是编辑层
    // 子控件，只绘制同款面板外观，不参与窗口模糊，全屏编辑层本身不模糊。
    for (QScreen *screen : QGuiApplication::screens()) {
        auto *toolbar = new DesktopEditToolbar(screen);
        toolbar->setPanelStyle(static_cast<quint8>(maskAlpha), m_cornerRadius);
        connect(toolbar, &DesktopEditToolbar::exitRequested, this, [this]() {
            setEditMode(false);
        });
        toolbar->show();
        m_editToolbars.append(toolbar);
    }
}

void MainWindow::destroyEditOverlays()
{
    const auto toolbars = m_editToolbars;
    m_editToolbars.clear();
    for (DesktopEditToolbar *toolbar : toolbars) {
        toolbar->hide();
        toolbar->deleteLater();
    }

    const auto overlays = m_editOverlays;
    m_editOverlays.clear();
    for (DesktopEditOverlay *overlay : overlays) {
        overlay->hide();
        overlay->deleteLater();
    }
}

QList<DesktopEditOverlay::WidgetInfo> MainWindow::editWidgetsForScreen(QScreen *screen) const
{
    QList<DesktopEditOverlay::WidgetInfo> result;
    if (!screen)
        return result;

    const QRect screenRect = screen->geometry();

    for (const WidgetInstance &instance : WidgetInstances::loadAll()) {
        ItemData *item = itemForPlugin(instance.pluginId);
        if (!item)
            continue;
        // 实例状态里保存了中心点和当前宽度/高度；初始值来自插件 metadata 的
        // Width/Height，之后由编辑模式的大小调整更新。
        if (!instance.rect.intersects(screenRect))
            continue;

        DesktopEditOverlay::WidgetInfo info;
        info.id = instance.id;
        info.name = item->title();
        info.stateFile = instance.stateFile;
        info.rect = instance.rect;
        const int minWidth = item->widgetMinWidth > 0
                ? item->widgetMinWidth : qMax(1, item->widgetWidth / 2);
        const int minHeight = item->widgetMinHeight > 0
                ? item->widgetMinHeight : qMax(1, item->widgetHeight / 2);
        info.minimumSize = QSize(qMax(1, minWidth), qMax(1, minHeight));
        result.append(info);
    }
    return result;
}

void MainWindow::refreshEditOverlay()
{
    if (!m_editMode)
        return;
    for (DesktopEditOverlay *overlay : m_editOverlays) {
        if (QScreen *screen = overlay->targetScreen())
            overlay->setWidgets(editWidgetsForScreen(screen));
    }
}

void MainWindow::setFocusToItem(int row, bool focusCloseButton)
{
    QModelIndex idx = m_model->index(row, 0);
    if (!idx.isValid())
        return;

    m_listview->setCurrentIndex(idx);
    if (QWidget *w = m_listview->indexWidget(idx)) {
        w->setFocus();
        if (focusCloseButton) {
            if (ItemWidget *item = qobject_cast<ItemWidget *>(w))
                item->setCloseButtonFocusState(true);
        }
    }
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_newPluginButton && event->type() == QEvent::KeyPress) {
        QKeyEvent *keyEvent = static_cast<QKeyEvent *>(event);
        if (keyEvent->key() == Qt::Key_Tab) {
            // 从新插件按钮按 Tab，跳到第一个 item
            if (m_model->data().size() > 0) {
                setFocusToItem(0);
                return true;
            }
        } else if (keyEvent->key() == Qt::Key_Backtab) {
            // 从新插件按钮按 Backtab，跳到最后一个 item 的关闭按钮
            int lastRow = m_model->data().size() - 1;
            if (lastRow >= 0) {
                setFocusToItem(lastRow, true);
                return true;
            }
        }
    }
    return DBlurEffectWidget::eventFilter(watched, event);
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    DBlurEffectWidget::resizeEvent(event);

    static bool firstResize = true;
    if (firstResize) {
        firstResize = false;
        m_windowHandle->setEnableBlurWindow(false);
        m_windowHandle->setEnableBlurWindow(true);
    }
}
