#include "include/configs/sub/ProviderPolicy.hpp"
#include <QRegularExpression>

#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>

namespace Subscription {
    namespace {
        // Значение может прийти как "base64:<...>"; при неудаче декодирования
        // возвращаем исходную строку — подписку из-за этого не отвергаем.
        QString decodeValue(const QByteArray &raw) {
            const QString text = QString::fromUtf8(raw).trimmed();
            if (!text.startsWith("base64:", Qt::CaseInsensitive)) return text;

            const QByteArray payload = text.mid(7).toUtf8();
            // Строгий режим обязателен: по умолчанию декодер молча пропускает
            // недопустимые символы и возвращает мусор со статусом Ok.
            const auto decoded = QByteArray::fromBase64Encoding(
                payload, QByteArray::Base64Encoding | QByteArray::AbortOnBase64DecodingErrors);
            if (decoded.decodingStatus != QByteArray::Base64DecodingStatus::Ok) {
                return text.mid(7);
            }
            return QString::fromUtf8(decoded.decoded);
        }

        void putOpt(QJsonObject &o, const char *key, const std::optional<bool> &v) {
            if (v.has_value()) o[key] = v.value();   // отсутствие = ключа нет
        }

        std::optional<bool> getOpt(const QJsonObject &o, const char *key) {
            if (!o.contains(key)) return std::nullopt;
            return o.value(key).toBool();
        }

        std::optional<bool> toBool(const QString &value) {
            const QString v = value.trimmed().toLower();
            if (v == "true" || v == "1" || v == "yes" || v == "on") return true;
            if (v == "false" || v == "0" || v == "no" || v == "off") return false;
            return std::nullopt;
        }
    }

    bool ProviderPolicy::isEmpty() const {
        return title.isEmpty() && announce.isEmpty() && supportUrl.isEmpty()
            && webPageUrl.isEmpty() && providerId.isEmpty()
            && refillDate == 0 && updateIntervalHours == 0
            && !tunEnable && !alwaysHwid && !autoUpdate && !dnsFromJson
            && !hideSettings && !hideUrl && !pin && !collapse && !pingOnOpen
            && subDomain.isEmpty() && subMirrors.isEmpty()
            && perAppProxyList.isEmpty() && perAppBypassList.isEmpty() && unknown.isEmpty();
    }

    namespace {
        // Значение-пустышка вместо списка: провайдер, у которого списка нет,
        // шлёт «0» или «false», а не пустой заголовок. Сверяем строку целиком,
        // а не по началу: иначе отсеялись бы 0ad.exe и offline-game.exe.
        bool isEmptyAppMarker(const QString &value) {
            static const QSet<QString> markers = {
                QStringLiteral("0"),    QStringLiteral("-"),    QStringLiteral("false"),
                QStringLiteral("off"),  QStringLiteral("none"), QStringLiteral("null"),
            };
            return markers.contains(value.trimmed().toLower());
        }
    } // namespace

    AppEntries ParseAppEntries(const QString &raw) {
        QString text = raw.trimmed();
        if (text.isEmpty()) return {};
        // До разбора base64: «none» — это валидный base64, и после разбора от
        // маркера осталась бы бинарная каша, которую уже не опознать.
        if (isEmptyAppMarker(text)) return {};

        // Иногда список приезжает целиком в base64 — заголовки не любят запятых
        // и кириллицы, и провайдеры перестраховываются.
        if (!text.contains(',') && !text.contains(';') && !text.contains('\n') && !text.contains('.')) {
            const auto decoded = QByteArray::fromBase64(text.toUtf8(), QByteArray::AbortOnBase64DecodingErrors);
            if (!decoded.isEmpty()) text = QString::fromUtf8(decoded).trimmed();
        }

        QStringList pieces;
        // Бывает и JSON-массив: ["qbittorrent.exe", "utorrent.exe"].
        if (text.startsWith('[')) {
            const auto doc = QJsonDocument::fromJson(text.toUtf8());
            if (doc.isArray()) {
                for (const auto &value : doc.array()) pieces << value.toString();
            }
        }
        if (pieces.isEmpty()) pieces = text.split(QRegularExpression("[,;\r\n]"), Qt::SkipEmptyParts);

        AppEntries out;
        for (QString piece : pieces) {
            piece = piece.trimmed();
            // Префиксы из наших же правил маршрутизации — и провайдер мог
            // списать строку прямо из окна настроек, и мы сами так пишем.
            bool isPath = false;
            if (piece.startsWith("processPath:", Qt::CaseInsensitive)) {
                piece = piece.mid(12).trimmed();
                isPath = true;
            } else if (piece.startsWith("processName:", Qt::CaseInsensitive)) {
                piece = piece.mid(12).trimmed();
            }
            if (piece.isEmpty() || isEmptyAppMarker(piece)) continue;
            auto &target = isPath ? out.paths : out.names;
            if (!target.contains(piece, Qt::CaseInsensitive)) target << piece;
        }
        return out;
    }

