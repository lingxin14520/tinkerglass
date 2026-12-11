import { firmwareFromBuild, firmwareInfo, type FirmwareInfo } from "./contract.ts";
import type { Device } from "./device.ts";

export type SelinuxMode = "Enforcing" | "Permissive" | "unknown";

export async function selinuxMode(dev: Device): Promise<SelinuxMode> {
  // The ADB root shell (u:r:su:s0) may not read the mode while enforcing: both
  // getenforce and the sysfs file then say "Permission denied". A permissive
  // kernel denies nothing, so a denial itself means enforcing (seen on fw 01.00.1600).
  let denied = false;
  for (let i = 0; i < 3; i++) {
    const r = await dev.sh("getenforce 2>&1 || cat /sys/fs/selinux/enforce 2>&1");
    const t = r.out.trim();
    if (/^permissive$/i.test(t) || t === "0") return "Permissive";
    if (/^enforcing$/i.test(t) || t === "1") return "Enforcing";
    if (/permission denied/i.test(t)) denied = true;
  }
  return denied ? "Enforcing" : "unknown";
}
/** Connecting must never change the device security policy. */
export const stayedEnforcing = (fw: FirmwareInfo | undefined) =>
  `SELinux stays enforcing (firmware ${fw?.version ?? "unknown"}). Status and logs are available; installation and startup require an authorized development device.`;
export async function connected(dev: Device): Promise<void> {
  dev.permissive = false;
  const fw = firmwareInfo(firmwareFromBuild((await dev.sh("getprop ro.dji.build.version")).out.trim()));
  dev.permissive = (await selinuxMode(dev)) === "Permissive";
  dev.firmware = fw;
}

export function requirePermissive(dev: Device): void {
  if (dev.permissive !== false) return;
  throw new Error(dev.firmware ? stayedEnforcing(dev.firmware)
    : "the SELinux mode is not known: the ADB connection did not finish opening; reconnect");
}
