#include <algorithm>

#include "include/ui/setting/dialog_per_app_proxy.h"

#include <QDir>
#include <QFileIconProvider>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QSet>
#include <QPushButton>
#include <QVBoxLayout>

#include "include/configs/sub/ProviderPolicy.hpp"
#include "include/database/RoutesRepo.h"
#include "include/database/entities/RouteProfile.h"
#include "include/global/Configs.hpp"
#include "include/sys/AppInventory.hpp"
#include "include/global/Utils.hpp"
#include "include/ui/fsnt/FsntControls.h"
#include "include/ui/fsnt/FsntTheme.hpp"

namespace {
    constexpr auto kAppPrefix = "processName:";
    constexpr auto kPathPrefix = "processPath:";
    constexpr int kAppIconSize = 30;
    constexpr int kAppRowHeight = 52;
} // namespace

QIcon DialogPerAppProxy::iconFor(const Sys::DiscoveredApp &entry) {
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
    m_entries = Sys::DiscoverApplications();

    // Уже настроенные приложения могли завершиться — показываем их вместе с
    // запущенными, иначе сохранение молча потеряло бы правило.
    QSet<QString> present;
    QSet<QString> presentPaths;
    for (const Sys::DiscoveredApp &entry : m_entries) {
        for (const QString &name : entry.processes) present.insert(name);
        for (const QString &path : entry.executables) presentPaths.insert(path.toLower());
    }
    for (const QString &configured : known.byName.keys()) {
        if (present.contains(configured)) continue;
        Sys::DiscoveredApp entry;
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
        Sys::DiscoveredApp entry;
        entry.name = QFileInfo(QDir::fromNativeSeparators(configured)).fileName();
        if (entry.name.isEmpty()) entry.name = configured;
        entry.iconPath = QDir::fromNativeSeparators(configured);
        entry.executables << configured;
        entry.userApp = true;
        m_entries << entry;
    }

    std::sort(m_entries.begin(), m_entries.end(), [](const Sys::DiscoveredApp &a, const Sys::DiscoveredApp &b) {
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });

    m_list = new QListWidget(this);
    m_list->setObjectName("fsntServerList");
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setSelectionMode(QAbstractItemView::NoSelection);

    for (const Sys::DiscoveredApp &entry : m_entries) {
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
        const Sys::DiscoveredApp &entry = m_entries[row];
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
