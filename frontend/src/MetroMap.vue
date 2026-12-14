<script setup lang="ts">
import { computed, onMounted, onUnmounted, ref, watch } from 'vue'
import { type Network, type Route, type Station } from './api'
import Icon from './Icon.vue'
import sourceDrawing from './map-topology.json'

const props = defineProps<{ network: Network; route: Route | null; start: number | null; end: number | null; focusId?: number }>()
const emit = defineEmits<{ station: [id: number] }>()
type Point = { x: number; y: number }
type MappedStation = Station & { map_x: number; map_y: number; originalPosition: boolean }
type ReferenceStation = { point: number[]; legacy?: number[] }
const drawing: { stations: Record<string, ReferenceStation>; rides: Record<string, string>; rivers: string[] } = sourceDrawing
const surface = ref<SVGSVGElement>()
const zoom = ref(1)
const offset = ref({ x: 0, y: 0 })
const activeLine = defineModel<number | null>('activeLine', { required: true })
const expanded = defineModel<boolean>('expanded', { required: true })
const width = ref(900)
const height = ref(600)
const observer = new ResizeObserver(([entry]) => {
  width.value = entry.contentRect.width
  height.value = entry.contentRect.height
})
onMounted(() => observer.observe(surface.value!))
const rawMap = ref(false)
const switching = ref(false)
let switchTimer: number | undefined
function setRawMap(value: boolean) {
  if (rawMap.value === value) return
  rawMap.value = value
  switching.value = true
  window.clearTimeout(switchTimer)
  switchTimer = window.setTimeout(() => { switching.value = false }, 420)
}
onUnmounted(() => {
  observer.disconnect()
  window.clearTimeout(switchTimer)
})
const sourceMapUrl = '/all.png'
const hover = ref<number | null>(null)
const pointers = new Map<number, Point>()
let press: { id: number; station?: number; point: Point } | undefined

