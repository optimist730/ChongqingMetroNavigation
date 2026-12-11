<script setup lang="ts">
defineProps<{ name: string; size?: number }>()
const paths: Record<string, string> = {
  metro: 'M5 16V6a3 3 0 0 1 3-3h8a3 3 0 0 1 3 3v10a3 3 0 0 1-3 3H8a3 3 0 0 1-3-3ZM5 11h14M9 19l-2 3m8-3 2 3M8.7 15h.1m6.4 0h.1',
  route: 'M6 20V8a4 4 0 0 1 4-4h8m-4-4 4 4-4 4M3 20a3 3 0 1 0 6 0 3 3 0 0 0-6 0Z',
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
  fit: 'M3 9V3h6m6 0h6v6m0 6v6h-6m-6 0H3v-6',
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
