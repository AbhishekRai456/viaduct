/**
 * Convert a "HH:MM" time string to seconds since midnight.
 * @param {string} timeStr  e.g. "10:30"
 * @returns {number}
 */
export function timeStringToSeconds(timeStr) {
  const [h, m] = timeStr.split(':').map(Number);
  return h * 3600 + m * 60;
}

/**
 * Convert seconds since midnight to a "HH:MM" display string.
 * Handles post-midnight GTFS times (e.g. 86400+ seconds).
 * @param {number} sec
 * @returns {string}
 */
export function secondsToTimeString(sec) {
  const h = Math.floor(sec / 3600);
  const m = Math.floor((sec % 3600) / 60);
  return `${String(h).padStart(2, '0')}:${String(m).padStart(2, '0')}`;
}

/**
 * Format a duration in seconds to a human string like "1h 10m" or "45m".
 * @param {number} sec
 * @returns {string}
 */
export function formatDuration(sec) {
  const h = Math.floor(sec / 3600);
  const m = Math.floor((sec % 3600) / 60);
  if (h > 0) return `${h}h ${m}m`;
  return `${m}m`;
}