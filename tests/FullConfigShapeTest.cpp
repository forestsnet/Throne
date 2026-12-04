#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTest>

#include "include/configs/sub/FullConfigShape.hpp"

using namespace Subscription;

namespace {
    // Одинарные кавычки вместо двойных: JSON с экранированием нечитаем, а сырые
    // строковые литералы здесь нельзя — moc на них спотыкается и молча отдаёт
    // пустой .moc. Приём взят из CustomOutboundsTest.
    QJsonObject parse(const char *json) {
        return QJsonDocument::fromJson(
                   QString::fromUtf8(json).replace(QLatin1Char('\''), QLatin1Char('"')).toUtf8())
            .object();
    }
} // namespace

class FullConfigShapeTest : public QObject {
    Q_OBJECT

private slots:
    // Форма живой подписки FlexibleVPN, снятой 04.12.2026: исходящие провайдера,
    // его правила маршрутизации, его DNS и его же inbounds.
    void theShapeAProviderActuallySendsIsAConfig() {
        QVERIFY(LooksLikeXrayFullConfig(parse(
            "{'remarks':'App not supported',"
            "'log':{'loglevel':'warning'},"
            "'dns':{'hosts':{'dns.google':['8.8.8.8']},'servers':['1.1.1.1']},"
            "'inbounds':[{'protocol':'socks','tag':'socks-in','port':10808}],"
            "'outbounds':[{'protocol':'vless','tag':'proxy'},{'protocol':'freedom','tag':'direct'}],"
            "'routing':{'domainStrategy':'IPIfNonMatch','rules':["
            "{'domain':['domain:youtube.com'],'outboundTag':'proxy'},"
            "{'protocol':['bittorrent'],'outboundTag':'direct'}]}}")));
    }

    // Самая частая форма у панелей: объект, в котором кроме исходящих ничего
    // нет. Это набор серверов, и резать его на профили правильно.
    void outboundsAloneAreJustServers() {
        QVERIFY(!LooksLikeXrayFullConfig(parse(
            "{'outbounds':["
            "{'protocol':'vless','tag':'nl','settings':{'vnext':[{'address':'a.example.com','port':443}]}},"
            "{'protocol':'vless','tag':'de','settings':{'vnext':[{'address':'b.example.com','port':443}]}}]}")));
    }

    // Пустые разделы оставляют некоторые панели: ключ есть, содержимого нет.
    // Это по-прежнему набор серверов.
    void emptySectionsDoNotMakeAConfig() {
        QVERIFY(!LooksLikeXrayFullConfig(parse(
            "{'outbounds':[{'protocol':'vless','tag':'a'}],'routing':{},'dns':{},'inbounds':[]}")));
        QVERIFY(!LooksLikeXrayFullConfig(parse(
            "{'outbounds':[{'protocol':'vless','tag':'a'}],'routing':{'rules':[],'domainStrategy':'AsIs'}}")));
    }

    // Конфиг с балансировщиком: правил может не быть вовсе, вся логика в
    // balancers, и потерять их так же больно, как правила.
    void balancersCountAsRouting() {
        QVERIFY(LooksLikeXrayFullConfig(parse(
            "{'outbounds':[{'protocol':'vless','tag':'a'},{'protocol':'vless','tag':'b'}],"
            "'routing':{'balancers':[{'tag':'bal','selector':['a','b']}]}}")));
    }

    // Цепочка живёт в самих исходящих: vless дозванивается через соседний
    // freedom с фрагментацией. Так генерирует Marzneshin, и ни одного раздела
    // конфига там нет — а при разрезании Throne ещё и выбрасывает freedom,
    // то есть цепочка рвётся молча.
    void outboundsLinkedByDialerProxyAreAConfig() {
        QVERIFY(LooksLikeXrayFullConfig(parse(
            "{'outbounds':["
            "{'protocol':'vless','tag':'proxy','streamSettings':{'sockopt':{'dialerProxy':'fragment_out'}}},"
            "{'protocol':'freedom','tag':'fragment_out','settings':{'fragment':{'length':'10-20'}}}]}")));
        // Та же связь во вложенном download-канале XHTTP.
        QVERIFY(LooksLikeXrayFullConfig(parse(
            "{'outbounds':["
            "{'protocol':'vless','tag':'proxy','streamSettings':{'xhttp':{},"
            "'downloadSettings':{'sockopt':{'dialerProxy':'hop'}}}},"
            "{'protocol':'freedom','tag':'hop'}]}")));
    }

