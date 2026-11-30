#pragma once

#include "core/data/MarketData.h"

#include <QVector>

#include <cmath>
#include <optional>

namespace oqt::application {

struct MovingAveragePoint {
    QDateTime timestamp;
    std::optional<double> value;
};

struct MovingAverageSeries {
    QString name;
    qsizetype period = 0;
    QVector<MovingAveragePoint> points;
};

// Pure, deterministic calculations over the supplied bar order. A non-finite
// close breaks the current window; the next valid run must warm up again.
// EMA is seeded with the SMA of the first complete valid window in each run.
class MarketMovingAverages final {
public:
    static constexpr qsizetype kMaximumPeriod = 5000;

    [[nodiscard]] static std::optional<MovingAverageSeries> sma(
        const QVector<oqt::data::CanonicalMarketBar>& bars,
        qsizetype period, QString* errorMessage = nullptr) {
        if (!validPeriod(period, errorMessage)) return std::nullopt;

        MovingAverageSeries result;
        result.name = QStringLiteral("SMA(%1)").arg(period);
        result.period = period;
        result.points.reserve(bars.size());

        QVector<double> window;
        window.reserve(period);
        long double sum = 0.0L;
        for (const auto& bar : bars) {
            MovingAveragePoint point{bar.timestamp, std::nullopt};
            if (!std::isfinite(bar.close)) {
                window.clear();
                sum = 0.0;
            } else {
                window.append(bar.close);
                sum += static_cast<long double>(bar.close);
                if (window.size() > period) {
                    sum -= static_cast<long double>(window.takeFirst());
                }
                if (!std::isfinite(sum)) {
                    window.clear();
                    sum = 0.0L;
                } else if (window.size() == period) {
                    const double value = static_cast<double>(sum / static_cast<long double>(period));
                    if (std::isfinite(value)) point.value = value;
                    else { window.clear(); sum = 0.0L; }
                }
            }
            result.points.append(point);
        }
        if (errorMessage) errorMessage->clear();
        return result;
    }

    [[nodiscard]] static std::optional<MovingAverageSeries> ema(
        const QVector<oqt::data::CanonicalMarketBar>& bars,
        qsizetype period, QString* errorMessage = nullptr) {
        if (!validPeriod(period, errorMessage)) return std::nullopt;

        MovingAverageSeries result;
        result.name = QStringLiteral("EMA(%1)").arg(period);
        result.period = period;
        result.points.reserve(bars.size());

        QVector<double> seed;
        seed.reserve(period);
        double previous = 0.0;
        const double alpha = 2.0 / (static_cast<double>(period) + 1.0);
        for (const auto& bar : bars) {
            MovingAveragePoint point{bar.timestamp, std::nullopt};
            if (!std::isfinite(bar.close)) {
                seed.clear();
                previous = 0.0;
            } else if (seed.size() < period) {
                seed.append(bar.close);
                if (seed.size() == period) {
                    long double sum = 0.0L;
                    for (const double value : seed) sum += static_cast<long double>(value);
                    previous = static_cast<double>(sum / static_cast<long double>(period));
                    if (std::isfinite(previous)) point.value = previous;
                    else seed.clear();
                }
            } else {
                const double value = alpha * bar.close + (1.0 - alpha) * previous;
                if (std::isfinite(value)) {
                    previous = value;
                    point.value = value;
                } else {
                    seed.clear();
                    previous = 0.0;
                }
            }
            result.points.append(point);
        }
        if (errorMessage) errorMessage->clear();
        return result;
    }

private:
    static bool validPeriod(qsizetype period, QString* errorMessage) {
        if (period < 1 || period > kMaximumPeriod) {
            if (errorMessage) {
                *errorMessage = QStringLiteral("Moving-average period must be between 1 and %1")
                                    .arg(kMaximumPeriod);
            }
            return false;
        }
        return true;
    }
};

} // namespace oqt::application
