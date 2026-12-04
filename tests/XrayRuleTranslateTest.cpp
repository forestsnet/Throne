#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTest>

#include "include/configs/XrayRuleTranslate.hpp"

using namespace Configs;

namespace {
    // Одинарные кавычки вместо двойных: JSON с экранированием нечитаем, а сырые
    // строковые литералы ломают moc.
    QJsonObject parse(const char *json) {
        return QJsonDocument::fromJson(
                   QString::fromUtf8(json).replace(QLatin1Char('\''), QLatin1Char('"')).toUtf8())
            .object();
    }

    QStringList strings(const QJsonValue &value) {
        QStringList out;
        for (const auto &item : value.toArray()) out << item.toString();
        return out;
    }
} // namespace

class XrayRuleTranslateTest : public QObject {
    Q_OBJECT

private slots:
    // Четыре способа задать домен у sing-box превращаются в один список Xray с
    // разными префиксами. Перепутать их значит поменять смысл правила.
    void domainsKeepTheirKindThroughPrefixes() {
        const auto out = TranslateRuleToXray(parse(
            "{'action':'route','outbound':'direct',"
            "'domain':['example.com'],"
            "'domain_suffix':['.vk.com'],"
            "'domain_keyword':['tracker'],"
            "'domain_regex':['^ads\\\\.']}"), false);
        QVERIFY2(out.ok(), qPrintable(out.skipped));
        QCOMPARE(strings(out.rule.value(QStringLiteral("domain"))),
                 QStringList({QStringLiteral("full:example.com"), QStringLiteral("domain:vk.com"),
                              QStringLiteral("keyword:tracker"), QStringLiteral("regexp:^ads\\.")}));
        QCOMPARE(out.rule.value(QStringLiteral("outboundTag")).toString(), QStringLiteral("direct"));
    }

    void addressesAndPortsAreRenamed() {
        const auto out = TranslateRuleToXray(parse(
            "{'action':'route','outbound':'proxy',"
            "'ip_cidr':['1.2.3.0/24','2001:db8::/32'],"
            "'source_ip_cidr':['192.168.1.0/24'],"
            "'port':[80,443],'port_range':['1000:2000'],"
            "'source_port':[5353],"
            "'network':'tcp'}"), false);
        QVERIFY2(out.ok(), qPrintable(out.skipped));
        QCOMPARE(strings(out.rule.value(QStringLiteral("ip"))),
                 QStringList({QStringLiteral("1.2.3.0/24"), QStringLiteral("2001:db8::/32")}));
        QCOMPARE(strings(out.rule.value(QStringLiteral("source"))), QStringList({QStringLiteral("192.168.1.0/24")}));
        // Диапазон у sing-box через двоеточие, у Xray через дефис.
        QCOMPARE(out.rule.value(QStringLiteral("port")).toString(), QStringLiteral("80,443,1000-2000"));
        QCOMPARE(out.rule.value(QStringLiteral("sourcePort")).toString(), QStringLiteral("5353"));
        QCOMPARE(out.rule.value(QStringLiteral("network")).toString(), QStringLiteral("tcp"));
    }

    void privateAddressesBecomeTheGeoipName() {
        const auto out = TranslateRuleToXray(parse("{'action':'route','outbound':'direct','ip_is_private':true}"), false);
        QVERIFY2(out.ok(), qPrintable(out.skipped));
        QCOMPARE(strings(out.rule.value(QStringLiteral("ip"))), QStringList({QStringLiteral("geoip:private")}));
    }

    // Xray не знает имён процессов. Перевести такое правило нельзя, и подменять
    // его похожим тоже нельзя: человек получил бы не то, что написал.
    void processRulesAreRefusedWithAReason() {
        for (const auto *field : {"process_name", "process_path", "process_path_regex", "package_name"}) {
            const auto rule = parse(QStringLiteral("{'action':'route','outbound':'direct','%1':['app.exe']}")
                                        .arg(QLatin1String(field)).toUtf8().constData());
            const auto out = TranslateRuleToXray(rule, false);
            QVERIFY2(!out.ok(), field);
            QVERIFY2(!out.skipped.isEmpty(), field);
        }
    }

    // Набор правил переводится только когда рядом лежат гео-файлы Xray.
    void ruleSetsNeedTheGeoFiles() {
        const auto rule = parse("{'action':'route','outbound':'direct','rule_set':['geosite-ru','geoip-ru']}");
        QVERIFY(!TranslateRuleToXray(rule, false).ok());
        const auto out = TranslateRuleToXray(rule, true);
        QVERIFY2(out.ok(), qPrintable(out.skipped));
        QCOMPARE(strings(out.rule.value(QStringLiteral("domain"))), QStringList({QStringLiteral("geosite:ru")}));
        QCOMPARE(strings(out.rule.value(QStringLiteral("ip"))), QStringList({QStringLiteral("geoip:ru")}));
    }

    void whatXrayHasNoWordsForIsRefused() {
        // Отрицания правила у Xray нет.
        QVERIFY(!TranslateRuleToXray(parse("{'action':'route','outbound':'direct','domain':['a.com'],'invert':true}"), false).ok());
        // Сеть Wi-Fi — понятие телефона, а не Xray.
        QVERIFY(!TranslateRuleToXray(parse("{'action':'route','outbound':'direct','wifi_ssid':['home']}"), false).ok());
        // Действия, кроме маршрутизации, внутрь не переводим.
        QVERIFY(!TranslateRuleToXray(parse("{'action':'reject','outbound':'block','domain':['a.com']}"), false).ok());
        QVERIFY(!TranslateRuleToXray(parse("{'action':'hijack-dns','protocol':'dns'}"), false).ok());
    }

    void aRuleWithoutATargetOrWithoutConditionsIsRefused() {
        // Цель обязана быть именем тега: число — это код внешнего слоя.
        QVERIFY(!TranslateRuleToXray(parse("{'action':'route','outbound':-2,'domain':['a.com']}"), false).ok());
        QVERIFY(!TranslateRuleToXray(parse("{'action':'route','domain':['a.com']}"), false).ok());
        // Правило без единого условия поймало бы весь трафик.
        QVERIFY(!TranslateRuleToXray(parse("{'action':'route','outbound':'direct'}"), false).ok());
    }

    void theSnifferProtocolSurvives() {
        const auto out = TranslateRuleToXray(parse("{'action':'route','outbound':'direct','protocol':'bittorrent'}"), false);
        QVERIFY2(out.ok(), qPrintable(out.skipped));
        QCOMPARE(strings(out.rule.value(QStringLiteral("protocol"))), QStringList({QStringLiteral("bittorrent")}));
    }
};

QTEST_MAIN(XrayRuleTranslateTest)
#include "XrayRuleTranslateTest.moc"