    // Ссылка в никуда — это сломанный список, а не конфиг: исполнять такое
    // целиком значило бы запустить заведомо нерабочее ядро.
    void aDialerProxyPointingNowhereIsNotAConfig() {
        QVERIFY(!LooksLikeXrayFullConfig(parse(
            "{'outbounds':[{'protocol':'vless','tag':'proxy',"
            "'streamSettings':{'sockopt':{'dialerProxy':'missing'}}}]}")));
    }

    void observatoryAndFakednsAlsoMarkAConfig() {
        QVERIFY(LooksLikeXrayFullConfig(parse(
            "{'outbounds':[{'protocol':'vless','tag':'a'}],'observatory':{'subjectSelector':['a']}}")));
        QVERIFY(LooksLikeXrayFullConfig(parse(
            "{'outbounds':[{'protocol':'vless','tag':'a'}],'fakedns':[{'ipPool':'198.18.0.0/15'}]}")));
    }

    void policyAndApiAlsoMarkAConfig() {
        QVERIFY(LooksLikeXrayFullConfig(parse(
            "{'outbounds':[{'protocol':'vless','tag':'a'}],'policy':{'levels':{'0':{'uplinkOnly':0}}}}")));
        QVERIFY(LooksLikeXrayFullConfig(parse(
            "{'outbounds':[{'protocol':'vless','tag':'a'}],'api':{'tag':'api','services':['StatsService']}}")));
    }

    // Без исходящих исполнять нечего, чем бы объект ни был украшен.
    void withoutOutboundsThereIsNoConfig() {
        QVERIFY(!LooksLikeXrayFullConfig(parse("{'routing':{'rules':[{'outboundTag':'proxy'}]},'dns':{'servers':['1.1.1.1']}}")));
        QVERIFY(!LooksLikeXrayFullConfig(parse("{'outbounds':[]}")));
        QVERIFY(!LooksLikeXrayFullConfig(parse("{}")));
    }

    // Одиночный исходящий без массива — другая форма, её разбирает своя ветка.
    void aLoneOutboundIsNotAConfig() {
        QVERIFY(!LooksLikeXrayFullConfig(parse(
            "{'protocol':'vless','tag':'a','settings':{'vnext':[{'address':'a.example.com','port':443}]}}")));
    }

    // Правило на все пользовательские входы разом: автор их не различает,
    // значит наш мост для него такой же вход, и правило обязано его увидеть.
    void aRuleOnEveryUserInboundGetsTheBridge() {
        auto config = parse("{'inbounds':[{'tag':'socks-in','protocol':'socks'},"
                            "{'tag':'http','protocol':'http'}],"
                            "'outbounds':[{'tag':'proxy'}],"
                            "'routing':{'rules':[{'inboundTag':['socks-in','http'],'outboundTag':'proxy'}]}}");
        QCOMPARE(WidenInboundScopeToBridge(config, "throne-bridge"), 1);
        const auto scope = config["routing"].toObject()["rules"].toArray()[0]
                               .toObject()["inboundTag"].toArray();
        QCOMPARE(scope.size(), 3);
        QCOMPARE(scope[2].toString(), QStringLiteral("throne-bridge"));
    }

    // Часть входов — своя мысль у автора. За него не выбираем.
    void aRuleOnSomeInboundsIsLeftAlone() {
        auto config = parse("{'inbounds':[{'tag':'socks-in','protocol':'socks'},"
                            "{'tag':'http','protocol':'http'}],"
                            "'outbounds':[{'tag':'proxy'}],"
                            "'routing':{'rules':[{'inboundTag':['socks-in'],'outboundTag':'proxy'},"
                            "{'inboundTag':['http'],'outboundTag':'direct'}]}}");
        QCOMPARE(WidenInboundScopeToBridge(config, "throne-bridge"), 0);
    }

