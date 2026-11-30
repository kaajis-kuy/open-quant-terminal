#pragma once

#include "application/MarketMomentumIndicators.h"
#include "application/MarketPriceChannelIndicators.h"
#include "application/MarketTrendIndicators.h"
#include "application/MarketVolatilityIndicators.h"
#include "application/MarketVolumeIndicators.h"

namespace oqt::application {

class MarketTechnicalIndicators final {
public:
    [[nodiscard]] static IndicatorResult calculate(
        const QVector<oqt::data::CanonicalMarketBar>& bars,
        const IndicatorInstanceConfig& config) {
        const auto definition = TechnicalIndicatorRegistry::find(config.indicatorId);
        if (!definition) {
            IndicatorResult result;
            result.instanceId = config.instanceId;
            result.indicatorId = config.indicatorId;
            result.status = IndicatorResultStatus::InvalidInput;
            result.message = QStringLiteral("Unknown indicator id");
            return result;
        }
        switch (definition->category) {
        case IndicatorCategory::Trend:
            return MarketTrendIndicators::calculate(bars, config);
        case IndicatorCategory::Momentum:
            return MarketMomentumIndicators::calculate(bars, config);
        case IndicatorCategory::Volatility:
            return MarketVolatilityIndicators::calculate(bars, config);
        case IndicatorCategory::Volume:
            return MarketVolumeIndicators::calculate(bars, config);
        case IndicatorCategory::PriceChannel:
            return MarketPriceChannelIndicators::calculate(bars, config);
        default: {
            IndicatorResult result;
            result.instanceId = config.instanceId;
            result.indicatorId = config.indicatorId;
            result.status = IndicatorResultStatus::InvalidInput;
            result.message = QStringLiteral("Indicator category is not implemented by this calculator");
            return result;
        }
        }
    }

    [[nodiscard]] static QVector<IndicatorResult> calculateMany(
        const QVector<oqt::data::CanonicalMarketBar>& bars,
        const QVector<IndicatorInstanceConfig>& configurations) {
        QVector<IndicatorResult> results;
        results.reserve(configurations.size());
        for (const auto& config : configurations) {
            if (config.enabled) results.append(calculate(bars, config));
        }
        return results;
    }
};

} // namespace oqt::application
