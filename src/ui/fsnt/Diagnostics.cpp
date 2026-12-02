#include "include/ui/fsnt/Diagnostics.hpp"

#include <QApplication>
#include <QDateTime>
#include <QFile>
#include <QLocale>
#include <QEventLoop>
#include <QNetworkInterface>
#include <QSettings>
#include <QTimer>

#include <memory>

#include "include/database/GroupsRepo.h"
#include "include/global/Configs.hpp"
#include "include/global/HTTPRequestHelper.hpp"
#include "include/global/Utils.hpp"
#include "include/global/DnsAutoSelect.hpp"
#include "include/database/ProfilesRepo.h"
#include "include/global/DirectDnsProbe.hpp"
#include <QHostAddress>
#include "include/engine/EngineHost.h"
#include "include/engine/connection/ConnectionManager.h"
#include "include/ui/fsnt/Transport.hpp"
#include "include/ui/mainwindow.h"

#ifdef Q_OS_WIN
#include "include/sys/TunDiagnostics.h"
#include "include/sys/windows/guihelper.h"
#include "include/ui/fsnt/FsntControls.h"
#endif

namespace {
    using Fsnt::CheckResult;

    CheckResult diagOk() { return {}; }

    CheckResult diagSkipped(const QString &why) {
        return {CheckResult::Skipped, why, {}, {}};
    }

    CheckResult diagFailed(const QString &detail, const QString &fixLabel = {},
                       std::function<void(const CheckResult::FixDone &)> fix = {}) {
        return {CheckResult::Failed, detail, fixLabel, std::move(fix)};
    }

    CheckResult diagWarn(const QString &detail, const QString &fixLabel = {},
                     std::function<void(const CheckResult::FixDone &)> fix = {}) {
        return {CheckResult::Warning, detail, fixLabel, std::move(fix)};
    }

    bool diagTunnelRunning() {
        const auto &s = Configs::dataManager->settingsRepo;
        return s->core_running && s->started_id >= 0;
    }

    // Страница без содержимого: нужен сам факт ответа и заголовок Date.
    const auto kDiagProbeUrl = QStringLiteral("http://www.msftconnecttest.com/connecttest.txt");

    QString diagHeaderValue(const Configs_network::HTTPResponse &response, const QByteArray &name) {
        for (const auto &[key, value] : response.header) {
            if (key.compare(name, Qt::CaseInsensitive) == 0) return QString::fromLatin1(value);
        }
        return {};
    }

    // Сколько ждём конца перезапуска, прежде чем отпустить кнопку всё равно.
    // Та же мера, что у панели подключения: дольше ядро всё равно не
    // поднимается, а без страховки не пришедший сигнал оставил бы кнопку в
    // «Working…» навсегда.
    constexpr int kDiagRestartTimeoutMs = 25000;

    // Отказ приходил молча: ApplyTransportMode возвращает false, возврат
    // выбрасывали, и починка докладывала об удаче — строка оставалась красной,
    // а кнопка выглядела мёртвой. Журнала человек в простом окне не видит,
    // отвечать надо здесь же.
    void diagReportTransportRefused() {
        MessageBoxWarning(QObject::tr("Connection mode"),
                          QObject::tr("The mode was not applied. The full tunnel needs "
                                      "administrator rights to create its network adapter, and "
                                      "without them traffic keeps going outside the tunnel."));
    }

