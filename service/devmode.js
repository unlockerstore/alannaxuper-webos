"use strict";
var fs = require("fs"),
    https = require("https"),
    DEVMODE_FILE = "/var/luna/preferences/devmode_enabled",
    UA_STRING = "Mozilla/5.0 (Web0S; SmartTV) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/79.0.3945.79 Safari/537.36 WebAppManager",
    RETRY_FAILED_MS = 18e5,
    RENEW_INTERVAL_MS = 432e5,
    devModeState = {
      enabled: !1,
      registered: !1,
      checking: !1,
      token: "",
      lastCheck: 0,
      lastAttempt: 0,
      remaining: "",
      message: "Modo desarrollador no detectado",
      error: ""
    },
    retryTimer = null;

function clearRetry() {
  if (retryTimer) { clearTimeout(retryTimer); retryTimer = null; }
}
function scheduleRetry() {
  if (!retryTimer) {
    retryTimer = setTimeout(function() { retryTimer = null; checkAndRenew(); }, RETRY_FAILED_MS);
  }
}
function readDevToken() {
  try {
    if (fs.existsSync(DEVMODE_FILE)) {
      var t = fs.readFileSync(DEVMODE_FILE, "utf8").trim();
      if (t && t.length > 0) {
        devModeState.enabled = !0;
        devModeState.token = t;
        return t;
      }
    }
  } catch (e) {
    devModeState.error = e.message;
  }
  devModeState.enabled = !1;
  return null;
}
function lgGetJson(path, cb) {
  var done = !1, req;
  function fin(err, data) { if (!done) { done = !0; cb(err, data); } }
  try {
    req = https.get({
      hostname: "developer.lge.com",
      port: 443,
      path: path,
      headers: { "User-Agent": UA_STRING, "Accept": "application/json" },
      rejectUnauthorized: !1
    }, function(res) {
      var chunks = [];
      res.on("data", function(c) { chunks.push(c); });
      res.on("error", function(err) { fin(err); });
      res.on("end", function() {
        var raw = Buffer.concat(chunks).toString("utf8");
        try { fin(null, JSON.parse(raw)); }
        catch (ex) { fin(new Error("Respuesta no JSON de LG (HTTP " + res.statusCode + ")")); }
      });
    });
  } catch (ex) {
    return fin(ex);
  }
  req.on("error", function(err) { fin(err); });
  req.setTimeout(12e3, function() {
    try { req.abort(); } catch (ex) {}
    fin(new Error("Timeout contactando developer.lge.com"));
  });
}
function publicStatus() {
  if (!devModeState.token) readDevToken();
  return {
    enabled: devModeState.enabled,
    registered: devModeState.registered,
    checking: devModeState.checking,
    remaining: devModeState.remaining,
    message: devModeState.message,
    lastCheck: devModeState.lastCheck,
    lastAttempt: devModeState.lastAttempt,
    error: devModeState.error
  };
}
function checkAndRenew(cb) {
  cb = "function" === typeof cb ? cb : function() {};
  if (devModeState.checking) return cb(null, publicStatus());
  var token = readDevToken();
  if (!token) {
    clearRetry();
    devModeState.registered = !1;
    devModeState.error = "";
    devModeState.remaining = "";
    devModeState.message = "Modo desarrollador no activo en esta TV";
    return cb(null, publicStatus());
  }
  devModeState.checking = !0;
  devModeState.lastAttempt = Date.now();
  devModeState.error = "";
  devModeState.message = "Renovando sesión directamente con LG…";
  var enc = encodeURIComponent(token);
  lgGetJson("/secure/ResetDevModeSession.dev?sessionToken=" + enc, function(err, res) {
    if (err || !res || "success" !== res.result) {
      devModeState.checking = !1;
      devModeState.lastCheck = Date.now();
      var msg = err ? err.message : ((res && res.errorMsg) || "Respuesta inesperada de LG");
      devModeState.error = msg;
      devModeState.message = "Error de renovación LG: " + msg;
      console.error("[devmode] Error renovando con LG: " + msg);
      scheduleRetry();
      return cb(new Error(msg), publicStatus());
    }
    lgGetJson("/secure/CheckDevModeSession.dev?sessionToken=" + enc, function(err2, res2) {
      devModeState.checking = !1;
      devModeState.lastCheck = Date.now();
      devModeState.registered = !0;
      devModeState.error = "";
      clearRetry();
      var rem = (!err2 && res2 && "success" === res2.result && res2.errorMsg) ? String(res2.errorMsg) : "";
      devModeState.remaining = rem;
      devModeState.message = rem ? ("Sesión LG renovada · restante: " + rem) : "Sesión LG renovada automáticamente";
      console.log("[devmode] " + devModeState.message);
      cb(null, publicStatus());
    });
  });
}
function init() {
  setTimeout(function() {
    checkAndRenew(function(e) {
      if (e) console.log("[devmode] Aviso inicial: " + (e.message || e));
    });
  }, 1e4);
  setInterval(function() { checkAndRenew(); }, RENEW_INTERVAL_MS);
}
module.exports = { init: init, checkAndRenew: checkAndRenew, status: publicStatus };
