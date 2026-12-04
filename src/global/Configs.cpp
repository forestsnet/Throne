#include "include/global/Configs.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>

#include "include/global/Logger.hpp"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QStandardPaths>
#include <utility>
#include <include/api/RPC.h>

#include "include/configs/sub/ProviderPolicy.hpp"
#include "include/database/GroupsRepo.h"
#include "include/database/MarkersRepo.h"
#include "include/database/RoutesRepo.h"
#include "include/database/entities/RouteProfile.h"
#include "include/scanner/DefaultIpLists.h"


#ifdef Q_OS_WIN
#include "include/sys/windows/guihelper.h"
#else
#ifdef Q_OS_LINUX
#include <include/sys/linux/LinuxCap.h>
#endif
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#endif

namespace Configs {
    namespace {
        // Переезд выбора приложений из профилей маршрутизации в настройки.
        //
        // Окно выбора приложений писало через UpdateSimpleRules, то есть в те же
        // правила, что показывает поле простых правил расширенного редактора:
        // хранилище у них было одно, и отличить одно от другого нельзя. Поэтому
        // переезжают обе записи сразу — иначе половина выбора осталась бы в
        // профиле, который перезапишет подписка.
        //
        // Строки по процессам, набранные в редакторе после переезда, остаются в
        // профиле и работают оттуда: внешний слой собирает и правила профиля, и
        // списки из настроек.
        void MovePerAppRulesToSettings() {
            const auto &settings = dataManager->settingsRepo;
            QStringList proxy = settings->per_app_proxy_list.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
            QStringList bypass = settings->per_app_bypass_list.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
            int moved = 0;

            for (const int id : dataManager->routesRepo->GetAllRouteProfileIds()) {
                auto profile = dataManager->routesRepo->GetRouteProfile(id);
                if (profile == nullptr) continue;
                QList<std::shared_ptr<RouteRule>> kept;
                bool changed = false;
                for (const auto &rule : profile->Rules) {
                    if (rule == nullptr) continue;
                    const bool toProxy = rule->type == simpleProcessNameProxy || rule->type == simpleProcessPathProxy;
                    const bool toDirect = rule->type == simpleProcessNameBypass || rule->type == simpleProcessPathBypass;
                    if (!toProxy && !toDirect) {
                        kept << rule;
                        continue;
                    }
                    auto &target = toProxy ? proxy : bypass;
                    for (const QString &name : rule->process_name) {
                        const QString line = QStringLiteral("processName:") + name;
                        if (!target.contains(line, Qt::CaseInsensitive)) target << line;
                    }
                    for (const QString &path : rule->process_path) {
                        const QString line = QStringLiteral("processPath:") + path;
                        if (!target.contains(line, Qt::CaseInsensitive)) target << line;
                    }
                    changed = true;
                    ++moved;
                }
                if (!changed) continue;
                profile->Rules = kept;
                dataManager->routesRepo->Save(profile);
            }

            if (moved == 0) return;
            settings->per_app_proxy_list = proxy.join(QLatin1Char('\n'));
            settings->per_app_bypass_list = bypass.join(QLatin1Char('\n'));
            settings->Save();
            LOG_INFO(QString("moved %1 per-app rule(s) out of routing profiles into settings").arg(moved));
        }
    } // namespace

