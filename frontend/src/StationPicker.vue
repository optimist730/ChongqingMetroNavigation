<script setup lang="ts">
import { computed, nextTick, ref, watch } from 'vue'
import { matchesStation, type Station } from './api'
import Icon from './Icon.vue'

const model = defineModel<number | null>({ required: true })
const props = defineProps<{ stations: Station[]; label: string; kind?: 'start' | 'end' }>()
const text = ref('')
const open = ref(false)
const cursor = ref(0)
const input = ref<HTMLInputElement>()
const listId = computed(() => `stations-${props.kind ?? 'search'}`)
const matches = computed(() => props.stations.filter(s => s.enabled !== false && matchesStation(s, text.value)).slice(0, 8))
watch(() => [model.value, props.stations] as const, ([id, stations]) => { text.value = stations.find(s => s.id === id)?.name ?? '' }, { immediate: true })

function choose(station: Station) {
  text.value = station.name
  model.value = station.id
  open.value = false
  input.value?.blur()
}

async function onInput(event: Event) {
  const value = (event.target as HTMLInputElement).value
  if (model.value !== null) {
    model.value = null
    await nextTick()
  }
  text.value = value
  open.value = true
  cursor.value = 0
}

function key(event: KeyboardEvent) {
  if (event.key === 'Escape') { open.value = false; return }
  if (event.key === 'ArrowDown' || event.key === 'ArrowUp') {
    event.preventDefault()
    open.value = true
    cursor.value = Math.max(0, Math.min(matches.value.length - 1, cursor.value + (event.key === 'ArrowDown' ? 1 : -1)))
  }
  const station = matches.value[cursor.value]
  if (event.key === 'Enter' && open.value && station) { event.preventDefault(); choose(station) }
}
</script>

<template>
  <div class="picker">
    <label :for="listId + '-input'">{{ label }}</label>
    <div class="picker-input">
      <i :class="['endpoint', kind === 'end' && 'end']" />
      <input :id="listId + '-input'" ref="input" :value="text" placeholder="输入站名或五位编号" autocomplete="off" role="combobox" :aria-expanded="open" :aria-controls="listId" :aria-activedescendant="open && matches[cursor] ? `${listId}-${cursor}` : undefined" @input="onInput" @keydown="key" @focus="open = true; cursor = 0" @blur="open = false" />
      <Icon name="search" :size="15" />
    </div>
    <div v-if="open" :id="listId" class="suggestions" role="listbox">
      <button v-for="(station, i) in matches" :id="`${listId}-${i}`" :key="station.id" type="button" role="option" :aria-selected="i === cursor" :aria-label="station.name" :class="{ active: i === cursor }" @mousedown.prevent @click="choose(station)"><span>{{ station.name }} <small>{{ station.station_codes?.join(' · ') }}</small></span><Icon name="chevron" :size="12" /></button>
      <p v-if="!matches.length">未找到可用站点</p>
    </div>
  </div>
</template>
