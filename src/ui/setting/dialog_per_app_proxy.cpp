#include <algorithm>

#include "include/ui/setting/dialog_per_app_proxy.h"

#include <QDir>
#include <QFileIconProvider>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QHash>
#include <QProcess>
#include <QSet>
#include <QPushButton>
#include <QVBoxLayout>

#include "include/configs/sub/ProviderPolicy.hpp"
#include "include/database/RoutesRepo.h"
#include "include/database/entities/RouteProfile.h"
#include "include/global/Configs.hpp"
#include "include/global/Utils.hpp"
#include "include/ui/fsnt/FsntControls.h"
#include "include/ui/fsnt/FsntTheme.hpp"

namespace {
    constexpr auto kAppPrefix = "processName:";
    constexpr auto kPathPrefix = "processPath:";
    constexpr int kAppIconSize = 30;
    constexpr int kAppRowHeight = 52;

    // Путь до бандла приложения, если исполняемый файл лежит внутри .app.
    // Берём первый .app в пути: вложенные — это хелперы того же приложения,
    // и относиться к ним надо как к нему самому.
    QString bundlePath(const QString &executable) {
        const int marker = executable.indexOf(QStringLiteral(".app/"));
        if (marker < 0) return {};
        return executable.left(marker + 4);
    }

    // Отличаем приложение пользователя от системной службы. Запасной вариант:
    // работает, когда точной разметки нет (см. AppScanResult::classified).
    // Без отсева список — сотни строк вроде cfprefsd, и найти в нём свой
    // браузер невозможно.
    bool looksLikeUserApp(const QString &path) {
        // Разделитель проверяем оба: в Windows путь идёт с обратным слэшем, и
        // проверка только на '/' помечала системным вообще всё, из-за чего
        // список приложений оказывался пустым.
        if (path.isEmpty() || (!path.contains('/') && !path.contains('\\'))) return false;

#ifdef Q_OS_MACOS
        // .appex — виджет или расширение внутри приложения, а не приложение.
        if (path.contains(QStringLiteral(".appex/"))) return false;
        // Приложение пользователя на macOS — это бандл, всё остальное служебное.
        if (!path.contains(QStringLiteral(".app/"))) return false;
        return !path.startsWith(QStringLiteral("/System/"));
#elif defined(Q_OS_WIN)
        const QString lower = path.toLower();
        return !lower.startsWith(QStringLiteral("c:\\windows\\"))
               && !lower.startsWith(QStringLiteral("c:/windows/"));
#else
        return !path.startsWith(QStringLiteral("/usr/lib"))
               && !path.startsWith(QStringLiteral("/usr/libexec"))
               && !path.startsWith(QStringLiteral("/lib"))
               && !path.startsWith(QStringLiteral("/sbin/"));
#endif
    }

    // Что нашли в системе. Пути — то, из чего строим строки списка; userFacing —
    // те из них, что точно приложения пользователя, а не служебные процессы.
    struct AppScanResult {
        QStringList paths;
        QHash<QString, QString> names;   // ключ — путь в нижнем регистре
        QSet<QString> userFacing;
        // Разметка получилась. Если нет (перечисление не отработало), падаем
        // обратно на эвристику по пути: пустой список хуже списка с лишним.
        bool classified = false;
    };

