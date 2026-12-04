#include "include/configs/sub/FullConfigShape.hpp"

#include <QJsonArray>
#include <QSet>

namespace Subscription {
    namespace {
        // Тег, на который этот исходящий дозванивается, если дозванивается.
        QString dialerProxyOf(const QJsonObject &outbound) {
            const auto stream = outbound.value(QStringLiteral("streamSettings")).toObject();
            for (const auto *leg : {"sockopt", "downloadSettings"}) {
                const auto section = stream.value(QLatin1String(leg)).toObject();
                // У downloadSettings свой sockopt уровнем глубже.
                const auto sockopt = section.contains(QStringLiteral("sockopt"))
                                         ? section.value(QStringLiteral("sockopt")).toObject()
                                         : section;
                const auto tag = sockopt.value(QStringLiteral("dialerProxy")).toString().trimmed();
                if (!tag.isEmpty()) return tag;
            }
            return {};
        }

        // Ссылается ли один исходящий на другой из этого же набора. Требуем
        // именно существующий тег: ссылка в никуда — сломанный список, а не
        // конфиг, и запускать его целиком незачем.
        bool hasLinkedOutbounds(const QJsonArray &outbounds) {
            QSet<QString> tags;
            for (const auto &item : outbounds) {
                const auto tag = item.toObject().value(QStringLiteral("tag")).toString().trimmed();
                if (!tag.isEmpty()) tags.insert(tag);
            }
            for (const auto &item : outbounds) {
                const auto target = dialerProxyOf(item.toObject());
                if (!target.isEmpty() && tags.contains(target)) return true;
            }
            return false;
        }

        bool hasItems(const QJsonValue &value) {
            if (value.isArray()) return !value.toArray().isEmpty();
            if (value.isObject()) return !value.toObject().isEmpty();
            return false;
        }
    } // namespace

    bool LooksLikeXrayFullConfig(const QJsonObject &config) {
        // Исполнять нечего: без исходящих это не конфиг, чем бы он ни был украшен.
        if (!hasItems(config.value(QStringLiteral("outbounds")))) return false;

        // Признак конфига — не ключ, а содержимое. Панели оставляют пустые
        // routing и dns в наборах серверов, и по наличию ключа такой набор
        // превратился бы в один профиль вместо списка узлов.
        const auto routing = config.value(QStringLiteral("routing")).toObject();
        if (hasItems(routing.value(QStringLiteral("rules")))) return true;
        // Логика конфига может жить целиком в балансировщиках, без единого правила.
        if (hasItems(routing.value(QStringLiteral("balancers")))) return true;

        for (const auto *section : {"dns", "inbounds", "policy", "api", "observatory", "burstObservatory", "fakedns"}) {
            if (hasItems(config.value(QLatin1String(section)))) return true;
        }
        // Разделов нет, но исходящие связаны друг с другом: так выглядит
        // цепочка с фрагментацией, которую генерирует Marzneshin. Разрезание
        // такую связь рвёт, причём молча — freedom при разборе отбрасывается.
        return hasLinkedOutbounds(config.value(QStringLiteral("outbounds")).toArray());
    }
} // namespace Subscription
