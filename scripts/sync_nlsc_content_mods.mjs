#!/usr/bin/env node
/**
 * Resumable local Google Chrome CDP downloader for NLSC NBA 2K22 content categories.
 *
 * Strict safety rules:
 * - Never solves, waits out, or bypasses CAPTCHAs, Turnstile, hCaptcha, reCAPTCHA, or login walls.
 * - Saves manifest.json after every item for clean resume.
 * - Aborts politely if NLSC repeatedly returns timeouts / 403 / 429.
 */

import {
  existsSync,
  mkdirSync,
  mkdtempSync,
  readdirSync,
  readFileSync,
  rmSync,
  statSync,
  writeFileSync,
} from "node:fs";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { spawn } from "node:child_process";

const CHROME_BIN = "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome";
const WORKSPACE = resolve(import.meta.dirname, "..");
const PACKS_ROOT = join(WORKSPACE, "nlsc_drop", "content_packs");
const MANIFEST_PATH = join(PACKS_ROOT, "manifest.json");

const CATEGORY_SLUGS = {
  255: "Jerseys",
  256: "Courts",
  257: "Shoes",
  258: "GameArt",
  259: "FrontendArt",
  260: "Misc",
  252: "Rosters",
  254: "PlayerCoach",
};

const BLOCKED_URLS = [
  "*doubleclick.net*",
  "*googlesyndication.com*",
  "*googleadservices.com*",
  "*syndication.twitter.com*",
  "*google-analytics.com*",
  "*googletagmanager.com*",
  "*fundingchoicesmessages.google.com*",
  "*adsystem.com*",
  "*adnxs.com*",
  "*rubiconproject.com*",
];

function sleep(ms) {
  return new Promise((r) => setTimeout(r, ms));
}

function safeSlug(s, maxLen = 48) {
  return (s || "mod")
    .replace(/[^A-Za-z0-9._-]+/g, "_")
    .replace(/^_+|_+$/g, "")
    .slice(0, maxLen) || "mod";
}

function parseSizeBytes(str) {
  if (!str) return null;
  const clean = str.replace(/\u00a0/g, " ").trim();
  const m = clean.match(/([\d.,]+)\s*(bytes?|b|kb|kib|mb|mib|gb|gib)/i);
  if (!m) return null;
  const val = parseFloat(m[1].replace(/,/g, ""));
  if (Number.isNaN(val)) return null;
  const u = m[2].toLowerCase();
  if (u.startsWith("g")) return Math.round(val * 1024 * 1024 * 1024);
  if (u.startsWith("m")) return Math.round(val * 1024 * 1024);
  if (u.startsWith("k")) return Math.round(val * 1024);
  return Math.round(val);
}

class CdpClient {
  constructor(wsUrl) {
    this.wsUrl = wsUrl;
    this.ws = null;
    this.nextId = 1;
    this.pending = new Map();
    this.listeners = new Map();
  }

  async connect() {
    this.ws = new WebSocket(this.wsUrl);
    await new Promise((res, rej) => {
      this.ws.addEventListener("open", res, { once: true });
      this.ws.addEventListener("error", (e) => rej(new Error(`WS error: ${e.message || e}`)), { once: true });
    });
    this.ws.addEventListener("message", (evt) => {
      let msg;
      try {
        msg = JSON.parse(String(evt.data));
      } catch {
        return;
      }
      if (msg.id) {
        const entry = this.pending.get(msg.id);
        if (entry) {
          this.pending.delete(msg.id);
          if (msg.error) entry.reject(new Error(`CDP ${msg.error.code}: ${msg.error.message}`));
          else entry.resolve(msg.result);
        }
      } else if (msg.method) {
        const set = this.listeners.get(msg.method);
        if (set) {
          for (const fn of [...set]) fn(msg.params || {});
        }
      }
    });
  }

  send(method, params = {}) {
    const id = this.nextId++;
    return new Promise((res, rej) => {
      const timer = setTimeout(() => {
        if (this.pending.has(id)) {
          this.pending.delete(id);
          rej(new Error(`CDP timeout calling ${method}`));
        }
      }, 30000);
      this.pending.set(id, {
        resolve: (v) => {
          clearTimeout(timer);
          res(v);
        },
        reject: (e) => {
          clearTimeout(timer);
          rej(e);
        },
      });
      this.ws.send(JSON.stringify({ id, method, params }));
    });
  }

  on(method, fn) {
    let set = this.listeners.get(method);
    if (!set) {
      set = new Set();
      this.listeners.set(method, set);
    }
    set.add(fn);
    return () => set.delete(fn);
  }