    // Перечисление идёт синхронно и блокирует открытие диалога, поэтому запас
    // по времени большой, но конечный: лучше неполный список, чем зависший.
    constexpr int kAppScanTimeoutMs = 20000;

#ifdef Q_OS_WIN
    // Три вида строк: R — запущенный процесс, W — запущенный с окном,
    // I — установленное приложение (реестр App Paths и меню «Пуск»).
    //
    // Одних запущенных процессов мало с обеих сторон. Установленный, но
    // закрытый браузер в списке не появлялся вовсе, а служб вроде
    // com.docker.service и FileCoAuth.exe, наоборот, было полно: отсев по
    // одному пути их не ловит. Наличие окна и запись установщика — признаки
    // точные, и по ним видно ровно то, что пользователь считает приложением.
    //
    // Имя приходит только с ярлыком: в реестре лежит то же имя файла, и оно
    // перебивало бы человеческое. Chrome записан в App Paths дважды и в «Пуске»
    // один раз, так что в списке он оказывался «chrome» вместо «Google Chrome».
    //
    // Кавычек в скрипте нет намеренно: строки только в апострофах, символ
    // кавычки — через [char]34.
    const char *kAppScanScript = R"PS(
[Console]::OutputEncoding = [Text.Encoding]::UTF8
$t = [char]9
$win = ($env:SystemRoot + '\').ToLower()

Get-Process -ErrorAction SilentlyContinue | ForEach-Object {
  $p = $_.Path
  if ($p) {
    'R' + $t + $p
    if ($_.MainWindowHandle -ne 0) { 'W' + $t + $p }
  }
}

$roots = @(
  'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\App Paths',
  'HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\App Paths',
  'HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\App Paths'
)
foreach ($root in $roots) {
  Get-ChildItem -Path $root -ErrorAction SilentlyContinue | ForEach-Object {
    $v = (Get-ItemProperty -Path $_.PSPath -ErrorAction SilentlyContinue).'(default)'
    if ($v) {
      $v = $v.Trim([char]34).Trim()
      if ($v.ToLower().EndsWith('.exe') -and -not $v.ToLower().StartsWith($win) -and (Test-Path -LiteralPath $v -PathType Leaf)) {
        'I' + $t + $v
      }
    }
  }
}

$shell = New-Object -ComObject WScript.Shell
$menus = @(
  (Join-Path $env:ProgramData 'Microsoft\Windows\Start Menu\Programs'),
  (Join-Path $env:AppData 'Microsoft\Windows\Start Menu\Programs')
)
foreach ($menu in $menus) {
  Get-ChildItem -LiteralPath $menu -Recurse -Filter *.lnk -ErrorAction SilentlyContinue | ForEach-Object {
    $name = $_.BaseName
    if ($name -notmatch 'uninstall') {
      $target = $null
      try { $target = $shell.CreateShortcut($_.FullName).TargetPath } catch { $target = $null }
      if ($target -and $target.ToLower().EndsWith('.exe') -and -not $target.ToLower().StartsWith($win) -and (Test-Path -LiteralPath $target -PathType Leaf)) {
        'I' + $t + $target + $t + $name
      }
    }
  }
}
)PS";

    // -EncodedCommand вместо -Command: скрипт длинный и многострочный, а Qt по
    // дороге собирает командную строку по своим правилам экранирования, и
    // разбор на стороне PowerShell ломается. Base64 от UTF-16LE — то, что ждёт
    // сам PowerShell.
    QString encodeAppScanCommand(const QString &script) {
        QByteArray utf16;
        utf16.reserve(script.size() * 2);
        for (const QChar symbol : script) {
            utf16.append(static_cast<char>(symbol.unicode() & 0xFF));
            utf16.append(static_cast<char>(symbol.unicode() >> 8));
        }
        return QString::fromLatin1(utf16.toBase64());
    }
#endif

