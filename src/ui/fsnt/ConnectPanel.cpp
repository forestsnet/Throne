#include "include/ui/fsnt/ConnectPanel.h"

#include "include/ui/fsnt/FsntControls.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>

#include "include/database/GroupsRepo.h"
#include "include/database/ProfilesRepo.h"
#include "include/global/Configs.hpp"
#include "include/ui/fsnt/FsntTheme.hpp"
#include "include/ui/fsnt/PowerButton.h"
#include "include/ui/fsnt/SpeedProbe.hpp"
#include "include/ui/fsnt/Transport.hpp"
#include "include/engine/EngineHost.h"
#include "include/engine/connection/ConnectionManager.h"
#include "include/engine/services/AssetUpdates.h"
#include "include/ui/mainwindow.h"

namespace {
    // Сколько ждём ответа ядра, прежде чем признать попытку неудавшейся.
    constexpr int kConnectPendingTimeoutMs = 25000;

    // Сколько раз догрузка гео-файлов может продлить это ожидание. Предел
    // нужен: без него ожидание живёт ровно столько, сколько движок повторяет
    // GeoAssetsMissing, а прервать его человеку нечем.
    constexpr int kGeoRetryRounds = 3;
}

ConnectPanel::ConnectPanel(QWidget *parent) : QWidget(parent) {
    // QPointer: колбэк живёт в глобальной переменной и переживёт панель.
    Fsnt_RequestConnection = [self = QPointer(this)](const bool wantConnect) {
        if (!self.isNull()) self->requestConnection(wantConnect);
    };

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);
    layout->addStretch();

    m_elapsed = new QLabel("00:00:00", this);
    m_elapsed->setObjectName("fsntElapsed");
    m_elapsed->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_elapsed);

    m_status = new QLabel(tr("Disconnected"), this);
    m_status->setObjectName("fsntStatus");
    m_status->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_status);

    layout->addSpacing(14);

    m_button = new PowerButton(this);
    connect(m_button, &PowerButton::clicked, this, &ConnectPanel::onButtonClicked);

    auto *buttonRow = new QHBoxLayout;
    buttonRow->addStretch();
    buttonRow->addWidget(m_button);
    buttonRow->addStretch();
    layout->addLayout(buttonRow);

    layout->addSpacing(14);

    m_server = new QLabel(tr("No server selected"), this);
    m_server->setObjectName("fsntCurrentServer");
    m_server->setAlignment(Qt::AlignCenter);
    m_server->setWordWrap(true);
    layout->addWidget(m_server);

    m_transport = new QLabel(this);
    m_transport->setObjectName("fsntSubMeta");
    m_transport->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_transport);

    m_speedResult = new QLabel(this);
    m_speedResult->setObjectName("fsntSubMeta");
    m_speedResult->setAlignment(Qt::AlignCenter);
    m_speedResult->setWordWrap(true);
    m_speedResult->hide();
    layout->addWidget(m_speedResult);

    m_speedButton = new QPushButton(tr("Measure the speed"), this);
    m_speedButton->setObjectName("fsntLinkButton");
    m_speedButton->setCursor(Qt::PointingHandCursor);
    m_speedButton->setToolTip(tr("The measurement pumps real traffic through the server for a few "
                                 "seconds, and your provider counts it against the subscription."));
    connect(m_speedButton, &QPushButton::clicked, this, &ConnectPanel::startSpeedTest);

    auto *speedRow = new QHBoxLayout;
    speedRow->addStretch();
    speedRow->addWidget(m_speedButton);
    speedRow->addStretch();
    layout->addLayout(speedRow);

    layout->addStretch();

    m_ticker = new QTimer(this);
    m_ticker->setInterval(1000);
    connect(m_ticker, &QTimer::timeout, this, &ConnectPanel::updateElapsed);

    m_pendingGuard = new QTimer(this);
    m_pendingGuard->setSingleShot(true);
    m_pendingGuard->setInterval(kConnectPendingTimeoutMs);
    connect(m_pendingGuard, &QTimer::timeout, this, [this] {
        const bool wasStopping = m_button->state() == PowerButton::State::Stopping;
        endPending();
        // Сначала приводим кнопку, часы и подпись к настоящему состоянию:
        // без этого кнопка гасла, а часы продолжали идти.
        refresh();
        // Состояние не изменилось — значит операция и правда не удалась.
        if (isConnected() == wasStopping) {
            m_failure = wasStopping ? tr("Could not disconnect") : tr("Could not connect");
            m_dropped = false;
            setStatus(m_failure, "bad");
        }
    });

    m_statePoll = new QTimer(this);
    m_statePoll->setInterval(1000);
    connect(m_statePoll, &QTimer::timeout, this, &ConnectPanel::refresh);

    refresh();
}