  close() {
    try {
      this.ws?.close();
    } catch {}
  }
}

async function launchChrome(port, userDataDir) {
  const proc = spawn(
    CHROME_BIN,
    [
      "--headless=new",
      "--no-sandbox",
      "--use-mock-keychain",
      "--disable-gpu",
      "--disable-quic",
      "--window-size=1280,900",
      "--no-first-run",
      "--no-default-browser-check",
      `--user-data-dir=${userDataDir}`,
      `--remote-debugging-port=${port}`,
      "about:blank",
    ],
    { stdio: ["ignore", "ignore", "pipe"] }
  );
  let stderrTail = "";
  proc.stderr.on("data", (chunk) => {
    stderrTail = (stderrTail + chunk.toString()).slice(-1500);
  });

  const base = `http://127.0.0.1:${port}`;
  for (let i = 0; i < 45; i++) {
    try {
      const vr = await fetch(`${base}/json/version`);
      if (vr.ok) {
        const ver = await vr.json();
        const lr = await fetch(`${base}/json/list`);
        const list = await lr.json();
        const page = list.find((t) => t.type === "page" && t.webSocketDebuggerUrl);
        if (ver.webSocketDebuggerUrl && page) {
          return { proc, base, browserWs: ver.webSocketDebuggerUrl, pageWs: page.webSocketDebuggerUrl, pageId: page.id };
        }
      }
    } catch {}
    if (proc.exitCode !== null) {
      throw new Error(`Chrome exited prematurely (${proc.exitCode}): ${stderrTail}`);
    }
    await sleep(200);
  }
  throw new Error(`Chrome CDP not ready: ${stderrTail}`);
}

function loadManifest() {
  mkdirSync(PACKS_ROOT, { recursive: true });
  if (existsSync(MANIFEST_PATH)) {
    try {
      return JSON.parse(readFileSync(MANIFEST_PATH, "utf-8"));
    } catch {}
  }
  return { categories: {}, items: {} };
}

function saveManifest(manifest) {
  const tmp = `${MANIFEST_PATH}.tmp`;
  writeFileSync(tmp, JSON.stringify(manifest, null, 2), "utf-8");
  writeFileSync(MANIFEST_PATH, readFileSync(tmp));
  rmSync(tmp, { force: true });
}

async function waitForNlscPage(pageCdp, matchSubstr, timeoutMs = 35000) {
  const t0 = Date.now();
  while (Date.now() - t0 < timeoutMs) {
    await sleep(450);
    const ev = await pageCdp.send("Runtime.evaluate", {
      returnByValue: true,
      expression: `(() => ({
        href: location.href,
        rs: document.readyState,
        title: document.title || "",
        len: document.body ? document.body.innerHTML.length : 0
      }))()`,
    });
    const v = ev?.result?.value;
    if (!v) continue;
    if (v.href.startsWith("chrome-error://")) return { ok: false, reason: "chrome_error" };
    if (v.href.includes(matchSubstr) && v.len > 1500 && v.rs !== "loading") {
      return { ok: true, href: v.href, title: v.title };
    }
  }
  return { ok: false, reason: "timeout" };
}

const NLSC_RETRY_COOLDOWN_MS = 15000;
const NLSC_ITEM_DELAY_MS = 3000;

async function navigateNlsc(pageCdp, url, matchSubstr) {
  for (let attempt = 1; attempt <= 2; attempt++) {
    let nav;
    try {
      nav = await pageCdp.send("Page.navigate", { url });
    } catch (err) {
      try { await pageCdp.send("Page.stopLoading"); } catch {}
      if (attempt === 1) {
        await sleep(NLSC_RETRY_COOLDOWN_MS);
        continue;
      }
      return { ok: false, reason: String(err.message || err) };
    }
    if (nav?.errorText) {
      try { await pageCdp.send("Page.stopLoading"); } catch {}
      if (attempt === 1 && /TIMED_OUT|RESET|ABORTED|CLOSED/i.test(nav.errorText)) {
        await sleep(NLSC_RETRY_COOLDOWN_MS);
        continue;
      }
      return { ok: false, reason: nav.errorText };
    }
    const st = await waitForNlscPage(pageCdp, matchSubstr, 35000);
    if (!st.ok) {
      try { await pageCdp.send("Page.stopLoading"); } catch {}
      if (attempt === 1) {
        await sleep(NLSC_RETRY_COOLDOWN_MS);
        continue;
      }
      return st;
    }
    const gate = await pageCdp.send("Runtime.evaluate", {
      returnByValue: true,
      expression: `(() => {
        const t = document.title || "";
        const txt = (document.body?.innerText || "").slice(0, 600);
        if (/403 Forbidden|429 Too Many|Just a moment/i.test(t) || /You don't have permission to access/i.test(txt)) {
          return t || txt.slice(0, 80);
        }
        return null;
      })()`,
    });
    if (gate?.result?.value) {
      return { ok: false, reason: `http_block:${gate.result.value}` };
    }
    return { ok: true };
  }
  return { ok: false, reason: "retry_exhausted" };
}

