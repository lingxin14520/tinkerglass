const loopback = new Set(["127.0.0.1", "[::1]", "localhost"]);
function developerUrl(value, packaged) {
  if (!value || packaged) return undefined;
  try {
    const u = new URL(value);
    if (["http:", "https:"].includes(u.protocol) && loopback.has(u.hostname) && !u.username && !u.password) return u.href;
  } catch {}
}
function isTrusted(value, devUrl) {
  try {
    const u = new URL(value);
    if (u.username || u.password) return false;
    return (u.protocol === "tg-desktop:" && u.host === "local") || Boolean(devUrl && u.origin === new URL(devUrl).origin && ["http:", "https:"].includes(u.protocol));
  } catch { return false; }
}
module.exports = { developerUrl, isTrusted };
