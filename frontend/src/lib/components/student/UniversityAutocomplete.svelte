<script lang="ts">
  // Search box with a suggestion dropdown for the Explore page.
  // Suggestions come from the C++ Trie (GET /api/search/autocomplete):
  // every typed word is matched as a prefix, and small typos are corrected
  // with edit distance on the same Trie ("bocconni" -> Bocconi).
  import { goto } from '$app/navigation';
  import Icon from '#lib/components/student/Icon.svelte';

  type Suggestion = {
    slug: string;
    name: string;
    city: string;
    country: string;
    matchedOn: 'name' | 'city' | 'country';
    corrected: boolean;
  };
  type AutocompleteResponse = {
    query: string;
    suggestions: Suggestion[];
    corrections: string[];
    completions: string[];
  };

  let {
    value = $bindable(''),
    trieSlugs = $bindable<string[]>([]),   // every university the Trie matched (up to 20), for the list below
    oninput = () => {},
    onpick = undefined,        // if given: picking calls this instead of opening the university's page
    exclude = [],              // slugs not to suggest (e.g. universities already chosen)
    id = 'uni-search',
    placeholder = 'Search universities, countries, cities, or academic scopes...'
  }: {
    value?: string;
    trieSlugs?: string[];
    oninput?: () => void;
    onpick?: (slug: string) => void;
    exclude?: string[];
    id?: string;
    placeholder?: string;
  } = $props();

  let suggestions = $state<Suggestion[]>([]);
  let corrections = $state<string[]>([]);
  let open = $state(false);
  let active = $state(-1);          // highlighted row for the arrow keys
  let timer: ReturnType<typeof setTimeout> | undefined;
  let requestId = 0;                // ignore answers to old requests

  async function fetchSuggestions(text: string) {
    const id = ++requestId;
    if (text.trim().length === 0) {
      trieSlugs = [];
      suggestions = [];
      corrections = [];
      open = false;
      return;
    }
    try {
      const res = await fetch(`/api/search/autocomplete?q=${encodeURIComponent(text)}&limit=20`);
      if (!res.ok) throw new Error(String(res.status));
      const data = (await res.json()) as AutocompleteResponse;
      if (id !== requestId) return;   // the student kept typing; a newer request is on its way
      trieSlugs = data.suggestions.map((s) => s.slug);
      suggestions = data.suggestions.filter((s) => !exclude.includes(s.slug)).slice(0, 6);   // the dropdown shows the best 6
      corrections = data.corrections;
      active = -1;
      open = suggestions.length > 0;
    } catch {
      if (id !== requestId) return;
      trieSlugs = [];
      suggestions = [];
      corrections = [];
      open = false;                   // the normal filter below still works without the dropdown
    }
  }

  function handleInput() {
    oninput();
    clearTimeout(timer);
    timer = setTimeout(() => fetchSuggestions(value), 120);   // wait for a short pause in typing
  }

  function choose(s: Suggestion) {
    open = false;
    if (onpick) {
      onpick(s.slug);
      value = '';
      suggestions = [];
      return;
    }
    goto(`/explore/university/${s.slug}`);
  }

  // "bocconni -> bocconi": put the corrected word in the box.
  function applyCorrection(c: string) {
    const [wrong, right] = c.split(' -> ');
    const words = value.split(/\s+/).map((w) =>
      w.toLowerCase().normalize('NFD').replace(/[\u0300-\u036f]/g, '') === wrong ? right : w
    );
    value = words.join(' ');
    oninput();
    fetchSuggestions(value);
  }

  function handleKeydown(e: KeyboardEvent) {
    if (!open || suggestions.length === 0) return;
    if (e.key === 'ArrowDown') {
      e.preventDefault();
      active = (active + 1) % suggestions.length;
    } else if (e.key === 'ArrowUp') {
      e.preventDefault();
      active = active <= 0 ? suggestions.length - 1 : active - 1;
    } else if (e.key === 'Enter' && active >= 0) {
      e.preventDefault();
      choose(suggestions[active]);
    } else if (e.key === 'Escape') {
      open = false;
    }
  }

  const fieldLabel: Record<Suggestion['matchedOn'], string> = { name: 'Name', city: 'City', country: 'Country' };
</script>

<div class="relative">
  <span class="absolute left-3.5 top-1/2 -translate-y-1/2 text-[#515f74]"><Icon name="search" class="w-[18px] h-[18px]" /></span>
  <input
    {id}
    aria-label="Search universities"
    role="combobox"
    aria-expanded={open}
    aria-controls={`${id}-list`}
    aria-autocomplete="list"
    autocomplete="off"
    bind:value
    oninput={handleInput}
    onkeydown={handleKeydown}
    onfocus={() => (open = suggestions.length > 0)}
    onblur={() => setTimeout(() => (open = false), 150)}
    {placeholder}
    class="w-full h-12 rounded-xl border border-[#c6c6cd]/60 bg-white pl-11 pr-4 text-sm text-[#0b1c30] placeholder:text-[#78869a] focus:border-[#0b1c30] focus:ring-0"
  />

  {#if open}
    <div id={`${id}-list`} role="listbox" class="absolute z-30 mt-1.5 w-full rounded-xl border border-[#c6c6cd]/60 bg-white shadow-lg overflow-hidden">
      {#if corrections.length > 0}
        <div class="px-4 py-2 text-xs text-[#515f74] border-b border-[#c6c6cd]/40">
          Did you mean
          {#each corrections as c, i}
            <button type="button" class="font-semibold text-[#0b1c30] underline" onmousedown={(e) => { e.preventDefault(); applyCorrection(c); }}>{c.split(' -> ')[1]}</button>{i < corrections.length - 1 ? ', ' : '?'}
          {/each}
        </div>
      {/if}
      {#each suggestions as s, i}
        <button
          type="button"
          role="option"
          aria-selected={i === active}
          class="w-full text-left px-4 py-2.5 flex items-center justify-between gap-3 hover:bg-[#eff4ff] {i === active ? 'bg-[#eff4ff]' : ''}"
          onmousedown={(e) => { e.preventDefault(); choose(s); }}
        >
          <span class="min-w-0">
            <span class="block text-sm font-semibold text-[#0b1c30] truncate">{s.name}</span>
            <span class="block text-xs text-[#515f74] truncate">{[s.city, s.country].filter(Boolean).join(', ')}</span>
          </span>
          <span class="shrink-0 rounded-md bg-[#eff4ff] px-2 py-0.5 text-[10px] font-bold text-[#515f74]">{fieldLabel[s.matchedOn]}</span>
        </button>
      {/each}
      <div class="px-4 py-1.5 text-[10px] text-[#78869a] border-t border-[#c6c6cd]/40">Suggestions from our C++ Trie</div>
    </div>
  {/if}
</div>
