#include "haversine.hpp"
#include <cmath>

namespace gtfs {

double haversine(double lat1_deg, double lon1_deg,
                 double lat2_deg, double lon2_deg)
{
    constexpr double R       = 6'371'000.0; // Earth radius in metres
    constexpr double DEG2RAD = 3.14159265358979323846 / 180.0;

    const double phi1 = lat1_deg * DEG2RAD;
    const double phi2 = lat2_deg * DEG2RAD;
    const double dphi = (lat2_deg - lat1_deg) * DEG2RAD;
    const double dlam = (lon2_deg - lon1_deg) * DEG2RAD;

    const double a = std::sin(dphi / 2.0) * std::sin(dphi / 2.0)
                   + std::cos(phi1) * std::cos(phi2)
                   * std::sin(dlam / 2.0) * std::sin(dlam / 2.0);

    return R * 2.0 * std::atan2(std::sqrt(a), std::sqrt(1.0 - a));
}

} // namespace gtfs