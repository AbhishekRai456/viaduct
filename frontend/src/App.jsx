import React, { useState, useCallback, useRef } from 'react'
import {
  MapContainer,
  TileLayer,
  Marker,
  Polyline,
  Popup,
  useMapEvents,
} from 'react-leaflet'
import L from 'leaflet'
import { fetchRoute } from './api.js'
import { timeStringToSeconds, secondsToTimeString, formatDuration } from './utils.js'

// Fix Leaflet's default icon paths in Vite by overriding with explicit imports
import markerIcon2x   from 'leaflet/dist/images/marker-icon-2x.png'
import markerIcon     from 'leaflet/dist/images/marker-icon.png'
import markerShadow   from 'leaflet/dist/images/marker-shadow.png'

delete L.Icon.Default.prototype._getIconUrl
L.Icon.Default.mergeOptions({
  iconUrl:       markerIcon,
  iconRetinaUrl: markerIcon2x,
  shadowUrl:     markerShadow,
})

// Custom marker icons
const iconA = new L.Icon({
  iconUrl:       markerIcon,
  iconRetinaUrl: markerIcon2x,
  shadowUrl:     markerShadow,
  iconSize:    [25, 41],
  iconAnchor:  [12, 41],
  popupAnchor: [1, -34],
  shadowSize:  [41, 41],
  className:   'marker-origin',
})

const iconB = new L.Icon({
  iconUrl:       markerIcon,
  iconRetinaUrl: markerIcon2x,
  shadowUrl:     markerShadow,
  iconSize:    [25, 41],
  iconAnchor:  [12, 41],
  popupAnchor: [1, -34],
  shadowSize:  [41, 41],
  className:   'marker-dest',
})

const iconStop = new L.Icon({
  iconUrl:       markerIcon,
  iconRetinaUrl: markerIcon2x,
  shadowUrl:     markerShadow,
  iconSize:    [18, 30],
  iconAnchor:  [9, 30],
  popupAnchor: [0, -30],
  shadowSize:  [30, 30],
})

// Separate component because useMapEvents must be inside <MapContainer>
function MapClickHandler({ onClick }) {
  useMapEvents({ click: (e) => onClick(e.latlng) })
  return null
}

// State machine constants
const STATE = {
  IDLE:        'idle',
  SELECTING_B: 'selecting',
  LOADING:     'loading',
  RESULT:      'result',
  ERROR:       'error',
}

// Default to London area (synthetic GTFS data)
const DEFAULT_CENTER = [51.5074, -0.1278]
const DEFAULT_ZOOM   = 12

