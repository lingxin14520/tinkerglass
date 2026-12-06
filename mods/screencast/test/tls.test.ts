import assert from "node:assert/strict";
import { execFileSync, spawn, spawnSync, type ChildProcess } from "node:child_process";
import { createHash, X509Certificate } from "node:crypto";
import { chmodSync, mkdirSync, mkdtempSync, readFileSync, rmSync, statSync, writeFileSync } from "node:fs";
import https from "node:https";
import type { TLSSocket } from "node:tls";
import { tmpdir } from "node:os";
import { dirname, join, resolve } from "node:path";
import { createInterface } from "node:readline";
import { fileURLToPath } from "node:url";
import { ensureBearssl } from "../../../host/cli/src/bearssl.ts";
import { linuxC } from "../../../host/testing.ts";

const { after, before, test } = linuxC;

const HERE = dirname(fileURLToPath(import.meta.url));
const BRIDGE = resolve(HERE, "../bridge");
const CACHE = resolve(HERE, "../../../out/cache");
const TMP = mkdtempSync(join(tmpdir(), "screencast-tls-"));
const BIN = join(TMP, "tls_driver");
const BIG_BYTES = 1024 * 1024;
const LIMIT = { timeout: 60000 };

let unavailable = "";
const children = new Set<ChildProcess>();
before(async () => {
  let lib;
  try {
    lib = await ensureBearssl(CACHE, { cc: "cc", ar: "ar", args: [] }, () => {});
  } catch (e) {
    unavailable = (e as Error).message;
    return;
  }
  execFileSync("cc", ["-O1", "-Wall", "-Wextra", "-Werror", "-std=gnu11", ...lib.include.flatMap((d) => ["-I", d]), "-o", BIN,
    resolve(HERE, "tls_driver.c"), join(BRIDGE, "tls.c"), join(BRIDGE, "tls_cert.c"), lib.archive], { stdio: "inherit" });
});
after(() => {
  for (const c of children) c.kill("SIGKILL");
  rmSync(TMP, { recursive: true, force: true });
});

const HAVE_OPENSSL = spawnSync("openssl", ["version"], { stdio: "ignore" }).status === 0;
const HAVE_PYTHON = spawnSync("python3", ["--version"], { stdio: "ignore" }).status === 0;

const pem = (der: Buffer) => `-----BEGIN CERTIFICATE-----\n${der.toString("base64").replace(/.{64}/g, "$&\n")}\n-----END CERTIFICATE-----\n`;
const sha256 = (b: Buffer) => createHash("sha256").update(b).digest("hex");
const fresh = (name: string) => {
  const dir = join(TMP, name);
  mkdirSync(dir);
  return dir;
};
const driver = (...args: string[]) => spawnSync(BIN, args, { timeout: 60000 });
const ca = (dir: string, days = 0) => {
  const r = driver("ca", dir, String(days));
  assert.equal(r.status, 0, r.stdout.toString() + r.stderr.toString());
  const m = r.stdout.toString().trim().match(/^created=([01]) fp=([0-9a-f]{64})$/);
  assert.ok(m, r.stdout.toString());
  return { created: m[1] === "1", fp: m[2] };
};

function deferred<T>() {
  let resolve!: (v: T) => void;
  let reject!: (e: unknown) => void;
  const promise = new Promise<T>((res, rej) => {
    resolve = res;
    reject = rej;
  });
  return { promise, resolve, reject };
}

/** The driver as a TLS server on 127.0.0.1 for the given number of connections; its stdout is the record of what each one did. */
function serve(dir: string, ip: string, connections: number) {
  const child = spawn(BIN, ["serve", dir, ip, String(connections)]);
  children.add(child);
  const lines: string[] = [];
  const waiting: { re: RegExp; resolve: (l: string) => void; reject: (e: Error) => void }[] = [];
  createInterface({ input: child.stdout }).on("line", (l) => {
    lines.push(l);
    for (const w of waiting.filter((x) => x.re.test(l))) {
      waiting.splice(waiting.indexOf(w), 1);
      w.resolve(l);
    }
  });
  const exited = deferred<number | null>();
  child.on("close", (code) => {
    exited.resolve(code);
    for (const w of waiting.splice(0)) w.reject(new Error(`the driver ended without a line matching ${w.re}: ${lines.join(" | ")}`));
  });
  const line = (re: RegExp) => {
    const seen = lines.find((l) => re.test(l));
    if (seen) return Promise.resolve(seen);
    const w = deferred<string>();
    waiting.push({ re, resolve: w.resolve, reject: w.reject });
    return w.promise;
  };
  return { lines, line, exited: exited.promise, port: async () => Number((await line(/^port=/)).match(/port=(\d+)/)![1]) };
}

