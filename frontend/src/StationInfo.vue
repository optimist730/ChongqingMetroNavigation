<script setup lang="ts">
import { computed } from 'vue'
import { km, minutes, type Network, type StationDetail } from './api'
import Icon from './Icon.vue'

const props = defineProps<{ network: Network; detail: StationDetail | null; error: string }>()
defineEmits<{ close: []; endpoint: [side: 'start' | 'end', id: number] }>()
const lines = computed(() => new Map(props.network.lines.map(l => [l.id, l])))
const memberships = computed(() => props.network.line_stations.filter(m => m.station_id === props.detail?.id))
const neighbors = computed(() => props.detail?.neighbors.filter(e => e.type === 'ride') ?? [])
</script>

<template>
  <article class="map-detail card" aria-live="polite">
    <div class="section-title">
      <h2><Icon name="pin" />{{ detail?.name ?? '车站详情' }}</h2>
      <button class="icon-button" aria-label="关闭站点详情" @click="$emit('close')"><Icon name="close" :size="18" /></button>
    </div>
    <p v-if="error" class="notice error" role="alert">{{ error }}</p>
    <template v-else-if="detail">
      <div class="line-badges">
        <span v-for="m in memberships" :key="m.line_id" :style="{ borderColor: lines.get(m.line_id)?.color }">
          {{ lines.get(m.line_id)?.name }} {{ m.station_code }}{{ lines.get(m.line_id)?.enabled === false ? ' · 停用' : '' }}
        </span>
      </div>
      <p v-if="detail.enabled === false" class="notice error">该站点已停用</p>
      <div v-else class="form-actions">
        <button class="primary compact" @click="$emit('endpoint', 'start', detail.id)">设为起点</button>
        <button class="secondary compact" @click="$emit('endpoint', 'end', detail.id)">设为终点</button>
      </div>
      <p v-if="detail.description">{{ detail.description }}</p>
      <p>周边设施 · {{ detail.facilities.join('、') || '暂无记录' }}</p>
      <hr />
      <h3>相邻乘车区间</h3>
      <div v-for="edge in neighbors" :key="edge.id" class="neighbor">
        <strong>{{ network.stations.find(s => s.id === edge.to.station_id)?.name }}</strong>
        <small>{{ lines.get(edge.to.line_id)?.name }} · {{ km(edge.weights.distance_m) }} · {{ minutes(edge.weights.time_s) }}</small>
      </div>
      <p v-if="!neighbors.length">没有启用的相邻区间。</p>
    </template>
    <p v-else>正在查询站点…</p>
  </article>
</template>
