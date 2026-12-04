#include <QtTest>

#include <QJsonArray>

#include "include/configs/UserRules.hpp"

using Configs::NormalizeUserRuleLine;
using Configs::NormalizeUserRules;
using Configs::UserRuleProblem;

// Разбор того, что человек напишет в простом редакторе маршрутизации.
class UserRulesTest : public QObject {
    Q_OBJECT

private slots:
    void aBareNameBecomesASuffix() {
        QCOMPARE(NormalizeUserRuleLine("example.com"), QStringLiteral("suffix:example.com"));
    }

    void theNameIsLowercased() {
        QCOMPARE(NormalizeUserRuleLine("Example.COM"), QStringLiteral("suffix:example.com"));
    }

    void aWrittenPrefixIsKept() {
        QCOMPARE(NormalizeUserRuleLine("domain:example.com"), QStringLiteral("domain:example.com"));
        QCOMPARE(NormalizeUserRuleLine("  keyword:torrent  "), QStringLiteral("keyword:torrent"));
    }

    void anAddressBecomesAnIpRule() {
        QCOMPARE(NormalizeUserRuleLine("10.1.2.3"), QStringLiteral("ip:10.1.2.3"));
    }

    void aSubnetKeepsItsMask() {
        QCOMPARE(NormalizeUserRuleLine("10.0.0.0/8"), QStringLiteral("ip:10.0.0.0/8"));
    }

    void anIpv6AddressIsNotMistakenForAPrefix() {
        QCOMPARE(NormalizeUserRuleLine("2001:db8::1"), QStringLiteral("ip:2001:db8::1"));
    }

    void aStarIsDroppedBecauseTheSuffixAlreadyMeansIt() {
        QCOMPARE(NormalizeUserRuleLine("*.example.com"), QStringLiteral("suffix:example.com"));
    }

    void aPastedLinkGivesUpItsPath() {
        QCOMPARE(NormalizeUserRuleLine("https://www.example.com/watch?v=1"),
                 QStringLiteral("suffix:www.example.com"));
    }

    void aNameWithAPathGivesUpThePathToo() {
        QCOMPARE(NormalizeUserRuleLine("example.com/news"), QStringLiteral("suffix:example.com"));
    }

    void aSingleWordIsNotGuessedAt() {
        // Домен верхнего уровня одним словом почти всегда опечатка, и правило
        // «всё, что кончается на localhost» человек не просил.
        QCOMPARE(NormalizeUserRuleLine("localhost"), QStringLiteral("localhost"));
        QVERIFY(!UserRuleProblem("localhost").isEmpty());
    }

    void anEmptyLineDisappears() {
        QCOMPARE(NormalizeUserRuleLine("   "), QString());
        QVERIFY(UserRuleProblem("   ").isEmpty());
    }

    void theWholeTextKeepsItsOrderAndLosesItsGaps() {
        const QString text = "example.com\n\n  \n10.0.0.0/8\nip:1.1.1.1\n";
        QCOMPARE(NormalizeUserRules(text),
                 QStringLiteral("suffix:example.com\nip:10.0.0.0/8\nip:1.1.1.1"));
    }

    void aRuleSetIsRefusedHere() {
        // Набор надо объявить в route.rule_set, и ссылка в никуда рушит запуск.
        QVERIFY(!UserRuleProblem("ruleset:geosite-google").isEmpty());
    }

    void aPrefixWithNothingBehindItIsRefused() {
        QVERIFY(!UserRuleProblem("suffix:").isEmpty());
    }

    void aRuleOfOneFamilyIsLeftAlone() {
        const QJsonObject rule{{"action", "route"}, {"outbound", "direct"},
                               {"domain_suffix", QJsonArray{"bank.example"}}};
        const auto parts = Configs::SplitRuleByMatchFamily(rule);
        QCOMPARE(parts.size(), 1);
        QCOMPARE(parts.first(), rule);
    }

    void namesAndAddressesGoTheirSeparateWays() {
        const QJsonObject rule{{"action", "route"},
                               {"outbound", "direct"},
                               {"domain_suffix", QJsonArray{"bank.example"}},
                               {"ip_cidr", QJsonArray{"10.0.0.0/8"}}};
        const auto parts = Configs::SplitRuleByMatchFamily(rule);
        QCOMPARE(parts.size(), 2);
        QVERIFY(parts[0].contains("domain_suffix"));
        QVERIFY(!parts[0].contains("ip_cidr"));
        QVERIFY(parts[1].contains("ip_cidr"));
        QVERIFY(!parts[1].contains("domain_suffix"));
        // Цель и действие нужны каждому куску: без них правило никуда не ведёт.
        for (const auto &part : parts) {
            QCOMPARE(part.value("outbound").toString(), QStringLiteral("direct"));
            QCOMPARE(part.value("action").toString(), QStringLiteral("route"));
        }
    }

    void theNameFieldsStayTogether() {
        // Их ядро проверяет одним сопоставителем, то есть по «или»: разводить
        // по разным правилам нечего, и лишнее правило только путало бы.
        const QJsonObject rule{{"action", "route"},
                               {"outbound", "proxy"},
                               {"domain", QJsonArray{"exact.example"}},
                               {"domain_suffix", QJsonArray{"example.com"}},
                               {"domain_keyword", QJsonArray{"blocked"}}};
        const auto parts = Configs::SplitRuleByMatchFamily(rule);
        QCOMPARE(parts.size(), 1);
        QCOMPARE(parts.first(), rule);
    }

    void aNarrowingFieldFollowsIntoEveryPart() {
        const QJsonObject rule{{"action", "route"},
                               {"outbound", "proxy"},
                               {"network", "tcp"},
                               {"domain_suffix", QJsonArray{"example.com"}},
                               {"process_name", QJsonArray{"curl"}}};
        const auto parts = Configs::SplitRuleByMatchFamily(rule);
        QCOMPARE(parts.size(), 2);
        for (const auto &part : parts) {
            QCOMPARE(part.value("network").toString(), QStringLiteral("tcp"));
        }
    }

    void aRuleWithoutAnyFamilyIsNotTouched() {
        const QJsonObject rule{{"action", "sniff"}};
        const auto parts = Configs::SplitRuleByMatchFamily(rule);
        QCOMPARE(parts.size(), 1);
        QCOMPARE(parts.first(), rule);
    }

    void aGoodLinePassesTheCheck() {
        QVERIFY(UserRuleProblem("example.com").isEmpty());
        QVERIFY(UserRuleProblem("ip:10.0.0.0/8").isEmpty());
        QVERIFY(UserRuleProblem("processName:torrent.exe").isEmpty());
    }
};

QTEST_GUILESS_MAIN(UserRulesTest)
#include "UserRulesTest.moc"
