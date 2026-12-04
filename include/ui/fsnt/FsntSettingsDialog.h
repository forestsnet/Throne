#pragma once

#include <QDialog>

class BusyButton;
class FsntSwitch;
class FsntSelect;
class QLineEdit;
class QPushButton;
class QTimer;
class QLabel;
class QVBoxLayout;

// Настройки простого режима.
//
// Раньше здесь было три поля, и за всем остальным — автозапуском, маршрутами,
// per-app прокси, отчётом для поддержки — приходилось идти в расширенный режим.
// Теперь тут всё, что нужно конечному клиенту; в расширенном остаётся то,
// что нужно инженеру.
class FsntSettingsDialog : public QDialog {
    Q_OBJECT

public:
    explicit FsntSettingsDialog(QWidget *parent = nullptr);

private:
    void save();
    void reject() override;
    void finishRestart(const QString &error = {});
    QPushButton *m_save = nullptr;
    BusyButton *m_saveBusy = nullptr;
    QLabel *m_saveStatus = nullptr;
    QTimer *m_restartGuard = nullptr;
    QMetaObject::Connection m_restartConnection;
    bool m_saving = false;

    void buildConnection(QVBoxLayout *column, QWidget *host);
    void buildSubscriptions(QVBoxLayout *column, QWidget *host);
    void buildDns(QVBoxLayout *column, QWidget *host);
    void buildApplication(QVBoxLayout *column, QWidget *host);
    void buildNotifications(QVBoxLayout *column, QWidget *host);

    // Дёргает действие расширенного режима по имени. Так переиспользуются его
    // проверки — и код, который правит upstream, остаётся нетронутым.
    void triggerMainWindowAction(const char *actionName);

    FsntSelect *m_transport = nullptr;
    FsntSelect *m_language = nullptr;
    FsntSelect *m_route = nullptr;
    // Стек TUN. Только на Windows: там он ломается о чужие сетевые фильтры.
    // Подпись под выбором: объясняет выбранную схему словами.
    QLabel *m_routeNote = nullptr;
    void updateRouteNote();
    FsntSelect *m_subAutoUpdate = nullptr;
    FsntSwitch *m_sendHwid = nullptr;
    FsntSelect *m_pingKind = nullptr;
    QLineEdit *m_pingUrl = nullptr;
    FsntSwitch *m_startMinimal = nullptr;
    FsntSwitch *m_blockPrivateRelay = nullptr;
    FsntSwitch *m_autoUpdate = nullptr;
    FsntSwitch *m_notifyUpdate = nullptr;
    FsntSwitch *m_notifySubscription = nullptr;
    FsntSwitch *m_notifyConnection = nullptr;
    FsntSwitch *m_autoConnect = nullptr;
    FsntSwitch *m_allowLan = nullptr;
    // Есть только при замке провайдера, поэтому проверяется на nullptr.
    FsntSwitch *m_routeOverride = nullptr;
    FsntSwitch *m_autoRun = nullptr;
    FsntSelect *m_theme = nullptr;
    FsntSelect *m_remoteDns = nullptr;
    FsntSelect *m_directDns = nullptr;
    FsntSwitch *m_dnsAuto = nullptr;
};