interface Got { status: number; body: Buffer; protocol: string | null; cipher: string | undefined }

function get(port: number, path: string, options: https.RequestOptions = {}) {
  const done = deferred<Got>();
  const req = https.get({ host: "127.0.0.1", port, path, agent: false, ...options }, (res) => {
    const chunks: Buffer[] = [];
    res.on("data", (c) => chunks.push(c));
    res.on("end", () => done.resolve({ status: res.statusCode!, body: Buffer.concat(chunks), protocol: (res.socket as TLSSocket).getProtocol(), cipher: (res.socket as TLSSocket).getCipher()?.name }));
    res.on("error", done.reject);
  });
  req.on("error", done.reject);
  return done.promise;
}

const refused = async (port: number, options: https.RequestOptions) => {
  try {
    await get(port, "/hello", options);
  } catch (e) {
    return (e as NodeJS.ErrnoException).code ?? String(e);
  }
  return assert.fail("the connection was accepted");
};

test("the authority is made once, kept in a 0600 file, and replaced before it runs out or when its key does not fit", (t) => {
  if (unavailable) return t.skip(unavailable);
  const dir = fresh("ca");
  const first = ca(dir);
  assert.equal(first.created, true);
  assert.equal(statSync(join(dir, "ca.key")).mode & 0o777, 0o600);
  assert.equal(statSync(join(dir, "ca.crt")).mode & 0o777, 0o644);
  assert.equal(readFileSync(join(dir, "ca.key")).length, 121);
  const der = readFileSync(join(dir, "ca.crt"));
  assert.equal(first.fp, sha256(der));
  const x = new X509Certificate(der);
  assert.equal(x.ca, true);
  assert.match(x.subject, /CN=tinkerglass goggles CA [0-9a-f]{8}/);
  assert.equal(x.subject, x.issuer);
  assert.equal(x.verify(x.publicKey), true);
  const years = (new Date(x.validTo).getTime() - new Date(x.validFrom).getTime()) / 86400e3 / 365.25;
  assert.ok(years > 9.9 && years < 10.1, String(years));

  assert.deepEqual(ca(dir), { created: false, fp: first.fp });
  assert.deepEqual(ca(dir, 3000), { created: false, fp: first.fp });
  const renewed = ca(dir, 3300);
  assert.equal(renewed.created, true);
  assert.notEqual(renewed.fp, first.fp);
  assert.deepEqual(ca(dir), { created: false, fp: renewed.fp });

  const other = fresh("ca-other");
  const otherCa = ca(other);
  writeFileSync(join(dir, "ca.key"), readFileSync(join(other, "ca.key")), { mode: 0o600 });
  const mismatched = ca(dir);
  assert.equal(mismatched.created, true);
  assert.notEqual(mismatched.fp, otherCa.fp);
  assert.notEqual(mismatched.fp, renewed.fp);

  writeFileSync(join(dir, "ca.key"), "not a key");
  chmodSync(join(dir, "ca.key"), 0o600);
  const broken = ca(dir);
  assert.equal(broken.created, true);
  assert.equal(statSync(join(dir, "ca.key")).mode & 0o777, 0o600);
  rmSync(join(dir, "ca.crt"));
  assert.equal(ca(dir).created, true);
});

test("a browser that trusts the authority gets TLS 1.2, ECDHE-ECDSA with AES-128-GCM, and every byte of a long stream", LIMIT, async (t) => {
  if (unavailable) return t.skip(unavailable);
  const dir = fresh("serve");
  const srv = serve(dir, "127.0.0.1", 2);
  const port = await srv.port();
  const trust = pem(readFileSync(join(dir, "ca.crt")));
  const hello = await get(port, "/hello", { ca: trust });
  assert.deepEqual([hello.status, hello.body.toString(), hello.protocol, hello.cipher], [200, "hello", "TLSv1.2", "ECDHE-ECDSA-AES128-GCM-SHA256"]);
  const big = await get(port, "/big", { ca: trust });
  const want = Buffer.alloc(BIG_BYTES);
  for (let i = 0; i < BIG_BYTES; i++) want[i] = (i * 31 + (i >> 8)) & 255;
  assert.equal(big.body.length, BIG_BYTES);
  assert.equal(sha256(big.body), sha256(want));
  assert.equal(await srv.exited, 0);
  assert.deepEqual(srv.lines.slice(1), ["1: GET /hello: sent", "2: GET /big: sent"]);
});

