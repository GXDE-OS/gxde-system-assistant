#include "mainwindow.h"
#include "cpufreq-common.h"
#include <QDBusConnection>
#include <QVBoxLayout>
#include <QApplication>
#include <QImageReader>
#include <QPushButton>
#include <QRadioButton>
#include <QButtonGroup>
#include <QCheckBox>
#include <QGroupBox>
#include <QMessageBox>
#include <QProcess>
#include <QTimer>
#include <QDBusMessage>
#include <dtitlebar.h>

#include <memory>

static QPixmap renderSVG(const QString &path, const QSize &size)
{
    QImageReader reader;
    QPixmap pixmap;
    reader.setFileName(path);

    if (reader.canRead()) {
        const qreal ratio = qApp->devicePixelRatio();
        reader.setScaledSize(size * ratio);
        pixmap = QPixmap::fromImage(reader.read());
        pixmap.setDevicePixelRatio(ratio);
    } else {
        pixmap.load(path);
    }

    return pixmap;
}

MainWindow::MainWindow(QWidget *parent)
    : DMainWindow(parent),
    m_layout(new QVBoxLayout)
{
    QWidget *centralWidget = new QWidget;
    m_layout->setSpacing(8);
    m_layout->setContentsMargins(12, 12, 12, 12);
    centralWidget->setLayout(m_layout);

    const qreal ratio = qApp->devicePixelRatio();
    QPixmap iconPixmap = QIcon::fromTheme("gxde-system-monitor").pixmap(QSize(64, 64) * ratio);
    iconPixmap.setDevicePixelRatio(ratio);

    QLabel *iconLabel = new QLabel();
    iconLabel->setPixmap(iconPixmap);

    QGroupBox *governorBox = new QGroupBox(tr("CPU 频率模式"));
    QVBoxLayout *governorLayout = new QVBoxLayout(governorBox);
    m_performanceMode = new QRadioButton(tr("高性能模式"));
    m_ondemandMode = new QRadioButton(tr("平衡模式"));
    m_powersaveMode = new QRadioButton(tr("节能模式"));
    m_otherMode = new QRadioButton(tr("其它模式"));

    m_performanceMode->setDisabled(true);
    m_ondemandMode->setDisabled(true);
    m_powersaveMode->setDisabled(true);
    for (QString i: GetModeList()) {
        if ("powersave" == i) {
            m_powersaveMode->setEnabled(true);
        }
        if ("ondemand" == i) {
            m_ondemandMode->setEnabled(true);
        }
        if ("performance" == i) {
            m_performanceMode->setEnabled(true);
        }
    }

    QString mode = GetMode();
    if (mode == "powersave") {
        m_powersaveMode->setChecked(true);
    }
    else if (mode == "performance") {
        m_performanceMode->setChecked(true);
    }
    else if (mode == "ondemand") {
        m_ondemandMode->setChecked(true);
    }
    else {
        m_otherMode->setChecked(true);
    }
    m_otherMode->setDisabled(true);

    governorLayout->addWidget(m_performanceMode);
    governorLayout->addWidget(m_ondemandMode);
    governorLayout->addWidget(m_powersaveMode);
    governorLayout->addWidget(m_otherMode);

    const int totalCores = Cpufreq::totalCpuCount();
    const auto coreLabel = [this, totalCores](Cpufreq::CoreMode coreMode) {
        QString name;
        switch (coreMode) {
        case Cpufreq::CoreMode::Medium:
            name = tr("中等模式");
            break;
        case Cpufreq::CoreMode::Saving:
            name = tr("节能模式");
            break;
        case Cpufreq::CoreMode::Full:
        default:
            name = tr("满血模式");
            break;
        }
        if (totalCores <= 0) {
            return name;
        }
        const int keep = Cpufreq::coreCountForMode(coreMode, totalCores);
        if (coreMode == Cpufreq::CoreMode::Full) {
            return tr("%1（全部 %2 核）").arg(name).arg(totalCores);
        }
        return tr("%1（CPU0-CPU%2，共 %3 核）").arg(name).arg(keep - 1).arg(keep);
    };

    QGroupBox *coreBox = new QGroupBox(tr("CPU 核心"));
    QVBoxLayout *coreLayout = new QVBoxLayout(coreBox);
    m_fullCoreMode = new QRadioButton(coreLabel(Cpufreq::CoreMode::Full));
    m_mediumCoreMode = new QRadioButton(coreLabel(Cpufreq::CoreMode::Medium));
    m_savingCoreMode = new QRadioButton(coreLabel(Cpufreq::CoreMode::Saving));
    m_coreModeGroup = new QButtonGroup(this);
    m_coreModeGroup->addButton(m_fullCoreMode, 0);
    m_coreModeGroup->addButton(m_mediumCoreMode, 1);
    m_coreModeGroup->addButton(m_savingCoreMode, 2);

    const Cpufreq::CoreMode savedMode = Cpufreq::readSavedMode();
    m_fullCoreMode->setChecked(savedMode == Cpufreq::CoreMode::Full);
    m_mediumCoreMode->setChecked(savedMode == Cpufreq::CoreMode::Medium);
    m_savingCoreMode->setChecked(savedMode == Cpufreq::CoreMode::Saving);

    m_coreStatusLabel = new QLabel;
    coreLayout->addWidget(m_fullCoreMode);
    coreLayout->addWidget(m_mediumCoreMode);
    coreLayout->addWidget(m_savingCoreMode);
    coreLayout->addWidget(m_coreStatusLabel);

    QGroupBox *turboBox = new QGroupBox(tr("CPU 睿频"));
    QVBoxLayout *turboLayout = new QVBoxLayout(turboBox);
    m_turboCheckBox = new QCheckBox(tr("启用睿频"));
    m_turboCheckBox->setChecked(Cpufreq::readSavedTurbo());
    m_turboCheckBox->setEnabled(Cpufreq::turboSupported());
    if (!Cpufreq::turboSupported()) {
        m_turboCheckBox->setToolTip(tr("当前内核未提供睿频控制接口"));
    }
    m_turboStatusLabel = new QLabel;
    turboLayout->addWidget(m_turboCheckBox);
    turboLayout->addWidget(m_turboStatusLabel);

    m_overallStatusLabel = new QLabel;

    m_layout->addWidget(iconLabel, 0, Qt::AlignHCenter);
    m_layout->addSpacing(10);
    m_layout->addWidget(governorBox);
    m_layout->addWidget(coreBox);
    m_layout->addWidget(turboBox);
    m_layout->addWidget(m_overallStatusLabel);
    m_layout->addStretch();

    setEnableWindowBackground(true);

    setWindowTitle(tr("电源计划"));
    titlebar()->setTitle(tr("电源计划"));
    setWindowFlags(Qt::Dialog);
    setCentralWidget(centralWidget);

    connect(m_performanceMode, &QRadioButton::toggled, this, &MainWindow::ModeRadioTriggered);
    connect(m_ondemandMode, &QRadioButton::toggled, this, &MainWindow::ModeRadioTriggered);
    connect(m_powersaveMode, &QRadioButton::toggled, this, &MainWindow::ModeRadioTriggered);
    connect(m_otherMode, &QRadioButton::toggled, this, &MainWindow::ModeRadioTriggered);
    connect(m_coreModeGroup, &QButtonGroup::idClicked, this, &MainWindow::CoreModeTriggered);
    connect(m_turboCheckBox, &QCheckBox::toggled, this, &MainWindow::TurboToggled);

    m_refreshTimer = new QTimer(this);
    connect(m_refreshTimer, &QTimer::timeout, this, &MainWindow::RefreshStatus);
    m_refreshTimer->start(2000);
    RefreshStatus();
}

