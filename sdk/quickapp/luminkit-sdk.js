/**
 * sdk/quickapp/luminkit-sdk.js — Universal Dual-Transport QuickApp SDK for LuminKit.
 *
 * Exposes two independent, unrestricted capability domains plus optional
 * exact-timestamp scheduling:
 *   - client.notification  (standard notifications via ctx->notify)
 *   - client.superIsland   (Focus V2 / Super Island capsules & cards)
 *   - client.schedule      (exact-timestamp trigger, zero business policy)
 *
 * Transport priority:
 *   1. Native QuickApp Feature ($app_require$('@app-module/luminkit'), ADR-CAN-014)
 *      when available and supported on the active firmware.
 *   2. Automatic fallback to a fixed single-file JSON mailbox overwritten in place
 *      (internal://files/luminkit_ipc_req.json + internal://cache/ copy, <= 4 KiB).
 *      LuminKit polls known mailboxes every 2s (stat-only when unchanged) and
 *      writes ACK replies to internal://files/luminkit_ipc_ack.json.
 *
 * Zero dependencies beyond Vela @system.file (for the JSON mailbox fallback).
 */

const REQ_PRIMARY_URI = 'internal://files/luminkit_ipc_req.json';
const REQ_CACHE_URI = 'internal://cache/luminkit_ipc_req.json';
const ACK_PRIMARY_URI = 'internal://files/luminkit_ipc_ack.json';
const ACK_CACHE_URI = 'internal://cache/luminkit_ipc_ack.json';
const MAX_PAYLOAD_BYTES = 4096;

function safeRequireNative() {
  try {
    if (typeof $app_require$ === 'function') {
      return $app_require$('@app-module/luminkit') || null;
    }
  } catch (e) {
    // Native Feature unavailable on this firmware; fallback handles it.
  }
  return null;
}

function safeRequireFile(fileModule) {
  if (fileModule) return fileModule;
  try {
    if (typeof $app_require$ === 'function') {
      return $app_require$('@system.file') || null;
    }
  } catch (e) {
    // Ignore
  }
  return null;
}