const mapped = computed(() => props.network.stations.flatMap((station): MappedStation[] => {
  if (station.map_x == null || station.map_y == null) return []
  const reference = drawing.stations[station.id]
  const saved = [station.map_x, station.map_y]
  const originalPosition = samePoint(saved, reference?.point) || samePoint(saved, reference?.legacy)
  const [map_x, map_y] = originalPosition ? reference.point : saved
  return [{ ...station, map_x, map_y, originalPosition }]
}))
const stations = computed(() => new Map(mapped.value.map(s => [s.id, s])))
const lines = computed(() => new Map(props.network.lines.map(l => [l.id, l])))
const routeIds = computed(() => new Set(props.route?.edges.map(e => e.id)))
const routeStations = computed(() => new Set(props.route?.station_sequence))
const transferStations = computed(() => new Set(props.route?.edges.filter(e => e.type === 'transfer').map(e => e.from.station_id)))
const memberships = computed(() => {
  const result = new Map<number, number[]>()
  for (const item of props.network.line_stations) {
    if (!result.has(item.station_id)) result.set(item.station_id, [])
    result.get(item.station_id)?.push(item.line_id)
  }
  return result
})
// Fit the diagram to its panel, keeping icons and text in screen pixels.
const base = computed(() => {
  const x = Math.max(1, width.value - 56) / 1820
  const y = Math.max(1, height.value - 48) / 1570
  if (rawMap.value) {
    const k = Math.min(width.value / 2000, height.value / 1838)
    return { x: k, y: k }
  }
  return { x: Math.min(x, y * 1.47), y: Math.min(y, x * 1.18) }
})
const sx = computed(() => base.value.x * zoom.value)
const sy = computed(() => base.value.y * zoom.value)
const origin = computed(() => ({
  x: width.value / 2 - (rawMap.value ? 1000 : 980) * sx.value + offset.value.x,
  y: height.value / 2 - 919 * sy.value + offset.value.y,
}))
const stops = computed(() => mapped.value.map(s => ({
  ...s, x: s.map_x * sx.value + origin.value.x, y: s.map_y * sy.value + origin.value.y,
  hub: (memberships.value.get(s.id)?.length ?? 0) > 1,
  endpoint: s.id === props.start || s.id === props.end,
  selected: s.id === props.focusId || s.id === hover.value,
  inLine: activeLine.value && memberships.value.get(s.id)?.includes(activeLine.value),
})))
const hubs = new Set('璧山 铜梁西 跳磴 沙坪坝 重庆西站 较场口 小什字 两路口 朝天门 冉家坝 北碚 重庆东站 重庆北站南广场 江北机场T2航站楼 江北机场T3航站楼 复盛 鱼洞 重庆大学 金童路 中央公园西 圣泉寺 西南大学 花石沟 沙河坝 举人坝 黄岭 观音桥 解放碑 茶园 大坪 南坪 红旗河沟 大学城 李子坝 重庆图书馆 大竹林 园博园 悦来 龙兴 磁器口 杨家坪 大渡口 南湖 九公里'.split(' '))
const labels = computed(() => {
  const visible = new Map<number, { x: number; y: number; anchor: 'start' | 'end' }>()
  type Box = { left: number; right: number; top: number; bottom: number }
  const occupied: Box[] = stops.value.filter(s => s.endpoint).map(s => ({
    left: s.x - 13, right: s.x + 13, top: s.y - 13, bottom: s.y + 13,
  }))
  function priority(s: typeof stops.value[number]) {
    if (s.selected) return 6
    if (s.endpoint) return 5
    if (rawMap.value) return 0
    if (transferStations.value.has(s.id)) return 4
    if (routeStations.value.has(s.id) || s.inLine) return 3
    if (props.route?.reachable || activeLine.value) return 0
    if (width.value < 550 && zoom.value < 1.5) {
      return ['北碚', '鱼洞', '璧山', '茶园', '重庆西站', '黄岭', '跳磴', '沙坪坝', '举人坝', '铜梁西', '复盛', '重庆东站', '中央公园西'].includes(s.name) ? 2 : 0
    }
    if (hubs.has(s.name) || (zoom.value > 1.2 && s.hub)) return 2
    return zoom.value > 1.65 ? 1 : 0
  }
  const candidates = stops.value.map(s => ({ s, rank: priority(s) }))
    .filter(({ rank }) => rank > 0).sort((a, b) => b.rank - a.rank)
  for (const { s, rank } of candidates) {
    const size = rank >= 5 ? 13 : 12
    const length = [...s.name].reduce((sum, char) => sum + (char.charCodeAt(0) < 128 ? .56 : 1), 0) * size + 3
    const gap = s.endpoint ? 16 : 8
    const placements = [
      { x: gap, y: -5, anchor: 'start' }, { x: -gap, y: -5, anchor: 'end' },
      { x: gap, y: 15, anchor: 'start' }, { x: -gap, y: 15, anchor: 'end' },
      { x: -length/2, y: 24, anchor: 'start' }, { x: -length/2, y: -19, anchor: 'start' },
    ] as const
    for (const place of placements) {
      const left = s.x + place.x - (place.anchor === 'end' ? length : 0)
      const bottom = s.y + place.y + 4
      const box = { left, right: left + length, top: bottom - size - 6, bottom }
      if (left < 3 || box.right > width.value - 3 || box.top < 0 || bottom > height.value) continue
      if (occupied.some(o => left < o.right && box.right > o.left && box.top < o.bottom && bottom > o.top)) continue
      if (rank < 3 && box.right > width.value - 60 && bottom > height.value - 190) continue
      visible.set(s.id, place)
      occupied.push(box)
      break
    }
  }
  return visible
})

function samePoint(point: number[], reference?: number[]) {
  return reference?.[0] === point[0] && reference?.[1] === point[1]
}

