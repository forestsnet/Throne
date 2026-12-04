#include "include/configs/XrayRuleTranslate.hpp"

#include <QJsonArray>
#include <QSet>
#include <QStringList>

namespace Configs {
    namespace {
        QStringList asStrings(const QJsonValue &value) {
            QStringList out;
            if (value.isString()) {
                out << value.toString();
                return out;
            }
            for (const auto &item : value.toArray()) {
                if (item.isString()) out << item.toString();
                else if (item.isDouble()) out << QString::number(item.toInt());
            }
            return out;
        }

        // Диапазон портов: у sing-box «1000:2000», у Xray «1000-2000».
        QString asPortRange(const QString &raw) {
            QString range = raw.trimmed();
            range.replace(QLatin1Char(':'), QLatin1Char('-'));
            return range;
        }

        // Набор правил клиента называется geosite-ru или geoip-ru, а Xray ждёт
        // geosite:ru и geoip:ru и читает их из своих гео-файлов. Всё, что не
        // укладывается в эти две формы — например ссылка на .srs, — не наше.
        bool appendRuleSet(const QString &name, QStringList &domains, QStringList &ips) {
            if (name.startsWith(QLatin1String("geosite-"))) {
                domains << QStringLiteral("geosite:") + name.mid(8);
                return true;
            }
            if (name.startsWith(QLatin1String("geoip-"))) {
                ips << QStringLiteral("geoip:") + name.mid(6);
                return true;
            }
            return false;
        }
    } // namespace

    XrayRuleTranslation TranslateRuleToXray(const QJsonObject &singBoxRule, const bool geoAssetsAvailable) {
        const auto refuse = [](const QString &why) { return XrayRuleTranslation{{}, why}; };

        // Внутрь переводим только маршрутизацию. Запрет и перехват DNS у Xray
        // делаются своими исходящими, которых в чужом конфиге может не быть, а
        // угадывать их имена значит менять смысл правила втихую.
        const auto action = singBoxRule.value(QStringLiteral("action")).toString(QStringLiteral("route"));
        if (action != QLatin1String("route")) return refuse(QStringLiteral("action \"%1\" has no inner equivalent").arg(action));

        // Цель должна быть именем тега чужого конфига. Число здесь — код
        // внешнего слоя (proxy, direct, block), и внутри он не значит ничего.
        const auto outbound = singBoxRule.value(QStringLiteral("outbound"));
        if (!outbound.isString() || outbound.toString().trimmed().isEmpty()) {
            return refuse(QStringLiteral("no outbound tag of the inner config"));
        }

        QStringList domains;
        QStringList ips;
        QStringList ports;
        QStringList sourcePorts;
        QJsonObject rule;

        // Два прохода. Сначала проверка, что каждое поле нам по силам: поле,
        // которое мы не умеем выразить, отбрасывает всё правило. Пропустить
        // одно условие значило бы расширить правило молча — человек написал
        // «этот домен с этого порта», а получил бы «этот домен».
        static const QSet<QString> known = {
            QStringLiteral("action"),         QStringLiteral("outbound"),
            QStringLiteral("domain"),         QStringLiteral("domain_suffix"),
            QStringLiteral("domain_keyword"), QStringLiteral("domain_regex"),
            QStringLiteral("ip_cidr"),        QStringLiteral("ip_is_private"),
            QStringLiteral("source_ip_cidr"), QStringLiteral("source_ip_is_private"),
            QStringLiteral("port"),           QStringLiteral("port_range"),
            QStringLiteral("source_port"),    QStringLiteral("source_port_range"),
            QStringLiteral("network"),        QStringLiteral("protocol"),
            QStringLiteral("rule_set"),
        };
        for (const QString &field : singBoxRule.keys()) {
            if (!known.contains(field)) return refuse(QStringLiteral("\"%1\" has no inner equivalent").arg(field));
        }

        // Второй проход — сборка, и порядок здесь наш, а не алфавитный:
        // keys() отдаёт поля отсортированными, и читать такой конфиг человеку
        // тяжелее, чем привычный «сначала точное имя, потом общее».
        const auto take = [&singBoxRule](const char *field) { return singBoxRule.value(QLatin1String(field)); };

        for (const auto &d : asStrings(take("domain"))) domains << QStringLiteral("full:") + d;
        // Точку в начале Xray не ждёт: domain:vk.com и так ловит поддомены.
        for (auto d : asStrings(take("domain_suffix"))) {
            while (d.startsWith(QLatin1Char('.'))) d.remove(0, 1);
            if (!d.isEmpty()) domains << QStringLiteral("domain:") + d;
        }
        for (const auto &d : asStrings(take("domain_keyword"))) domains << QStringLiteral("keyword:") + d;
        for (const auto &d : asStrings(take("domain_regex"))) domains << QStringLiteral("regexp:") + d;

        ips << asStrings(take("ip_cidr"));
        if (take("ip_is_private").toBool()) ips << QStringLiteral("geoip:private");

        if (singBoxRule.contains(QStringLiteral("rule_set"))) {
            if (!geoAssetsAvailable) {
                return refuse(QStringLiteral("rule sets need geoip.dat and geosite.dat, which are not installed"));
            }
            for (const auto &name : asStrings(take("rule_set"))) {
                if (!appendRuleSet(name, domains, ips)) {
                    return refuse(QStringLiteral("rule set \"%1\" has no geo-file equivalent").arg(name));
                }
            }
        }

        ports << asStrings(take("port"));
        for (const auto &range : asStrings(take("port_range"))) ports << asPortRange(range);
        sourcePorts << asStrings(take("source_port"));
        for (const auto &range : asStrings(take("source_port_range"))) sourcePorts << asPortRange(range);

        if (const auto sources = asStrings(take("source_ip_cidr")); !sources.isEmpty()) {
            rule[QStringLiteral("source")] = QJsonArray::fromStringList(sources);
        } else if (take("source_ip_is_private").toBool()) {
            rule[QStringLiteral("source")] = QJsonArray{QStringLiteral("geoip:private")};
        }
        if (const auto network = take("network").toString(); !network.isEmpty()) {
            rule[QStringLiteral("network")] = network;
        }
        if (const auto protocols = asStrings(take("protocol")); !protocols.isEmpty()) {
            rule[QStringLiteral("protocol")] = QJsonArray::fromStringList(protocols);
        }

        if (!domains.isEmpty()) rule[QStringLiteral("domain")] = QJsonArray::fromStringList(domains);
        if (!ips.isEmpty()) rule[QStringLiteral("ip")] = QJsonArray::fromStringList(ips);
        if (!ports.isEmpty()) rule[QStringLiteral("port")] = ports.join(QLatin1Char(','));
        if (!sourcePorts.isEmpty()) rule[QStringLiteral("sourcePort")] = sourcePorts.join(QLatin1Char(','));

        // Правило без единого условия поймало бы весь трафик, а человек такого
        // не писал: у него условие просто не перевелось.
        if (rule.isEmpty()) return refuse(QStringLiteral("nothing left to match on"));

        rule[QStringLiteral("type")] = QStringLiteral("field");
        rule[QStringLiteral("outboundTag")] = outbound.toString().trimmed();
        return {rule, {}};
    }
} // namespace Configs
