<script setup lang="ts">
import { computed, ref } from 'vue'
import { type Network, type Route, type Station } from './api'
import Icon from './Icon.vue'
import sourceDrawing from './map-topology.json'

const props = defineProps<{ network: Network; route: Route | null; start: number | null; end: number | null }>()
const emit = defineEmits<{ station: [id: number] }>()
type Point = { x: number; y: number }
type MappedStation = Station & { map_x: number; map_y: number; originalPosition: boolean }
type ReferenceStation = { point: number[]; legacy?: number[] }
const drawing: { stations: Record<string, ReferenceStation>; rides: Record<string, string>; rivers: string[] } = sourceDrawing
const surface = ref<SVGSVGElement>()
const zoom = ref(1)
const offset = ref({ x: 0, y: 0 })
const activeLine = ref<number | null>(null)
const rawMap = ref(false)
const sourceMapUrl = '/source-map.png'
const hover = ref<number | null>(null)
let drag: { pointer: Point; offset: Point; id: number } | undefined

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
const hubs = new Set('璧山 铜梁西 跳磴 沙坪坝 重庆西站 较场口 小什字 两路口 朝天门 冉家坝 北碚 重庆东站 重庆北站南广场 江北机场T2航站楼 江北机场T3航站楼 复盛 鱼洞 重庆大学 金童路 中央公园西 圣泉寺'.split(' '))
const labelScale = computed(() => Math.min(1, 1.55 / zoom.value))
const labels = computed(() => {
  const visible = new Map<number, { x: number; y: number; anchor: 'start' | 'end' }>()
  const occupied: { left: number; right: number; top: number; bottom: number }[] = []
  function priority(id: number, name: string) {
    if (id === props.start || id === props.end || id === hover.value) return 4
    if (rawMap.value) return 0
    if (transferStations.value.has(id) || (zoom.value > 2 && routeStations.value.has(id))) return 3
    if (hubs.has(name)) return 2
    return zoom.value > 2.1 && !props.route?.reachable ? 1 : 0
  }
  const candidates = mapped.value.map(s => ({ s, rank: priority(s.id, s.name) }))
    .filter(({ rank }) => rank > 0).sort((a, b) => b.rank - a.rank)
  for (const { s, rank } of candidates) {
    const gap = s.id === props.start || s.id === props.end ? 18 : 10
    const size = (rank === 4 ? 23 : 20) * labelScale.value
    const width = [...s.name].reduce((sum, char) => sum + (char.charCodeAt(0) < 128 ? .56 : 1), 0) * size + 3
    const placements = [
      { x: gap, y: -gap / 2, anchor: 'start' }, { x: -gap, y: -gap / 2, anchor: 'end' },
      { x: gap, y: gap + size / 2, anchor: 'start' }, { x: -gap, y: gap + size / 2, anchor: 'end' },
    ] as const
    for (const place of placements) {
      const left = s.map_x + place.x - (place.anchor === 'end' ? width : 0)
      const bottom = s.map_y + place.y + 3
      const box = { left, right: left + width, top: bottom - size - 5, bottom }
      if (occupied.some(other => box.left < other.right && box.right > other.left && box.top < other.bottom && box.bottom > other.top)) continue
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
  const bySegment = new Map<string, { d: string; line: number; ids: number[]; enabled: boolean; aligned: boolean }>()
  for (const e of props.network.ride_edges) {
    const a = stations.value.get(Math.min(e.from_station, e.to_station))
    const b = stations.value.get(Math.max(e.from_station, e.to_station))
    if (!a || !b) continue
    const key = `${e.line_id}:${a.id}:${b.id}`
    const existing = bySegment.get(key)
    const enabled = e.enabled !== false && a.enabled !== false && b.enabled !== false && lines.value.get(e.line_id)?.enabled !== false
    if (existing) {
      existing.ids.push(e.id)
      existing.enabled ||= enabled
    } else {
      const source = a.originalPosition && b.originalPosition ? drawing.rides[key] : undefined
      bySegment.set(key, { d: source ?? `M${a.map_x},${a.map_y} ${b.map_x},${b.map_y}`,
                           line: e.line_id, ids: [e.id], enabled, aligned: Boolean(source) })
    }
  }
  return [...bySegment.values()].map(row => ({ ...row, color: lines.value.get(row.line)?.color ?? '#6b8c82', key: row.ids[0] }))
})
const highlight = computed(() => geometry.value.filter(g => g.ids.some(id => routeIds.value.has(id))))

function svgPoint(x: number, y: number) {
  const matrix = surface.value?.getScreenCTM()
  return matrix ? new DOMPoint(x, y).matrixTransform(matrix.inverse()) : { x, y }
}

function scaleTo(scale: number, focus: Point = { x: 1000, y: 919 }) {
  const next = Math.max(0.65, Math.min(7, scale))
  const ratio = next / zoom.value
  offset.value = { x: focus.x - (focus.x - offset.value.x) * ratio, y: focus.y - (focus.y - offset.value.y) * ratio }
  zoom.value = next
}

function wheel(event: WheelEvent) {
  if (!event.ctrlKey && !event.metaKey) return
  event.preventDefault()
  scaleTo(zoom.value * Math.exp(-event.deltaY * .004), svgPoint(event.clientX, event.clientY))
}

function startDrag(event: PointerEvent) {
  if (event.button !== 0 || (event.target as Element).closest('[data-station]')) return
  drag = { pointer: svgPoint(event.clientX, event.clientY), offset: offset.value, id: event.pointerId }
  surface.value?.setPointerCapture(event.pointerId)
}

function move(event: PointerEvent) {
  if (!drag || drag.id !== event.pointerId) return
  const point = svgPoint(event.clientX, event.clientY)
  offset.value = { x: drag.offset.x + point.x - drag.pointer.x, y: drag.offset.y + point.y - drag.pointer.y }
}

function fit() {
  const points = mapped.value.filter(s => routeStations.value.has(s.id))
  if (points.length < 2) { zoom.value = 1; offset.value = { x: 0, y: 0 }; return }
  const xs = points.map(p => p.map_x), ys = points.map(p => p.map_y)
  const left = Math.min(...xs), right = Math.max(...xs), top = Math.min(...ys), bottom = Math.max(...ys)
  zoom.value = Math.min(4.5, 1600 / (right - left + 130), 1390 / (bottom - top + 130))
  offset.value = { x: 1000 - (left + right) * zoom.value / 2, y: 919 - (top + bottom) * zoom.value / 2 }
}

</script>

<template>
  <section class="map-card" aria-label="重庆线路地图">
    <div class="map-toolbar">
      <div class="map-title"><span class="map-icon"><Icon name="layers" :size="19" /></span><div><h2>重庆轨道交通线网</h2><p>{{ network.lines.length }} 条线路记录 <span>·</span> {{ network.stations.length }} 座站点</p></div></div>
      <div class="switcher map-switch" aria-label="地图类型"><button :class="{ selected: !rawMap }" @click="rawMap = false">示意图</button><button :class="{ selected: rawMap }" @click="rawMap = true">附件原图</button></div>
    </div>
    <div class="map-stage">
      <svg ref="surface" class="map-svg" viewBox="0 0 2000 1838" aria-label="可缩放轨道交通线网" @wheel="wheel" @pointerdown="startDrag" @pointermove="move" @pointerup="drag = undefined" @pointercancel="drag = undefined" @lostpointercapture="drag = undefined">
        <g :transform="`translate(${offset.x} ${offset.y}) scale(${zoom})`">
          <image v-if="rawMap" :href="sourceMapUrl" width="2000" height="1838" />
          <g v-else class="river" aria-hidden="true">
            <path v-for="d in drawing.rivers" :key="d" :d="d" />
            <text x="374" y="659" transform="rotate(90 374 659)">嘉陵江</text><text x="1568" y="922">长江</text>
          </g>
          <g v-if="!rawMap" fill="none" stroke-linecap="round" stroke-linejoin="round">
            <path v-for="edge in geometry" :key="edge.key" :d="edge.d" :stroke="edge.color" stroke-width="8.2" :opacity="!edge.enabled ? .18 : activeLine && edge.line !== activeLine ? .16 : route?.reachable ? .27 : .92" :stroke-dasharray="edge.enabled && edge.aligned ? undefined : '5 11'" />
          </g>
          <g fill="none" stroke-linecap="round" stroke-linejoin="round">
            <path v-for="edge in highlight" :key="`halo-${edge.key}`" :d="edge.d" stroke="#f9fffb" stroke-width="16" :stroke-dasharray="edge.aligned ? undefined : '5 11'" />
            <path v-for="edge in highlight" :key="`active-${edge.key}`" :d="edge.d" :stroke="edge.color" stroke-width="11" :stroke-dasharray="edge.aligned ? undefined : '5 11'" />
          </g>
          <g v-for="station in mapped" :key="station.id" :transform="`translate(${station.map_x} ${station.map_y})`" class="map-stop" data-station="true" :opacity="activeLine && !memberships.get(station.id)?.includes(activeLine) && !routeStations.has(station.id) && station.id !== start && station.id !== end ? .25 : 1" @mouseenter="hover = station.id" @mouseleave="hover = null" @click.stop="emit('station', station.id)">
            <title>{{ station.name }}{{ station.enabled === false ? '（已停用）' : '' }}</title>
            <circle r="14" fill="transparent" />
            <circle v-if="!rawMap || routeStations.has(station.id)" :r="transferStations.has(station.id) ? 12 : (memberships.get(station.id)?.length ?? 0) > 1 ? 8.2 : 5.2" fill="white" :stroke="routeStations.has(station.id) ? '#0d533e' : station.enabled === false ? '#a5ada8' : '#3c5d55'" :stroke-width="transferStations.has(station.id) ? 5 : 2.2" />
            <circle v-if="station.id === start || station.id === end" r="16" :fill="station.id === end ? '#bd5a36' : '#117b60'" stroke="#fff" stroke-width="4" />
            <text v-if="station.id === start || station.id === end" y="5" text-anchor="middle" class="map-endpoint">{{ station.id === start && station.id === end ? '同' : station.id === start ? '起' : '终' }}</text>
            <text v-if="labels.has(station.id)" :transform="`translate(${labels.get(station.id)!.x} ${labels.get(station.id)!.y}) scale(${labelScale})`" :text-anchor="labels.get(station.id)!.anchor" class="map-stop-label" :class="{ 'map-stop-strong': station.id === start || station.id === end || station.id === hover }">{{ station.name }}</text>
          </g>
        </g>
      </svg>
      <div class="map-tools" aria-label="缩放控制">
        <button title="放大" aria-label="放大" @click="scaleTo(zoom * 1.3)"><Icon name="plus" :size="21" /></button>
        <button title="缩小" aria-label="缩小" @click="scaleTo(zoom / 1.3)"><Icon name="minus" :size="21" /></button>
        <button :title="route?.reachable ? '适应路线' : '恢复全图'" aria-label="适应视图" @click="fit"><Icon name="fit" :size="19" /></button>
        <button title="恢复全图" aria-label="恢复全图" @click="zoom = 1; offset = { x: 0, y: 0 }"><Icon name="target" :size="19" /></button>
      </div>
      <div class="map-hint">拖动平移 · Ctrl / ⌘ + 滚轮缩放<span v-if="geometry.some(edge => !edge.aligned)"> · 自定义走线以虚线表示</span></div>
    </div>
    <div class="map-legend" aria-label="线路筛选">
      <button :class="{ current: !activeLine }" @click="activeLine = null">全部</button>
      <button v-for="line in network.lines" :key="line.id" :class="{ current: activeLine === line.id }" :aria-pressed="activeLine === line.id" @click="activeLine = activeLine === line.id ? null : line.id"><i :style="{ background: line.color }" />{{ line.name }}</button>
    </div>
  </section>
</template>