    QStringList ParseAppList(const QString &raw) {
        return ParseAppEntries(raw).names;
    }

    ProviderPolicy ParseProviderPolicy(const QList<QPair<QByteArray, QByteArray>> &headers) {
        // Заголовки, которые шлёт любой HTTP-сервер: в unknown им не место.
        static const QSet<QString> ignored = {
            "server", "date", "content-type", "content-length", "content-encoding",
            "set-cookie", "expires", "cache-control", "pragma", "etag", "vary",
            "connection", "transfer-encoding", "accept-ranges", "age", "location",
            "cross-origin-opener-policy", "cross-origin-resource-policy",
            "referrer-policy", "access-control-allow-origin", "content-disposition",
            "strict-transport-security", "x-content-type-options", "x-frame-options",
            "subscription-userinfo", // читается отдельно, в group->info
        };

        ProviderPolicy p;
        for (const auto &[nameRaw, valueRaw] : headers) {
            const QString name = QString::fromUtf8(nameRaw).trimmed().toLower();
            const QString value = decodeValue(valueRaw);

            if (name == "profile-title")                        { p.title = value; continue; }
            if (name == "announce")                             { p.announce = value; continue; }
            if (name == "support-url")                          { p.supportUrl = value; continue; }
            if (name == "profile-web-page-url")                 { p.webPageUrl = value; continue; }
            if (name == "providerid")                           { p.providerId = value; continue; }
            if (name == "x-fsnt-sub-domain")                    { p.subDomain = value; continue; }
            if (name == "x-fsnt-sub-mirrors")                   { p.subMirrors = value; continue; }
            if (name == "per-app-proxy-list")                   { p.perAppProxyList = value; continue; }
            if (name == "per-app-bypass-list")                  { p.perAppBypassList = value; continue; }

            if (name == "profile-update-interval") {
                bool ok = false;
                const int hours = value.toInt(&ok);
                if (ok && hours > 0) p.updateIntervalHours = hours;
                continue;
            }
            if (name == "subscription-refill-date") {
                bool ok = false;
                const qint64 ts = value.toLongLong(&ok);
                if (ok && ts > 0) p.refillDate = ts;
                continue;
            }

            if (name == "tun-enable")                          { p.tunEnable = toBool(value); continue; }
            if (name == "subscription-always-hwid-enable")     { p.alwaysHwid = toBool(value); continue; }
            if (name == "subscription-auto-update-enable")     { p.autoUpdate = toBool(value); continue; }
            if (name == "dns-from-json-enable")                { p.dnsFromJson = toBool(value); continue; }
            if (name == "hide-settings")                       { p.hideSettings = toBool(value); continue; }
            if (name == "hide-url")                            { p.hideUrl = toBool(value); continue; }
            if (name == "subscription-pin")                    { p.pin = toBool(value); continue; }
            if (name == "subscriptions-collapse")              { p.collapse = toBool(value); continue; }
            if (name == "subscription-ping-onopen-enabled")    { p.pingOnOpen = toBool(value); continue; }

            if (ignored.contains(name)) continue;
            p.unknown[name] = value;
        }
        return p;
    }

    QString SerializeProviderPolicy(const ProviderPolicy &policy) {
        QJsonObject o;
        o["schema"] = policy.schema;
        if (!policy.title.isEmpty())           o["title"] = policy.title;
        if (!policy.announce.isEmpty())        o["announce"] = policy.announce;
        if (!policy.supportUrl.isEmpty())      o["supportUrl"] = policy.supportUrl;
        if (!policy.webPageUrl.isEmpty())      o["webPageUrl"] = policy.webPageUrl;
        if (!policy.providerId.isEmpty())      o["providerId"] = policy.providerId;
        if (policy.refillDate != 0)            o["refillDate"] = policy.refillDate;
        if (policy.updateIntervalHours != 0)   o["updateIntervalHours"] = policy.updateIntervalHours;
        if (!policy.subDomain.isEmpty())       o["subDomain"] = policy.subDomain;
        if (!policy.subMirrors.isEmpty())      o["subMirrors"] = policy.subMirrors;
        if (!policy.perAppProxyList.isEmpty()) o["perAppProxyList"] = policy.perAppProxyList;
        if (!policy.perAppBypassList.isEmpty()) o["perAppBypassList"] = policy.perAppBypassList;

        putOpt(o, "tunEnable", policy.tunEnable);
        putOpt(o, "alwaysHwid", policy.alwaysHwid);
        putOpt(o, "autoUpdate", policy.autoUpdate);
        putOpt(o, "dnsFromJson", policy.dnsFromJson);
        putOpt(o, "hideSettings", policy.hideSettings);
        putOpt(o, "hideUrl", policy.hideUrl);
        putOpt(o, "pin", policy.pin);
        putOpt(o, "collapse", policy.collapse);
        putOpt(o, "pingOnOpen", policy.pingOnOpen);

        if (!policy.unknown.isEmpty()) o["unknown"] = policy.unknown;

        return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
    }

