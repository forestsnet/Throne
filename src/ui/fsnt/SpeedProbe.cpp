#include "include/ui/fsnt/SpeedProbe.hpp"

#include <QCoreApplication>
#include <QMetaObject>
#include <QObject>

#include "include/database/ProfilesRepo.h"
#include "include/database/SettingsRepo.h"
#include "include/engine/EngineControl.h"
#include "include/engine/EngineHost.h"
#include "include/global/Configs.hpp"

namespace Fsnt {
    namespace {
        // Что ядро записало в профиль по итогу замера. Оно кладёт «N/A» там, где
        // замер не удался, и это единственный след ошибки, который до нас доходит:
        // runSpeedTests о причине не рассказывает, она уходит в журнал.
        SpeedResult readBackResult(const int profileId) {
            SpeedResult result;
            const auto profile = Configs::dataManager->profilesRepo->GetProfile(profileId);
            if (profile == nullptr) {
                result.error = QObject::tr("The server is gone from the list.");
                return result;
            }
            const auto unknown = [](const QString &value) {
                return value.isEmpty() || value == QStringLiteral("N/A");
            };
            if (unknown(profile->dl_speed) && unknown(profile->ul_speed)) {
                result.error = QObject::tr("The measurement did not finish. The log says why.");
                return result;
            }
            if (!unknown(profile->dl_speed)) result.download = profile->dl_speed;
            if (!unknown(profile->ul_speed)) result.upload = profile->ul_speed;
            return result;
        }
    } // namespace

    bool MeasureCurrentSpeed(const std::function<void(const SpeedResult &)> &done) {
        auto *engine = Engine::host();
        if (engine == nullptr) return false;

        const auto &settings = Configs::dataManager->settingsRepo;
        // Мерить нечего, пока туннель не поднят: ядро в этом случае ищет текущий
        // профиль, не находит и молча не делает ничего.
        if (!settings->core_running || settings->started_id < 0) return false;
        const int profileId = settings->started_id;

        // Колбэк движка приходит с потока замера, а читать профиль и рисовать
        // можно только из главного.
        return engine->runCurrentSpeedTest([profileId, done] {
            if (!done) return;
            QMetaObject::invokeMethod(QCoreApplication::instance(), [profileId, done] {
                done(readBackResult(profileId));
            }, Qt::QueuedConnection);
        });
    }
} // namespace Fsnt