function createClient(options) {
  const opts = options || {};
  const appId = String(opts.appId || '').trim();
  const appName = String(opts.appName || appId);
  if (!appId) {
    throw new Error('LuminKit SDK requires options.appId');
  }

  const nativeMod = opts.nativeModule !== undefined ? opts.nativeModule : safeRequireNative();
  const fileMod = safeRequireFile(opts.fileModule);
  const ackTimeoutMs = opts.ackTimeoutMs || 6000;
  const ackPollMs = opts.ackPollMs || 500;
  let seq = opts.initialSeq || Math.floor(Date.now() % 1000000) || 1;
  let useNative = false;

  if (nativeMod && typeof nativeMod.getCapabilities === 'function') {
    try {
      const caps = nativeMod.getCapabilities();
      if (caps && caps.targetId) {
        useNative = true;
      }
    } catch (e) {
      useNative = false;
    }
  }

  function nextSeq() {
    seq = (seq + 1) >>> 0;
    if (seq === 0) seq = 1;
    return seq;
  }

  function callCallbacks(reqOpts, err, res) {
    if (!reqOpts) return;
    if (err) {
      if (typeof reqOpts.fail === 'function') {
        reqOpts.fail(err.message || String(err), err.code !== undefined ? err.code : -1);
      }
    } else if (typeof reqOpts.success === 'function') {
      reqOpts.success(res);
    }
    if (typeof reqOpts.complete === 'function') {
      reqOpts.complete();
    }
  }

  function writeText(uri, text, done) {
    if (!fileMod || typeof fileMod.writeText !== 'function') {
      done({ message: '@system.file unavailable', code: -38 });
      return;
    }
    fileMod.writeText({
      uri,
      text,
      success() { done(null); },
      fail(data, code) { done({ message: data || 'writeText failed', code: code || -5 }); }
    });
  }

  function readAck(uri, expectedSeq, done) {
    if (!fileMod || typeof fileMod.readText !== 'function') {
      done(null);
      return;
    }
    fileMod.readText({
      uri,
      success(res) {
        try {
          const obj = JSON.parse(res && res.text ? res.text : '');
          if (obj && obj.appId === appId && obj.seq === expectedSeq) {
            done(obj);
            return;
          }
        } catch (e) {
          // Wait for next poll cycle if ACK is still being flushed.
        }
        done(null);
      },
      fail() { done(null); }
    });
  }

  function waitForAck(expectedSeq, reqOpts) {
    const start = Date.now();
    function tick() {
      readAck(ACK_PRIMARY_URI, expectedSeq, (ack) => {
        if (ack) {
          if (ack.ok) {
            callCallbacks(reqOpts, null, ack);
          } else {
            callCallbacks(reqOpts, { message: 'LuminKit error', code: ack.code || -1 });
          }
          return;
        }
        readAck(ACK_CACHE_URI, expectedSeq, (ack2) => {
          if (ack2) {
            if (ack2.ok) {
              callCallbacks(reqOpts, null, ack2);
            } else {
              callCallbacks(reqOpts, { message: 'LuminKit error', code: ack2.code || -1 });
            }
            return;
          }
          if (Date.now() - start >= ackTimeoutMs) {
            callCallbacks(reqOpts, { message: 'ACK timeout (is LuminKit active?)', code: -110 });
            return;
          }
          setTimeout(tick, ackPollMs);
        });
      });
    }
    setTimeout(tick, ackPollMs);
  }

  const queue = [];
  let inFlight = false;

  function drainQueue() {
    if (inFlight || queue.length === 0) return;
    const item = queue.shift();
    inFlight = true;
    const reqOpts = item.reqOpts || {};
    const wrapped = Object.assign({}, reqOpts, {
      success(res) {
        inFlight = false;
        if (typeof reqOpts.success === 'function') reqOpts.success(res);
        drainQueue();
      },
      fail(err, code) {
        inFlight = false;
        if (typeof reqOpts.fail === 'function') reqOpts.fail(err, code);
        drainQueue();
      }
    });
    sendMailboxNow(item.op, item.payload, wrapped);
  }

  function sendMailboxNow(op, payload, reqOpts) {
    const reqSeq = nextSeq();
    const env = {
      v: 1,
      appId,
      appName,
      seq: reqSeq,
      op,
      payload: payload || {}
    };
    const json = JSON.stringify(env) + '\n';
    if (json.length > MAX_PAYLOAD_BYTES) {
      callCallbacks(reqOpts, { message: 'Payload exceeds 4096 bytes', code: -22 });
      return;
    }
    // Overwrite fixed single request file (files + cache dual-write).
    writeText(REQ_PRIMARY_URI, json, (err1) => {
      writeText(REQ_CACHE_URI, json, (err2) => {
        if (err1 && err2) {
          callCallbacks(reqOpts, err1);
          return;
        }
        waitForAck(reqSeq, reqOpts);
      });
    });
  }

  function sendMailbox(op, payload, reqOpts) {
    queue.push({ op, payload, reqOpts });
    drainQueue();
  }

  return {
    getTransport() {
      return useNative ? 'native' : 'mailbox';
    },

    getCapabilities(reqOpts) {
      if (useNative && typeof nativeMod.getCapabilities === 'function') {
        try {
          const caps = nativeMod.getCapabilities();
          callCallbacks(reqOpts, null, caps);
          return caps;
        } catch (e) {
          // Fall through to mailbox
        }
      }
      sendMailbox('caps', {}, reqOpts);
      return null;
    },

    notification: {
      post(reqOpts) {
        const p = reqOpts || {};
        if (useNative && nativeMod.notification && typeof nativeMod.notification.post === 'function') {
          return nativeMod.notification.post(p);
        }
        sendMailbox('notify.post', {
          tag: p.tag || '',
          title: p.title || '',
          body: p.body || '',
          iconPath: p.iconPath || '',
          priority: p.priority === 'urgent' ? 3 : p.priority === 'high' ? 2 : p.priority === 'low' ? 0 : 1,
          vibrate: p.vibrate !== false,
          replaceTag: p.replaceTag !== false,
          dryRun: !!p.dryRun
        }, p);
      },

      cancel(reqOpts) {
        const p = reqOpts || {};
        if (useNative && nativeMod.notification && typeof nativeMod.notification.cancel === 'function') {
          return nativeMod.notification.cancel(p);
        }
        sendMailbox('notify.cancel', { id: Number(p.id || 0) }, p);
      },

      getQuota(reqOpts) {
        const p = reqOpts || {};
        if (useNative && nativeMod.notification && typeof nativeMod.notification.getQuota === 'function') {
          return nativeMod.notification.getQuota(p);
        }
        sendMailbox('notify.getQuota', {}, p);
      }
    },

    superIsland: {
      publish(reqOpts) {
        const p = reqOpts || {};
        if (useNative && nativeMod.superIsland && typeof nativeMod.superIsland.publish === 'function') {
          return nativeMod.superIsland.publish(p);
        }
        sendMailbox('island.publish', {
          key: p.key || 'default',
          appName: p.appName || appName,
          title: p.title || '',
          subtitle: p.subtitle || p.body || '',
          shortText: p.shortText || '',
          hintLabel: p.hintLabel || '',
          hintValue: p.hintValue || '',
          iconPath: p.iconPath || '',
          smallIconPath: p.smallIconPath || '',
          accentColor: p.accentColor || 0,
          progress: p.progress !== undefined ? Number(p.progress) : undefined,
          priority: Number(p.priority || 1),
          vibrate: !!p.vibrate,
          dryRun: !!p.dryRun
        }, p);
      },

      update(reqOpts) {
        const p = reqOpts || {};
        if (useNative && nativeMod.superIsland && typeof nativeMod.superIsland.update === 'function') {
          return nativeMod.superIsland.update(p);
        }
        sendMailbox('island.update', {
          id: Number(p.id || 0),
          title: p.title || undefined,
          subtitle: p.subtitle !== undefined ? p.subtitle : p.body,
          shortText: p.shortText,
          iconPath: p.iconPath,
          accentColor: p.accentColor,
          progress: p.progress !== undefined ? Number(p.progress) : undefined
        }, p);
      },

      dismiss(reqOpts) {
        const p = reqOpts || {};
        if (useNative && nativeMod.superIsland && typeof nativeMod.superIsland.dismiss === 'function') {
          return nativeMod.superIsland.dismiss(p);
        }
        sendMailbox('island.dismiss', { id: Number(p.id || 0) }, p);
      }
    },

    schedule: {
      /**
       * Schedule a single exact-timestamp notification or Super Island trigger.
       * Zero business policy: fires the exact kind at triggerEpochSec (UTC seconds).
       */
      set(reqOpts) {
        const p = reqOpts || {};
        sendMailbox('sched.set', {
          jobKey: p.jobKey || p.key || 'default',
          kind: p.kind === 'island' || p.kind === 'focus' ? 'island' : 'notify',
          triggerEpochSec: Math.floor(Number(p.triggerEpochSec || p.atSec || 0)),
          appName: p.appName || appName,
          title: p.title || '',
          body: p.body || p.subtitle || '',
          shortText: p.shortText || '',
          hintLabel: p.hintLabel || '',
          hintValue: p.hintValue || '',
          iconPath: p.iconPath || '',
          smallIconPath: p.smallIconPath || '',
          accentColor: p.accentColor || 0,
          vibrate: p.vibrate !== false,
          dryRun: !!p.dryRun
        }, p);
      },

      cancel(reqOpts) {
        const p = reqOpts || {};
        sendMailbox('sched.cancel', {
          jobKey: p.jobKey || p.key || ''
        }, p);
      }
    }
  };
}

module.exports = {
  createClient,
  REQ_PRIMARY_URI,
  ACK_PRIMARY_URI
};