async function openFreshTab(browserCdp, chromeBase) {
  const { targetId } = await browserCdp.send("Target.createTarget", { url: "about:blank" });
  const list = await (await fetch(`${chromeBase}/json/list`)).json();
  const page = list.find((t) => t.id === targetId && t.webSocketDebuggerUrl);
  if (!page) {
    throw new Error(`Could not locate WebSocket for target ${targetId}`);
  }
  const cdp = new CdpClient(page.webSocketDebuggerUrl);
  await cdp.connect();
  await cdp.send("Network.enable");
  await cdp.send("Network.setBlockedURLs", { urls: BLOCKED_URLS });
  await cdp.send("Page.enable");
  await cdp.send("Runtime.enable");
  return { targetId, cdp };
}

async function closeTab(browserCdp, targetId, cdp) {
  try {
    cdp?.close();
  } catch {}
  if (targetId) {
    try {
      await browserCdp.send("Target.closeTarget", { targetId });
    } catch {}
  }
}

async function resetReusableTab(pageCdp) {
  try {
    await Promise.race([
      (async () => {
        try { await pageCdp.send("Page.stopLoading"); } catch {}
        await pageCdp.send("Page.navigate", { url: "about:blank" });
      })(),
      sleep(5000).then(() => { throw new Error("reset_timeout"); }),
    ]);
    return true;
  } catch {
    return false;
  }
}

async function listCategoryItems(pageCdp, catId) {
  const firstUrl = `https://forums.nba-live.com/downloads.php?cat=${catId}`;
  const nav = await navigateNlsc(pageCdp, firstUrl, `cat=${catId}`);
  if (!nav.ok) throw new Error(`Failed loading cat=${catId}: ${nav.reason}`);

    const info = await pageCdp.send("Runtime.evaluate", {
      returnByValue: true,
      expression: `(() => {
        const starts = new Set();
        for (const a of document.querySelectorAll('a[href*="cat=${catId}"][href*="start="]')) {
          const m = a.getAttribute('href').match(/start=(\\d+)/);
          if (m) starts.add(Number(m[1]));
        }
        const items = [];
        const seen = new Set();
        for (const a of document.querySelectorAll('a[href*="view=detail"][href*="df_id="]')) {
          const m = a.getAttribute('href').match(/df_id=(\\d+)/);
          const title = a.innerText.replace(/\\s+/g, ' ').trim();
          if (m && title && !seen.has(m[1])) {
            seen.add(m[1]);
            items.push({ df_id: Number(m[1]), title });
          }
        }
        return { starts: Array.from(starts).sort((a,b) => a - b), items };
      })()`,
    });

    const data = info?.result?.value || { starts: [], items: [] };
    const all = new Map();
    for (const it of data.items) all.set(it.df_id, it);

    for (const startVal of data.starts) {
      await sleep(NLSC_ITEM_DELAY_MS);
      const pUrl = `https://forums.nba-live.com/downloads.php?cat=${catId}&start=${startVal}`;
      const pNav = await navigateNlsc(pageCdp, pUrl, `cat=${catId}`);
      if (!pNav.ok) continue;
      const pInfo = await pageCdp.send("Runtime.evaluate", {
        returnByValue: true,
        expression: `(() => {
          const out = [];
          for (const a of document.querySelectorAll('a[href*="view=detail"][href*="df_id="]')) {
            const m = a.getAttribute('href').match(/df_id=(\\d+)/);
            const title = a.innerText.replace(/\\s+/g, ' ').trim();
            if (m && title) out.push({ df_id: Number(m[1]), title });
          }
          return out;
        })()`,
      });
      for (const it of pInfo?.result?.value || []) {
        if (!all.has(it.df_id)) all.set(it.df_id, it);
      }
    }
    return Array.from(all.values());
}