    // Перестановка режимов транспорта с ожиданием настоящего конца перезапуска.
    //
    // ApplyTransportMode переставляет флаги синхронно, а профиль поднимается
    // заново уже после её возврата. Доложить о починке сразу означало бы
    // запустить проверки посреди перезапуска ядра: человек нажимал кнопку и
    // тут же получал свежий красный диагноз «ядро не запущено».
#ifdef Q_OS_WIN
    // Снятие чужих адаптеров необратимо и трогает не наше имущество, поэтому
    // спрашиваем, и спрашиваем с числом: человек должен видеть, сколько штук
    // исчезнет. Вернуть их может только переустановка того клиента.
    void diagRemoveLeftovers(const QStringList &ids, const CheckResult::FixDone &done) {
        const bool agreed = Fsnt::Confirm(
            GetMessageBoxParent(), QObject::tr("Remove the leftovers?"),
            QObject::tr("This removes %1 tunnel adapters that another VPN client left behind. They are not working now, so nothing "
                        "else changes. Restart Windows afterwards and start the tunnel again.")
                .arg(ids.size()),
            QObject::tr("Remove"));
        if (!agreed) {
            done();
            return;
        }

        const auto result = Sys::WinTunDiag::RemoveDevices(ids);
        if (result == Sys::WinTunDiag::RemovalResult::Done) {
            MessageBoxInfo(QObject::tr("Leftovers of other VPN clients"),
                           QObject::tr("Done. Restart Windows and start the tunnel again."));
        } else {
            MessageBoxWarning(QObject::tr("Leftovers of other VPN clients"), Sys::WinTunDiag::RemovalText(result));
        }
        done();
    }
#endif

    void diagApplyTransport(const CheckResult::FixDone &done) {
        auto *engine = Engine::host();
        auto *connection = engine == nullptr ? nullptr : engine->connection();

        // Читаем до перестановки: setTun и setSystemProxy смотрят на это же
        // значение и без запущенного профиля только меняют флаги. Ждать
        // сигнала в этом случае — четверть минуты «Working…» впустую.
        const bool expectRestart =
            connection != nullptr && Configs::dataManager->settingsRepo->started_id >= 0;
        if (!expectRestart) {
            if (!Fsnt::ApplyTransportMode()) diagReportTransportRefused();
            done();
            return;
        }

        // done по контракту вызывается ровно один раз, а дёрнуть его могут и
        // сигнал, и сторожевой таймер, и сама ApplyTransportMode: запуск умеет
        // ответить отказом синхронно, ещё до её возврата.
        const auto settled = std::make_shared<bool>(false);
        const auto link = std::make_shared<QMetaObject::Connection>();
        auto *guard = new QTimer(connection);
        guard->setSingleShot(true);

        const auto settle = [done, settled, link, guard] {
            if (*settled) return;
            *settled = true;
            // Подписка одноразовая: иначе каждая починка оставляла бы на
            // движке ещё одного слушателя до конца работы программы.
            QObject::disconnect(*link);
            guard->stop();
            guard->deleteLater();
            done();
        };

        // Контекстом берём сам таймер: он уйдёт вместе с починкой и унесёт
        // подписку, даже если settle до неё не доберётся.
        *link = QObject::connect(
            connection, &Engine::ConnectionManager::startFinished, guard,
            [settle](quint64, int, const Engine::StartOutcome outcome, const QString &) {
                // Попытку сменила следующая — конец будет у неё. Переход в
                // туннель сперва гасит системный прокси, и первый перезапуск
                // здесь штатно отменяется вторым.
                if (outcome == Engine::StartOutcome::Superseded) return;
                settle();
            });
        QObject::connect(guard, &QTimer::timeout, guard, settle);
        guard->start(kDiagRestartTimeoutMs);

        if (!Fsnt::ApplyTransportMode()) {
            diagReportTransportRefused();
            settle();
        }
    }
}

