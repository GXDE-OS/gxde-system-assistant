#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <DMainWindow>
#include <QVBoxLayout>
#include <QLabel>
#include <dspinner.h>
#include <QRadioButton>
#include <QButtonGroup>
#include <QCheckBox>
#include <QGroupBox>
#include <QTimer>

#include <functional>

#define POWER_DESTINATION "com.gxde.daemon.power"
#define POWER_PATH "/com/gxde/daemon/power/cpu"
#define POWER_INTERFACE "com.gxde.daemon.power.cpu"

DWIDGET_USE_NAMESPACE

class MainWindow : public DMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = 0);
    ~MainWindow();

private:
    QStringList GetModeList();
    QString GetMode();
    void SetMode(QString mode);
    void ModeRadioTriggered();
    void CoreModeTriggered(int id);
    void TurboToggled(bool enabled);
    void RefreshStatus();
    void RunHelper(const QStringList &arguments, const QString &successMessage,
                   const std::function<void()> &onFailure = {});

    QVBoxLayout *m_layout;

    QRadioButton *m_performanceMode;
    QRadioButton *m_ondemandMode;
    QRadioButton *m_powersaveMode;
    QRadioButton *m_otherMode;

    QButtonGroup *m_coreModeGroup = nullptr;
    QRadioButton *m_fullCoreMode = nullptr;
    QRadioButton *m_mediumCoreMode = nullptr;
    QRadioButton *m_savingCoreMode = nullptr;
    QCheckBox *m_turboCheckBox = nullptr;
    QLabel *m_coreStatusLabel = nullptr;
    QLabel *m_turboStatusLabel = nullptr;
    QLabel *m_overallStatusLabel = nullptr;
    QTimer *m_refreshTimer = nullptr;
};

#endif // MAINWINDOW_H