    ProviderPolicy DeserializeProviderPolicy(const QString &json) {
        ProviderPolicy p;
        if (json.trimmed().isEmpty()) return p;

        const auto doc = QJsonDocument::fromJson(json.toUtf8());
        if (!doc.isObject()) return p;   // битая строка -> пустая политика, ограничений нет
        const auto o = doc.object();

        p.schema              = o.value("schema").toInt(1);
        p.title               = o.value("title").toString();
        p.announce            = o.value("announce").toString();
        p.supportUrl          = o.value("supportUrl").toString();
        p.webPageUrl          = o.value("webPageUrl").toString();
        p.providerId          = o.value("providerId").toString();
        p.refillDate          = o.value("refillDate").toVariant().toLongLong();
        p.updateIntervalHours = o.value("updateIntervalHours").toInt(0);
        p.subDomain           = o.value("subDomain").toString();
        p.subMirrors          = o.value("subMirrors").toString();
        p.perAppProxyList     = o.value("perAppProxyList").toString();
        p.perAppBypassList    = o.value("perAppBypassList").toString();

        p.tunEnable    = getOpt(o, "tunEnable");
        p.alwaysHwid   = getOpt(o, "alwaysHwid");
        p.autoUpdate   = getOpt(o, "autoUpdate");
        p.dnsFromJson  = getOpt(o, "dnsFromJson");
        p.hideSettings = getOpt(o, "hideSettings");
        p.hideUrl      = getOpt(o, "hideUrl");
        p.pin          = getOpt(o, "pin");
        p.collapse     = getOpt(o, "collapse");
        p.pingOnOpen   = getOpt(o, "pingOnOpen");

        p.unknown = o.value("unknown").toObject();
        return p;
    }

    namespace {
        ProviderPolicy g_active;
        int g_activeGid = -1;
        std::function<ProviderPolicy(int)> g_storedLookup;

        // Ограничение действует, только если панель прислала его как true.
        bool on(const std::optional<bool> &flag) { return flag.has_value() && flag.value(); }
    }

    const ProviderPolicy &ActiveProviderPolicy() { return g_active; }
    int ActiveProviderPolicyGroup() { return g_activeGid; }

    void SetActiveProviderPolicy(const ProviderPolicy &policy, int gid) {
        g_active = policy;
        g_activeGid = gid;
    }

    void ClearActiveProviderPolicy() {
        g_active = ProviderPolicy{};
        g_activeGid = -1;
    }

    bool PolicyHidesSettings()  { return on(g_active.hideSettings); }
    bool PolicyHidesUrl()       { return on(g_active.hideUrl); }

    // Закрепление относится только к своей группе: чужие подписки удалять можно.
    bool PolicyBlocksDeletion(int gid) {
        return gid >= 0 && gid == g_activeGid && on(g_active.pin);
    }

    void SetStoredPolicyLookup(std::function<ProviderPolicy(int)> lookup) {
        g_storedLookup = std::move(lookup);
    }

    namespace {
        // Политика группы: сохранённая, если читать её есть чем, иначе активная.
        // Без чтения из базы (headless, тесты) поведение прежнее.
        ProviderPolicy policyOfGroup(int gid) {
            if (g_storedLookup) return g_storedLookup(gid);
            return gid == g_activeGid ? g_active : ProviderPolicy{};
        }
    } // namespace

    bool PolicyHidesConfig(int gid) {
        if (gid < 0) return false;
        const auto policy = policyOfGroup(gid);
        return on(policy.hideSettings) || on(policy.hideUrl);
    }

    bool PolicyHidesUrlOf(int gid) {
        if (gid < 0) return false;
        return on(policyOfGroup(gid).hideUrl);
    }
}