namespace Fsnt {
    QList<Check> BuildChecks() {
        QList<Check> checks;
        const auto &settings = Configs::dataManager->settingsRepo;

        checks << Check{
            QObject::tr("Core files"), [] {
                auto *mw = GetMainWindow();
                if (mw == nullptr) return diagOk();
                if (mw->EnsureCorePresent(false)) return diagOk();
                // Самый частый виновник — антивирус: ядро для него выглядит
                // подозрительно, и он уносит файл в карантин молча.
                // Кнопка не качает: EnsureCorePresent(true) открывает окно с
                // путём к пропавшему файлу и ссылкой на страницу загрузки.
                // Подпись «Download again» обещала загрузку, и закрытое окно
                // с красной строкой выглядело как сорвавшееся скачивание.
                return diagFailed(QObject::tr("The core executable is missing. Antivirus software "
                                          "often quarantines it without asking."),
                              QObject::tr("How to fix this"), [](const auto &done) {
                                  if (auto *m = GetMainWindow(); m != nullptr) {
                                      m->EnsureCorePresent(true);
                                  }
                                  done();
                              });
            }};

        checks << Check{
            QObject::tr("Direct DNS"), [] {
                const auto &s = Configs::dataManager->settingsRepo;
                if (s->use_dns_object) return diagSkipped(QObject::tr("Set by hand in the DNS object."));

                const auto address = (s->direct_dns_auto && !s->direct_dns_effective.isEmpty())
                                         ? s->direct_dns_effective
                                         : s->direct_dns;

                // По имени сервера, к которому подключаемся, а не по
                // постороннему: отвечающий на чужое имя резолвер может не знать
                // нужного, и тогда зелёная строка здесь — неправда.
                QString serverName;
                // Запущенный профиль, а если не запущен — тот, что запомнили:
                // спрашивать надо про имя, к которому человек подключается.
                const int probeProfile = s->started_id >= 0 ? s->started_id : s->remember_id;
                if (const auto ent = Configs::dataManager->profilesRepo->GetProfile(probeProfile);
                    ent != nullptr && ent->outbound != nullptr) {
                    const auto addr = ent->outbound->GetAddress().trimmed();
                    if (!addr.isEmpty() && QHostAddress(addr).isNull()) serverName = addr;
                }

                // This check already runs on a worker thread.
                const auto round = Configs::ProbeDirectDns({address}, 3000, serverName);
                const auto &results = round.results;
                if (!round.error.isEmpty()) {
                    return diagFailed(Configs::DirectDnsFailureText(Configs::DirectDnsFailure::ProbeUnavailable));
                }

                if (!results.isEmpty() && results.first().ok) return diagOk();

                const auto why = results.isEmpty() ? QObject::tr("no answer") : results.first().error;
                // Это причина, а не следствие: пока имя сервера не разрешается,
                // подключаться некуда, и всё остальное ниже будет красным зря.
                return diagFailed(
                    QObject::tr("The direct DNS check for %1 failed (%2). Try another DNS or check the network connection.")
                        .arg(address, why),
                    QObject::tr("Find a working one"), [serverName](const auto &done) {
                        auto *select = new Configs::DnsAutoSelect(GetMainWindow());
                        QObject::connect(select, &Configs::DnsAutoSelect::Selected, select,
                                         [select, done](const QString &found, bool,
                                                        const QMap<QString, QStringList> &,
                                                        Configs::DirectDnsFailure failure) {
                                             select->deleteLater();
                                             auto &st = Configs::dataManager->settingsRepo;
                                             if (found.isEmpty()) {
                                                 // Молчать тут нельзя: человек
                                                 // нажал кнопку и ждёт ответа, а
                                                 // журнал он не видит.
                                                 MessageBoxWarning(
                                                     QObject::tr("Direct DNS"),
                                                     Configs::DirectDnsFailureText(failure));
                                             } else {
                                                 // В сам адрес, а не в подобранный на сессию: с
                                                 // выключенным автопереключением подобранный не
                                                 // читает никто, и кнопка выглядела мёртвой —
                                                 // круг отрабатывал, в настройках оставался
                                                 // прежний адрес, и проверка краснела снова.
                                                 st->direct_dns = found;
                                                 // Как и выбор руками в настройках: подбор прошлой
                                                 // сессии относится уже не к этому адресу.
                                                 st->direct_dns_effective.clear();
                                                 st->Save();
                                                 MW_show_log(QObject::tr("Direct DNS switched to %1").arg(found));
                                                 // Журнала человек в простом окне не видит, а
                                                 // ответа на своё нажатие ждёт здесь же.
                                                 MessageBoxInfo(QObject::tr("Direct DNS"),
                                                                QObject::tr("Direct DNS switched to %1.")
                                                                    .arg(found));
                                             }
                                             done();
                                         });
                        select->Start(Configs::dataManager->settingsRepo->direct_dns, 2500, serverName);
                    });
            }};

        checks << Check{
            QObject::tr("Subscription"), [] {
                const auto group = Configs::dataManager->groupsRepo->CurrentGroup();
                if (group && !group->Profiles().isEmpty()) return diagOk();
                return diagFailed(QObject::tr("No servers in the current subscription. Add the link "
                                          "your provider gave you, or refresh the subscription."));
            }};

#ifdef Q_OS_WIN
        checks << Check{
            QObject::tr("Administrator rights"), [] {
                if (Configs::dataManager->settingsRepo->simple_transport != 0) {
                    return diagSkipped(QObject::tr("Only needed for the full tunnel."));
                }
                if (Windows_IsInAdmin()) return diagOk();
                return diagFailed(QObject::tr("The full tunnel needs administrator rights to create "
                                          "its network adapter. Restart the client as "
                                          "administrator."));
            }};
#endif

        checks << Check{
            QObject::tr("Conflicting programs"), [] {
                auto *mw = GetMainWindow();
                if (mw == nullptr) return diagOk();
                const auto found = mw->CheckConflictingProcesses();
                if (found.isEmpty()) return diagOk();
                // Предупреждение, а не ошибка: часть из них уживается мирно, и
                // объявлять поломку по одному лишь факту запуска нельзя.
                return diagWarn(QObject::tr("Running: %1. Other VPN clients and traffic filters "
                                        "intercept packets before they reach the tunnel.")
                                .arg(found.join(", ")));
            }};

        checks << Check{
            QObject::tr("Connection"), [] {
                if (!Configs::dataManager->settingsRepo->core_running) {
                    return diagFailed(QObject::tr("The core is not running. Press the power button."));
                }
                if (Configs::dataManager->settingsRepo->started_id < 0) {
                    return diagFailed(QObject::tr("Not connected. Press the power button."));
                }
                return diagOk();
            }};

        checks << Check{
            QObject::tr("Connection mode"), [] {
                const auto &s = Configs::dataManager->settingsRepo;
                if (!diagTunnelRunning()) return diagSkipped(QObject::tr("Connect first."));

                if (s->simple_transport == 0) {
                    if (s->spmode_vpn) return diagOk();
                    return diagFailed(QObject::tr("Full tunnel is selected, but the tunnel mode is "
                                              "not active."),
                                  QObject::tr("Apply"), [](const auto &done) { diagApplyTransport(done); });
                }
#ifdef Q_OS_WIN
                // Здесь уже ловили настоящую поломку: адрес прокси в реестре
                // был, а флаг остался нулевым, и трафик шёл мимо VPN.
                const QSettings ie(
                    QStringLiteral(
                        "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Internet Settings"),
                    QSettings::NativeFormat);
                if (ie.value(QStringLiteral("ProxyEnable"), 0).toInt() == 0) {
                    return diagFailed(QObject::tr("System proxy is selected, but Windows has it "
                                              "switched off, so traffic bypasses the VPN."),
                                  QObject::tr("Turn on"), [](const auto &done) { diagApplyTransport(done); });
                }
#endif
                if (s->spmode_system_proxy) return diagOk();
                return diagFailed(QObject::tr("System proxy is selected, but it is not active."),
                              QObject::tr("Apply"), [](const auto &done) { diagApplyTransport(done); });
            }};

#ifdef Q_OS_WIN
        // Перед проверкой самого адаптера: если чужие остатки и правда мешают,
        // то отсутствие нашего адаптера — их следствие, а не отдельная беда.
        checks << Check{
            QObject::tr("Leftovers of other VPN clients"), [] {
                const auto leftovers = Sys::WinTunDiag::ForeignTunnelLeftovers();
                if (leftovers.isEmpty()) return diagOk();

                QStringList names;
                QStringList ids;
                for (const auto &device : leftovers) {
                    names << (device.description.isEmpty() ? device.instanceId : device.description);
                    ids << device.instanceId;
                }
                // Текст берём тот же, что печатает отказ запуска: одна строка на
                // две витрины, и человек читает в окне ровно то, что в журнале.
                return diagWarn(Sys::WinTunDiag::HeadlineFor(Sys::WinTunDiag::Verdict::ForeignTunnelLeftover,
                                                             QString::number(names.size()),
                                                             names.join(QStringLiteral(", "))),
                                QObject::tr("Remove"),
                                [ids](const CheckResult::FixDone &done) { diagRemoveLeftovers(ids, done); });
            }};
#endif

        checks << Check{
            QObject::tr("Tunnel adapter"), [] {
                const auto &s = Configs::dataManager->settingsRepo;
                if (s->simple_transport != 0) return diagSkipped(QObject::tr("Not used in proxy mode."));
                if (!diagTunnelRunning()) return diagSkipped(QObject::tr("Connect first."));

                // По имени искать нельзя: genTunName() отдаёт "throne-tun" только
                // в Windows и Linux, а macOS имя не принимает вовсе и называет
                // интерфейс utunN. Адрес туннеля один и тот же везде — это и
                // единственный признак, работающий на всех системах.
                const auto tunAddress = s->vpn_tun_ipv4_cidr.section('/', 0, 0).trimmed();
                for (const auto &iface : QNetworkInterface::allInterfaces()) {
                    if (!iface.flags().testFlag(QNetworkInterface::IsUp)) continue;
                    if (iface.humanReadableName().contains(QStringLiteral("throne"),
                                                           Qt::CaseInsensitive)) {
                        return diagOk();
                    }
                    if (tunAddress.isEmpty()) continue;
                    for (const auto &entry : iface.addressEntries()) {
                        if (entry.ip().toString() == tunAddress) return diagOk();
                    }
                }
                return diagFailed(QObject::tr("The tunnel adapter was not created. Usually this is "
                                          "missing administrator rights or an antivirus blocking "
                                          "the driver."));
            }};

        checks << Check{
            QObject::tr("Traffic through the tunnel"), [] {
                if (!diagTunnelRunning()) return diagSkipped(QObject::tr("Connect first."));
                // Мимо своего локального прокси: запрос должен пройти тем же
                // путём, что и трафик обычной программы, иначе проверка мерит
                // не тот участок и на сломанном туннеле показывает «всё хорошо».
                const auto response = Configs_network::NetworkRequestHelper::HttpGet(kDiagProbeUrl);
                if (response.error.isEmpty()) return diagOk();

                return diagFailed(QObject::tr("The tunnel is up, but nothing passes through it: %1")
                                  .arg(response.error));
            }};

        checks << Check{
            QObject::tr("System clock"), [] {
                const auto response = Configs_network::NetworkRequestHelper::HttpGet(kDiagProbeUrl);
                const QString date = diagHeaderValue(response, "Date");
                if (date.isEmpty()) return diagSkipped(QObject::tr("No answer to compare against."));

                const auto server = QLocale::c().toDateTime(
                    date.left(date.size() - 4), QStringLiteral("ddd, dd MMM yyyy HH:mm:ss"));
                if (!server.isValid()) return diagSkipped(QObject::tr("Could not read server time."));

                const auto serverUtc = QDateTime(server.date(), server.time(), Qt::UTC);
                const qint64 skew = qAbs(serverUtc.secsTo(QDateTime::currentDateTimeUtc()));
                if (skew < 120) return diagOk();
                // Сбитые часы ломают проверку сертификатов, и соединение
                // рвётся на рукопожатии без единого внятного сообщения.
                return diagFailed(QObject::tr("The clock is off by %1 minutes. Certificate checks "
                                          "fail and connections break during the handshake. "
                                          "Turn on automatic time in Windows settings.")
                                  .arg(skew / 60));
            }};

        Q_UNUSED(settings)
        return checks;
    }
} // namespace Fsnt