async function detectExternalState(cdpClient) {
  const res = await cdpClient.send("Runtime.evaluate", {
    returnByValue: true,
    expression: `(() => {
      const href = location.href;
      const host = location.hostname.toLowerCase();
      const title = document.title || "";
      const txt = (document.body?.innerText || "");
      const hasCaptcha = !!document.querySelector('input[name="confirm_code"], input[name="captcha"], .g-recaptcha, .h-captcha, .cf-turnstile, iframe[src*="recaptcha"], iframe[src*="turnstile"], iframe[src*="hcaptcha"]')
        || /just a moment|verify you are human|attention required|checking your browser/i.test(title + " " + txt.slice(0, 1000));
      const isShortener = /(adf\\.ly|ouo\\.io|linkvertise|shrinkme|exe\\.io|fc\\.lc|loot-link)/i.test(host);
      const isDead = /file was deleted|invalid or deleted file|404 not found|no longer available|has been removed|does not exist|quota exceeded|too many users have viewed|unable to download/i.test(title + " " + txt.slice(0, 2000));
      const needLogin = /sign in to|please log in|must be logged in|request access/i.test(txt.slice(0, 1500));

      let action = null;
      if (host.includes("mediafire.com")) {
        const btn = document.querySelector('#downloadButton, a.popsok[href*="download"]');
        const dlHref = btn?.getAttribute("href") || "";
        if (btn && /^https?:\\/\\//i.test(dlHref)) {
          action = { type: "mediafire", href: dlHref };
        }
      } else if (host.includes("drive.google.com") || host.includes("drive.usercontent.google.com")) {
        const form = document.querySelector('form#download-form');
        const link = document.querySelector('#uc-download-link');
        const fileIdMatch = href.match(/\\/d\\/([A-Za-z0-9_-]+)/) || href.match(/[?&]id=([A-Za-z0-9_-]+)/);
        if (form) {
          action = { type: "gdrive_form" };
        } else if (link) {
          action = { type: "gdrive_link", href: link.href };
        } else if (fileIdMatch && !needLogin && !isDead) {
          action = {
            type: "gdrive_direct",
            href: "https://drive.usercontent.google.com/download?id=" + fileIdMatch[1] + "&export=download&confirm=t"
          };
        }
      } else if (host.includes("dropbox.com")) {
        const url = new URL(href);
        url.searchParams.set("dl", "1");
        action = { type: "direct_url", href: url.toString() };
      }

      return { href, host, title, hasCaptcha, isShortener, isDead, needLogin, action };
    })()`,
  });
  return res?.result?.value;
}

