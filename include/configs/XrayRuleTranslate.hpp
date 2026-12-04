#pragma once

#include <QJsonObject>
#include <QString>

// Перевод правила маршрутизации клиента в схему Xray.
//
// Правила клиента написаны в схеме sing-box: так их хранит база и так их
// исполняет внешний слой. Внутренний слой — это чужой конфиг Xray за мостом, и
// чтобы правило человека могло адресовать его собственные исходящие, правило
// надо переписать в чужой схеме.
//
// Переводится не всё, и это не упущение, а свойство Xray: имён процессов он не
// знает вовсе, отрицания правила у него нет, а наборы правил он читает из
// geosite.dat и geoip.dat, которых у человека по умолчанию нет. Непереводимое
// правило не калечится до похожего, а честно отбрасывается с причиной: тихо
// изменить смысл правила хуже, чем не применить его.
namespace Configs {
    struct XrayRuleTranslation {
        // Пусто, когда перевести нельзя.
        QJsonObject rule;
        // Причина для журнала, по-английски. Пусто при успехе.
        QString skipped;

        [[nodiscard]] bool ok() const { return !rule.isEmpty(); }
    };

    // singBoxRule — правило в том виде, в каком его отдаёт RouteRule::get_rule_json.
    // geoAssetsAvailable — лежат ли рядом geosite.dat и geoip.dat: без них набор
    // правил перевести не во что.
    XrayRuleTranslation TranslateRuleToXray(const QJsonObject &singBoxRule, bool geoAssetsAvailable);
} // namespace Configs
