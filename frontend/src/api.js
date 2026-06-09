const API_BASE = import.meta.env.VITE_API_URL || 'http://localhost:3001';

/**
 * POST /route
 * @param {number} fromLat
 * @param {number} fromLon
 * @param {number} toLat
 * @param {number} toLon
 * @param {number} departSec  : seconds since midnight
 * @param {number[]} blocked  : array of stop node indices
 * @returns {Promise<object>} : engine response
 */
export async function fetchRoute(fromLat, fromLon, toLat, toLon, departSec, blocked = []) {
  const res = await fetch(`${API_BASE}/route`, {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({
      from_lat:   fromLat,
      from_lon:   fromLon,
      to_lat:     toLat,
      to_lon:     toLon,
      depart_sec: departSec,
      blocked,
    }),
  });

  if (!res.ok) {
    const body = await res.json().catch(() => ({}));
    throw new Error(body.error || `HTTP ${res.status}`);
  }

  return res.json();
}