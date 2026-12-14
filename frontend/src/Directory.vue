<script setup lang="ts">
import { computed, ref, watch } from 'vue'
import { matchesStation, type Network } from './api'
import Icon from './Icon.vue'

const props = defineProps<{ page: 'lines' | 'stations'; network: Network }>()
const activeLine = defineModel<number | null>('activeLine', { required: true })
const emit = defineEmits<{ station: [id: number] }>()
const line = computed(() => props.network.lines.find(l => l.id === activeLine.value))
const term = ref('')
const stations = computed(() => new Map(props.network.stations.map(s => [s.id, s])))
const shown = computed(() => props.network.stations.filter(s => matchesStation(s, term.value)))
const memberships = computed(() => props.network.line_stations
  .filter(m => m.line_id === activeLine.value)
  .sort((a, b) => (a.station_code || '').localeCompare(b.station_code || '')))
const pane = ref<HTMLElement>()
watch(activeLine, () => { if (pane.value?.parentElement) pane.value.parentElement.scrollTop = 0 })

function select(id: number) {
  emit('station', id)
  if (window.matchMedia('(max-width: 800px)').matches) {
    document.querySelector('.map-column')?.scrollIntoView({ block: 'start' })
  }
}
</script>

<template>
  <section ref="pane" class="directory">
    <template v-if="page === 'stations'">
      <h1>站点查询</h1>
      <label class="filter-input"><Icon name="search" :size="18" /><input v-model="term" type="search" placeholder="输入站名或五位编号" aria-label="站名或五位编号" /></label>
      <p class="muted">共 {{ shown.length }} 座车站</p>
      <button v-for="s in shown" :key="s.id" class="directory-row" @click="select(s.id)">
        <Icon name="pin" :size="17" /><strong>{{ s.name }}</strong>
        <small>{{ s.enabled === false ? '停用' : s.station_codes?.join(' · ') }}</small><Icon name="chevron" :size="14" />
      </button>
      <p v-if="!shown.length" class="empty">没有匹配的车站，请尝试其他站名或编号。</p>
    </template>
    <template v-else-if="!line">
      <h1>线路查询</h1>
      <p class="muted">共 {{ network.lines.length }} 条线路，选择线路查看沿线车站。</p>
      <button v-for="l in network.lines" :key="l.id" class="directory-row" @click="activeLine = l.id">
        <span class="rail-icon" :style="{ background: l.color }"><Icon name="metro" :size="18" /></span>
        <strong>{{ l.name }}</strong>
        <small>{{ l.enabled === false ? '停用' : network.line_stations.filter(m => m.line_id === l.id).length + ' 站' }}</small>
        <Icon name="chevron" :size="15" />
      </button>
    </template>
    <template v-else>
      <button class="link-button" @click="activeLine = null"><Icon name="back" :size="17" />全部线路</button>
      <h1><i class="line-dot" :style="{ background: line.color }" /> {{ line.name }}</h1>
      <p class="muted">{{ line.enabled === false ? '线路停用 · ' : '' }}共 {{ memberships.length }} 站 · 按站点编号排列</p>
      <button v-for="m in memberships" :key="m.station_id" class="directory-row line-row" :style="{ '--rail': line.color }" @click="select(m.station_id)">
        <i /><strong>{{ stations.get(m.station_id)?.name }}</strong>
        <small>{{ stations.get(m.station_id)?.enabled === false ? '停用' : m.station_code }}</small>
        <Icon name="chevron" :size="14" />
      </button>
    </template>
  </section>
</template>