    AppScanResult scanApplications() {
        AppScanResult result;
        QProcess process;
#ifdef Q_OS_WIN
        process.start(QStringLiteral("powershell"), QStringList()
            << QStringLiteral("-NoProfile") << QStringLiteral("-NonInteractive")
            << QStringLiteral("-EncodedCommand")
            << encodeAppScanCommand(QString::fromUtf8(kAppScanScript)));
        if (!process.waitForFinished(kAppScanTimeoutMs)) return result;

        for (const QString &raw : QString::fromUtf8(process.readAllStandardOutput())
                                      .split('\n', Qt::SkipEmptyParts)) {
            const QStringList parts = raw.trimmed().split('\t');
            if (parts.size() < 2) continue;
            const QString path = QDir::fromNativeSeparators(parts[1].trimmed());
            if (path.isEmpty()) continue;
            const QString key = path.toLower();

            if (parts[0] == QLatin1String("R")) {
                result.paths << path;
                continue;
            }
            result.classified = true;
            result.userFacing.insert(key);
            if (parts[0] == QLatin1String("W")) continue;

            result.paths << path;
            if (parts.size() > 2 && !parts[2].trimmed().isEmpty() && !result.names.contains(key)) {
                result.names.insert(key, parts[2].trimmed());
            }
        }

        // Страховка: если развёрнутый запрос не отработал совсем, спрашиваем так
        // же, как версия 1.2.2. Список без установленных программ хуже полного,
        // но несравнимо лучше пустого, а пустой здесь уже случался.
        if (result.paths.isEmpty()) {
            QProcess plain;
            plain.start(QStringLiteral("powershell"), QStringList()
                << QStringLiteral("-NoProfile") << QStringLiteral("-NonInteractive")
                << QStringLiteral("-Command")
                << QStringLiteral("[Console]::OutputEncoding=[Text.Encoding]::UTF8; "
                                  "Get-Process -ErrorAction SilentlyContinue | "
                                  "ForEach-Object { $_.Path } | Where-Object { $_ } | "
                                  "Sort-Object -Unique"));
            if (plain.waitForFinished(kAppScanTimeoutMs)) {
                result = AppScanResult{};
                result.paths = QString::fromUtf8(plain.readAllStandardOutput())
                                   .split('\n', Qt::SkipEmptyParts);
            }
        }
#else
        process.start(QStringLiteral("ps"), QStringList() << "ax" << "-o" << "comm=");
        if (!process.waitForFinished(kAppScanTimeoutMs)) return result;
        result.paths = QString::fromUtf8(process.readAllStandardOutput())
                           .split('\n', Qt::SkipEmptyParts);
#endif
        return result;
    }
}

QList<DialogPerAppProxy::AppEntry> DialogPerAppProxy::discoverApplications() {
    const AppScanResult scan = scanApplications();

    // Ключ группы — бандл приложения, а для одиночных программ их собственный
    // путь. Иначе Electron даёт четыре строки «Claude» на один значок.
    QMap<QString, AppEntry> groups;
    for (const QString &raw : scan.paths) {
        const QString path = QDir::fromNativeSeparators(raw.trimmed());
        // Ядерные потоки ps печатает в скобках, исполняемого файла у них нет.
        if (path.isEmpty() || path.startsWith('[')) continue;

        const QString processName = QFileInfo(path).fileName();
        if (processName.isEmpty()) continue;

        const QString bundle = bundlePath(path);
        const QString key = bundle.isEmpty() ? path : bundle;

        AppEntry &entry = groups[key];
        if (entry.processes.isEmpty()) {
            entry.iconPath = key;
            entry.name = bundle.isEmpty() ? processName : QFileInfo(bundle).completeBaseName();
        }
        // Имя из ярлыка приходит позже пути запущенного процесса, поэтому
        // подменяем уже проставленное: «Google Chrome» читается лучше, чем
        // chrome.exe.
        if (const QString shortcut = scan.names.value(path.toLower()); !shortcut.isEmpty()) {
            entry.name = shortcut;
        }
        if (!entry.processes.contains(processName)) entry.processes << processName;
        // Путь храним в родном для системы виде: правило уходит прямо в ядро,
        // а оно на Windows знает процессы по обратным слэшам.
        const QString native = QDir::toNativeSeparators(path);
        if (!entry.executables.contains(native, Qt::CaseInsensitive)) entry.executables << native;
        // Достаточно одного «настоящего» процесса, чтобы показать приложение:
        // сам бандл лежит в /Applications, а хелперы — в его Frameworks.
        entry.userApp = entry.userApp
            || (scan.classified ? scan.userFacing.contains(path.toLower())
                                : looksLikeUserApp(path));
    }

    return groups.values();
}