// Настоящее состояние перехода. «Подключено» для этого не годится: на
// переключении сервера туннель поднят всё время, и ожидание закрывалось бы в
// том же кадре, в котором началось.
Engine::ConnectionState ConnectPanel::tunnelState() {
    auto *engine = Engine::host();
    if (engine == nullptr || engine->connection() == nullptr) {
        return isConnected() ? Engine::ConnectionState::Running : Engine::ConnectionState::Idle;
    }
    return engine->connection()->connectionState();
}

bool ConnectPanel::isConnected() {
    const auto &settings = Configs::dataManager->settingsRepo;
    return settings->core_running && settings->started_id >= 0;
}

ConnectPanel::Choice ConnectPanel::resolveProfile() {
    const auto &settings = Configs::dataManager->settingsRepo;
    if (settings->started_id >= 0) return {settings->started_id, false};

    const auto group = Configs::dataManager->groupsRepo->CurrentGroup();
    if (!group) return {};
    const auto ids = group->Profiles();
    if (ids.isEmpty()) return {};

    const auto profiles = Configs::dataManager->profilesRepo->GetProfileBatch(ids);

    // Явный выбор пользователя — по имени и только в пределах этой подписки.
    // По имени, потому что при sub_clear обновление пересоздаёт все профили:
    // сохранённый id переставал существовать после первого же обновления.
    if (const QString chosen = settings->simple_selected_server; !chosen.isEmpty()) {
        for (const auto &profile : profiles) {
            if (profile && profile->outbound->DisplayName() == chosen) return {profile->id, false};
        }
    }

    // Авто-селектор сам держит лучший сервер — это и есть верное умолчание.
    for (const auto &profile : profiles) {
        if (profile && profile->AutoSelector() != nullptr) return {profile->id, true};
    }

    // Иначе самый быстрый из измеренных. Раньше здесь брался просто первый в
    // списке, и это мог оказаться сервер на другом конце света.
    int best = -1;
    int bestLatency = 0;
    for (const auto &profile : profiles) {
        if (!profile || profile->latency <= 0) continue;
        if (best < 0 || profile->latency < bestLatency) {
            best = profile->id;
            bestLatency = profile->latency;
        }
    }
    if (best >= 0) return {best, true};

    // Пинги ещё не мерили — деваться некуда, но пометим выбор автоматическим.
    return {ids.first(), true};
}

void ConnectPanel::setStatus(const QString &text, const char *tone) {
    m_status->setText(text);
    m_status->setProperty("tone", tone);
    m_status->style()->unpolish(m_status);
    m_status->style()->polish(m_status);
}

QWidget *ConnectPanel::powerButton() const { return m_button; }

void ConnectPanel::switchServer(const int profileId) {
    if (profileId < 0 || !isConnected()) return;
    if (Configs::dataManager->settingsRepo->started_id == profileId) return;
    auto *mw = GetMainWindow();
    if (mw == nullptr) return;
    // Ядро переключается на новый профиль само, отдельная остановка не нужна:
    // она оставила бы пользователя без связи на время пересборки конфига.
    beginPending(false, tr("Connecting"), profileId);
    mw->profile_start(profileId);
}

void ConnectPanel::requestConnection(const bool wantConnect) {
    if (isConnected() == wantConnect) return;
    onButtonClicked();
}

void ConnectPanel::onButtonClicked() {
    auto *mw = GetMainWindow();
    if (mw == nullptr) return;

    // Переход уже идёт. Нажатие на крутящееся кольцо — жест «прерви», и
    // раньше оно делало обратное: isConnected() во время подключения ещё
    // ложно, поэтому кнопка открывала второе ожидание и слала второй запуск,
    // продлевая то самое ожидание, которое человек хотел прервать. Прервать
    // начатый переход движок не умеет, так что запрос просто не повторяем —
    // кольцо и подпись и так говорят, что идёт.
    if (m_pending) return;

    if (isConnected()) {
        beginPending(true, tr("Disconnecting"));
        mw->profile_stop(false, false, true);
        return;
    }

    const int id = resolveProfile().id;
    if (id < 0) {
        setStatus(tr("Add a subscription first"), "");
        emit subscriptionNeeded();
        return;
    }

    beginPending(false, tr("Connecting"), id);

    // Одна кнопка: режим клиент выбирает сам. По умолчанию TUN, но пользователь
    // может переключиться на системный прокси в настройках простого режима.
    if (!Fsnt::ApplyTransportMode()) {
        // Прав на туннель не дали. Раньше клиент всё равно запускал профиль:
        // трафик шёл напрямую, а на экране горело «Подключено».
        endPending();
        refresh();
        // Человек мог отправиться вводить пароль: тогда права появятся через
        // несколько секунд, и подключение надо довести самим — он уже нажал
        // кнопку и ждёт результата, а не второго захода.
        MW_show_log("[Connect] tunnel mode refused: no administrator rights");
        offerWayWithoutRights(id);
        return;
    }
    mw->profile_start(id);
}

