import { authorNames, isExperimental, modMaturity, type Manifest, type ModMaturity } from "#core/manifest.ts";
import { compareModCounts, type KnownMod } from "#core/mod-proxy.ts";
import type { ModSource } from "#core/mod-source.ts";
import { rcompare, satisfies, valid } from "semver";

export type ListedMod =
  | { kind: "local"; mod: { id: string; directory: string; manifest?: Manifest } }
  | { kind: "remote"; mod: KnownMod };

export function compatibleManifest(manifest: Manifest, platformVersion: string): boolean {
  if (!valid(platformVersion)) throw new Error("The tinkerglass bundle has an invalid version.");
  return manifest.schema === 2 || satisfies(platformVersion, manifest.tinkerglass);
}

export function compatibleReleases(mods: KnownMod[], platformVersion: string): KnownMod[] {
  if (!valid(platformVersion)) throw new Error("The tinkerglass bundle has an invalid version.");
  return mods.filter((mod) => mod.yanked === undefined && compatibleManifest(mod.manifest, platformVersion))
    .sort((a, b) => rcompare(a.version, b.version) || a.tag.localeCompare(b.tag));
}

export function catalogReleases(mods: KnownMod[], platformVersion: string, tags: Record<string, string>): KnownMod[] {
  const grouped = new Map<string, KnownMod[]>();
  for (const mod of compatibleReleases(mods, platformVersion)) {
    const releases = grouped.get(mod.source.url) ?? [];
    releases.push(mod);
    grouped.set(mod.source.url, releases);
  }
  return [...grouped.values()].map((releases) => releases.find((mod) => mod.tag === tags[mod.source.url]) ?? releases[0]);
}

export function spdxLicenseUrl(license: string): string | null {
  if (!/^[A-Za-z0-9][A-Za-z0-9.-]*$/.test(license) ||
      /^(?:LicenseRef-|DocumentRef-|NONE$|NOASSERTION$)/i.test(license)) return null;
  return `https://spdx.org/licenses/${license}.html`;
}

export function safeModLink(value: string | undefined): string | null {
  if (!value) return null;
  try {
    const url = new URL(value);
    return (url.protocol === "https:" || url.protocol === "http:") && !url.username && !url.password ? url.href : null;
  } catch { return null; }
}

export function isGitHubSource(source: ModSource | undefined, url: string | null): boolean {
  return !!source || !!url && new URL(url).hostname === "github.com";
}

export function filterMods(
  mods: ListedMod[], query: string, origin: "all" | "local" | "remote",
  status: "all" | "experimental" | "other" | ModMaturity, sort: "name" | "stars" | "downloads" | "author",
): ListedMod[] {
  const terms = query.toLocaleLowerCase().trim().split(/\s+/).filter(Boolean);
  return mods.filter(({ kind, mod }) => {
    if (origin !== "all" && kind !== origin) return false;
    const manifest = mod.manifest;
    if (status === "experimental" && (!manifest || !isExperimental(manifest))) return false;
    if (status === "other" && (!manifest || isExperimental(manifest))) return false;
    if (status !== "all" && status !== "experimental" && status !== "other" &&
        (!manifest || modMaturity(manifest) !== status)) return false;
    const text = [
      mod.id, manifest?.name, manifest?.summary, manifest?.description, manifest?.version,
      manifest?.license, ...(manifest ? authorNames(manifest) : []),
      ...(manifest?.schema === 3 ? Object.entries(manifest.platforms).flat() : manifest?.firmware ?? []),
      ...(manifest?.capabilities ?? []), manifest?.schema === 3 ? manifest.tinkerglass : undefined,
      ...Object.entries(manifest?.requires ?? {}).flat(), ...Object.entries(manifest?.conflicts ?? {}).flat(),
      kind === "remote" ? mod.source.url : undefined,
    ].filter((value): value is string => typeof value === "string").join(" ").toLocaleLowerCase();
    return terms.every((term) => text.includes(term));
  }).sort((a, b) => {
    if (sort === "stars" || sort === "downloads") {
      const order = compareModCounts(a.kind === "remote" ? a.mod[sort] : null, b.kind === "remote" ? b.mod[sort] : null);
      if (order) return order;
    }
    if (sort === "author") {
      const aAuthor = a.mod.manifest && authorNames(a.mod.manifest)[0];
      const bAuthor = b.mod.manifest && authorNames(b.mod.manifest)[0];
      if (!aAuthor && bAuthor) return 1;
      if (aAuthor && !bAuthor) return -1;
      if (aAuthor && bAuthor) {
        const order = aAuthor.localeCompare(bAuthor);
        if (order) return order;
      }
    }
    return (a.mod.manifest?.name ?? a.mod.id).localeCompare(b.mod.manifest?.name ?? b.mod.id)
      || a.mod.id.localeCompare(b.mod.id)
      || a.kind.localeCompare(b.kind)
      || (a.kind === "remote" && b.kind === "remote" ? a.mod.source.url.localeCompare(b.mod.source.url) : 0);
  });
}