    // Вход API трафик не принимает, и требовать его в правиле незачем.
    void theApiInboundDoesNotCount() {
        auto config = parse("{'inbounds':[{'tag':'socks-in','protocol':'socks'},"
                            "{'tag':'api-in','protocol':'dokodemo-door'}],"
                            "'api':{'tag':'api-in','services':['StatsService']},"
                            "'outbounds':[{'tag':'proxy'}],"
                            "'routing':{'rules':[{'inboundTag':['socks-in'],'outboundTag':'proxy'}]}}");
        QCOMPARE(WidenInboundScopeToBridge(config, "throne-bridge"), 1);
    }

    // Правило на вход, которого в конфиге нет: дописывать мост не к чему, и
    // его собственный смысл нам неизвестен.
    void aRuleOnAnInboundThatDoesNotExistIsLeftAlone() {
        auto config = parse("{'inbounds':[{'tag':'socks-in','protocol':'socks'}],"
                            "'outbounds':[{'tag':'proxy'}],"
                            "'routing':{'rules':[{'inboundTag':['dns-inbound'],'outboundTag':'proxy'}]}}");
        QCOMPARE(WidenInboundScopeToBridge(config, "throne-bridge"), 0);
    }

    // Правило без inboundTag и так видит весь трафик, трогать нечего.
    void anUnscopedRuleIsLeftAlone() {
        auto config = parse("{'inbounds':[{'tag':'socks-in','protocol':'socks'}],"
                            "'outbounds':[{'tag':'proxy'}],"
                            "'routing':{'rules':[{'domain':['example.com'],'outboundTag':'proxy'}]}}");
        QCOMPARE(WidenInboundScopeToBridge(config, "throne-bridge"), 0);
    }

    // Второй проход по уже расширенному конфигу ничего не меняет: сборка
    // запускается и для проверки, и для туннеля, по одному и тому же объекту.
    void wideningTwiceChangesNothing() {
        auto config = parse("{'inbounds':[{'tag':'socks-in','protocol':'socks'}],"
                            "'outbounds':[{'tag':'proxy'}],"
                            "'routing':{'rules':[{'inboundTag':['socks-in'],'outboundTag':'proxy'}]}}");
        QCOMPARE(WidenInboundScopeToBridge(config, "throne-bridge"), 1);
        const auto once = QJsonDocument(config).toJson(QJsonDocument::Compact);
        QCOMPARE(WidenInboundScopeToBridge(config, "throne-bridge"), 0);
        QCOMPARE(QJsonDocument(config).toJson(QJsonDocument::Compact), once);
    }

    // Без входов у конфига нет и пользовательских входов: сравнивать не с чем,
    // и правило остаётся как есть.
    void withoutInboundsNothingIsWidened() {
        auto config = parse("{'outbounds':[{'tag':'proxy'}],"
                            "'routing':{'rules':[{'inboundTag':['socks-in'],'outboundTag':'proxy'}]}}");
        QCOMPARE(WidenInboundScopeToBridge(config, "throne-bridge"), 0);
    }

    // Строка вместо массива — Xray её принимает, значит принимаем и мы.
    void aScopeWrittenAsAStringIsUnderstood() {
        auto config = parse("{'inbounds':[{'tag':'socks-in','protocol':'socks'}],"
                            "'outbounds':[{'tag':'proxy'}],"
                            "'routing':{'rules':[{'inboundTag':'socks-in','outboundTag':'proxy'}]}}");
        QCOMPARE(WidenInboundScopeToBridge(config, "throne-bridge"), 1);
        const auto scope = config["routing"].toObject()["rules"].toArray()[0]
                               .toObject()["inboundTag"].toArray();
        QCOMPARE(scope.size(), 2);
    }
};

QTEST_MAIN(FullConfigShapeTest)
#include "FullConfigShapeTest.moc"
