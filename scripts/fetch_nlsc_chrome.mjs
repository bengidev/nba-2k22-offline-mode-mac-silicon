#!/usr/bin/env node
/**
 * Local Google Chrome CDP downloader & inspector for NLSC NBA 2K22 downloads (cat=253).
 * Strict safety rule: never solves or bypasses CAPTCHA / anti-bot / login gates.
 */

import { mkdtempSync, rmSync, statSync, existsSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { spawn } from "node:child_process";

const CHROME_BIN = "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome";
const WORKSPACE = resolve(import.meta.dirname, "..");
const DEFAULT_DROP_DIR = join(WORKSPACE, "nlsc_drop");

function sleep(ms) {
  return new Promise((r) => setTimeout(r, ms));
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
    await new Promise((resolveConn, rejectConn) => {
      this.ws.addEventListener("open", resolveConn, { once: true });
      this.ws.addEventListener("error", (e) => rejectConn(new Error(`WS error: ${e.message || e}`)), { once: true });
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
    return new Promise((resolveCmd, rejectCmd) => {
      this.pending.set(id, { resolve: resolveCmd, reject: rejectCmd });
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

  waitFor(method, predicate = () => true, timeoutMs = 30000) {
    return new Promise((resolveWait, rejectWait) => {
      const timer = setTimeout(() => {
        off();
        rejectWait(new Error(`Timeout waiting for CDP event ${method}`));
      }, timeoutMs);
      const off = this.on(method, (params) => {
        try {
          if (predicate(params)) {
            clearTimeout(timer);
            off();
            resolveWait(params);
          }
        } catch (err) {
          clearTimeout(timer);
          off();
          rejectWait(err);
        }
      });
    });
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
  for (let i = 0; i < 40; i++) {
    try {
      const r = await fetch(`${base}/json/version`);
      if (r.ok) {
        const version = await r.json();
        const tr = await fetch(`${base}/json/list`);
        const targets = await tr.json();
        const page = targets.find((t) => t.type === "page" && t.webSocketDebuggerUrl);
        if (version.webSocketDebuggerUrl && page) {
          return { proc, browserWs: version.webSocketDebuggerUrl, pageWs: page.webSocketDebuggerUrl };
        }
      }
    } catch {}
    if (proc.exitCode !== null) {
      throw new Error(`Chrome exited prematurely (${proc.exitCode}): ${stderrTail}`);
    }
    await sleep(200);
  }
  throw new Error(`Chrome CDP not ready on port ${port}: ${stderrTail}`);
}

async function inspectPage(pageCdp, dfId) {
  const url = `https://forums.nba-live.com/downloads.php?view=detail&df_id=${dfId}`;
  for (let attempt = 1; attempt <= 2; attempt++) {
    const navRes = await pageCdp.send("Page.navigate", { url });
    if (navRes?.errorText) {
      if (attempt === 1) {
        await sleep(5000);
        continue;
      }
      throw new Error(`Navigation error for df_id=${dfId}: ${navRes.errorText}`);
    }
    const t0 = Date.now();
    let ready = false;
    while (Date.now() - t0 < 40000) {
      await sleep(500);
      const chk = await pageCdp.send("Runtime.evaluate", {
        returnByValue: true,
        expression: `(() => ({ href: location.href, rs: document.readyState, hasBody: !!document.body && document.body.innerHTML.length > 500 }))()`,
      });
      const v = chk?.result?.value;
      if (!v) continue;
      if (v.href.startsWith("chrome-error://")) {
        break;
      }
      if (v.href.includes(`df_id=${dfId}`) && v.hasBody && (v.rs === "interactive" || v.rs === "complete")) {
        const hasMain = await pageCdp.send("Runtime.evaluate", {
          returnByValue: true,
          expression: `!!(document.querySelector('form[action*="downloads.php"]') || document.querySelector('h2') || document.body.innerText.includes('Downloads'))`,
        });
        if (hasMain?.result?.value) {
          ready = true;
          break;
        }
      }
    }
    if (ready) break;
    if (attempt === 1) await sleep(5000);
  }
  await sleep(400);

  const evalRes = await pageCdp.send("Runtime.evaluate", {
    returnByValue: true,
    expression: `(() => {
      const title = document.title || "";
      const bodyText = (document.body?.innerText || "");
      const hasCaptchaInput = !!document.querySelector('input[name="confirm_code"], input[name="captcha"], input[name="dl_captcha"], .g-recaptcha, .cf-turnstile, iframe[src*="turnstile"], iframe[src*="recaptcha"]');
      const hasViewCodeImg = !!document.querySelector('img[src*="view=code"], form[action*="downloads.php"] img[src*="confirm"]');
      const hasCloudflare = /just a moment/i.test(title) || !!document.querySelector('#challenge-running, #cf-challenge-running');
      const loadForm = Array.from(document.querySelectorAll('form[action*="downloads.php"]')).find(f => f.querySelector('input[name="view"][value="load"]'));
      const submitBtn = loadForm ? loadForm.querySelector('#submit, input[type="submit"], input[type="image"], button[type="submit"], a[href*="view=load"]') : null;
      const dlTextArea = loadForm ? (loadForm.closest('.panel, .inner, td, div')?.innerText || '') : '';
      const hasLoginGate = /must be logged in|cannot download|no permission to download|please log in to download/i.test(dlTextArea);
      const pairs = {};
      const dts = Array.from(document.querySelectorAll('dt'));
      for (const dt of dts) {
        const dd = dt.nextElementSibling;
        if (dd && dd.tagName === 'DD') {
          const k = dt.innerText.replace(/[:\s]+$/g, '').trim();
          const v = dd.innerText.replace(/\s+/g, ' ').trim();
          if (k && v && !(k in pairs)) pairs[k] = v;
        }
      }
      const h2 = document.querySelector('#page-body h2, .postbody h3, .panel h2, h2')?.innerText?.trim() || '';
      const rawHtml = document.documentElement.innerHTML;
      const mVer = rawHtml.match(/File\\s*version[\\s\\S]{0,120}?<dd[^>]*>([\\s\\S]*?)<\\/dd>/i);
      const version = mVer ? mVer[1].replace(/<[^>]+>/g, '').replace(/&nbsp;/g, ' ').trim() : '';
      const mFile = rawHtml.match(/([A-Za-z0-9_.-]+\\.(?:zip|rar|7z|exe|CT))/i);
      return {
        url: location.href,
        title,
        h2,
        version,
        guessedFile: mFile ? mFile[1] : '',
        meta: pairs,
        hasDownloadForm: !!loadForm,
        hasSubmitBtn: !!submitBtn,
        hasCaptchaInput,
        hasViewCodeImg,
        hasCloudflare,
        hasLoginGate
      };
    })()`,
  });
  if (evalRes.exceptionDetails) {
    throw new Error(`DOM eval error for df_id=${dfId}: ${evalRes.exceptionDetails.text}`);
  }
  return evalRes.result.value;
}

async function main() {
  const args = process.argv.slice(2);
  let mode = null;
  let ids = [];
  let dropDir = DEFAULT_DROP_DIR;

  for (let i = 0; i < args.length; i++) {
    if (args[i] === "--inspect") {
      mode = "inspect";
      ids = (args[++i] || "").split(",").map((s) => s.trim()).filter(Boolean);
    } else if (args[i] === "--download") {
      mode = "download";
      ids = (args[++i] || "").split(",").map((s) => s.trim()).filter(Boolean);
    } else if (args[i] === "--out") {
      dropDir = resolve(args[++i] || DEFAULT_DROP_DIR);
    }
  }

  if (!mode || ids.length === 0) {
    console.error("Usage: fetch_nlsc_chrome.mjs --inspect <id1,id2,...> | --download <id1,id2,...> [--out dir]");
    process.exit(2);
  }

  const ud = mkdtempSync(join(tmpdir(), "chrome_nlsc_cdp_"));
  const port = 19222 + (process.pid % 500);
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
    await pageCdp.send("Network.setBlockedURLs", {
      urls: [
        "*doubleclick.net*",
        "*googlesyndication.com*",
        "*googleadservices.com*",
        "*syndication.twitter.com*",
        "*google-analytics.com*",
        "*googletagmanager.com*",
        "*fundingchoicesmessages.google.com*",
      ],
    });
    await pageCdp.send("Page.enable");
    await pageCdp.send("Runtime.enable");
    await browserCdp.send("Browser.setDownloadBehavior", {
      behavior: "allow",
      downloadPath: dropDir,
      eventsEnabled: true,
    });

    if (mode === "inspect") {
      const results = [];
      for (const id of ids) {
        const info = await inspectPage(pageCdp, id);
        results.push({ df_id: Number(id), ...info });
        await sleep(2500);
      }
      console.log(JSON.stringify(results, null, 2));
    } else if (mode === "download") {
      const downloaded = [];
      for (const id of ids) {
        const info = await inspectPage(pageCdp, id);
        if (info.hasCaptchaInput || info.hasViewCodeImg || info.hasCloudflare) {
          throw new Error(`BLOCKED: CAPTCHA or anti-bot gate detected on df_id=${id}`);
        }
        if (info.hasLoginGate || !info.hasDownloadForm || !info.hasSubmitBtn) {
          throw new Error(`BLOCKED: No accessible download form on df_id=${id} (loginGate=${info.hasLoginGate})`);
        }

        let guid = null;
        let suggestedFilename = null;
        const beginP = browserCdp.waitFor("Browser.downloadWillBegin", (p) => {
          guid = p.guid;
          suggestedFilename = p.suggestedFilename;
          return true;
        }, 25000);
        const doneP = browserCdp.waitFor(
          "Browser.downloadProgress",
          (p) => (!guid || p.guid === guid) && (p.state === "completed" || p.state === "canceled"),
          60000
        );

        await pageCdp.send("Runtime.evaluate", {
          returnByValue: true,
          expression: `(() => {
            const f = Array.from(document.querySelectorAll('form[action*="downloads.php"]')).find(x => x.querySelector('input[name="view"][value="load"]'));
            const btn = f?.querySelector('#submit, input[type="submit"], input[type="image"], button[type="submit"]');
            if (btn) { btn.click(); return true; }
            if (f) { f.submit(); return true; }
            return false;
          })()`,
        });

        await beginP;
        const prog = await doneP;
        if (prog.state !== "completed") {
          throw new Error(`Download failed/canceled for df_id=${id}: ${prog.state}`);
        }
        await sleep(300);
        const dest = join(dropDir, suggestedFilename);
        if (!existsSync(dest)) {
          throw new Error(`Expected downloaded file missing: ${dest}`);
        }
        const size = statSync(dest).size;
        downloaded.push({ df_id: Number(id), filename: suggestedFilename, path: dest, bytes: size, title: info.title });
      }
      console.log(JSON.stringify(downloaded, null, 2));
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