void ConnectPanel::offerWayWithoutRights(int profileId) {
    // Тупик без выхода — худшее, что можно показать. Поэтому два пути: выдать
    // права ещё раз (человек мог промахнуться паролем) или пойти через
    // системный прокси — он работает без прав вообще, просто мимо него идут
    // программы, которые прокси не спрашивают.
    const int picked = Fsnt::Choose(
        this, tr("The tunnel needs administrator rights"),
        tr("Full tunnel routes every program on the computer, and macOS gives that only with your "
           "password.\n\n"
           "You can try again — the password window will come back. Or connect through the system "
           "proxy: it works without any rights, browsers and most programs go through it, and the "
           "few that ignore proxy settings stay outside."),
        {tr("Ask for the password again"), tr("Connect through the proxy"), tr("Cancel")});

    MW_show_log(QString("[Connect] way without rights: picked %1").arg(picked));
    if (picked != 0 && picked != 1) return;
    if (picked == 1) {
        Configs::dataManager->settingsRepo->simple_transport = 1;
        Configs::dataManager->settingsRepo->Save();
    }

    // Повторную попытку запускаем следующим тактом: сейчас мы внутри обработки
    // нажатия, и вызывать её же рекурсивно — верный способ запутать состояние
    // кнопки.
    QTimer::singleShot(0, this, [this] { onButtonClicked(); });
}

void ConnectPanel::beginPending(const bool stopping, const QString &status, const int profileId) {
    // Новая попытка отменяет прошлую причину: о ней уже рассказали.
    m_failure.clear();
    m_dropped = false;
    m_pendingProfileId = profileId;
    m_pending = true;
    m_geoRounds = 0;
    m_button->setState(stopping ? PowerButton::State::Stopping : PowerButton::State::Connecting);
    setStatus(status, "busy");
    m_pendingGuard->start();
    m_statePoll->start();
}

void ConnectPanel::endPending() {
    m_pending = false;
    m_pendingGuard->stop();
    m_statePoll->stop();
}

void ConnectPanel::reportCoreExit(const bool wasConnected, const QString &reason) {
    // Ядро, которое до подключения не дошло, этой панели само по себе ничего не
    // говорит: о неудавшейся попытке расскажет startFinished. Кроме одного
    // случая — когда на экране уже висит обрыв. Тогда это ядро не поднялось
    // обратно, обрыв от этого стал неустранимым, и причину стоит дописать:
    // «Связь оборвалась» звучит так, будто надо подождать, а ждать нечего.
    if (!wasConnected) {
        if (m_pending || !m_dropped || reason.isEmpty()) return;
        m_failure = dropText(reason);
        refresh();
        return;
    }

    const bool wasStopping = m_button->state() == PowerButton::State::Stopping;
    if (m_pending) {
        endPending();
        // Падение ядра во время остановки — это и есть успешная остановка,
        // сообщать об ошибке незачем.
        if (!wasStopping) {
            m_failure = tr("Could not connect");
            m_dropped = false;
        }
        refresh();
        return;
    }

    // Ничего не ждали — значит туннель упал под работающим соединением:
    // провайдер снял сеанс, кончился лимит устройств, сменилась сеть. Сюда
    // доходит только внезапный выход, и завершение приложения, и свой же
    // перезапуск CoreSupervisor отсекает раньше. Раньше эта причина
    // выбрасывалась первой же строкой, и на экране оставалось одно слово
    // «Отключено» без всяких объяснений.
    m_failure = dropText(reason);
    m_dropped = true;
    refresh();
}

QString ConnectPanel::dropText(const QString &reason) {
    return reason.isEmpty() ? tr("The connection dropped") : tr("The connection dropped: %1").arg(reason);
}