test("the certificate names the goggles' address and is signed by the authority", LIMIT, async (t) => {
  if (unavailable) return t.skip(unavailable);
  const dir = fresh("leaf");
  const srv = serve(dir, "192.168.68.70", 1);
  const port = await srv.port();
  const trust = pem(readFileSync(join(dir, "ca.crt")));
  const peer = deferred<X509Certificate>();
  const req = https.get({ host: "127.0.0.1", port, path: "/hello", agent: false, ca: trust, checkServerIdentity: () => undefined }, (res) => {
    peer.resolve(new X509Certificate((res.socket as TLSSocket).getPeerCertificate().raw));
    res.resume();
  });
  req.on("error", peer.reject);
  const x = await peer.promise;
  assert.equal(x.subjectAltName, "IP Address:192.168.68.70");
  assert.equal(x.ca, false);
  assert.equal(x.verify(new X509Certificate(readFileSync(join(dir, "ca.crt"))).publicKey), true);
  assert.deepEqual(x.keyUsage, ["1.3.6.1.5.5.7.3.1"]);
  const days = (new Date(x.validTo).getTime() - new Date(x.validFrom).getTime()) / 86400e3;
  assert.ok(days > 396 && days < 400, String(days));
  assert.equal(await srv.exited, 0);
});

test("a browser that does not trust the authority, asks for another protocol or another name is turned away", LIMIT, async (t) => {
  if (unavailable) return t.skip(unavailable);
  const dir = fresh("refuse");
  const srv = serve(dir, "127.0.0.1", 5);
  const port = await srv.port();
  const trust = pem(readFileSync(join(dir, "ca.crt")));
  assert.match(await refused(port, {}), /SELF_SIGNED|UNABLE_TO_VERIFY|CERT/);
  await srv.line(/^1: handshake: ok, no request$/);
  await refused(port, { ca: trust, minVersion: "TLSv1.3" });
  await srv.line(/^2: handshake: no protocol or cipher suite in common with the browser \(sent alert 40\)$/);
  await refused(port, { ca: trust, maxVersion: "TLSv1.2", ciphers: "ECDHE-RSA-AES128-GCM-SHA256" });
  await srv.line(/^3: handshake: no protocol or cipher suite in common with the browser \(sent alert 40\)$/);
  assert.equal(await refused(port, { ca: trust, servername: "localhost" }), "ERR_TLS_CERT_ALTNAME_INVALID");
  await srv.line(/^4: handshake: ok, no request$/);
  const first = deferred<void>();
  const req = https.get({ host: "127.0.0.1", port, path: "/gone", agent: false, ca: trust }, (res) => {
    res.once("data", () => {
      res.destroy();
      first.resolve();
    });
  });
  req.on("error", first.reject);
  await first.promise;
  await srv.line(/^5: GET \/gone: peer gone$/);
  assert.equal(await srv.exited, 0);
});

test("a browser that stops reading ends the session within the stall time", LIMIT, async (t) => {
  if (unavailable) return t.skip(unavailable);
  const dir = fresh("stall");
  const srv = serve(dir, "127.0.0.1", 1);
  const port = await srv.port();
  const req = https.get({ host: "127.0.0.1", port, path: "/stall", agent: false, ca: pem(readFileSync(join(dir, "ca.crt"))) }, (res) => res.pause());
  req.on("error", () => {});
  const m = (await srv.line(/^1: GET \/stall: /)).match(/stalled after (\d+) ms$/);
  req.destroy();
  assert.ok(m, srv.lines.join(" | "));
  assert.ok(Number(m[1]) >= 250 && Number(m[1]) < 5000, m[1]);
  await srv.exited;
});

