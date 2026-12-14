<script setup lang="ts">
import { computed } from 'vue'
import { km, minutes, modes, type Network, type Route } from './api'
import Icon from './Icon.vue'

const props = defineProps<{ network: Network; route: Route; routes: Route[] }>()
defineEmits<{ select: [mode: Route['mode']] }>()

const lines = computed(() => new Map(props.network.lines.map(l => [l.id, l])))
const stations = computed(() => new Map(props.network.stations.map(s => [s.id, s.name])))
const weights = computed(() => new Map(props.route.edges.map(e => [e.id, e.weights])))
const preference = (route: Route) => modes.find(item => item.id === route.mode)
const fare = (route: Route) => route.fare_yuan != null ? `${route.fare_yuan} 元` : route.fare_note ?? '—'

function objective(route: Route) {
  const totals = route.totals
  if (!totals) return '不可达'
  switch (route.mode) {
    case 'distance': return km(totals.distance_m)
    case 'time': return minutes(totals.time_s)
    case 'transfers': return `${totals.transfers} 次`
  }
}
</script>

<template>
  <article v-if="routes.length > 1" class="result-card compare-card">
    <div class="section-title"><h2><Icon name="compare" :size="17" />方案对比</h2></div>
    <button v-for="item in routes" :key="item.mode" class="comparison-row" :aria-pressed="item.mode === route.mode" @click="$emit('select', item.mode)">
      <Icon :name="preference(item)?.icon ?? 'route'" :size="16" />
      <span>{{ preference(item)?.name }}</span>
      <strong>{{ objective(item) }}</strong>
      <Icon :name="item.mode === route.mode ? 'check' : 'chevron'" :size="15" />
      <small v-if="item.totals">{{ km(item.totals.distance_m) }} · {{ minutes(item.totals.time_s) }} · {{ fare(item) }} · {{ item.totals.transfers }} 次换乘</small>
    </button>
  </article>
  <article class="result-card" aria-live="polite">
    <div class="section-title">
      <h2><Icon name="route" :size="18" />{{ preference(route)?.name }}</h2>
      <span class="subtle-tag">{{ route.algorithm === 'dijkstra' ? 'Dijkstra' : 'Floyd' }}</span>
    </div>
    <p v-if="!route.reachable || !route.edges.length" class="notice" :class="{ error: !route.reachable }">{{ route.message }}</p>
    <template v-if="route.totals">
      <div class="metrics">
        <div><small><Icon name="clock" :size="16" />预计用时</small><strong>{{ minutes(route.totals.time_s) }}</strong></div>
        <div><small><Icon name="ruler" :size="16" />轨道里程</small><strong>{{ km(route.totals.distance_m) }}</strong></div>
        <div><small><Icon name="switch" :size="16" />换乘次数</small><strong>{{ route.totals.transfers }} 次</strong></div>
        <div><small><Icon name="coin" :size="16" />单程参考票价</small><strong>{{ fare(route) }}</strong></div>
      </div>
      <div v-if="route.edges.length" :key="route.mode" class="itinerary">
        <details v-for="(segment, index) in route.segments" :key="index">
          <summary>
            <template v-if="segment.type === 'ride'">
              <span class="rail-icon" :style="{ background: lines.get(segment.line_id)?.color }"><Icon name="metro" :size="19" /></span>
              <span>
                <strong>{{ lines.get(segment.line_id)?.name }}</strong>
                <small>{{ stations.get(segment.station_ids[0]) }} → {{ stations.get(segment.station_ids.at(-1)!) }} · {{ segment.edge_ids.length }} 站</small>
              </span>
            </template>
            <template v-else>
              <span class="rail-icon transfer"><Icon name="switch" :size="17" /></span>
              <span>
                <strong>{{ stations.get(segment.station_id) }}换乘</strong>
                <small>{{ lines.get(segment.from_line_id)?.name }} → {{ lines.get(segment.to_line_id)?.name }}</small>
              </span>
            </template>
            <Icon name="down" :size="16" />
          </summary>
          <div class="edge-weights" v-for="(id, i) in segment.edge_ids" :key="id">
            <template v-if="segment.type === 'ride'">
              <span>{{ stations.get(segment.station_ids[i]) }} → {{ stations.get(segment.station_ids[i + 1]) }}</span>
              <small v-if="weights.has(id)">{{ km(weights.get(id)!.distance_m) }} · {{ minutes(weights.get(id)!.time_s) }}</small>
            </template>
            <small v-else-if="weights.has(id)">换乘约 {{ minutes(weights.get(id)!.time_s) }}</small>
          </div>
        </details>
      </div>
    </template>
  </article>
  <p class="muted" v-if="route.totals">
    <template v-if="route.fare_distance_m != null">计费里程 {{ km(route.fare_distance_m) }}。</template>
    时间包含乘车和换乘，不含候车。票价按课程模型估算。
  </p>
</template>