QString ConnectPanel::startFailureText(const Engine::StartOutcome outcome) {
    switch (outcome) {
        case Engine::StartOutcome::NotFound:
        case Engine::StartOutcome::GroupUnavailable:
            return tr("No server to connect to");
        case Engine::StartOutcome::CoreUnavailable:
            return tr("The core is not answering");
        case Engine::StartOutcome::BuildFailed:
            return tr("Could not build the configuration");
        case Engine::StartOutcome::TunFailed:
        case Engine::StartOutcome::StrictRouteUnavailable:
            return tr("Could not bring the tunnel up");
        case Engine::StartOutcome::KillSwitchInactive:
            return tr("The kill switch is not armed");
        case Engine::StartOutcome::Busy:
            return tr("Another connection is still finishing");
        case Engine::StartOutcome::Started:
        case Engine::StartOutcome::Exiting:
        case Engine::StartOutcome::Superseded:
        case Engine::StartOutcome::ExtraCoreBlocked:
        case Engine::StartOutcome::StartFailed:
            break;
        case Engine::StartOutcome::GeoAssetsMissing:
            // Сюда попадаем, только когда файлы на месте: иначе запуск ждёт
            // загрузки и до этой строки не доходит.
            return tr("The routing data lacks what this server needs");
    }
    return tr("Could not connect");
}

void ConnectPanel::onStartFinished(const int profileId, const Engine::StartOutcome outcome,
                                   const QString &error) {
    Q_UNUSED(error)
    // Панель ждёт остановки — чужой запуск её не касается.
    if (m_pending && m_button->state() == PowerButton::State::Stopping) return;
    // Как и ответ о чужом профиле: запуск могли заказать лоток, восстановление
    // после перезапуска или внешнее управление, и его отказ к этой попытке
    // отношения не имеет.
    if (m_pendingProfileId >= 0 && profileId >= 0 && profileId != m_pendingProfileId) return;

    if (outcome == Engine::StartOutcome::Started) {
        endPending();
        refresh();
        return;
    }
    // Попытку сменила следующая — отвечать будет она. Выход из программы не
    // отказ, и показывать его уже некому.
    if (outcome == Engine::StartOutcome::Superseded || outcome == Engine::StartOutcome::Exiting) return;
    if (!m_pending) return;

    // Гео-файлы догружаются, и запуск повторится сам. Это не конец попытки, а
    // её часть: сторожевому таймеру даём ещё круг, чтобы он не объявил отказ
    // посреди загрузки. А вот когда файлы на месте и в них просто нет нужной
    // категории, качать нечего и ждать не́чего — это отказ.
    if (outcome == Engine::StartOutcome::GeoAssetsMissing &&
        (!Engine::AssetUpdates::GeoAssetsPresent() || Engine::AssetUpdates::GeoUpdateRunning()) &&
        ++m_geoRounds <= kGeoRetryRounds) {
        setStatus(tr("Downloading the routing data"), "busy");
        m_pendingGuard->start();
        return;
    }

    endPending();
    m_failure = startFailureText(outcome);
    m_dropped = false;
    refresh();
}

void ConnectPanel::onStopFinished() {
    // Остановка бывает и половиной переключения сервера: тогда панель ждёт
    // запуска, и конец остановки для неё ничего не значит.
    if (!m_pending || m_button->state() != PowerButton::State::Stopping) return;
    endPending();
    refresh();
}

void ConnectPanel::onConnectionState(const Engine::ConnectionState state) {
    switch (state) {
        case Engine::ConnectionState::Connecting:
            // Без refresh следом: он закрыл бы только что начатое ожидание.
            if (!m_pending || m_button->state() == PowerButton::State::Stopping) {
                beginPending(false, tr("Connecting"));
            }
            return;
        case Engine::ConnectionState::Stopping:
            if (!m_pending) beginPending(true, tr("Disconnecting"));
            return;
        case Engine::ConnectionState::Running:
        case Engine::ConnectionState::Idle:
            break;
    }
    // Переход завершён — его и ждали.
    if (m_pending) endPending();
    refresh();
}

void ConnectPanel::updateElapsed() {
    if (!m_connectedAt.isValid()) {
        m_elapsed->setText("00:00:00");
        return;
    }
    const qint64 secs = m_connectedAt.secsTo(QDateTime::currentDateTime());
    m_elapsed->setText(QString("%1:%2:%3")
                           .arg(secs / 3600, 2, 10, QChar('0'))
                           .arg((secs % 3600) / 60, 2, 10, QChar('0'))
                           .arg(secs % 60, 2, 10, QChar('0')));
}

