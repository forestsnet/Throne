#pragma once

#include "include/ui/fsnt/Notifier.hpp"

#include <QMainWindow>
#include <QPixmap>

#include "include/global/Utils.hpp"
#include "include/ui/fsnt/UpdateWatcher.hpp"

class FsntIconButton;
class ConnectPanel;
class FsntLogDialog;
class FsntToast;
class ServerListPanel;
class SubscriptionCard;
class QLabel;
class QVBoxLayout;

namespace Fsnt { class CoachMarks; class TunnelProbe; }

// Потребительское окно FSNT Client. В этом приросте панели пустые:
// список серверов, кнопку подключения и карточку подписки добавляют
// следующие приросты, каждый в своём файле.
class FsntWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit FsntWindow(QWidget *parent = nullptr);

public slots:
    // Строка поверх окна. Зовётся и из MainWindow — там про простой режим
    // знают только через QMetaObject, поэтому это слот, а не обычный метод.
    //
    // milliseconds <= 0 — работа без известного срока: строка висит, пока её не
    // сменят или не уберут hideNotice.
    void showNotice(const QString &text, int milliseconds);

    // Убрать строку. Нужна показавшему её без срока: сама она не уйдёт.
    void hideNotice();

    // Обновление доехало. Зовётся из MainWindow — он один знает, встала ли
    // ожидаемая версия, — и знает про простой режим только через QMetaObject,
    // поэтому это слот.
    void announceUpdateInstalled(const QString &version);

signals:
    // Строка журнала. Окно перехватывает MW_show_log один раз и раздаёт
    // сигналом: снимать перехват при закрытии диалога было бы легко забыть,
    // а ошибка здесь оставила бы вызов по указателю на удалённое окно.
    void logLine(const QString &line);

protected:
    // Тост центрируем сами: он лежит поверх компоновки, и та его не двигает.
    void resizeEvent(QResizeEvent *event) override;
    // Крестик прячет окно в трей. Без этого закрытие окна гасило единственное
    // видимое окно приложения, Qt завершал программу — и туннель вместе с ней.
    void closeEvent(QCloseEvent *event) override;

    // Точки расширения для следующих приростов.
    QVBoxLayout *serverPanelLayout() const { return m_serverLayout; }
    QVBoxLayout *sidePanelLayout() const { return m_sideLayout; }

public slots:
    // Спрашивает и перезапускает программу в расширенном окне. Открыто наружу:
    // выбор интерфейса живёт в настройках, а не только в меню шапки.
    void switchToAdvancedMode();

private:
    // Подписка на события движка: состояние подключения, обновления подписок
    // и строки журнала. Раньше это делалось подменой MW_dialog_message и
    // MW_show_log; теперь у движка есть свои сигналы, и подменять ничего не надо.
    void observeEngine();
    void refreshConnectionState();
    void refreshServerList();
    QPixmap renderLogo(int size);
    void buildHeader(QVBoxLayout *root);
    void buildPanels(QVBoxLayout *root);
    void applyTheme();
    // Меню «ещё» в шапке: очевидные действия, которые незачем искать в настройках.
    void showMainMenu(QWidget *anchor);
    // Дёргает именованное действие MainWindow: он остаётся движком, и повторять
    // его логику здесь было бы вторым местом, где её надо чинить.
    static void triggerAction(const char *actionName);
    // Диалог живёт здесь, а не в панелях: его открывают и список серверов,
    // и панель подключения, когда запускать нечего.
    void openAddSubscription();
    // Экскурсия по интерфейсу. Первый запуск показывает её сам, повторить
    // можно из меню «ещё».
    static bool shouldRunTour();

    // Вторая подписка меняет правила игры: серверы теперь лежат в двух местах,
    // и переключатель, на который раньше не было причин смотреть, становится
    // главным. Показываем его один раз — в тот момент, когда это случилось.
    void maybeHintSubscriptionSwitch();

    // Нашлась новая версия: зажигаем колокольчик и, если человек не запретил,
    // один раз показываем системное уведомление.
    // Одна дорога для всех сообщений: строка в окне, пока человек в нём, и
    // системное уведомление, когда он ушёл в другие дела.
    void announce(Fsnt::NotifyKind kind, const QString &title, const QString &body,
                  const QString &inWindow, const std::function<void()> &onActivated = {});
    void onConnectionChanged(bool connected, const QString &server);
    void onSubscriptionUpdated();
    void onSubscriptionMoved(int gid, const QString &host);
    void onUpdateFound(const QString &tag, const QString &notes);
    void maybeAskAboutAutoUpdate();
    void showUpdateCard();
    void runTour();
    // Туннель поднят, но трафик не идёт: предлагаем совместимый стек.
    void offerCompatibleTunnel();

    ConnectPanel *m_connectPanel = nullptr;
    ServerListPanel *m_serverList = nullptr;
    SubscriptionCard *m_subscriptionCard = nullptr;
    FsntToast *m_toast = nullptr;
    QLabel *m_logo = nullptr;
    // Кнопки шапки держим не ради обработчиков, а как цели подсветки.
    // Колокольчик появляется только когда есть что сказать: постоянный значок,
    // который девять дней из десяти ничего не значит, глаз перестаёт замечать.
    FsntIconButton *m_bell = nullptr;
    QWidget *m_bellDot = nullptr;
    Fsnt::UpdateWatcher *m_updates = nullptr;
    // Обновление уже запущено: проверка ходит каждые шесть часов, и второй
    // заход не должен начинать скачивание заново.
    bool m_updateStarted = false;
    QString m_updateTag;
    QString m_updateNotes;

    QWidget *m_gear = nullptr;
    QWidget *m_logs = nullptr;
    QWidget *m_more = nullptr;
    Fsnt::CoachMarks *m_tour = nullptr;
    Fsnt::TunnelProbe *m_probe = nullptr;
    // Предлагаем сменить стек один раз за запуск: если человек отказался,
    // повторять при каждом переподключении значило бы навязываться.
    bool m_compatibleOffered = false;
    QVBoxLayout *m_serverLayout = nullptr;
    QVBoxLayout *m_sideLayout = nullptr;
};
