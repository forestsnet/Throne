#pragma once

#include <functional>

#include <optional>

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QPair>
#include <QString>

namespace Subscription {
    // Настройки, присланные панелью в HTTP-заголовках ответа подписки.
    // Трёхзначность обязательна: отсутствие заголовка не равно false.
    struct ProviderPolicy {
        int schema = 1;

        // Информационные
        QString title;                    // profile-title
        QString announce;                 // announce
        QString supportUrl;               // support-url
        QString webPageUrl;               // profile-web-page-url
        QString providerId;               // providerid
        qint64  refillDate = 0;           // subscription-refill-date
        int     updateIntervalHours = 0;  // profile-update-interval, 0 = не прислан

        // Управляющие
        std::optional<bool> tunEnable;    // tun-enable
        std::optional<bool> alwaysHwid;   // subscription-always-hwid-enable
        std::optional<bool> autoUpdate;   // subscription-auto-update-enable
        std::optional<bool> dnsFromJson;  // dns-from-json-enable
        std::optional<bool> hideSettings; // hide-settings
        std::optional<bool> hideUrl;      // hide-url
        std::optional<bool> pin;          // subscription-pin
        std::optional<bool> collapse;     // subscriptions-collapse
        std::optional<bool> pingOnOpen;   // subscription-ping-onopen-enabled

        // Адрес самой подписки. subDomain переносит её на новый домен, subMirrors
        // хранит запасные на случай, когда текущий перестал отвечать. Разбор и
        // проверки — в SubscriptionHost.hpp: здесь лежит присланное как есть.
        QString subDomain;                // x-fsnt-sub-domain
        QString subMirrors;               // x-fsnt-sub-mirrors

        // Списки приложений от провайдера. per-app-proxy-list — что вести через
        // туннель, per-app-bypass-list — что пускать мимо: провайдеры так
        // отсекают торренты, которые им запрещено пропускать.
        QString perAppProxyList;          // per-app-proxy-list
        QString perAppBypassList;         // per-app-bypass-list
        QJsonObject unknown;              // нераспознанные заголовки, чтобы не терять

        bool isEmpty() const;
    };

    ProviderPolicy ParseProviderPolicy(const QList<QPair<QByteArray, QByteArray>> &headers);

    // Приложения списка, разложенные по тому, чем их опознавать. Имя процесса
    // коротко и переносимо, но одноимённых svchost.exe в системе десяток, а
    // переносная сборка зовётся как угодно. Путь однозначен, но привязан к
    // месту установки. Поэтому храним и то и другое, а правило ядра на них
    // нужно отдельное: внутри одного правила поля складываются по «и».
    struct AppEntries {
        QStringList names;
        QStringList paths;

        [[nodiscard]] bool isEmpty() const { return names.isEmpty() && paths.isEmpty(); }
    };

    // Разбирает список приложений. Провайдеры и наш же диалог пишут их как
    // придётся: через запятую, точку с запятой или по строкам, с префиксом
    // processName: или processPath: и иногда целиком в base64 — принимаем всё.
    // Запись без префикса считается именем процесса: так писали до появления
    // путей, и ломать уже сохранённые списки незачем.
    AppEntries ParseAppEntries(const QString &raw);

    // То же, но только имена: для мест, которым пути не нужны.
    QStringList ParseAppList(const QString &raw);
    QString        SerializeProviderPolicy(const ProviderPolicy &policy);
    ProviderPolicy DeserializeProviderPolicy(const QString &json);

    // Политика группы, которой принадлежит запущенный профиль.
    // Пустая, если профиль не запущен: остановка профиля снимает все ограничения.
    const ProviderPolicy &ActiveProviderPolicy();
    // Группа, чья политика сейчас активна; -1 если активной политики нет.
    int ActiveProviderPolicyGroup();
    void SetActiveProviderPolicy(const ProviderPolicy &policy, int gid);
    void ClearActiveProviderPolicy();

    // Запросы ограничений. Общее правило: отсутствие заголовка — ограничение снято,
    // поэтому остановка профиля всегда возвращает пользователю полный интерфейс.
    bool PolicyHidesSettings();
    bool PolicyHidesUrl();
    bool PolicyBlocksDeletion(int gid);

    // Политика группы, как её прислал провайдер, независимо от того, запущен ли
    // её профиль. Этот слой базы не знает, поэтому чтение приходит снаружи:
    // ставится один раз при открытии базы. Без него остаётся только активная.
    void SetStoredPolicyLookup(std::function<ProviderPolicy(int)> lookup);

    // Закрывает просмотр, выгрузку и копирование конфигурации серверов группы.
    // Ссылка vless:// несёт ровно те же учётные данные, что и скрытый URL
    // подписки, поэтому hide-url закрывает и её, а hide-settings — конфиг,
    // которым провайдер управляет сам. Действует только на свою группу: чужие
    // подписки остаются открыты.
    //
    // Единственное ограничение, которое НЕ снимается остановкой профиля.
    // Настройки и маршрутизация отпираются ею намеренно: запирать человека в
    // его собственном клиенте нельзя. С учётными данными наоборот — замок,
    // который снимается нажатием «отключить», не замок вовсе, а UUID, ключ
    // Reality и адрес узла после этого просто лежат в редакторе профиля.
    bool PolicyHidesConfig(int gid);

    // То же для ссылки подписки: она несёт те же учётные данные.
    bool PolicyHidesUrlOf(int gid);
}