const geometry = computed(() => {
  const bySegment = new Map<string, { d: string; line: number; ids: number[]; enabled: boolean; blocked: boolean; aligned: boolean }>()
  const order = new Map(props.network.line_stations.map(m => [m.id, m.station_order]))
  for (const e of props.network.ride_edges) {
    // Successful insertion leaves the old A–B pair in SQL for historical references.
    if (!e.enabled && !lines.value.get(e.line_id)?.is_loop &&
        Math.abs(order.get(e.from_line_station_id)! - order.get(e.to_line_station_id)!) > 1) continue
    const a = stations.value.get(Math.min(e.from_station, e.to_station))
    const b = stations.value.get(Math.max(e.from_station, e.to_station))
    if (!a || !b) continue
    const key = `${e.line_id}:${a.id}:${b.id}`
    const existing = bySegment.get(key)
    const enabled = e.available && !e.interrupted && e.enabled !== false && a.enabled !== false && b.enabled !== false && lines.value.get(e.line_id)?.enabled !== false
    if (existing) {
      existing.ids.push(e.id)
      existing.enabled ||= enabled
      existing.blocked ||= e.interrupted
    } else {
      const source = a.originalPosition && b.originalPosition ? drawing.rides[key] : undefined
      bySegment.set(key, { d: source ?? `M${a.map_x},${a.map_y} ${b.map_x},${b.map_y}`,
                           line: e.line_id, ids: [e.id], enabled, blocked: e.interrupted, aligned: Boolean(source) })
    }
  }
  return [...bySegment.values()].map(row => ({ ...row, color: lines.value.get(row.line)?.color ?? '#6b8c82', key: row.ids[0] }))
})
const highlight = computed(() => geometry.value.filter(g => g.ids.some(id => routeIds.value.has(id))))

function svgPoint(x: number, y: number) {
  const matrix = surface.value?.getScreenCTM()
  return matrix ? new DOMPoint(x, y).matrixTransform(matrix.inverse()) : { x, y }
}

function scaleTo(scale: number, focus: Point = { x: width.value / 2, y: height.value / 2 }) {
  const next = Math.max(0.65, Math.min(7, scale))
  const ratio = next / zoom.value
  offset.value = {
    x: (focus.x - width.value / 2) * (1 - ratio) + offset.value.x * ratio,
    y: (focus.y - height.value / 2) * (1 - ratio) + offset.value.y * ratio,
  }
  zoom.value = next
}

function wheel(event: WheelEvent) {
  if (event.ctrlKey || event.metaKey) return
  event.preventDefault()
  scaleTo(zoom.value * Math.exp(-event.deltaY * .004), svgPoint(event.clientX, event.clientY))
}

function startDrag(event: PointerEvent) {
  if (event.button !== 0) return
  const point = svgPoint(event.clientX, event.clientY)
  const station = (event.target as Element).closest<SVGElement>('[data-station]')?.dataset.station
  pointers.set(event.pointerId, point)
  press = pointers.size === 1 ? { id: event.pointerId, station: Number(station), point } : undefined
  surface.value?.setPointerCapture(event.pointerId)
}

function move(event: PointerEvent) {
  const previous = pointers.get(event.pointerId)
  if (!previous) return
  const point = svgPoint(event.clientX, event.clientY)
  if (press && Math.hypot(point.x - press.point.x, point.y - press.point.y) > 5) press = undefined
  pointers.set(event.pointerId, point)
  if (pointers.size === 2) {
    const other = [...pointers.values()].find(p => p !== point)!
    const before = Math.hypot(previous.x - other.x, previous.y - other.y)
    const after = Math.hypot(point.x - other.x, point.y - other.y)
    if (before > 0) scaleTo(zoom.value * after / before, other)
  } else {
    offset.value = { x: offset.value.x + point.x - previous.x, y: offset.value.y + point.y - previous.y }
  }
}

function release(event: PointerEvent) {
  pointers.delete(event.pointerId)
  if (event.type === 'pointerup' && press?.id === event.pointerId && press.station) emit('station', press.station)
  press = undefined
}

