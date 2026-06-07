#pragma once

namespace gtfs {

// Returns the great-circle distance in meters between two WGS-84 coordinates.
double haversine(double lat1_deg, double lon1_deg,
                 double lat2_deg, double lon2_deg);

} // namespace gtfs