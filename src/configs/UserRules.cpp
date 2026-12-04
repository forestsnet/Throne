#include "include/configs/UserRules.hpp"

#include <QCoreApplication>
#include <QRegularExpression>

namespace Configs {
    namespace {
        // Префиксы разбора простых правил. Наборы правил здесь есть намеренно:
        // строку с ними надо узнать, чтобы отказать по делу, а не переписать её
        // в суффикс и выдать правило совсем о другом.
        const QStringList &userRulePrefixes() {
            static const QStringList prefixes = {
                QStringLiteral("domain"), QStringLiteral("suffix"), QStringLiteral("keyword"),
                QStringLiteral("regex"),  QStringLiteral("ruleset"), QStringLiteral("ip"),
                QStringLiteral("processName"), QStringLiteral("processPath"),
            };
            return prefixes;
        }

        // Префикс строки, если он из известных. IPv6-адрес тоже полон двоеточий,
        // и его первая группа префиксом не окажется — для него вернётся пусто.
        QString prefixOf(const QString &line) {
            const auto colon = line.indexOf(QLatin1Char(':'));
            if (colon < 0) return {};
            const QString prefix = line.left(colon).trimmed();
            return userRulePrefixes().contains(prefix) ? prefix : QString();
        }

        // Разбор адреса свой, без QHostAddress: тот живёт в QtNetwork, а TU
        // держится на одном QtCore, чтобы собираться с тестом в отдельности.
        // Задача здесь не проверить адрес, а узнать его среди имён: настоящую
        // проверку делает RouteRule::check_value, и её сообщение человеку
        // полезнее любой нашей догадки.
        bool looksLikeIpv4(const QString &value) {
            const auto groups = value.split(QLatin1Char('.'));
            if (groups.size() != 4) return false;
            for (const auto &group : groups) {
                if (group.isEmpty() || group.size() > 3) return false;
                for (const auto ch : group) {
                    if (!ch.isDigit()) return false;
                }
                if (group.toInt() > 255) return false;
            }
            return true;
        }

        bool looksLikeIpv6(const QString &value) {
            if (!value.contains(QLatin1Char(':'))) return false;
            if (value.count(QStringLiteral("::")) > 1) return false;
            static const QRegularExpression shape(QStringLiteral("^[0-9A-Fa-f:.]+$"));
            if (!shape.match(value).hasMatch()) return false;
            // Одно двоеточие — это скорее «host:port» или чужой префикс.
            return value.count(QLatin1Char(':')) >= 2;
        }

        bool looksLikeAddress(const QString &value) {
            const auto slash = value.indexOf(QLatin1Char('/'));
            const QString host = slash < 0 ? value : value.left(slash);
            if (slash >= 0) {
                const QString mask = value.mid(slash + 1);
                bool ok = false;
                const int bits = mask.toInt(&ok);
                if (mask.isEmpty() || !ok || bits < 0 || bits > 128) return false;
            }
            return looksLikeIpv4(host) || looksLikeIpv6(host);
        }

        bool looksLikeDomain(const QString &value) {
            // Ни пробелов, ни косых: то, что ими пахнет, — не имя, и угадывать
            // по нему нельзя. Точка обязательна: одно слово это скорее опечатка,
            // чем домен верхнего уровня, который кто-то правда хотел.
            static const QRegularExpression shape(
                QStringLiteral("^[A-Za-z0-9_\\-]+(\\.[A-Za-z0-9_\\-]+)+\\.?$"));
            return shape.match(value).hasMatch();
        }
    } // namespace

    QString NormalizeUserRuleLine(const QString &line) {
        const QString trimmed = line.trimmed();
        if (trimmed.isEmpty()) return {};
        if (!prefixOf(trimmed).isEmpty()) return trimmed;

        // Звёздочку человек пишет по привычке из браузера. Ядро её не знает, а
        // смысл «и сам домен, и всё под ним» у суффикса и так есть.
        QString value = trimmed;
        if (value.startsWith(QStringLiteral("*."))) value = value.mid(2);
        // Полный адрес страницы вместо имени: берём из него имя, остальное
        // правилам маршрутизации не нужно — они работают до запроса.
        if (const auto scheme = value.indexOf(QStringLiteral("://")); scheme >= 0) {
            value = value.mid(scheme + 3);
        }
        if (const auto slash = value.indexOf(QLatin1Char('/')); slash >= 0 && !looksLikeAddress(value)) {
            value = value.left(slash);
        }
        value = value.trimmed();
        if (value.isEmpty()) return trimmed;

        if (looksLikeAddress(value)) return QStringLiteral("ip:") + value;
        if (looksLikeDomain(value)) return QStringLiteral("suffix:") + value.toLower();
        return trimmed;
    }

    QString NormalizeUserRules(const QString &text) {
        QStringList lines;
        const auto raw = text.split(QLatin1Char('\n'));
        for (const auto &line : raw) {
            const QString normalized = NormalizeUserRuleLine(line);
            if (!normalized.isEmpty()) lines << normalized;
        }
        return lines.join(QLatin1Char('\n'));
    }

    QList<QJsonObject> SplitRuleByMatchFamily(const QJsonObject &rule) {
        // Порядок семейств — порядок кусков на выходе: он виден в конфиге, и
        // читать его приятнее постоянным.
        static const QList<QStringList> families = {
            {QStringLiteral("domain"), QStringLiteral("domain_suffix"),
             QStringLiteral("domain_keyword"), QStringLiteral("domain_regex")},
            {QStringLiteral("ip_cidr")},
            {QStringLiteral("process_name")},
            {QStringLiteral("process_path")},
        };

        QStringList present;
        for (const auto &family : families) {
            for (const auto &field : family) {
                if (rule.contains(field)) present << field;
            }
        }
        // Ни одного семейства или ровно одно: делить нечего, и правило уходит
        // как есть — вместе со всем, что в нём было.
        if (present.size() < 2) return {rule};

        // То, что осталось, сужает правило и должно быть в каждом куске.
        QJsonObject common = rule;
        for (const auto &field : present) common.remove(field);

        QList<QJsonObject> parts;
        for (const auto &family : families) {
            QJsonObject part = common;
            bool filled = false;
            for (const auto &field : family) {
                if (!rule.contains(field)) continue;
                part.insert(field, rule.value(field));
                filled = true;
            }
            if (filled) parts.append(part);
        }
        return parts;
    }

    QString UserRuleProblem(const QString &line) {
        const QString normalized = NormalizeUserRuleLine(line);
        if (normalized.isEmpty()) return {};
        const QString prefix = prefixOf(normalized);
        if (prefix.isEmpty()) {
            return QCoreApplication::translate(
                "Validation", "This is neither a site name nor an IP address.");
        }
        if (prefix == QStringLiteral("ruleset")) {
            return QCoreApplication::translate(
                "Validation", "Rule sets are set up in the advanced interface.");
        }
        if (normalized.mid(prefix.size() + 1).trimmed().isEmpty()) {
            return QCoreApplication::translate("Validation", "Nothing after the colon.");
        }
        return {};
    }
} // namespace Configs
