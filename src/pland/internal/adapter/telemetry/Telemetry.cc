#include "Telemetry.h"
#include "pland/BuildInfo.h"
#include "pland/land/Config.h"

#include <ll-bstats/bstats/Charts.h>
#include <ll/api/Versions.h>
#include <ll/api/service/Bedrock.h>

#include "mc/world/actor/player/Player.h"
#include "mc/world/level/Level.h"

#include <magic_enum.hpp>
#include <string>
#include <string_view>

namespace land::internal::adapter {

Telemetry::Telemetry() : ll_bstats::Telemetry(27389, std::string{BuildInfo::kBuildTag}) {}

constexpr std::string_view kLeviLaminaVersionChartId = "levilamina_version";
constexpr std::string_view kVariantChartId           = "variant";
constexpr std::string_view kPlayerPlatformChartId    = "player_platform";
constexpr std::string_view kDrawBackendChartId       = "draw_backend";
constexpr std::string_view kEconomyBackendChartId    = "economy_backend";

void Telemetry::initCharts() {
    ll_bstats::Telemetry::initCharts();

    addCustomChart<ll_bstats::SimplePieData>(kLeviLaminaVersionChartId, ll::getLoaderVersion().to_string(), nullptr);
    addCustomChart<ll_bstats::SimplePieData>(kVariantChartId, BuildInfo::kBuildVariant.data(), nullptr);
    addCustomChart<ll_bstats::SimplePieData>(
        kDrawBackendChartId,
        std::string{magic_enum::enum_name(ConfigProvider::getDrawConfig().backend)},
        nullptr
    );
    addCustomChart<ll_bstats::SimplePieData>(
        kEconomyBackendChartId,
        std::string{magic_enum::enum_name(ConfigProvider::cfg.economy.backend)},
        nullptr
    );

    addCustomChart<ll_bstats::AdvancedPieData>(kPlayerPlatformChartId, {}, [](ll_bstats::CustomChart& chart) {
        if (!chart.hold<ll_bstats::AdvancedPieData>()) [[unlikely]] {
            return;
        }
        auto& pie       = chart.get<ll_bstats::AdvancedPieData>();
        auto& platforms = pie.values;

        platforms.clear();
        ll::service::getLevel().transform([&platforms](auto& level) {
            level.forEachPlayer([&platforms](Player& player) {
                std::string platformName = std::string{magic_enum::enum_name(player.mBuildPlatform)};
                ++platforms[platformName];
                return true;
            });
            return true;
        });
    });
}

void Telemetry::collect() {
    // mNeedUpdateConfigData 需要原子操作，不能每个 chart 都注册独立的 updater 挨个操作 mNeedUpdateConfigData
    if (mNeedUpdateConfigData.exchange(false, std::memory_order_acq_rel)) {
        if (auto chart = this->getCustomChart(kDrawBackendChartId)) {
            if (chart->hold<ll_bstats::SimplePieData>()) {
                chart->get<ll_bstats::SimplePieData>().value =
                    std::string{magic_enum::enum_name(ConfigProvider::getDrawConfig().backend)};
            }
        }
        if (auto chart = this->getCustomChart(kEconomyBackendChartId)) {
            if (chart->hold<ll_bstats::SimplePieData>()) {
                chart->get<ll_bstats::SimplePieData>().value =
                    std::string{magic_enum::enum_name(ConfigProvider::cfg.economy.backend)};
            }
        }
    }

    ll_bstats::Telemetry::collect();
}


} // namespace land::internal::adapter