QIcon DialogPerAppProxy::iconFor(const AppEntry &entry) {
    static QFileIconProvider provider;
    const QFileInfo info(entry.iconPath);
    if (!info.exists()) return {};
    return provider.icon(info);
}

DialogPerAppProxy::DialogPerAppProxy(QWidget *parent) : QDialog(parent) {
    setObjectName("fsntDialog");
    setWindowTitle(tr("Per-app proxy"));
    resize(580, 660);

    // Выбор приложений живёт в настройках, а не в профиле маршрутизации:
    // профиль пересобирается при выборе пресета и перезаписывается подпиской
    // раз в час, и выбор пропадал вместе с ним. Заодно он больше не зависит от
    // того, какой профиль сейчас выбран.
    const auto &settings = Configs::dataManager->settingsRepo;
    const auto storedProxy = Subscription::ParseAppEntries(settings->per_app_proxy_list);
    const auto storedDirect = Subscription::ParseAppEntries(settings->per_app_bypass_list);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 22, 24, 20);
    layout->setSpacing(12);

    auto *title = new QLabel(tr("Per-app proxy"), this);
    title->setObjectName("fsntDialogTitle");
    layout->addWidget(title);

    auto *hint = new QLabel(
        tr("Choose how each application is routed. The choice is kept in the settings, so it "
           "survives switching routing profiles and subscription updates."), this);
    hint->setObjectName("fsntDialogHint");
    hint->setWordWrap(true);
    layout->addWidget(hint);

    // Провайдер мог прислать свои списки приложений. Они не лежат в правилах
    // профиля и в этом окне не редактируются — но человек должен понимать,
    // почему торрент ходит мимо туннеля, хотя он такого не просил.
    const auto &policy = Subscription::ActiveProviderPolicy();
    const auto providerBypass = Subscription::ParseAppList(policy.perAppBypassList);
    const auto providerProxy = Subscription::ParseAppList(policy.perAppProxyList);
    if (!providerBypass.isEmpty() || !providerProxy.isEmpty()) {
        QStringList lines;
        if (!providerBypass.isEmpty()) {
            lines << tr("Past the VPN: %1").arg(providerBypass.join(", "));
        }
        if (!providerProxy.isEmpty()) {
            lines << tr("Through the VPN: %1").arg(providerProxy.join(", "));
        }
        auto *fromProvider = new QLabel(tr("Your provider routes these itself. %1")
                                            .arg(lines.join(" · ")), this);
        fromProvider->setObjectName("fsntDialogHint");
        fromProvider->setWordWrap(true);
        layout->addWidget(fromProvider);
    }

    StoredChoice known;
    for (const QString &p : storedProxy.names) known.byName[p] = Proxy;
    for (const QString &p : storedDirect.names) known.byName[p] = Direct;
    for (const QString &p : storedProxy.paths) known.byPath[p] = Proxy;
    for (const QString &p : storedDirect.paths) known.byPath[p] = Direct;

    m_filter = new QLineEdit(this);
    m_filter->setObjectName("fsntSearch");
    m_filter->setPlaceholderText(tr("Search applications"));
    m_filter->setClearButtonEnabled(true);
    layout->addWidget(m_filter);

    auto *systemRow = new QHBoxLayout;
    auto *systemLabel = new QLabel(tr("Show system processes"), this);
    systemLabel->setObjectName("fsntRowLabel");
    systemRow->addWidget(systemLabel);
    systemRow->addStretch();
    m_showSystem = new FsntSwitch(this);
    systemRow->addWidget(m_showSystem);
    layout->addLayout(systemRow);

    buildList(known);
    layout->addWidget(m_list, 1);

    connect(m_filter, &QLineEdit::textChanged, this, &DialogPerAppProxy::applyFilter);
    connect(m_showSystem, &FsntSwitch::toggled, this, &DialogPerAppProxy::applyFilter);
    applyFilter();

    auto *cancel = new QPushButton(tr("Cancel"), this);
    cancel->setObjectName("fsntGhost");
    cancel->setCursor(Qt::PointingHandCursor);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);

    auto *ok = new QPushButton(tr("Save"), this);
    ok->setObjectName("fsntPrimary");
    ok->setCursor(Qt::PointingHandCursor);
    ok->setDefault(true);
    connect(ok, &QPushButton::clicked, this, [this] {
        save();
        accept();
    });

    auto *buttons = new QHBoxLayout;
    buttons->addStretch();
    buttons->addWidget(cancel);
    buttons->addWidget(ok);
    layout->addLayout(buttons);

    setStyleSheet(Fsnt::BuildStyleSheet());
}

