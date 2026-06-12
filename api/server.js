'use strict';

const express = require('express');
const cors    = require('cors');
const path    = require('path');
const EngineBridge = require('./engine_bridge');

const PORT        = process.env.PORT        || 3001;
const BINARY_PATH = process.env.BINARY_PATH || path.resolve(__dirname, '..', 'router');
const GTFS_DIR    = process.env.GTFS_DIR    || path.resolve(__dirname, '..', 'data', 'uk');

const bridge = new EngineBridge(BINARY_PATH, GTFS_DIR);

const app = express();
app.use(cors());
app.use(express.json());

app.get('/health', (_req, res) => {
  res.json({ status: 'ok', engine: 'running' });
});

/**
 * POST /route
 *
 * Body (JSON):
 * {
 * "from_lat":   <number>,
 * "from_lon":   <number>,
 * "to_lat":     <number>,
 * "to_lon":     <number>,
 * "depart_sec": <integer>,
 * "blocked":    <integer[]>
 * }
 */
app.post('/route', async (req, res) => {
  const { from_lat, from_lon, to_lat, to_lon, depart_sec, blocked } = req.body;

  if (
    typeof from_lat   !== 'number' ||
    typeof from_lon   !== 'number' ||
    typeof to_lat     !== 'number' ||
    typeof to_lon     !== 'number' ||
    typeof depart_sec !== 'number'
  ) {
    return res.status(400).json({
      error: 'Missing or invalid fields: from_lat, from_lon, to_lat, to_lon, depart_sec are required numbers'
    });
  }

  const params = {
    from_lat,
    from_lon,
    to_lat,
    to_lon,
    depart_sec: Math.floor(depart_sec),
    blocked:    Array.isArray(blocked) ? blocked.map(Number) : [],
  };

  // If client disconnects mid-flight, we cannot cancel the C++ query
  // (it is already in-flight), but we can at least not crash the bridge.
  res.on('close', () => {
    if (!res.writableEnded) {
      console.warn('client disconnected before response was sent');
    }
  });

  try {
    const result = await bridge.query(params);
    res.json(result);
  } catch (err) {
    console.error(`engine query failed: ${err.message}`);
    res.status(500).json({ found: false, error: `Engine error: ${err.message}` });
  }
});

function shutdown(signal) {
  console.log(`\nreceived ${signal}, shutting down gracefully`);
  bridge.shutdown();
  process.exit(0);
}

process.on('SIGTERM', () => shutdown('SIGTERM'));
process.on('SIGINT',  () => shutdown('SIGINT'));

app.listen(PORT, () => {
  console.log(`api listening on port ${PORT}`);
  console.log(`binary: ${BINARY_PATH}`);
  console.log(`data:   ${GTFS_DIR}`);
});