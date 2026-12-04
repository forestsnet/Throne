# Маршрутизация, прирост 1: импорт, честность, мусорные списки

**Спека:** [2026-12-04-routing-over-foreign-configs-design.md](../specs/2026-12-04-routing-over-foreign-configs-design.md)
**Ветка:** `sync-upstream-2026-10`
**Состояние:** выполнено 04.12.2026, коммиты `2a16d75f`, `f2b6364d`, `9ba39c87`
**Состав:** W1 (не терять маршрутизацию при вставке), W4 (перестать врать), W7 (пустые списки приложений)

Три работы независимы друг от друга, каждая сама по себе имеет смысл и может выйти отдельно. Порядок ниже — от самой мелкой к самой заметной, чтобы ранний коммит был безрисковым.

## Общие требования

Действуют на все задачи, повторять в каждой не буду.

* Комментарии в коде — по-русски, объясняют **почему**, а не что. Английский — в CHANGELOG, README и сообщениях коммитов.
* Чистые решения живут в своём TU и покрываются тестом. Образцы рядом: `src/configs/CustomOutbounds.cpp`, `src/configs/XrayDnsStrip.cpp`, `src/configs/sub/SubscriptionHost.cpp`.
* Строки для человека — только в переносимых TU. Файл, который собирается не на всех системах, `lupdate` не видит, и строка уедет к людям по-английски. Проверено на `src/sys/windows/TunDiagnostics.cpp` 02.12.2026.
* После правки исходников: `cmake --build build`, `cmake --build build-test && ctest` в `build-test`, `cmake -DROOT=$PWD -P cmake/EngineBoundary.cmake`, `./script/translate.sh`.
* Каждая задача заканчивается своим коммитом. Релиз — отдельным решением, после всех трёх.

## Файлы

| Файл | Что с ним |
|---|---|
| `src/configs/sub/ProviderPolicy.cpp` | правка `ParseAppList` (W7) |
| `tests/ProviderPolicyTest.cpp` | случаи на мусор в списке (W7) |
| `include/configs/sub/FullConfigShape.hpp` | новый: предикат формы конфига (W1) |
| `src/configs/sub/FullConfigShape.cpp` | новый: сам предикат (W1) |
| `tests/FullConfigShapeTest.cpp` | новый: формы из жизни (W1) |
| `src/configs/sub/SubscriptionParser.cpp` | новый подтип и ветка разбора (W1) |
| `include/global/RunningProfiles.hpp`, `src/global/RunningProfiles.cpp` | состояние «конфиг без нашей маршрутизации» (W4) |
| `src/engine/connection/ConnectionManager.cpp` | выставление этого состояния (W4) |
| `src/ui/mainWindow/mainwindow_connections.cpp` | причина отказа в `routeRuleAppendBlocker` (W4) |
| `src/ui/mainWindow/mainwindow_view.cpp` | заголовок не показывает чужой профиль (W4) |
| `CMakeLists.txt`, `tests/CMakeLists.txt` | новый TU и новая цель теста (W1) |

## Задача 1 — W7, пустые списки приложений

Провайдер шлёт `per-app-proxy-list: 0`, имея в виду «списка нет». `ParseAppList` сегодня вернёт из этого элемент `0`, и [generate.cpp:2470](../../../src/configs/generate.cpp) построит правило `process_name: ["0"] → proxy` впереди правил пользователя. Процесса с таким именем не существует, вреда нет, но мусор в конфиге есть, и он сбивает с толку при разборе.

- [x] **Шаг 1.** Тест в `tests/ProviderPolicyTest.cpp`: `emptyMarkersAreNotApplications()` — `ParseAppList("0")`, `("-")`, `("false")`, `("off")`, `("none")` пусты, `("0, qbittorrent.exe")` отдаёт один `qbittorrent.exe`, а `("0ad.exe")` отдаёт `0ad.exe` целиком (отбрасываем маркер, а не всё, что начинается с нуля).
- [x] **Шаг 2.** Прогнать, убедиться что падает.
- [x] **Шаг 3.** В `ParseAppList` отбросить элементы, равные маркерам пустоты, сравнение без учёта регистра, после `trimmed()`. Комментарий — почему именно равенство, а не префикс.
- [x] **Шаг 4.** Прогнать, убедиться что проходит. Мутация: вернуть сравнение по префиксу — падает случай `0ad.exe`.
- [x] **Шаг 5.** Коммит.

## Задача 2 — W1, не терять маршрутизацию при вставке