MainWindow::~MainWindow()
{

}

void MainWindow::ModeRadioTriggered()
{
    if (m_performanceMode->isChecked()) {
        SetMode("performance");
    }
    else if (m_powersaveMode->isChecked()) {
        SetMode("powersave");
    }
    else if (m_ondemandMode->isChecked()) {
        SetMode("ondemand");
    }
    else {
        SetMode("powersave");
    }
}

void MainWindow::SetMode(QString mode)
{
    QDBusMessage dbus = QDBusMessage::createMethodCall(POWER_DESTINATION,
                                                       POWER_PATH,
                                                       POWER_INTERFACE,
                                                       "SetGovernor");
    QList<QVariant> arlist;
    arlist << mode;
    dbus.setArguments(arlist);
    QDBusMessage res = QDBusConnection::systemBus().call(dbus);
    qDebug() << res;
}

QString MainWindow::GetMode()
{
    QDBusMessage dbus = QDBusMessage::createMethodCall(POWER_DESTINATION,
                                                       POWER_PATH,
                                                       POWER_INTERFACE,
                                                       "Governor");
    QDBusMessage res = QDBusConnection::systemBus().call(dbus);
    if (res.arguments().count() <= 0) {
        return "";
    }
    return res.arguments().first().toString();
}


QStringList MainWindow::GetModeList()
{
    QDBusMessage dbus = QDBusMessage::createMethodCall(POWER_DESTINATION,
                                                       POWER_PATH,
                                                       POWER_INTERFACE,
                                                       "GetGovernorList");
    QDBusMessage res = QDBusConnection::systemBus().call(dbus);
    if (res.arguments().count() <= 0) {
        return QStringList();
    }
    return res.arguments().first().toStringList();
}