void DialogPerAppProxy::buildList(const StoredChoice &known) {
    m_entries = discoverApplications();

    // Уже настроенные приложения могли завершиться — показываем их вместе с
    // запущенными, иначе сохранение молча потеряло бы правило.
    QSet<QString> present;
    QSet<QString> presentPaths;
    for (const AppEntry &entry : m_entries) {
        for (const QString &name : entry.processes) present.insert(name);
        for (const QString &path : entry.executables) presentPaths.insert(path.toLower());
    }
    for (const QString &configured : known.byName.keys()) {
        if (present.contains(configured)) continue;
        AppEntry entry;
        entry.name = configured;
        entry.processes << configured;
        entry.userApp = true;   // раз правило есть, прятать его нельзя
        m_entries << entry;
    }
    // Путь мог задать редактор правил или прошлая версия окна. Своей строкой он
    // и остаётся: иначе «Сохранить» вернуло бы вместо него имя процесса, и
    // правило начало бы ловить одноимённые программы из других папок.
    for (const QString &configured : known.byPath.keys()) {
        if (presentPaths.contains(configured.toLower())) continue;
        AppEntry entry;
        entry.name = QFileInfo(QDir::fromNativeSeparators(configured)).fileName();
        if (entry.name.isEmpty()) entry.name = configured;
        entry.iconPath = QDir::fromNativeSeparators(configured);
        entry.executables << configured;
        entry.userApp = true;
        m_entries << entry;
    }

    std::sort(m_entries.begin(), m_entries.end(), [](const AppEntry &a, const AppEntry &b) {
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });

    m_list = new QListWidget(this);
    m_list->setObjectName("fsntServerList");
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setSelectionMode(QAbstractItemView::NoSelection);

    for (const AppEntry &entry : m_entries) {
        auto *item = new QListWidgetItem(m_list);
        item->setSizeHint(QSize(0, kAppRowHeight));

        auto *row = new QWidget(m_list);
        auto *box = new QHBoxLayout(row);
        box->setContentsMargins(10, 6, 10, 6);
        box->setSpacing(12);

        auto *icon = new QLabel(row);
        icon->setFixedSize(kAppIconSize, kAppIconSize);
        icon->setScaledContents(true);
        if (const QIcon pic = iconFor(entry); !pic.isNull()) {
            icon->setPixmap(pic.pixmap(kAppIconSize, kAppIconSize));
        }
        box->addWidget(icon);

        auto *name = new QLabel(entry.name, row);
        name->setObjectName("fsntRowLabel");
        // Длинное имя не имеет права выдавливать переключатели за край окна:
        // у списка нет горизонтальной прокрутки, и выдавленное просто пропадёт.
        name->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        name->setToolTip(entry.processes.join(QStringLiteral(", ")));
        box->addWidget(name, 1);

        // Опознавать по имени или по пути. Пункт «по пути» есть только когда
        // путь известен: у строки, восстановленной по одному имени, его нет.
        auto *match = new FsntSelect(row);
        match->setMinimumWidth(120);
        match->addItem(tr("By name"), ByName);
        if (!entry.executables.isEmpty()) match->addItem(tr("By full path"), ByPath);
        box->addWidget(match);

        auto *mode = new FsntSelect(row);
        mode->setMinimumWidth(140);
        mode->addItem(tr("Not set"), None);
        mode->addItem(tr("Through proxy"), Proxy);
        mode->addItem(tr("Direct"), Direct);
        // Режим группы — режим любого её процесса: правила у них общие.
        int current = None;
        for (const QString &process : entry.processes) {
            if (const int stored = known.byName.value(process, None); stored != None) {
                current = stored;
                break;
            }
        }
        // Путь перебивает имя: если выбор задан им, строка обязана вернуться
        // путём, иначе точное правило подменится приблизительным.
        for (const QString &path : entry.executables) {
            int stored = known.byPath.value(path, None);
            if (stored == None) {
                for (auto it = known.byPath.constBegin(); it != known.byPath.constEnd(); ++it) {
                    if (it.key().compare(path, Qt::CaseInsensitive) == 0) { stored = it.value(); break; }
                }
            }
            if (stored == None) continue;
            current = stored;
            match->setCurrentIndex(match->findData(ByPath));
            break;
        }
        mode->setCurrentIndex(current);
        box->addWidget(mode);

        // Чем опознавать — вопрос только к настроенной строке. У остальных
        // список и так длинный, и лишний переключатель в каждой строке мешает
        // читать имена.
        match->setVisible(current != None);
        connect(mode, &QComboBox::currentIndexChanged, match, [mode, match] {
            match->setVisible(mode->currentData().toInt() != None);
        });

        m_matches << match;
        m_modes << mode;
        m_list->setItemWidget(item, row);
    }
}