Одиночный объект с полным конфигом Xray сейчас режется на серверы, а `routing`, `dns` и `balancers` выбрасываются молча ([SubscriptionParser.cpp:339](../../../src/configs/sub/SubscriptionParser.cpp) и [:835](../../../src/configs/sub/SubscriptionParser.cpp)).

- [x] **Шаг 1.** `include/configs/sub/FullConfigShape.hpp`: `bool LooksLikeXrayFullConfig(const QJsonObject &config);` с комментарием о том, что предикат решает судьбу импорта и потому обязан ошибаться в сторону «это набор серверов».
- [x] **Шаг 2.** `tests/FullConfigShapeTest.cpp` на формах из жизни: конфиг vflex (непустые `routing.rules`, `dns`, `inbounds`) — да; объект только с `outbounds` — нет; объект с `outbounds` и пустым `routing` — нет; объект с `outbounds` и `routing` без `rules`, но с `balancers` — да; одиночный outbound без массива — нет; пустой объект — нет.
- [x] **Шаг 3.** Прогнать, убедиться что не собирается (функции ещё нет).
- [x] **Шаг 4.** `src/configs/sub/FullConfigShape.cpp`: непустой массив `outbounds` И хотя бы одно из непустых `routing.rules`, `routing.balancers`, `dns`, `inbounds`, `policy`, `api`. Добавить TU в `CMakeLists.txt`, цель в `tests/CMakeLists.txt`.
- [x] **Шаг 5.** Прогнать, зелено. Мутация: убрать требование непустоты у `routing` — падает случай с пустым `routing`.
- [x] **Шаг 6.** В `SubscriptionParser.cpp`: значение `XraySubType::fullConfigObject`, `getXraySubType` отдаёт его, когда предикат согласен, и только иначе — `outboundInJson`. В `Parser::xray` ветка для него: та же сборка, что у массива ([:815](../../../src/configs/sub/SubscriptionParser.cpp)) — убрать `inbounds`, тип `CustomXrayFullConfig`, имя из `remarks`.
- [x] **Шаг 7.** Сборка, тесты, граница движка, переводы.
- [x] **Шаг 8.** Проверка на живом: сохранить тело подписки vflex в файл, вставить его как одиночный объект через импорт и убедиться, что получился один профиль полного конфига, а не список серверов.
- [x] **Шаг 9.** Коммит.

## Задача 3 — W4, перестать врать про маршрутизацию

Полный конфиг sing-box идёт в ядро дословно, клиентская маршрутизация к нему не применяется вовсе, но `ActiveRouteId()` ([RunningProfiles.cpp:66](../../../src/global/RunningProfiles.cpp)) при `runningRoute == -1` откатывается на `current_route_id`. Отсюда чужое имя в заголовке и активный пункт «Modify rules», который сохраняет правило в никуда.

- [x] **Шаг 1.** В `RunningProfiles`: состояние «запущен конфиг со своей маршрутизацией», выставляется там же, где `SetRunningRoute`, снимается при остановке. `ActiveRouteId()` при нём не откатывается на `current_route_id`, а отдаёт −1.
- [x] **Шаг 2.** `ConnectionManager` выставляет его, когда `result->routeId < 0`.
- [x] **Шаг 3.** `routeRuleAppendBlocker` отдаёт отдельную причину: профиль — готовый конфиг, правила клиента к нему не применяются. Строка переводится.
- [x] **Шаг 4.** Заголовок окна не показывает профиль маршрутизации, когда он не применяется ([mainwindow_view.cpp:249](../../../src/ui/mainWindow/mainwindow_view.cpp)).
- [x] **Шаг 5.** Проверить остальных потребителей `ActiveRouteId()`: галочка в меню маршрутизации ([mainwindow_system.cpp:99](../../../src/ui/mainWindow/mainwindow_system.cpp)), `RouteProfile::OfRoute`, HTTP API. Ни один не должен падать на −1.
- [x] **Шаг 6.** Сборка, тесты, граница, переводы. Ручная проверка: запустить профиль с полным конфигом sing-box и убедиться, что «Modify rules» объясняет отказ, а заголовок не называет чужой профиль.
- [x] **Шаг 7.** Коммит.

## Приёмка прироста

На живой подписке FlexibleVPN: вставка одиночного объекта даёт полный конфиг с сохранённой маршрутизацией, в конфиге ядра нет правила на процесс `0`, а при запущенном полном конфиге sing-box интерфейс не обещает несуществующую маршрутизацию.