void ConnectPanel::refresh() {
    const bool connected = isConnected();

    // Переход кончился — ожидание тоже. Спрашиваем движок, а не сравниваем
    // «подключено» с «отключаемся»: на переключении сервера второе ничего не
    // говорит о первом.
    if (m_pending) {
        const auto state = tunnelState();
        if (state == Engine::ConnectionState::Running || state == Engine::ConnectionState::Idle) {
            endPending();
        }
    }

    if (connected && !m_connectedAt.isValid()) {
        m_connectedAt = QDateTime::currentDateTime();
        m_ticker->start();
        // Связь поднялась заново — прошлая причина больше не о чём.
        m_failure.clear();
        m_dropped = false;
    } else if (!connected) {
        m_connectedAt = QDateTime();
        m_ticker->stop();
        m_elapsed->setText("00:00:00");
    }

    if (!m_pending) {
        m_button->setState(connected ? PowerButton::State::Connected : PowerButton::State::Off);
        if (!connected && !m_failure.isEmpty()) setStatus(m_failure, "bad");
        else setStatus(connected ? tr("Connected") : tr("Disconnected"), connected ? "ok" : "");
    }

    const Choice choice = resolveProfile();
    QString serverName;
    if (const auto profile = Configs::dataManager->profilesRepo->GetProfile(choice.id)) {
        serverName = profile->outbound->DisplayName();
        m_server->setText(serverName);
    } else {
        m_server->setText(tr("No server selected"));
    }

    // Первый refresh только запоминает состояние: запуск клиента с уже
    // поднятым туннелем — не событие.
    const int now = connected ? 1 : 0;
    if (m_lastConnected != now) {
        const bool first = m_lastConnected < 0;
        m_lastConnected = now;
        if (!first) emit connectionChanged(connected, serverName);
    }

    QString line = Configs::dataManager->settingsRepo->simple_transport == 0
                       ? tr("Full tunnel (TUN)")
                       : tr("System proxy");
    // Без этой пометки непонятно, откуда взялся сервер, если его никто не выбирал.
    if (choice.id >= 0 && choice.automatic) line += " · " + tr("chosen automatically");
    m_transport->setText(line);

    syncSpeedRow(connected);

    // Шлём на каждом обновлении, а не только при смене: конструктор панели
    // вызывает refresh() раньше, чем окно успевает подключиться к сигналу.
    // Зацикливания нет — selectProfile выходит сразу, если строка уже текущая.
    if (choice.id >= 0) emit profileResolved(choice.id);
}

void ConnectPanel::syncSpeedRow(const bool connected) {
    if (m_speedButton == nullptr) return;
    // Мерить можно только живое подключение: ядро меряет тот выход, по которому
    // идёт трафик, а на отключённом его нет.
    m_speedButton->setVisible(connected);
    m_speedButton->setEnabled(connected && !m_measuring);
    m_speedButton->setText(m_measuring ? tr("Measuring\u2026") : tr("Measure the speed"));
    if (!connected && m_speedResult != nullptr) {
        // Прошлый замер относился к прошлому подключению, и показывать его
        // рядом с другим сервером значило бы врать.
        m_speedResult->clear();
        m_speedResult->hide();
    }
}

void ConnectPanel::startSpeedTest() {
    if (m_measuring) return;
    m_measuring = true;
    syncSpeedRow(true);
    if (m_speedResult != nullptr) {
        m_speedResult->clear();
        m_speedResult->hide();
    }

    // QPointer: замер живёт в движке и переживёт панель, если окно закроют.
    const auto started = Fsnt::MeasureCurrentSpeed([self = QPointer(this)](const Fsnt::SpeedResult &result) {
        if (self.isNull()) return;
        self->m_measuring = false;
        self->syncSpeedRow(ConnectPanel::isConnected());
        if (self->m_speedResult == nullptr) return;
        QString text = result.error;
        if (text.isEmpty()) {
            QStringList parts;
            if (!result.download.isEmpty()) parts << tr("down %1").arg(result.download);
            if (!result.upload.isEmpty()) parts << tr("up %1").arg(result.upload);
            text = parts.join(QStringLiteral(" \u00b7 "));
        }
        self->m_speedResult->setText(text);
        self->m_speedResult->setVisible(!text.isEmpty());
    });

    if (!started) {
        m_measuring = false;
        syncSpeedRow(isConnected());
        if (m_speedResult != nullptr) {
            // Отказ на старте — это либо чужой замер в работе, либо туннель уже
            // лёг. Разбирать который именно незачем: ответ один — повторить.
            m_speedResult->setText(tr("Another measurement is running. Try again in a moment."));
            m_speedResult->show();
        }
    }
}