    void initDB(const std::string& dbPath) {
        dataManager = new DatabaseManager(dbPath);

        // Учётные данные группы закрыты её собственной политикой, а не тем,
        // запущен ли сейчас её профиль: иначе замок снимался бы нажатием
        // «отключить». Слой политики базы не знает, поэтому чтение даём ему мы.
        Subscription::SetStoredPolicyLookup([](const int gid) {
            const auto group = dataManager->groupsRepo->GetGroup(gid);
            if (group == nullptr) return Subscription::ProviderPolicy{};
            return Subscription::DeserializeProviderPolicy(group->provider_policy_json);
        });

        if (dataManager->groupsRepo->GetAllGroupIds().empty()) {
            auto defaultGroup = GroupsRepo::NewGroup();
            defaultGroup->name = QObject::tr("Default");
            dataManager->groupsRepo->AddGroup(defaultGroup);
        }
        // The window repairs this when it lists the groups; without one (headless) imports would target no group.
        if (dataManager->groupsRepo->CurrentGroup() == nullptr) {
            if (const auto order = dataManager->groupsRepo->GetGroupsTabOrder(); !order.isEmpty()) {
                dataManager->settingsRepo->current_group = order.first();
                dataManager->settingsRepo->Save();
            }
        }
        if (dataManager->routesRepo->GetAllRouteProfileIds().empty()) {
            auto defaultRoute = RouteProfile::GetDefaultChain();
            dataManager->routesRepo->AddRouteProfile(defaultRoute);
            // Устанавливаем созданный дефолтный маршрут как текущий
            dataManager->settingsRepo->current_route_id = defaultRoute->id;
            dataManager->settingsRepo->Save();
        }
        // Once only, so lists the user deleted stay deleted.
        if (!dataManager->markersRepo->IsMarked(Markers::DefaultIpLists)) {
            Scanner::DefaultIpLists::EnsureAll();
            dataManager->markersRepo->Mark(Markers::DefaultIpLists);
        }
        // Выбор приложений переехал из профилей маршрутизации в настройки:
        // в профиле он пропадал при выборе пресета и при обновлении подписки.
        // Переносим то, что люди уже настроили, иначе новая версия встретит их
        // пустым окном.
        if (!dataManager->markersRepo->IsMarked(Markers::PerAppToSettings)) {
            MovePerAppRulesToSettings();
            dataManager->markersRepo->Mark(Markers::PerAppToSettings);
        }
    }

#ifdef Q_OS_LINUX
    QString AppImageCoreDir() {
        return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/core";
    }

    bool RunningFromAppImage() {
        // AppImage выставляет эту переменную сам; ничего другого, по чему бы
        // отличить запуск из образа, у нас нет.
        return qEnvironmentVariableIsSet("APPIMAGE");
    }

    void PrepareAppImageCore() {
        if (!RunningFromAppImage()) return;

        // Образ примонтирован только для чтения и с nosuid: setuid на ядро
        // внутри него поставить нельзя, а без setuid не поднять TUN. Поэтому
        // ядро и его таблицы живут рядом с настройками, снаружи образа.
        const QString target = AppImageCoreDir();
        QDir().mkpath(target);

        const QString source = QCoreApplication::applicationDirPath();
        for (const QString &name : {QStringLiteral("ThroneCore"), QStringLiteral("geoip.dat"),
                                    QStringLiteral("geosite.dat")}) {
            const QFileInfo from(source + "/" + name);
            if (!from.exists()) continue;
            const QFileInfo to(target + "/" + name);
            // Тот же файл трогать незачем: после обновления образа размер или
            // время меняются, и копия обновляется вместе с ним — но setuid при
            // этом слетает, и права придётся выдать заново.
            if (to.exists() && to.size() == from.size() && to.lastModified() >= from.lastModified()) continue;
            QFile::remove(to.absoluteFilePath());
            if (!QFile::copy(from.absoluteFilePath(), to.absoluteFilePath())) {
                LOG_WARN(QString("could not place %1 next to the settings").arg(name));
                continue;
            }
            if (name == QStringLiteral("ThroneCore")) {
                QFile::setPermissions(to.absoluteFilePath(),
                                      QFile::permissions(to.absoluteFilePath()) | QFileDevice::ExeOwner |
                                          QFileDevice::ExeGroup | QFileDevice::ExeOther);
            }
        }
    }
#endif

    QString FindCoreRealPath() {
#ifdef NKR_CORE_IN_PATH
        // Packaged installs may launch the core through a privilege wrapper on PATH (NixOS security wrappers).
        const auto wrapped = QStandardPaths::findExecutable("ThroneCore");
        if (!wrapped.isEmpty()) return wrapped;
#endif
#ifdef Q_OS_LINUX
        if (RunningFromAppImage()) return AppImageCoreDir() + "/ThroneCore";
#endif
        auto fn = QCoreApplication::applicationDirPath() + "/ThroneCore";
#ifdef Q_OS_WIN
        fn += ".exe";
#endif
        auto fi = QFileInfo(fn);
        QString path;
        if (fi.isSymLink()) path =  fi.symLinkTarget();
        path = fn;
#ifdef Q_OS_WIN
        path.replace("/", "\\");
#endif
        return path;
    }

