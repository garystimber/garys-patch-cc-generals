'use strict';
// Zero-dependency NDJSON-over-TCP client for the opt-in Zero Hour QA Test API (127.0.0.1 only).
// See docs/QA_TEST_API_PLAN.md.

const net = require('net');

class ZhTestClient {
  constructor(port, opts = {}) {
    this.port = port;
    this.host = '127.0.0.1';
    this.token = opts.token || '';
    this.defaultTimeoutMs = opts.timeoutMs || 15000;
    this.socket = null;
    this.buffer = '';
    this.nextId = 1;
    this.pending = new Map();
    this.closed = false;
  }

  static async connectWithRetry(port, opts = {}) {
    const deadline = Date.now() + (opts.connectTimeoutMs || 30000);
    const interval = opts.retryMs || 100;
    let lastErr = null;
    while (Date.now() < deadline) {
      const client = new ZhTestClient(port, opts);
      try {
        await client.connect(Math.min(2000, Math.max(250, deadline - Date.now())));
        return client;
      } catch (err) {
        lastErr = err;
        client.close();
        await new Promise((r) => setTimeout(r, interval));
      }
    }
    throw new Error(`Timed out connecting to TestApi 127.0.0.1:${port}: ${lastErr ? lastErr.message : 'unknown'}`);
  }

  connect(timeoutMs = 5000) {
    return new Promise((resolve, reject) => {
      let settled = false;
      const timer = setTimeout(() => {
        if (!settled) {
          settled = true;
          this.close();
          reject(new Error(`Connect timeout (${timeoutMs} ms)`));
        }
      }, timeoutMs);

      const sock = net.createConnection({ host: this.host, port: this.port });
      sock.setNoDelay(true);
      sock.setEncoding('utf8');
      this.socket = sock;
      this.closed = false;

      sock.once('connect', () => {
        if (!settled) {
          settled = true;
          clearTimeout(timer);
          resolve(this);
        }
      });

      sock.on('data', (chunk) => {
        this.buffer += chunk;
        let nl;
        while ((nl = this.buffer.indexOf('\n')) !== -1) {
          const line = this.buffer.slice(0, nl).trim();
          this.buffer = this.buffer.slice(nl + 1);
          if (!line) continue;
          let msg;
          try {
            msg = JSON.parse(line);
          } catch (e) {
            continue;
          }
          const id = msg.id;
          const entry = this.pending.get(id);
          if (entry) {
            this.pending.delete(id);
            clearTimeout(entry.timer);
            entry.resolve(msg);
          }
        }
      });

      const failAll = (err) => {
        this.closed = true;
        if (!settled) {
          settled = true;
          clearTimeout(timer);
          reject(err);
        }
        for (const [, entry] of this.pending) {
          clearTimeout(entry.timer);
          entry.reject(err);
        }
        this.pending.clear();
      };

      sock.on('error', (err) => failAll(err));
      sock.on('close', () => failAll(new Error('TestApi socket closed')));
    });
  }

  rawCall(cmd, args = {}, timeoutMs = this.defaultTimeoutMs) {
    if (!this.socket || this.closed) {
      return Promise.reject(new Error(`TestApi not connected (cmd=${cmd})`));
    }
    const id = this.nextId++;
    const payload = { id, cmd, args };
    if (this.token) payload.token = this.token;
    const line = JSON.stringify(payload) + '\n';

    return new Promise((resolve, reject) => {
      const timer = setTimeout(() => {
        this.pending.delete(id);
        reject(new Error(`TestApi timeout after ${timeoutMs} ms for cmd=${cmd} id=${id}`));
      }, timeoutMs);
      this.pending.set(id, { resolve, reject, timer });
      try {
        this.socket.write(line);
      } catch (err) {
        this.pending.delete(id);
        clearTimeout(timer);
        reject(err);
      }
    });
  }

  async call(cmd, args = {}, timeoutMs = this.defaultTimeoutMs) {
    const res = await this.rawCall(cmd, args, timeoutMs);
    if (!res.ok) {
      const err = new Error(`TestApi ${cmd} failed: ${res.error || 'unknown'}`);
      err.response = res;
      throw err;
    }
    return res;
  }

  async waitFrames(n, timeoutMs = Math.max(this.defaultTimeoutMs, n * 250 + 5000)) {
    return this.call('wait.frames', { n }, timeoutMs);
  }

  async waitUntil(expr, timeoutMs = 15000) {
    return this.call('wait.until', { expr, timeoutMs }, timeoutMs + 5000);
  }

  close() {
    this.closed = true;
    if (this.socket) {
      try { this.socket.destroy(); } catch {}
      this.socket = null;
    }
    for (const [, entry] of this.pending) {
      clearTimeout(entry.timer);
      entry.reject(new Error('TestApi client closed'));
    }
    this.pending.clear();
  }
}

module.exports = { ZhTestClient };