function reset() {
  zoom.value = 1
  offset.value = { x: 0, y: 0 }
}

function fit() {
  const points = stops.value.filter(s => routeStations.value.has(s.id) || (!props.route && s.inLine))
  if (points.length < 2) { reset(); return }
  const xs = points.map(p => p.map_x), ys = points.map(p => p.map_y)
  const left = Math.min(...xs), right = Math.max(...xs), top = Math.min(...ys), bottom = Math.max(...ys)
  zoom.value = Math.max(1, Math.min(5, width.value * .72 / ((right - left) * base.value.x), height.value * .74 / ((bottom - top) * base.value.y)))
  offset.value = { x: ((rawMap.value ? 1000 : 980) - (left + right) / 2) * sx.value, y: (919 - (top + bottom) / 2) * sy.value }
}
watch([() => props.route, activeLine, rawMap, width, height], fit)
</script>

<template>
  <section class="map-card" aria-label="重庆线路地图">
    <div class="map-toolbar">
      <div class="map-title">
        <Icon name="map" :size="22" /><h2>重庆轨道交通线网图</h2>
        <p><b>{{ network.lines.length }}</b> 条线路 <span>·</span> <b>{{ network.stations.length }}</b> 座车站</p>
      </div>
      <div class="switcher map-switch" aria-label="地图类型">
        <button :class="{ selected: !rawMap }" @click="setRawMap(false)">示意图</button>
        <button :class="{ selected: rawMap }" @click="setRawMap(true)">原图</button>
      </div>
      <button class="icon-button" :aria-label="expanded ? '退出全屏' : '全屏地图'" :title="expanded ? '退出全屏' : '全屏地图'" @click="expanded = !expanded">
        <Icon :name="expanded ? 'shrink' : 'expand'" :size="19" />
      </button>
    </div>
    <div class="map-stage">
      <svg ref="surface" class="map-svg" aria-label="可缩放轨道交通线网" @wheel="wheel" @pointerdown="startDrag" @pointermove="move" @pointerup="release" @pointercancel="release" @lostpointercapture="release">
        <g :transform="`translate(${origin.x} ${origin.y}) scale(${sx} ${sy})`" :class="{ 'map-moving': switching }">
          <image class="map-layer" :class="{ shown: rawMap }" :href="sourceMapUrl" width="2000" height="1838" />
          <g class="map-layer" :class="{ shown: !rawMap }">
            <g class="river" aria-hidden="true">
              <path v-for="d in drawing.rivers" :key="d" :d="d" />
              <text x="374" y="659" transform="rotate(90 374 659)">嘉陵江</text><text x="1568" y="922">长江</text>
            </g>
            <g fill="none" stroke-linecap="round" stroke-linejoin="round">
              <path v-for="edge in geometry" :key="edge.key" :d="edge.d" :stroke="edge.blocked ? '#da4328' : edge.color" :stroke-width="Math.min(6, 3.6 * zoom ** .5)" vector-effect="non-scaling-stroke" :opacity="edge.blocked ? 1 : !edge.enabled ? .38 : activeLine && edge.line !== activeLine ? .16 : route?.reachable ? .17 : 1" :stroke-dasharray="edge.enabled && !edge.blocked ? undefined : '5 11'" />
            </g>
          </g>
          <g fill="none" stroke-linecap="round" stroke-linejoin="round">
            <path v-for="edge in highlight" :key="`halo-${edge.key}`" :d="edge.d" stroke="#f9fffb" stroke-width="11" vector-effect="non-scaling-stroke" :stroke-dasharray="edge.aligned ? undefined : '5 11'" />
            <path v-for="edge in highlight" :key="`active-${edge.key}`" :d="edge.d" :stroke="edge.color" stroke-width="6" vector-effect="non-scaling-stroke" :stroke-dasharray="edge.aligned ? undefined : '5 11'" />
          </g>
        </g>
        <g v-for="s in stops" :key="s.id" :transform="`translate(${s.x} ${s.y})`"
          class="map-stop" :class="{ 'map-moving': switching }" :data-station="s.id" :aria-label="s.name"
          :opacity="(activeLine || route?.reachable) && !s.inLine && !routeStations.has(s.id) && !s.endpoint && !s.selected ? .24 : 1"
          @mouseenter="hover = s.id" @mouseleave="hover = null">
          <circle r="8" fill="transparent" />
          <circle v-if="!rawMap || routeStations.has(s.id)" :r="transferStations.has(s.id) ? 6 : s.hub ? 4.2 : 2.5"
            fill="white" :stroke="s.enabled === false ? '#dc5249' : (s.hub ? '#233b45' : lines.get(memberships.get(s.id)?.[0] ?? 0)?.color)"
            :stroke-width="s.hub ? 1.8 : 1.4" />
          <path v-if="s.enabled === false" d="M-4-4 4 4M-4 4 4-4" stroke="#dc5249" stroke-width="2" />
        </g>
        <g v-for="s in stops" :key="'label'+s.id" :transform="`translate(${s.x} ${s.y})`" :class="{ 'map-moving': switching }" pointer-events="none">
          <circle v-if="s.selected" r="14" stroke="#018d70" stroke-width="2" fill="#0b9e7933" />
          <g v-if="s.endpoint">
            <circle r="12" :fill="s.id === end ? '#f27349' : '#008e69'" stroke="white" stroke-width="2" class="endpoint-marker" />
            <text y="4" text-anchor="middle" class="map-endpoint">{{ s.id === start && s.id === end ? '同' : s.id === start ? '起' : '终' }}</text>
          </g>
          <text v-if="labels.has(s.id)" :x="labels.get(s.id)!.x" :y="labels.get(s.id)!.y" :text-anchor="labels.get(s.id)!.anchor" class="map-stop-label" :class="{ 'map-stop-strong': s.endpoint || s.selected }">{{ s.name }}</text>
        </g>
      </svg>
      <details v-if="network.ride_edges.some(e=>e.interrupted)" class="service-warning">
        <summary><Icon name="alert" :size="14" /> {{ network.ride_edges.filter(e=>e.interrupted).length }} 个方向临时停运</summary>
        <p v-for="e in network.ride_edges.filter(e=>e.interrupted)" :key="e.id">
          {{ lines.get(e.line_id)?.name }} · {{ stations.get(e.from_station)?.name }} → {{ stations.get(e.to_station)?.name }}
        </p>
      </details>
      <div class="map-tools" aria-label="缩放控制">
        <button title="放大" aria-label="放大" @click="scaleTo(zoom * 1.3)"><Icon name="plus" :size="21" /></button>
        <span>{{ Math.round(zoom * 100) }}%</span>
        <button title="缩小" aria-label="缩小" @click="scaleTo(zoom / 1.3)"><Icon name="minus" :size="21" /></button>
        <button :title="route?.reachable ? '适应路线' : '恢复全图'" aria-label="适应视图" @click="fit"><Icon name="fit" :size="19" /></button>
        <button title="恢复全图" aria-label="恢复全图" @click="reset"><Icon name="target" :size="19" /></button>
      </div>
      <div class="map-hint"><Icon name="mouse" :size="15" />拖动平移 · 滚轮缩放 · 非地理比例</div>
    </div>
    <div class="map-legend" aria-label="线路筛选">
      <button :class="{ current: !activeLine }" @click="activeLine = null"><Icon name="layers" :size="15" />全部</button>
      <button v-for="line in network.lines" :key="line.id" :class="{ current: activeLine === line.id }" :aria-pressed="activeLine === line.id" @click="setRawMap(false); activeLine = activeLine === line.id ? null : line.id"><i :style="{ background: line.color }" />{{ line.name }}{{ line.enabled === false ? ' (停用)' : '' }}</button>
    </div>
  </section>
</template>
