// Electron desktop wrapper for tinkerglass (iOS Clean White edition).
// Serves host/web/build over tg-desktop://local/ (or dev URL via --url=http://...)
// and exposes native Windows RC Motion 3 mouse control, Via minimalist browser, and LAN/USB phone cast.

const {
  app, BrowserWindow, desktopCapturer, dialog, ipcMain, Menu, net, protocol, session, shell,
} = require("electron");
const fs = require("node:fs");
const path = require("node:path");
const { pathToFileURL } = require("node:url");
const { PcInputController } = require("./pc-control.cjs");
const { PhoneBridge } = require("./phone-relay.cjs");
const { ViaBrowserController } = require("./via-browser.cjs");

const appOrigin = "tg-desktop://local";
const trust = require("./trust.cjs");
const devUrl = trust.developerUrl(process.argv.find((a) => a.startsWith("--url="))?.slice(6), app.isPackaged);
const buildRoot = path.join(__dirname, "..", "host", "web", "build");

let mainWindow;
let pcControl;
let phoneBridge;
let viaBrowser;

protocol.registerSchemesAsPrivileged([{
  scheme: "tg-desktop",
  privileges: { standard: true, secure: true, supportFetchAPI: true, corsEnabled: true },
}]);

function isTrusted(url) {
  return trust.isTrusted(url, devUrl);
}

function trustedFrame(frame) {
  return Boolean(mainWindow && frame === mainWindow.webContents.mainFrame && isTrusted(frame.url));
}

function setupProtocol() {
  protocol.handle("tg-desktop", (request) => {
    const url = new URL(request.url);
    if (url.host !== "local" || request.method !== "GET") {
      return new Response("Not found", { status: 404 });
    }
    let rel = decodeURIComponent(url.pathname).replace(/^\/+/, "");
    if (!rel || rel.endsWith("/")) rel = path.join(rel, "index.html");
    const target = path.resolve(buildRoot, rel);
    const relative = path.relative(buildRoot, target);
    if (relative === ".." || relative.startsWith(".." + path.sep) || path.isAbsolute(relative)) {
      return new Response("Forbidden", { status: 403 });
    }
    const finalPath = fs.existsSync(target) && fs.statSync(target).isFile()
      ? target
      : fs.existsSync(`${target}.html`)
        ? `${target}.html`
        : path.join(buildRoot, "index.html");
    return net.fetch(pathToFileURL(finalPath).toString());
  });
}

function setupPermissions() {
  const ses = session.defaultSession;
  ses.setPermissionCheckHandler((contents, permission, origin, details) =>
    contents === mainWindow?.webContents && isTrusted(origin) && details.isMainFrame !== false &&
    (permission === "usb" || permission === "display-capture"),
  );
  ses.setPermissionRequestHandler((contents, permission, callback, details) => {
    callback(contents === mainWindow?.webContents && details.isMainFrame && isTrusted(details.requestingUrl) &&
      (permission === "usb" || permission === "display-capture"));
  });
  ses.on("select-usb-device", (event, details, callback) => {
    event.preventDefault();
    if (!trustedFrame(details.frame)) return callback();
    const devices = details.deviceList.filter((d) => d.vendorId === 0x2ca3);
    if (!devices.length) return callback();
    if (devices.length === 1) return callback(devices[0].deviceId);
    const names = devices.map((d, i) => d.productName || `DJI Goggles 3 #${i + 1}`);
    dialog.showMessageBox(mainWindow, {
      type: "question",
      title: "连接 DJI Goggles 3",
      message: "请选择要连接的飞行眼镜。",
      buttons: [...names, "取消"],
      cancelId: names.length,
      noLink: true,
    }).then(({ response }) => callback(trustedFrame(details.frame) ? devices[response]?.deviceId : undefined), () => callback());
  });
  ses.setDisplayMediaRequestHandler(async (request, callback) => {
    if (!trustedFrame(request.frame) || !request.userGesture || !request.videoRequested) return callback(null);
    try {
      const sources = await desktopCapturer.getSources({
        types: ["screen", "window"],
        thumbnailSize: { width: 0, height: 0 },
      });
      if (!sources.length) return callback(null);
      const names = sources.map((s) => s.name);
      const { response } = await dialog.showMessageBox(mainWindow, {
        type: "question",
        title: "选择共享画面",
        message: "请选择要共享的屏幕或窗口。",
        buttons: [...names, "取消"],
        cancelId: names.length,
        noLink: true,
      });
      callback(trustedFrame(request.frame) && sources[response] ? { video: sources[response] } : null);
    } catch {
      callback(null);
    }
  });
}