void DialogPerAppProxy::applyFilter() {
    const QString text = m_filter->text().trimmed();
    const bool showSystem = m_showSystem->isChecked();

    for (int row = 0; row < m_list->count() && row < m_entries.size(); ++row) {
        const AppEntry &entry = m_entries[row];
        // Настроенное приложение видно всегда: иначе правило можно потерять из виду.
        const bool configured = row < m_modes.size() && m_modes[row]->currentIndex() != None;

        const bool matchesKind = showSystem || entry.userApp || configured;
        const bool matchesText = text.isEmpty()
            || entry.name.contains(text, Qt::CaseInsensitive)
            || entry.processes.filter(text, Qt::CaseInsensitive).size() > 0;

        m_list->item(row)->setHidden(!(matchesKind && matchesText));
    }
}

void DialogPerAppProxy::save() {
    QStringList newProxy, newDirect;
    for (int row = 0; row < m_entries.size() && row < m_modes.size(); ++row) {
        const int mode = m_modes[row]->currentData().toInt();
        if (mode == None) continue;
        QStringList &target = mode == Proxy ? newProxy : newDirect;
        const bool byPath = row < m_matches.size()
                            && m_matches[row]->currentData().toInt() == ByPath
                            && !m_entries[row].executables.isEmpty();
        if (byPath) {
            for (const QString &path : m_entries[row].executables) {
                target << QString(kPathPrefix) + path;
            }
            continue;
        }
        // Строку пишем на каждый процесс приложения: маршрутизатор знает только
        // процессы и про бандлы не в курсе.
        for (const QString &process : m_entries[row].processes) {
            target << QString(kAppPrefix) + process;
        }
    }

    const auto &settings = Configs::dataManager->settingsRepo;
    settings->per_app_proxy_list = newProxy.join(QLatin1Char('\n'));
    settings->per_app_bypass_list = newDirect.join(QLatin1Char('\n'));
    settings->Save();

    MW_show_log(tr("Per-app routing updated: %1 via proxy, %2 direct")
                    .arg(newProxy.size()).arg(newDirect.size()));
}