    short isAdminCache = -1;

    bool isSetuidSet(const std::string& path) {
#ifdef Q_OS_MACOS
        struct stat fileInfo;

        if (stat(path.c_str(), &fileInfo) != 0) {
            return false;
        }

        if (fileInfo.st_mode & S_ISUID) {
            return true;
        } else {
            return false;
        }
#else
        return false;
#endif
    }

    // IsAdmin 主要判断：有无权限启动 Tun
    bool IsAdmin(bool forceRenew) {
        if (isAdminCache >= 0 && !forceRenew) return isAdminCache;

        bool admin = false;
#ifdef Q_OS_WIN
        admin = Windows_IsInAdmin();
        Configs::dataManager->settingsRepo->windows_set_admin = admin;
#else
        // Unknown until the core answers; caching that would pin "not elevated" for the session.
        if (API::defaultClient == nullptr || !API::defaultClient->IsConnected()) return false;
        bool ok;
        const auto info = API::defaultClient->Privileges(&ok);
        if (!ok) return false;
        admin = info.privileged;
        SetKnownCapabilities(info);
#endif
        isAdminCache = admin;
        return admin;
    }

    std::optional<bool> KnownAdmin() {
        if (isAdminCache >= 0) return isAdminCache != 0;
#ifdef Q_OS_WIN
        // Local and cheap; unlike IsAdmin it leaves windows_set_admin alone.
        return Windows_IsInAdmin();
#else
        return std::nullopt;
#endif
    }

    void SetKnownAdmin(bool admin) {
        isAdminCache = admin ? 1 : 0;
    }

    namespace {
        std::optional<API::PrivilegeInfo> configsKnownCapabilities;
    } // namespace

    std::optional<API::PrivilegeInfo> KnownCapabilities() {
        return configsKnownCapabilities;
    }

    void SetKnownCapabilities(const API::PrivilegeInfo &info) {
        configsKnownCapabilities = info;
    }

    void RefreshStaleTunDevice(int timeoutMs) {
#ifdef Q_OS_WIN
        Q_UNUSED(timeoutMs);
#else
        // Only the device can appear later; a running core never gains CAP_NET_ADMIN.
        const auto caps = KnownCapabilities();
        if (!caps || caps->tunDevice != false) return;
        if (API::defaultClient == nullptr || !API::defaultClient->IsConnected()) return;
        bool ok = false;
        const auto info = API::defaultClient->Privileges(&ok, timeoutMs);
        if (!ok) return;
        SetKnownAdmin(info.privileged);
        SetKnownCapabilities(info);
#endif
    }

    namespace {
        QString basePathOverride;
        QString configPathOverride;
    } // namespace

    bool ResumingAfterUpdate() {
        static const bool resuming = [] {
            auto &settings = Configs::dataManager->settingsRepo;
            if (!settings->resume_after_update) return false;
            settings->resume_after_update = false;
            settings->Save();
            LOG_INFO("resuming after an update: connecting once as if start-on-launch were on");
            return true;
        }();
        return resuming;
    }

    void SetConfigPath(const QString &path) {
        configPathOverride = path;
    }

    QString GetConfigPath() {
        if (!configPathOverride.isEmpty()) return configPathOverride;
        return GetBasePath();
    }

    void SetBasePath(const QString &path) {
        basePathOverride = path;
    }

    QString GetBasePath() {
        if (!basePathOverride.isEmpty()) return basePathOverride;
        if (Configs::dataManager->settingsRepo->flag_use_appdata) return QStandardPaths::writableLocation(
              QStandardPaths::AppConfigLocation);
        return QCoreApplication::applicationDirPath();
    }
} // namespace Configs
