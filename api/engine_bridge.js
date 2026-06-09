'use strict';

const { spawn } = require('child_process');
const path = require('path');
const EventEmitter = require('events');
const QUERY_TIMEOUT_MS = 5000; // 5 seconds max per query

/**
 * Spawns and maintains the C++ router binary.
 * Exposes a single async method: query(params) -> Promise<object>
 *
 * Protocol:
 * stdin  <- one JSON line per query
 * stdout -> one JSON line per response
 * stderr -> debug logs (forwarded to console, unparsed)
 *
 * Queries are queued and dispatched serially to match the C++ while(getline) loop.
 */
class EngineBridge extends EventEmitter {
  /**
   * @param {string} binaryPath
   * @param {string} gtfsDir
   */
  constructor(binaryPath, gtfsDir) {
    super();

    this._binaryPath = binaryPath;
    this._gtfsDir    = gtfsDir;

    // Queue stores { resolve, reject, raw serialized JSON }
    this._queue   = [];
    this._pending = null;
    this._ready   = false;

    // Buffer for stdout framing since Node data events may not align to lines.
    this._lineBuffer = '';

    this._proc = null;
    this._spawn();
  }

  _spawn() {
    console.log(`spawning: ${this._binaryPath} ${this._gtfsDir}`);

    this._proc = spawn(this._binaryPath, [this._gtfsDir], {
      stdio: ['pipe', 'pipe', 'pipe'],
    });

    // Forward C++ diagnostics to console. Do not parse.
    this._proc.stderr.on('data', (chunk) => {
      process.stderr.write(`engine: ${chunk}`);
    });

    // Accumulate stdout and dispatch on full lines.
    this._proc.stdout.setEncoding('utf8');
    this._proc.stdout.on('data', (chunk) => {
      this._lineBuffer += chunk;
      this._drainLines();
    });

    this._proc.on('error', (err) => {
      console.error(`spawn error: ${err.message}`);
      this._failPending(err);
      this.emit('error', err);
    });

    this._proc.on('exit', (code, signal) => {
      const reason = signal ? `signal ${signal}` : `code ${code}`;
      console.error(`engine exited unexpectedly (${reason})`);
      this._failPending(new Error(`Engine exited: ${reason}`));
      // No auto-restart to ensure visibility during development.
    });


    // Flush stale stdout bytes on startup
    this._proc.stdout.once('data', () => {
      if (this._pending === null) {
        console.warn('discarding stale stdout line on startup');
        this._lineBuffer = '';
      }
    });

    // 200ms delay to let the C++ graph build finish before accepting queries
    setTimeout(() => {
      this._ready = true;
      console.log('engine ready');
    }, 200);
  }

  /**
   * Dispatch complete '\n'-terminated lines to the pending resolver.
   */
  _drainLines() {
    let newline;
    while ((newline = this._lineBuffer.indexOf('\n')) !== -1) {
      const line = this._lineBuffer.slice(0, newline).trimEnd(); // strip \r if present
      this._lineBuffer = this._lineBuffer.slice(newline + 1);

      if (line.length === 0) continue; // skip blank lines

      this._dispatchLine(line);
    }
  }

  _dispatchLine(line) {
    if (!this._pending) {
        console.warn(`unexpected output line (no pending query): ${line}`);
        return;
    }

    const entry = this._pending;
    this._pending = null;

    // Always clear the safety timer when a response arrives normally.
    if (entry._timer) {
        clearTimeout(entry._timer);
        entry._timer = null;
    }

    let parsed;
    try {
        parsed = JSON.parse(line);
    } catch (e) {
        entry.reject(new Error(`Engine returned non-JSON: ${line}`));
        this._next();
        return;
    }

    entry.resolve(parsed);
    this._next();
    }

  _next() {
    if (this._queue.length === 0) return;
    const entry = this._queue.shift();
    this._send(entry);
  }

  _send(entry) {
    this._pending = entry;

    // Safety timeout: if C++ never responds within 5s, reject and unblock the queue.
    entry._timer = setTimeout(() => {
        if (this._pending === entry) {
        console.error('query timed out, unblocking queue');
        this._pending = null;
        entry.reject(new Error('Engine query timed out'));
        this._next();
        }
    }, QUERY_TIMEOUT_MS);

    // Write exact line. C++ std::getline requires the trailing '\n' to unblock.
    this._proc.stdin.write(entry.raw + '\n', 'utf8');
    }

  _failPending(err) {
    if (this._pending) {
      this._pending.reject(err);
      this._pending = null;
    }
    // Drain the queue with the same error.
    for (const entry of this._queue) {
      entry.reject(err);
    }
    this._queue.length = 0;
  }

  /**
   * Send a routing query to the C++ engine.
   *
   * @param {object} params
   * from_lat    {number}
   * from_lon    {number}
   * to_lat      {number}
   * to_lon      {number}
   * depart_sec  {number}   - Seconds-since-midnight
   * blocked     {number[]} - Stop index integers to treat as outages
   *
   * @returns {Promise<object>}
   */
  query(params) {
    return new Promise((resolve, reject) => {
        if (!this._ready || !this._proc) {
        reject(new Error('Engine not ready'));
        return;
        }

        // Serialize here, once, before entering the queue.
        let raw;
        try {
        raw = JSON.stringify(params);
        } catch (e) {
        reject(new Error('Failed to serialize query params'));
        return;
        }

        const entry = { resolve, reject, raw };

        if (this._pending === null) {
        this._send(entry);
        } else {
        this._queue.push(entry);
        }
    });
    }

  /**
   * Graceful shutdown for SIGTERM/SIGINT.
   */
  shutdown() {
    console.log('shutting down engine process');
    this._ready = false;
    if (this._proc) {
      this._proc.stdin.end();  // signal EOF to the C++ getline loop
    }
  }
}

module.exports = EngineBridge;