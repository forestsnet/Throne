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

    int WidenInboundScopeToBridge(QJsonObject &config, const QString &bridgeTag) {
        // Вход API объявляется в inbounds наравне с остальными, но трафика не
        // принимает, поэтому в «все пользовательские входы» не входит.
        const auto apiTag = config.value(QStringLiteral("api")).toObject()
                                .value(QStringLiteral("tag")).toString().trimmed();
        QSet<QString> userInbounds;
        for (const auto &item : config.value(QStringLiteral("inbounds")).toArray()) {
            const auto tag = item.toObject().value(QStringLiteral("tag")).toString().trimmed();
            if (tag.isEmpty() || tag == apiTag) continue;
            userInbounds.insert(tag);
        }
        if (userInbounds.isEmpty()) return 0;

        auto routing = config.value(QStringLiteral("routing")).toObject();
        auto rules = routing.value(QStringLiteral("rules")).toArray();
        int widened = 0;
        for (qsizetype i = 0; i < rules.size(); ++i) {
            auto rule = rules[i].toObject();
            const auto value = rule.value(QStringLiteral("inboundTag"));
            // Xray принимает и одну строку вместо массива.
            const QJsonArray scope = value.isString() ? QJsonArray{value} : value.toArray();
            if (scope.isEmpty()) continue;

            QSet<QString> named;
            for (const auto &tag : scope) named.insert(tag.toString().trimmed());
            // Ровно все пользовательские входы и ничего сверх них: правило на
            // часть — его собственная мысль, правило на чужой тег — не о нас.
            // Отсюда же и повторный проход: во второй раз в правиле уже стоит
            // лишний тег моста, и равенства не будет.
            if (named != userInbounds) continue;

            QJsonArray wider = scope;
            wider.append(bridgeTag);
            rule[QStringLiteral("inboundTag")] = wider;
            rules[i] = rule;
            ++widened;
        }
        if (widened == 0) return 0;

        routing[QStringLiteral("rules")] = rules;
        config[QStringLiteral("routing")] = routing;
        return widened;
    }
} // namespace Subscription