async function processItem(browserCdp, pageCdp, baseHttp, item, catId, maxSizeBytes) {
  const slug = CATEGORY_SLUGS[catId] || `Cat${catId}`;

  const nlscUrl = `https://forums.nba-live.com/downloads.php?view=detail&df_id=${item.df_id}`;
  let nav;
  try {
    nav = await navigateNlsc(pageCdp, nlscUrl, `df_id=${item.df_id}`);
  } catch (err) {
    return {
      df_id: item.df_id, category_id: catId, category: slug, title: item.title,
      nlsc_url: nlscUrl, status: "nlsc_error", reason: String(err.message || err), transient_nlsc_failure: true,
    };
  }
  if (!nav.ok) {
    return {
      df_id: item.df_id,
      category_id: catId,
      category: slug,
      title: item.title,
      nlsc_url: nlscUrl,
      status: "nlsc_error",
      reason: nav.reason,
      transient_nlsc_failure: true,
    };
  }

  await sleep(300);
  const detailRes = await pageCdp.send("Runtime.evaluate", {
    returnByValue: true,
    expression: `(() => {
      const title = document.title || "";
      const hTitle = (document.querySelector('#page-body h2 a, #page-body h2, .panel h2, h3 a[href*="view=detail"]')?.innerText || "").replace(/\\s+/g, " ").trim();
      const hasCaptcha = !!document.querySelector('input[name="confirm_code"], input[name="captcha"], input[name="dl_captcha"], .g-recaptcha, .cf-turnstile, iframe[src*="turnstile"], iframe[src*="recaptcha"], img[src*="view=code"]');
      const hasCf = /just a moment/i.test(title) || !!document.querySelector('#challenge-running, #cf-challenge-running');
      const loadForm = Array.from(document.querySelectorAll('form[action*="downloads.php"]')).find(f => f.querySelector('input[name="view"][value="load"]'));
      const submitBtn = loadForm ? loadForm.querySelector('#submit, input[type="submit"], input[type="image"], button[type="submit"]') : null;
      const dlBox = loadForm ? (loadForm.closest('.panel, .inner, td, div')?.innerText || '') : '';
      const loginGate = /must be logged in|cannot download|no permission to download|please log in to download/i.test(dlBox);
      const pairs = {};
      for (const dt of document.querySelectorAll('dt')) {
        const dd = dt.nextElementSibling;
        if (dd && dd.tagName === 'DD') {
          const k = dt.innerText.replace(/[:\\s]+$/g, '').trim();
          const v = dd.innerText.replace(/\\s+/g, ' ').trim();
          if (k && v && !(k in pairs)) pairs[k] = v;
        }
      }
      return { title, hTitle, hasCaptcha: hasCaptcha || hasCf, loginGate, hasDownloadForm: !!loadForm && !!submitBtn, meta: pairs };
    })()`,
  });
  const detail = detailRes?.result?.value;
  if (!detail) {
    return { df_id: item.df_id, category_id: catId, category: slug, title: item.title, nlsc_url: nlscUrl, status: "nlsc_error", reason: "empty_detail_dom" };
  }
  const cleanDocTitle = (detail.title || "")
    .replace(/^NLSC Forum\s*[•·\-]\s*Downloads\s*-\s*/i, "")
    .replace(/^NLSC Forum\s*[•·\-]\s*/i, "")
    .trim();
  const cleanTitle = (detail.hTitle && !/^NLSC/i.test(detail.hTitle) ? detail.hTitle : cleanDocTitle) || "";
  if (cleanTitle && (!item.title || /^df_\d+$/.test(item.title))) {
    item.title = cleanTitle;
  }

  if (detail.hasCaptcha || detail.loginGate || !detail.hasDownloadForm) {
    return {
      df_id: item.df_id,
      category_id: catId,
      category: slug,
      title: item.title,
      nlsc_url: nlscUrl,
      meta: detail.meta,
      status: "skipped_gate",
      reason: detail.hasCaptcha ? "nlsc_captcha" : detail.loginGate ? "nlsc_login" : "no_download_form",
    };
  }

  const announcedBytes = parseSizeBytes(detail.meta?.["File Size"]);
  if (announcedBytes !== null && announcedBytes > maxSizeBytes) {
    return {
      df_id: item.df_id,
      category_id: catId,
      category: slug,
      title: item.title,
      nlsc_url: nlscUrl,
      meta: detail.meta,
      status: "skipped_too_large",
      reason: `size_${announcedBytes}_exceeds_${maxSizeBytes}`,
    };
  }

  const itemDir = join(PACKS_ROOT, slug, `${item.df_id}_${safeSlug(item.title, 40)}`);
  mkdirSync(itemDir, { recursive: true });
  await browserCdp.send("Browser.setDownloadBehavior", {
    behavior: "allow",
    downloadPath: itemDir,
    eventsEnabled: true,
  });

  // Track downloads, document redirects & new tabs
  let dlBegin = null;
  let dlState = null;
  let dlErr = null;
  let newTabTargetId = null;
  let capturedExternalDocUrl = null;

  const offBegin = browserCdp.on("Browser.downloadWillBegin", (p) => {
    if (!dlBegin) dlBegin = p;
  });
  const offProg = browserCdp.on("Browser.downloadProgress", (p) => {
    if (dlBegin && p.guid === dlBegin.guid) {
      dlState = p;
    }
  });
  const offReq = pageCdp.on("Network.requestWillBeSent", (p) => {
    if (p.type === "Document" && p.request?.url && !p.request.url.includes("forums.nba-live.com") && !p.request.url.startsWith("chrome")) {
      capturedExternalDocUrl = p.request.url;
    }
  });

  let externalClient = null;
  let externalUrl = null;
  try {
    const beforeTabs = await (await fetch(`${baseHttp}/json/list`)).json();
    const beforeIds = new Set(beforeTabs.map((t) => t.id));

    await pageCdp.send("Runtime.evaluate", {
      userGesture: true,
      returnByValue: true,
      expression: `(() => {
        const f = Array.from(document.querySelectorAll('form[action*="downloads.php"]')).find(x => x.querySelector('input[name="view"][value="load"]'));
        if (f) {
          // Prevent popup blocker on target="_blank" redirects for File: External
          f.removeAttribute("target");
        }
        const b = f?.querySelector('#submit, input[type="submit"], input[type="image"], button[type="submit"]');
        if (b) { b.click(); return true; }
        if (f) { f.submit(); return true; }
        return false;
      })()`,
    });

    // Race for download start OR leaving forums.nba-live.com OR new tab
    const raceStart = Date.now();
    while (Date.now() - raceStart < 18000) {
      if (dlBegin) break;

      // Check new tab
      const nowTabs = await (await fetch(`${baseHttp}/json/list`)).json();
      const extra = nowTabs.find((t) => t.type === "page" && !beforeIds.has(t.id) && t.url && t.url !== "about:blank");
      if (extra) {
        newTabTargetId = extra.id;
        externalUrl = extra.url;
        externalClient = new CdpClient(extra.webSocketDebuggerUrl);
        await externalClient.connect();
        await externalClient.send("Runtime.enable");
        await externalClient.send("Page.enable");
        break;
      }

      // Check same-tab navigation off downloads.php?view=detail
      const curEv = await pageCdp.send("Runtime.evaluate", {
        returnByValue: true,
        expression: `({ href: location.href, rs: document.readyState })`,
      });
      const curHref = curEv?.result?.value?.href || "";
      if (curHref && !curHref.includes("forums.nba-live.com/downloads.php") && curHref !== "about:blank") {
        externalUrl = curHref;
        externalClient = pageCdp;
        break;
      }
      await sleep(300);
    }

    // If navigated to an external host (without immediate download)
    if (!dlBegin && externalClient) {
      // Wait for external DOM ready
      const extT0 = Date.now();
      let extState = null;
      while (Date.now() - extT0 < 12000) {
        if (dlBegin) break;
        try {
          const rsEv = await externalClient.send("Runtime.evaluate", {
            returnByValue: true,
            expression: `document.readyState`,
          });
          if (rsEv?.result?.value && rsEv.result.value !== "loading") {
            await sleep(700);
            extState = await detectExternalState(externalClient);
            externalUrl = extState?.href || externalUrl;
            break;
          }
        } catch {}
        await sleep(350);
      }

      if (!dlBegin && extState) {
        if (extState.hasCaptcha || extState.isShortener) {
          return {
            df_id: item.df_id, category_id: catId, category: slug, title: item.title,
            nlsc_url: nlscUrl, external_url: externalUrl, meta: detail.meta,
            status: "skipped_external_gate",
            reason: extState.isShortener ? "ad_shortener" : "external_captcha_or_turnstile",
          };
        }
        if (extState.isDead) {
          return {
            df_id: item.df_id, category_id: catId, category: slug, title: item.title,
            nlsc_url: nlscUrl, external_url: externalUrl, meta: detail.meta,
            status: "skipped_dead",
            reason: "external_file_removed_or_quota",
          };
        }
        if (extState.needLogin) {
          return {
            df_id: item.df_id, category_id: catId, category: slug, title: item.title,
            nlsc_url: nlscUrl, external_url: externalUrl, meta: detail.meta,
            status: "skipped_external_gate",
            reason: "external_login_required",
          };
        }

        // Clean public handler (zero-CAPTCHA only)
        if (extState.action) {
          if (extState.action.type === "mediafire") {
            await externalClient.send("Runtime.evaluate", {
              returnByValue: true,
              expression: `document.querySelector('#downloadButton, a.popsok[href*="download"]')?.click()`,
            });
          } else if (extState.action.type === "gdrive_form") {
            await externalClient.send("Runtime.evaluate", {
              returnByValue: true,
              expression: `document.querySelector('form#download-form')?.submit()`,
            });
          } else if (extState.action.type === "gdrive_link") {
            await externalClient.send("Page.navigate", { url: extState.action.href });
          } else if (extState.action.type === "gdrive_direct" || extState.action.type === "direct_url") {
            await externalClient.send("Page.navigate", { url: extState.action.href });
          }

          // Wait up to 15s for download to begin after clean external click
          const wt0 = Date.now();
          while (Date.now() - wt0 < 15000 && !dlBegin) {
            await sleep(300);
          }

          // Check Google Drive large-file confirm page once if dlBegin still hasn't triggered
          if (!dlBegin && externalClient) {
            try {
              const postState = await detectExternalState(externalClient);
              if (postState?.hasCaptcha) {
                return {
                  df_id: item.df_id, category_id: catId, category: slug, title: item.title,
                  nlsc_url: nlscUrl, external_url: postState.href || externalUrl, meta: detail.meta,
                  status: "skipped_external_gate", reason: "external_captcha_on_confirm",
                };
              }
              if (postState?.isDead) {
                return {
                  df_id: item.df_id, category_id: catId, category: slug, title: item.title,
                  nlsc_url: nlscUrl, external_url: postState.href || externalUrl, meta: detail.meta,
                  status: "skipped_dead", reason: "external_quota_or_deleted",
                };
              }
              if (postState?.action?.type === "gdrive_form") {
                await externalClient.send("Runtime.evaluate", {
                  returnByValue: true,
                  expression: `document.querySelector('form#download-form')?.submit()`,
                });
                const wt1 = Date.now();
                while (Date.now() - wt1 < 12000 && !dlBegin) await sleep(300);
              }
            } catch {}
          }
        }
      }
    }

    if (!dlBegin) {
      const bestExt = capturedExternalDocUrl || (externalUrl && !externalUrl.startsWith("chrome-error") ? externalUrl : null);
      return {
        df_id: item.df_id,
        category_id: catId,
        category: slug,
        title: item.title,
        nlsc_url: nlscUrl,
        external_url: bestExt || externalUrl,
        meta: detail.meta,
        status: bestExt || externalUrl ? "skipped_external_manual" : "skipped_no_download",
        reason: bestExt || externalUrl ? "external_host_not_direct" : "download_did_not_start",
      };
    }

    // Monitor download progress: up to 10 min total while bytes keep advancing (45s stall limit)
    const dlT0 = Date.now();
    let lastBytes = -1;
    let lastAdvanceAt = Date.now();
    while (Date.now() - dlT0 < 600000) {
      if (dlState) {
        if (dlState.totalBytes > maxSizeBytes || dlState.receivedBytes > maxSizeBytes) {
          dlErr = `size_exceeded_${maxSizeBytes}`;
          try { await browserCdp.send("Browser.cancelDownload", { guid: dlBegin.guid }); } catch {}
          break;
        }
        if (dlState.receivedBytes > lastBytes) {
          lastBytes = dlState.receivedBytes;
          lastAdvanceAt = Date.now();
        }
        if (dlState.state === "completed") break;
        if (dlState.state === "canceled") {
          dlErr = "download_canceled";
          break;
        }
      }
      if (Date.now() - lastAdvanceAt > 45000) {
        dlErr = "download_stalled";
        break;
      }
      await sleep(300);
    }

    if (dlErr) {
      return {
        df_id: item.df_id, category_id: catId, category: slug, title: item.title,
        nlsc_url: nlscUrl, external_url: externalUrl, meta: detail.meta,
        status: dlErr.startsWith("size_exceeded") ? "skipped_too_large" : "download_error",
        reason: dlErr,
      };
    }

    if (!dlState || dlState.state !== "completed") {
      try { await browserCdp.send("Browser.cancelDownload", { guid: dlBegin.guid }); } catch {}
      return {
        df_id: item.df_id, category_id: catId, category: slug, title: item.title,
        nlsc_url: nlscUrl, external_url: externalUrl, meta: detail.meta,
        status: "download_error", reason: "download_timeout_600s",
      };
    }

    await sleep(350);
    // Find saved file in itemDir
    const files = readdirSync(itemDir).filter((f) => !f.startsWith(".") && !f.endsWith(".crdownload"));
    const targetName = files.includes(dlBegin.suggestedFilename) ? dlBegin.suggestedFilename : files[0];
    if (!targetName) {
      return {
        df_id: item.df_id, category_id: catId, category: slug, title: item.title,
        nlsc_url: nlscUrl, external_url: externalUrl, meta: detail.meta,
        status: "download_error", reason: "file_missing_after_complete",
      };
    }
    const savedPath = join(itemDir, targetName);
    const sz = statSync(savedPath).size;
    // Sanity check: reject accidental HTML error pages
    const head = readFileSync(savedPath).subarray(0, 256).toString("utf-8").trim().toLowerCase();
    if (head.startsWith("<!doctype") || head.startsWith("<html")) {
      rmSync(savedPath, { force: true });
      return {
        df_id: item.df_id, category_id: catId, category: slug, title: item.title,
        nlsc_url: nlscUrl, external_url: externalUrl, meta: detail.meta,
        status: "skipped_external_manual", reason: "saved_html_not_archive",
      };
    }

    return {
      df_id: item.df_id,
      category_id: catId,
      category: slug,
      title: item.title,
      nlsc_url: nlscUrl,
      external_url: externalUrl,
      meta: detail.meta,
      status: "downloaded",
      filename: targetName,
      path: savedPath,
      bytes: sz,
    };
  } finally {
    offBegin();
    offProg();
    offReq();
    if (externalClient && externalClient !== pageCdp) {
      externalClient.close();
    }
    if (newTabTargetId) {
      try {
        await browserCdp.send("Target.closeTarget", { targetId: newTabTargetId });
      } catch {}
    }
  }
}