void MainWindow::CoreModeTriggered(int id)
{
    const char *value = "full";
    QString name = tr("满血模式");
    if (id == 1) {
        value = "medium";
        name = tr("中等模式");
    } else if (id == 2) {
        value = "saving";
        name = tr("节能模式");
    }

    RunHelper(QStringList() << "set-cores" << value,
              tr("已应用%1，重启后仍会生效").arg(name));
}

void MainWindow::TurboToggled(bool enabled)
{
    if (!Cpufreq::turboSupported()) {
        m_turboCheckBox->blockSignals(true);
        m_turboCheckBox->setChecked(!enabled);
        m_turboCheckBox->blockSignals(false);
        QMessageBox::warning(this, tr("设置失败"), tr("当前内核未提供睿频控制接口。"));
        return;
    }

    m_turboCheckBox->setEnabled(false);
    RunHelper(QStringList() << "set-turbo" << (enabled ? "on" : "off"),
              enabled ? tr("已启用睿频，重启后仍会生效") : tr("已禁用睿频，重启后仍会生效"),
              [this, enabled]() {
                  m_turboCheckBox->blockSignals(true);
                  m_turboCheckBox->setChecked(!enabled);
                  m_turboCheckBox->blockSignals(false);
              });
}

void MainWindow::RefreshStatus()
{
    m_coreStatusLabel->setText(tr("在线核心：%1 / %2")
                                   .arg(Cpufreq::onlineCpuCount())
                                   .arg(Cpufreq::totalCpuCount()));

    const bool supported = Cpufreq::turboSupported();
    if (!supported) {
        m_turboCheckBox->setEnabled(false);
        m_turboStatusLabel->setText(tr("当前睿频：接口不可用"));
        return;
    }

    bool enabled = false;
    if (!Cpufreq::readTurboEnabled(enabled)) {
        m_turboStatusLabel->setText(tr("当前睿频：无法读取"));
        return;
    }
    m_turboCheckBox->setEnabled(true);
    m_turboStatusLabel->setText(tr("当前睿频：%1")
                                    .arg(enabled ? tr("已启用") : tr("已禁用")));
}

void MainWindow::RunHelper(const QStringList &arguments,
                           const QString &successMessage,
                           const std::function<void()> &onFailure)
{
    auto *process = new QProcess(this);
    const auto finished = std::make_shared<bool>(false);

    connect(process, &QProcess::finished, this,
            [this, process, successMessage, onFailure, finished](int exitCode,
                                                                 QProcess::ExitStatus) {
                if (*finished) {
                    return;
                }
                *finished = true;
                process->deleteLater();

                if (exitCode != 0) {
                    QString detail = QString::fromLocal8Bit(
                                         process->readAllStandardError()).trimmed();
                    if (detail.isEmpty()) {
                        detail = QString::fromLocal8Bit(
                                     process->readAllStandardOutput()).trimmed();
                    }
                    QMessageBox::warning(this, tr("设置失败"),
                                         detail.isEmpty() ? tr("无法应用 CPU 设置，请检查权限组件。")
                                                          : detail);
                    if (onFailure) {
                        onFailure();
                    }
                    return;
                }

                m_overallStatusLabel->setText(successMessage);
                QTimer::singleShot(500, this, &MainWindow::RefreshStatus);
            });

    connect(process, &QProcess::errorOccurred, this,
            [this, process, onFailure, finished](QProcess::ProcessError) {
                if (*finished) {
                    return;
                }
                *finished = true;
                process->deleteLater();
                QMessageBox::warning(this, tr("设置失败"),
                                     tr("无法启动 pkexec，请确认已安装 policykit-1。"));
                if (onFailure) {
                    onFailure();
                }
            });

    process->start("pkexec", QStringList() << QString::fromLatin1(Cpufreq::kHelperPath)
                                           << arguments);
}