function setupBridge() {
  pcControl = new PcInputController();
  phoneBridge = new PhoneBridge(
    (buffer, mime) => {
      if (mainWindow && !mainWindow.isDestroyed()) {
        mainWindow.webContents.send("phone:frame", { data: new Uint8Array(buffer), mime });
      }
    },
    (info) => {
      if (mainWindow && !mainWindow.isDestroyed()) mainWindow.webContents.send("phone:status", info);
    },
  );
  viaBrowser = new ViaBrowserController(
    (jpeg) => {
      if (mainWindow && !mainWindow.isDestroyed()) mainWindow.webContents.send("via:frame", new Uint8Array(jpeg));
    },
    (state) => {
      if (mainWindow && !mainWindow.isDestroyed()) mainWindow.webContents.send("via:state", state);
    },
  );

  ipcMain.on("control:stick", (event, text) => {
    if (!trustedFrame(event.senderFrame)) return;
    pcControl.handleStickEvent(text);
    phoneBridge.controlAndroidPhone(text);
    if (viaBrowser.streaming) viaBrowser.handleStickEvent(text);
  });
  ipcMain.on("control:pose", (event, angles) => {
    if (trustedFrame(event.senderFrame)) pcControl.handlePoseSample(angles);
  });
  ipcMain.on("control:motion3-ptr", (event, pos) => {
    if (trustedFrame(event.senderFrame) && pos) pcControl.handleMotion3Pointer(pos.nx, pos.ny);
  });
  ipcMain.on("control:motion3-act", (event, action) => {
    if (trustedFrame(event.senderFrame)) pcControl.handleMotion3Action(action);
  });
  ipcMain.handle("control:start", (event, opts) =>
    trustedFrame(event.senderFrame) ? pcControl.start(opts) : { error: "未授权调用" });
  ipcMain.handle("control:config", (event, opts) =>
    trustedFrame(event.senderFrame) ? pcControl.updateConfig(opts) : { error: "未授权调用" });
  ipcMain.handle("control:stop", (event) =>
    trustedFrame(event.senderFrame) ? pcControl.stop() : { error: "未授权调用" });

  ipcMain.handle("phone:lan-start", (event, port) =>
    trustedFrame(event.senderFrame) ? phoneBridge.startLan(Number(port) || 8775) : { error: "未授权调用" });
  ipcMain.handle("phone:lan-stop", (event) =>
    trustedFrame(event.senderFrame) ? phoneBridge.stopLan() : { error: "未授权调用" });
  ipcMain.handle("phone:usb-list", (event) =>
    trustedFrame(event.senderFrame) ? phoneBridge.listAndroidPhones() : { error: "未授权调用", devices: [] });
  ipcMain.handle("phone:usb-start", (event, serial) =>
    trustedFrame(event.senderFrame) ? phoneBridge.startAndroidUsb(serial) : { error: "未授权调用" });
  ipcMain.handle("phone:usb-stop", (event) =>
    trustedFrame(event.senderFrame) ? phoneBridge.stopAndroidUsb() : { error: "未授权调用" });

  ipcMain.handle("via:open", (event, url) =>
    trustedFrame(event.senderFrame) ? viaBrowser.open(url) : { error: "未授权调用" });
  ipcMain.handle("via:navigate", (event, url) =>
    trustedFrame(event.senderFrame) ? viaBrowser.navigate(url) : { error: "未授权调用" });
  ipcMain.handle("via:action", (event, name) =>
    trustedFrame(event.senderFrame) ? viaBrowser.action(name) : { error: "未授权调用" });
  ipcMain.handle("via:stream-start", (event, fps, quality) =>
    trustedFrame(event.senderFrame) ? viaBrowser.startStream(fps, quality) : { error: "未授权调用" });
  ipcMain.handle("via:stream-stop", (event) =>
    trustedFrame(event.senderFrame) ? viaBrowser.stopStream() : { error: "未授权调用" });


}

function createWindow() {
  Menu.setApplicationMenu(null);
  mainWindow = new BrowserWindow({
    title: "tinkerglass · G3 控制台",
    width: 1180,
    height: 840,
    minWidth: 460,
    minHeight: 580,
    backgroundColor: "#f2f2f7",
    show: false,
    webPreferences: {
      contextIsolation: true,
      nodeIntegration: false,
      sandbox: true,
      backgroundThrottling: false,
      preload: path.join(__dirname, "preload.cjs"),
    },
  });
  for (const eventName of ["will-navigate", "will-redirect"]) {
    mainWindow.webContents.on(eventName, (event, target) => { if (!isTrusted(target)) event.preventDefault(); });
  }
  mainWindow.webContents.setWindowOpenHandler(({ url }) => {
    if (["https://zadig.akeo.ie/", "https://github.com/lingxin14520/tinkerglass/releases/tag/g3-v0.4.1"].includes(url)) void shell.openExternal(url);
    return { action: "deny" };
  });
  mainWindow.once("ready-to-show", () => {
    if (process.argv.includes("--smoke-check")) return;
    mainWindow.show();
    mainWindow.focus();
  });
  mainWindow.on("closed", () => { mainWindow = undefined; });
  return mainWindow.loadURL(devUrl || `${appOrigin}/app/`);
}

if (!app.requestSingleInstanceLock()) {
  app.quit();
} else {
  app.on("second-instance", () => {
    if (mainWindow) {
      if (mainWindow.isMinimized()) mainWindow.restore();
      mainWindow.show();
      mainWindow.focus();
    }
  });
  app.on("before-quit", () => {
    pcControl?.dispose();
    phoneBridge?.dispose();
    viaBrowser?.dispose();
  });
  app.on("window-all-closed", () => app.quit());
  app.whenReady().then(async () => {
    setupProtocol();
    setupPermissions();
    setupBridge();
    await createWindow();
    if (process.argv.includes("--smoke-check")) {
      let state;
      for (let i=0;i<80;i++){
        state=await mainWindow.webContents.executeJavaScript("({secure:isSecureContext, usb:!!navigator.usb, bridge:!!window.g3Telemetry, text:document.body.innerText.trim().slice(0,120),url:location.href})");
        if(state.secure && state.usb && state.bridge && state.text && state.text !== "Not found") break;
        await new Promise(resolve=>setTimeout(resolve,100));
      }
      if(!(state?.secure && state.usb && state.bridge && state.text && state.text !== "Not found"))throw Error("Renderer startup: "+JSON.stringify(state));
      const out = process.argv.find(x=>x.startsWith("--smoke-output="))?.slice(15);
      if(out)fs.writeFileSync(out,"Tinkerglass ready");
      app.quit();
    }
  }).catch(e=>{
    const out=process.argv.includes("--smoke-check") && process.argv.find(x=>x.startsWith("--smoke-output="))?.slice(15);
    if(out)fs.writeFileSync(out,String(e.stack ?? e));
    console.error(e); app.exit(1);
  });
}