async function main() {
  const args = process.argv.slice(2);
  let cats = [];
  let maxSizeMb = 500;
  for (let i = 0; i < args.length; i++) {
    if (args[i] === "--cats") {
      cats = (args[++i] || "").split(",").map((x) => Number(x.trim())).filter(Boolean);
    } else if (args[i] === "--max-size-mb") {
      maxSizeMb = Number(args[++i] || 500);
    }
  }
  if (!cats.length) {
    console.error("Usage: sync_nlsc_content_mods.mjs --cats 257,259,258 [--max-size-mb 500]");
    process.exit(2);
  }
  const maxSizeBytes = maxSizeMb * 1024 * 1024;
  const manifest = loadManifest();

  const ud = mkdtempSync(join(tmpdir(), "chrome_nlsc_sync_"));
  const port = 19350 + (process.pid % 400);
  let chrome = null;
  let browserCdp = null;
  let pageCdp = null;

  try {
    chrome = await launchChrome(port, ud);
    browserCdp = new CdpClient(chrome.browserWs);
    pageCdp = new CdpClient(chrome.pageWs);
    await browserCdp.connect();
    await pageCdp.connect();

    await pageCdp.send("Network.enable");
    await pageCdp.send("Network.setBlockedURLs", { urls: BLOCKED_URLS });
    await pageCdp.send("Page.enable");
    await pageCdp.send("Runtime.enable");

    let pageTargetId = null;
    let consecutiveNlscFailures = 0;

    for (const catId of cats) {
      const slug = CATEGORY_SLUGS[catId] || `Cat${catId}`;
      console.log(`\n=== Scanning Category ${catId} (${slug}) ===`);
      let items;
      try {
        items = await listCategoryItems(pageCdp, catId);
        console.log(`Found ${items.length} items in ${slug}.`);
        manifest.categories[String(catId)] = {
          name: slug,
          count: items.length,
          df_ids: items.map((x) => x.df_id),
        };
        saveManifest(manifest);
      } catch (err) {
        const cached = manifest.categories[String(catId)];
        if (cached && Array.isArray(cached.df_ids) && cached.df_ids.length) {
          console.warn(`Category ${catId} scan failed (${err.message}); using cached ${cached.df_ids.length} df_ids from manifest.`);
          items = cached.df_ids.map((id) => ({
            df_id: id,
            title: manifest.items[String(id)]?.title || `df_${id}`,
          }));
        } else {
          throw err;
        }
      }

      for (let idx = 0; idx < items.length; idx++) {
        const it = items[idx];
        const prev = manifest.items[String(it.df_id)];
        if (prev && prev.status === "downloaded" && prev.path && existsSync(prev.path)) {
          console.log(`  [${idx + 1}/${items.length}] SKIP (already downloaded) ${it.df_id} ${prev.title || it.title}`);
          continue;
        }
        if (prev && prev.status && prev.status.startsWith("skipped_")) {
          console.log(`  [${idx + 1}/${items.length}] SKIP (${prev.status}) ${it.df_id} ${prev.title || it.title}`);
          continue;
        }

        await sleep(NLSC_ITEM_DELAY_MS);
        const res = await processItem(browserCdp, pageCdp, chrome.base, it, catId, maxSizeBytes);
        manifest.items[String(it.df_id)] = res;
        saveManifest(manifest);

        const okReset = await resetReusableTab(pageCdp);
        if (!okReset) {
          console.warn("Reusable tab became unresponsive; replacing with a fresh tab.");
          await closeTab(browserCdp, pageTargetId, pageCdp);
          const fresh = await openFreshTab(browserCdp, chrome.base);
          pageTargetId = fresh.targetId;
          pageCdp = fresh.cdp;
        }

        console.log(
          `  [${idx + 1}/${items.length}] ${it.df_id} "${res.title || it.title}" -> ${res.status}` +
            (res.filename ? ` (${res.filename}, ${(res.bytes / 1024).toFixed(1)} KB)` : res.reason ? ` (${res.reason})` : "")
        );

        if (res.transient_nlsc_failure) {
          consecutiveNlscFailures++;
          if (consecutiveNlscFailures >= 3) {
            console.error("STOPPING EARLY: 3 consecutive NLSC transient/rate-limit errors.");
            process.exitCode = 1;
            return;
          }
        } else {
          consecutiveNlscFailures = 0;
        }
      }
    }
  } finally {
    try { pageCdp?.close(); } catch {}
    try { browserCdp?.close(); } catch {}
    if (chrome?.proc && chrome.proc.exitCode === null) {
      chrome.proc.kill("SIGTERM");
      await sleep(300);
      if (chrome.proc.exitCode === null) chrome.proc.kill("SIGKILL");
    }
    try { rmSync(ud, { recursive: true, force: true }); } catch {}
  }
}

main().catch((err) => {
  console.error(err.stack || String(err));
  process.exit(1);
});