export default function App() {
  const [appState, setAppState] = useState(STATE.IDLE)

  // Map selection
  const [pointA, setPointA]   = useState(null)
  const [pointB, setPointB]   = useState(null)

  // Engine route result
  const [routeResult, setRouteResult] = useState(null)

  // Blocked stop indices (persists across re-queries)
  const [blocked, setBlocked] = useState([])

  // Departure time string (HH:MM)
  const [departTime, setDepartTime] = useState('10:00')

  const [errorMsg, setErrorMsg] = useState('')

  // Refs to bypass stale closures
  const blockedRef    = useRef(blocked)
  const departTimeRef = useRef(departTime)
  const pointARef     = useRef(pointA)
  const pointBRef     = useRef(pointB)

  // Sync refs on render
  blockedRef.current    = blocked
  departTimeRef.current = departTime
  pointARef.current     = pointA
  pointBRef.current     = pointB

  // Map click handler
  const handleMapClick = useCallback((latlng) => {
    const current = appState

    if (current === STATE.IDLE) {
        setPointA(latlng)
        pointARef.current = latlng
        setAppState(STATE.SELECTING_B)
        return
    }

    if (current === STATE.SELECTING_B) {
        setPointB(latlng)
        pointBRef.current = latlng
        runQueryWithRefs(pointARef.current, latlng)
        return
    }

    // Reset and start over if clicking while in result or error state
    if (current === STATE.RESULT || current === STATE.ERROR) {
        setPointA(latlng)
        pointARef.current = latlng
        setPointB(null)
        setBlocked([])
        blockedRef.current = []
        setRouteResult(null)
        setAppState(STATE.SELECTING_B)
    }
    }, [appState])

  // Query runner
  const runQueryWithRefs = useCallback(async (from, to) => {
    const currentBlocked    = blockedRef.current
    const currentDepartTime = departTimeRef.current

    setAppState(STATE.LOADING)
    setErrorMsg('')
    setRouteResult(null)

    try {
        const departSec = timeStringToSeconds(currentDepartTime)
        const result = await fetchRoute(
        from.lat, from.lng,
        to.lat,   to.lng,
        departSec,
        currentBlocked,
        )

        if (result.found) {
        setRouteResult(result)
        setAppState(STATE.RESULT)
        } else {
        setErrorMsg(result.error || 'No route found')
        setAppState(STATE.ERROR)
        }
    } catch (err) {
        setErrorMsg(err.message)
        setAppState(STATE.ERROR)
    }
    }, [])

  // Block/unblock a stop
  // Using array position as a proxy for the C++ node index here.
  // In a real feed, expose stop_index directly from the C++ serializer.
  const toggleBlock = useCallback((stopIndex) => {
    setBlocked(prev => {
        const next = prev.includes(stopIndex)
        ? prev.filter(i => i !== stopIndex)
        : [...prev, stopIndex]
        blockedRef.current = next
        return next
    })
    }, [])

  // Re-run query when clicking recalculate
  const recalculate = useCallback(() => {
    if (pointARef.current && pointBRef.current) {
        runQueryWithRefs(pointARef.current, pointBRef.current)
    }
    }, [runQueryWithRefs])

  // Reset state
  const reset = useCallback(() => {
    setAppState(STATE.IDLE)
    setPointA(null)
    setPointB(null)
    setRouteResult(null)
    setBlocked([])
    setErrorMsg('')
  }, [])

  // Derived display values
  const polylinePositions = routeResult
    ? routeResult.route.map(s => [s.lat, s.lon])
    : []

  const statusLabel = {
    [STATE.IDLE]:        'Click map to set origin',
    [STATE.SELECTING_B]: 'Now click destination',
    [STATE.LOADING]:     'Routing…',
    [STATE.RESULT]:      'Route found',
    [STATE.ERROR]:       'No route',
  }[appState]

  return (
    <div className="app">
      <header className="header">
        <h1>GTFS Transit Router</h1>
        <span className="subtitle">C++ Dijkstra Engine</span>
        <div style={{ marginLeft: 'auto' }}>
          <span className={`status-pill ${appState}`}>
            <span className={`status-dot ${appState === STATE.LOADING ? 'pulse' : ''}`} />
            {statusLabel}
          </span>
        </div>
      </header>

      <div className="main">
        <div className="map-container">
          <MapContainer
            center={DEFAULT_CENTER}
            zoom={DEFAULT_ZOOM}
            style={{ height: '100%', width: '100%' }}
          >
            <TileLayer
              attribution='&copy; <a href="https://www.openstreetmap.org/copyright">OpenStreetMap</a>'
              url="https://{s}.tile.openstreetmap.org/{z}/{x}/{y}.png"
            />

            <MapClickHandler onClick={handleMapClick} />

            {pointA && (
              <Marker position={pointA} icon={iconA}>
                <Popup>Origin</Popup>
              </Marker>
            )}

            {pointB && (
              <Marker position={pointB} icon={iconB}>
                <Popup>Destination</Popup>
              </Marker>
            )}

            {polylinePositions.length > 1 && (
              <Polyline
                positions={polylinePositions}
                pathOptions={{ color: '#818cf8', weight: 4, opacity: 0.85 }}
              />
            )}

            {routeResult && routeResult.route.map((stop, idx) => (
              <Marker
                key={stop.stop_id}
                position={[stop.lat, stop.lon]}
                icon={iconStop}
              >
                <Popup>
                  <strong>{stop.stop_name}</strong><br />
                  Arrive: {secondsToTimeString(stop.arrival_sec)}<br />
                  <small style={{ color: '#888' }}>Index {idx} — click sidebar to block</small>
                </Popup>
              </Marker>
            ))}
          </MapContainer>

          {(appState === STATE.IDLE || appState === STATE.SELECTING_B) && (
            <div className="map-hint">
              {appState === STATE.IDLE
                ? '🟢 Click to set origin'
                : '🔴 Click to set destination'}
            </div>
          )}
        </div>

        <aside className="sidebar">
          <div className="sidebar-section">
            <h2>Controls</h2>

            <div className="instruction">
              {appState === STATE.IDLE &&
                <span><strong>Step 1:</strong> Click the map to set your origin stop.</span>}
              {appState === STATE.SELECTING_B &&
                <span><strong>Step 2:</strong> Click the map to set your destination.</span>}
              {appState === STATE.LOADING &&
                <span>Querying C++ engine…</span>}
              {appState === STATE.RESULT &&
                <span>Route found. Click a stop below to block it, then recalculate.</span>}
              {appState === STATE.ERROR &&
                <span>No route found. Try unblocking stops or changing departure time.</span>}
            </div>

            <div className="time-row">
              <label>Depart</label>
              <input
                type="time"
                value={departTime}
                onChange={e => setDepartTime(e.target.value)}
                disabled={appState === STATE.LOADING}
              />
            </div>

            <button
              className="btn btn-ghost"
              onClick={reset}
              disabled={appState === STATE.LOADING}
            >
              Reset
            </button>

            {(appState === STATE.RESULT || appState === STATE.ERROR) && (
              <button
                className="btn btn-primary"
                onClick={recalculate}
                disabled={appState === STATE.LOADING}
              >
                Recalculate
              </button>
            )}
          </div>

          {appState === STATE.RESULT && routeResult && (
            <div className="sidebar-section">
              <h2>Route Stats</h2>
              <div className="stats-grid">
                <div className="stat-card">
                  <div className="stat-value">{formatDuration(routeResult.total_time_sec)}</div>
                  <div className="stat-label">Total time</div>
                </div>
                <div className="stat-card">
                  <div className="stat-value">{routeResult.route.length}</div>
                  <div className="stat-label">Stops</div>
                </div>
                <div className="stat-card">
                  <div className="stat-value">{routeResult.engine_ms}ms</div>
                  <div className="stat-label">Engine latency</div>
                </div>
                <div className="stat-card">
                  <div className="stat-value">{blocked.length}</div>
                  <div className="stat-label">Blocked stops</div>
                </div>
              </div>
            </div>
          )}

          {appState === STATE.ERROR && (
            <div className="sidebar-section">
              <div className="error-box">{errorMsg}</div>
            </div>
          )}

          {appState === STATE.RESULT && routeResult && (
            <div className="sidebar-section">
              <h2>Stops — click to block</h2>
              <ul className="stop-list">
                {routeResult.route.map((stop, idx) => (
                  <li
                    key={stop.stop_id}
                    className={`stop-item ${blocked.includes(stop.node_idx) ? 'blocked' : ''}`}
                    onClick={() => toggleBlock(stop.node_idx)}
                    title="Click to toggle block"
                  >
                    <span className="stop-index">{idx}</span>
                    <div className="stop-info">
                      <div className="stop-name">{stop.stop_name}</div>
                      <div className="stop-time">
                        {secondsToTimeString(stop.arrival_sec)}
                      </div>
                    </div>
                  </li>
                ))}
              </ul>
            </div>
          )}

          {blocked.length > 0 && (
            <div className="sidebar-section">
              <h2>Blocked stops</h2>
              <div className="blocked-tag-list">
                {blocked.map(nodeIdx => {
                    const stop = routeResult?.route.find(s => s.node_idx === nodeIdx)
                    return (
                        <span key={nodeIdx} className="blocked-tag">
                        {stop ? stop.stop_name : `Node ${nodeIdx}`}
                        <button onClick={() => toggleBlock(nodeIdx)}>×</button>
                        </span>
                    )
                })}
              </div>
              <button
                className="btn btn-danger"
                style={{ marginTop: '10px' }}
                onClick={() => setBlocked([])}
              >
                Clear all blocks
              </button>
            </div>
          )}
        </aside>
      </div>
    </div>
  )
}