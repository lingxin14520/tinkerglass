<script lang="ts">
  import type { Snippet } from "svelte";
  import { authorNames, modMaturity, type Manifest } from "#core/manifest.ts";
  import { modReleaseUrl, type ModSource } from "#core/mod-source.ts";
  import { isGitHubSource, safeModLink } from "#web/mod-catalog.ts";
  import Icon, { type IconName } from "./Icon.svelte";
  import ModStats from "./ModStats.svelte";

  let { id, manifest, version, source, tag, versions = [], onversion, stars = null, downloads = null, yanked, local = false, selected = false, disabled = false, onselect, detailHref, children }: {
    id: string;
    manifest?: Manifest;
    version?: string;
    source?: ModSource;
    tag?: string;
    versions?: { tag: string; version: string }[];
    onversion?: (tag: string) => void;
    stars?: number | null;
    downloads?: number | null;
    yanked?: string;
    local?: boolean;
    selected?: boolean;
    disabled?: boolean;
    onselect?: () => void;
    detailHref?: string;
    children?: Snippet;
  } = $props();

  const icon = $derived<IconName>(id === "pcdisplay" ? "monitor" : id === "background" ? "image" : id === "sounds" ? "bolt" : "puzzle");
  const name = $derived(manifest?.name ?? id);
  const sourceUrl = $derived(source?.url ?? safeModLink(manifest?.links?.source));
  const github = $derived(isGitHubSource(source, sourceUrl));
  const displayVersion = $derived(version ?? manifest?.version);
</script>

<article class="available" class:selected>
  <div class="top">
    <span class="mod-icon"><Icon name={icon} size={22} /></span>
    <div class="heading">
      <span class="origin" class:local>{local ? "Local" : "Remote"}</span>
      <h3>{#if detailHref}<a href={detailHref} target={onselect ? "_blank" : undefined}
        rel={onselect ? "noopener" : undefined} aria-label={onselect ? `${name} details (opens in a new tab)` : undefined}>{name}</a>{:else}{name}{/if}</h3>
    </div>
    {#if onselect}
      <label class="select">
        <input type="checkbox" checked={selected} onchange={onselect} disabled={disabled || (!!yanked && !selected)}
          aria-label={`Select ${local ? "local" : "remote"} ${name}${manifest ? "" : ` (${id})`}`} />
      </label>
    {/if}
  </div>

  {#if manifest}
    <p class="summary">{manifest.summary}</p>
    {#if manifest.authors?.length}<p class="byline">By {authorNames(manifest).join(", ")}</p>{/if}
    {#if versions.length && tag}
      <label class="version">Version
        <select value={tag} onchange={(event) => onversion?.(event.currentTarget.value)} {disabled}>
          {#each versions as release (release.tag)}<option value={release.tag}>{release.version} ({release.tag})</option>{/each}
        </select>
      </label>
    {/if}
    <div class="facts">
      {#if source && tag}
        <a class="fact link" href={modReleaseUrl(source, tag)} aria-label={`Release ${tag}, version ${displayVersion}`}>v{displayVersion} ↗</a>
      {:else}
        <span class="fact">v{displayVersion}</span>
      {/if}
      {#if sourceUrl}<a class="fact link" href={sourceUrl}>{#if github}<Icon name="github" size={14} />{/if} {github ? "GitHub" : "Source"} ↗</a>{/if}
      <ModStats {stars} {downloads} />
      {#if modMaturity(manifest) !== "stable"}<span class="pill warn">{modMaturity(manifest).toUpperCase()}</span>{/if}
      {#if manifest.web?.panel}<span class="fact">Web panel</span>{/if}
    </div>
  {:else}
    <p class="small muted">Mod details unavailable in the current bundle.</p>
    {#if version}<span class="fact">v{version}</span>{/if}
  {/if}

  {#if yanked}<p class="yanked" role="alert">Yanked: {yanked}</p>{/if}

  {@render children?.()}
</article>

<style>
  .available { position: relative; display: flex; flex-direction: column; gap: 14px; min-width: 0; height: 100%; padding: 20px;
    border: 1px solid var(--line); border-radius: var(--r); background: var(--surface); box-shadow: var(--shadow);
    overflow-wrap: anywhere; transition: border-color 0.15s, box-shadow 0.15s; }
  .available:hover { border-color: var(--line-strong); }
  .available.selected { border-color: color-mix(in srgb, var(--accent) 70%, var(--line)); }
  .top { display: flex; align-items: flex-start; gap: 12px; }
  .mod-icon { display: grid; place-items: center; flex: none; width: 42px; height: 42px; border-radius: 12px;
    color: var(--accent); background: var(--accent-soft); }
  .heading { display: grid; gap: 4px; flex: 1; min-width: 0; }
  .select { display: grid; place-items: center; flex: none; width: 44px; height: 44px; cursor: pointer; }
  .select:has(input:disabled) { cursor: not-allowed; }
  .select input { width: 20px; height: 20px; margin: 0; }
  .origin { justify-self: start; padding: 3px 7px; border-radius: 6px; background: var(--surface-2); color: var(--muted);
    font-size: 10px; font-weight: 750; letter-spacing: 0.07em; text-transform: uppercase; }
  .origin.local { background: var(--accent-soft); color: var(--accent); }
  h3 { font-size: 17px; }
  h3 a { color: inherit; text-decoration: none; }
  h3 a:hover { color: var(--accent); text-decoration: underline; }
  .summary { color: var(--muted); line-height: 1.5; }
  .byline { color: var(--muted); font-size: 13px; margin-top: -6px; }
  .version { display: grid; gap: 5px; font-size: 13px; font-weight: 620; }
  .facts { display: flex; flex-wrap: wrap; align-items: center; gap: 6px; }
  .fact { padding: 4px 9px; border-radius: 6px; background: var(--surface-2); color: var(--muted); font-size: 12px; font-weight: 600; }
  .link { display: inline-flex; align-items: center; gap: 4px; text-decoration: none; color: var(--accent); }
  .link:hover { text-decoration: underline; }
  .yanked { padding: 10px 12px; border-radius: var(--r-sm); background: var(--bad-soft); color: var(--bad); font-size: 13px; }
  @media (max-width: 600px) {
    .available { padding: 16px; }
  }
</style>
