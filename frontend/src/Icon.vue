<script setup lang="ts">
defineProps<{ name: string; size?: number }>()
const paths: Record<string, string> = {
  user: 'M16 7a4 4 0 1 1-8 0 4 4 0 0 1 8 0ZM4 21v-2a6 6 0 0 1 6-6h4a6 6 0 0 1 6 6v2',
  chart: 'M3 3v18h18M8 16v-4m5 4V5m5 11V9',
  alert: 'M12 3 2 21h20zM12 9v5m0 3h.01',
  metro: 'M5 16V6a3 3 0 0 1 3-3h8a3 3 0 0 1 3 3v10a3 3 0 0 1-3 3H8a3 3 0 0 1-3-3ZM5 11h14M9 19l-2 3m8-3 2 3M8.7 15h.1m6.4 0h.1',
  route: 'M8 5a3 3 0 1 1-6 0 3 3 0 1 1 6 0Zm0 0h9a3.5 3.5 0 1 1 0 7H7a3.5 3.5 0 1 0 0 7h9m6 0a3 3 0 1 1-6 0 3 3 0 1 1 6 0Z',
  map: 'M3 6l6-3 6 3 6-3v15l-6 3-6-3-6 3zM9 3v15M15 6v15',
  grid: 'M3 3h7v7H3zM14 3h7v7h-7zM3 14h7v7H3zM14 14h7v7h-7z',
  heart: 'M12 21C9 18 2 14 2 8.5A5.5 5.5 0 0 1 12 5a5.5 5.5 0 0 1 10 3.5C22 14 15 18 12 21Z',
  star: 'm12 2 3 6.4 7 .9-5.2 5 1.4 7L12 18l-6.2 3.3 1.4-7L2 9.3l7-.9Z',
  history: 'M3 4v6h6M3 10a9 9 0 1 1 1 7m8-10v5l3 2',
  refresh: 'M21 4v6h-6M3 20v-6h6M4 9a8.5 8.5 0 0 1 14-3l3 4M3 14l3 4a8.5 8.5 0 0 0 14-3',
  navigation: 'm21 3-7 18-3-8-8-3z',
  compass: 'M22 12a10 10 0 1 1-20 0 10 10 0 1 1 20 0Zm-6-4-2.4 5.6L8 16l2.4-5.6z',
  settings: 'M3 7h3m5 0h10M3 17h10m5 0h3M11 7a2.5 2.5 0 1 1-5 0 2.5 2.5 0 1 1 5 0Zm7 10a2.5 2.5 0 1 1-5 0 2.5 2.5 0 1 1 5 0Z',
  bolt: 'M14 2 4 14h7l-1 8 10-12h-7z',
  landmark: 'm3 9 9-6 9 6H3Zm2 3v6m5-6v6m4-6v6m5-6v6M2 21h20',
  building: 'M3 21V8h7v13m0-18h9v18M2 21h20M6 12h1m-1 4h1m6-9h2m-2 4h2m-2 4h2',
  download: 'M12 3v12m-5-5 5 5 5-5M4 16v5h16v-5',
  leaf: 'M20 3C17 6 5 2 4 13c-1 9 12 10 15 2 2-5 1-9 1-12ZM3 22l11-11',
  down: 'm5 9 7 7 7-7',
  back: 'M20 12H4m7-7-7 7 7 7',
  expand: 'M3 9V3h6m6 0h6v6m0 6v6h-6m-6 0H3v-6',
  shrink: 'M9 3v6H3m18 0h-6V3m0 18v-6h6M3 15h6v6',
  outbound: 'M6 18 18 6M7 6h11v11',
  compare: 'M3 4h7v16H3zM14 4h7v16h-7zM3 9h7m4 0h7',
  mouse: 'M5 9a7 7 0 0 1 14 0v6a7 7 0 0 1-14 0zM12 6v4',
  edit: 'm4 15 12-12 5 5L9 20l-6 1zm9-9 5 5',
  trash: 'M3 6h18M9 6V3h6v3M5 6l1 15h12l1-15m-9 4v7m4-7v7',
  bulb: 'M9 17c0-4-4-4-4-9a7 7 0 1 1 14 0c0 5-4 5-4 9zM10 21h4',
  pin: 'M19 10c0 5-7 10-7 10s-7-5-7-10a7 7 0 1 1 14 0Zm-4.5 0a2.5 2.5 0 1 0-5 0 2.5 2.5 0 0 0 5 0Z',
  search: 'M21 21l-5-5m2-5a7 7 0 1 1-14 0 7 7 0 0 1 14 0Z',
  database: 'M4 6c0-2 4-4 8-4s8 2 8 4-4 4-8 4-8-2-8-4Zm0 0v6c0 2 4 4 8 4s8-2 8-4V6M4 12v6c0 2 4 4 8 4s8-2 8-4v-6',
  ruler: 'M3 15 15 3l6 6L9 21Zm10-10 2 2m-5 1 3 3m-6 0 2 2m-5 1 3 3',
  clock: 'M22 12a10 10 0 1 1-20 0 10 10 0 0 1 20 0Zm-10-5v5l3 2',
  coin: 'M22 12a10 10 0 1 1-20 0 10 10 0 0 1 20 0ZM9 8l3 4 3-4m-6 4h6m-6 3h6m-3-3v6',
  switch: 'M4 7h16l-4-4m4 4-4 4M20 17H4l4-4m-4 4 4 4',
  swap: 'M8 3v18m-4-4 4 4 4-4m4 4V3m-4 4 4-4 4 4',
  arrow: 'M4 12h15m-6-6 6 6-6 6',
  chevron: 'm9 5 7 7-7 7',
  plus: 'M12 5v14M5 12h14', minus: 'M5 12h14',
  target: 'M12 2v4m0 12v4M2 12h4m12 0h4m-3-0a7 7 0 1 1-14 0 7 7 0 0 1 14 0Z',
  layers: 'm12 3 10 5-10 5L2 8Zm-10 9 10 5 10-5M2 16l10 5 10-5',
  fit: 'M3 9V3h6m6 0h6v6m0 6v6h-6m-6 0H3v-6M15 12a3 3 0 1 1-6 0 3 3 0 1 1 6 0Z',
  info: 'M22 12a10 10 0 1 1-20 0 10 10 0 0 1 20 0Zm-10-1v6m0-10h.01',
  close: 'm6 6 12 12M18 6 6 18',
  check: 'm5 12 4 4L19 6',
  branch: 'M6 3v18m0-5c0-7 12-7 12-12m-3 2 3-3 3 3',
}
</script>

<template>
  <svg :width="size ?? 20" :height="size ?? 20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">
    <path :d="paths[name] || paths.info" />
  </svg>
</template>