test("a leaf is issued only for the private network addresses the authority is limited to", (t) => {
  if (unavailable) return t.skip(unavailable);
  const dir = fresh("ips");
  for (const ip of ["127.0.0.1", "10.0.0.1", "10.255.255.254", "172.16.0.1", "172.31.255.1", "192.168.4.1", "192.168.68.70", "169.254.7.7"]) {
    const r = driver("serve", dir, ip, "0");
    assert.equal(r.status, 0, `${ip}: ${r.stdout}`);
  }
  for (const ip of ["8.8.8.8", "172.15.255.255", "172.32.0.1", "192.169.0.1", "100.64.0.1", "11.0.0.1", "0.0.0.0", "224.0.0.1", "169.255.0.1"]) {
    const r = driver("serve", dir, ip, "0");
    assert.equal(r.status, 3, `${ip}: ${r.stdout}`);
    assert.match(r.stdout.toString(), /^refused: /);
  }
});

test("openssl, a second implementation, accepts the chain, the name constraints and the address", { ...LIMIT, skip: !HAVE_OPENSSL && "needs openssl" }, async (t) => {
  if (unavailable) return t.skip(unavailable);
  const dir = fresh("openssl");
  const srv = serve(dir, "127.0.0.1", 2);
  const port = await srv.port();
  const caPem = join(dir, "ca.pem");
  writeFileSync(caPem, pem(readFileSync(join(dir, "ca.crt"))));
  const connect = (ip: string) => spawnSync("openssl", ["s_client", "-connect", `127.0.0.1:${port}`, "-CAfile", caPem, "-verify_return_error", "-verify_ip", ip, "-tls1_2", "-brief"],
    { input: "GET /hello HTTP/1.1\r\nHost: x\r\n\r\n", timeout: 20000 });
  const ok = connect("127.0.0.1");
  const text = ok.stdout.toString() + ok.stderr.toString();
  assert.match(text, /Protocol version: TLSv1\.2/);
  assert.match(text, /Ciphersuite: ECDHE-ECDSA-AES128-GCM-SHA256/);
  assert.match(text, /Verification: OK/);
  assert.equal(await srv.line(/GET \/hello/), "1: GET /hello: sent");
  const wrong = connect("127.0.0.2");
  assert.doesNotMatch(wrong.stdout.toString() + wrong.stderr.toString(), /Verification: OK/);
  await srv.exited;
  const info = spawnSync("openssl", ["x509", "-inform", "DER", "-in", join(dir, "ca.crt"), "-noout", "-text"]).stdout.toString();
  assert.match(info, /CA:TRUE/);
  assert.match(info, /Name Constraints/);
  for (const net of ["127.0.0.0/255.0.0.0", "10.0.0.0/255.0.0.0", "172.16.0.0/255.240.0.0", "192.168.0.0/255.255.0.0", "169.254.0.0/255.255.0.0"])
    assert.ok(info.includes(`IP:${net}`), net);
  assert.match(info, /Certificate Sign/);
});

test("the Apple profile installs the authority as a root and nothing else", { skip: !HAVE_PYTHON && "needs python3" }, (t) => {
  if (unavailable) return t.skip(unavailable);
  const dir = fresh("profile");
  const first = ca(dir);
  const r = driver("profile", dir);
  assert.equal(r.status, 0);
  const script = "import plistlib,sys,json,base64\nd=plistlib.loads(sys.stdin.buffer.read())\nc=d['PayloadContent']\nprint(json.dumps({'n':len(c),'type':c[0]['PayloadType'],'outer':d['PayloadType'],'der':base64.b64encode(c[0]['PayloadContent']).decode(),'id':c[0]['PayloadIdentifier'],'uuid':[d['PayloadUUID'],c[0]['PayloadUUID']]}))";
  const p = spawnSync("python3", ["-c", script], { input: r.stdout });
  assert.equal(p.status, 0, p.stderr.toString());
  const got = JSON.parse(p.stdout.toString());
  assert.equal(got.n, 1);
  assert.equal(got.type, "com.apple.security.root");
  assert.equal(got.outer, "Configuration");
  assert.equal(Buffer.from(got.der, "base64").toString("hex"), readFileSync(join(dir, "ca.crt")).toString("hex"));
  assert.ok(got.id.includes(first.fp.slice(0, 8)));
  assert.notEqual(got.uuid[0], got.uuid[1]);
  assert.equal(driver("profile", dir).stdout.toString(), r.stdout.toString());
});
