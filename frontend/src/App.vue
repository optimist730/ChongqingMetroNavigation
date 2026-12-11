<script setup lang="ts">
import { computed, onMounted, ref, watch } from 'vue'
import { api, km, matchesStation, minutes, modes, type Algorithm, type Mode, type Network, type Route, type StationDetail } from './api'
import Icon from './Icon.vue'
import MetroMap from './MetroMap.vue'
import StationPicker from './StationPicker.vue'
import Management from './Management.vue'

const pages = [
  { id: 'route', label: '路线规划', icon: 'route' },
  { id: 'stations', label: '站点查询', icon: 'pin' },
  { id: 'manage', label: '数据维护', icon: 'database' },
] as const
const page = ref<typeof pages[number]['id']>('route')
const network = ref<Network | null>(null)
const start = ref<number | null>(null)
const end = ref<number | null>(null)
const mode = ref<Mode>('distance')
const algorithm = ref<Algorithm>('dijkstra')
const pick = ref<'start' | 'end' | null>(null)
const routes = ref<Route[]>([])
const detail = ref<StationDetail | null>(null)
const stationTerm = ref('')
const stationPage = ref(0)
const stationPageSize = 20
const stationError = ref('')
const networkError = ref('')
const routeError = ref('')
const busy = ref(false)
const isLoading = ref(true)
let requestId = 0
let stationRequestId = 0

const stations = computed(() => new Map(network.value?.stations.map(s => [s.id, s])))
const lines = computed(() => new Map(network.value?.lines.map(l => [l.id, l])))
const stationName = (id: number) => stations.value.get(id)?.name ?? '未知站点'
const lineName = (id: number) => lines.value.get(id)?.name ?? '未知线路'
const detailLines = computed(() => network.value?.line_stations.filter(row => row.station_id === detail.value?.id) ?? [])
const current = computed(() => routes.value.find(item => item.mode === mode.value) ?? null)
const filtered = computed(() => network.value?.stations.filter(item => matchesStation(item, stationTerm.value)) ?? [])
const shownStations = computed(() => filtered.value.slice(stationPage.value * stationPageSize, (stationPage.value + 1) * stationPageSize))
const uniqueNeighbors = computed(() => detail.value?.neighbors.filter(e => e.type === 'ride') ?? [])

watch(stationTerm, () => { stationPage.value = 0 })
watch(() => filtered.value.length, count => { stationPage.value = Math.min(stationPage.value, Math.max(0, Math.ceil(count / stationPageSize) - 1)) })
watch([start, end, algorithm], () => { ++requestId; routes.value = []; routeError.value = ''; busy.value = false })

async function load() {
  isLoading.value = true; networkError.value = ''
  try {
    const first = !network.value
    network.value = await api<Network>('/api/network')
    if (first) {
      start.value = network.value.stations.find(s => s.name === '朝天门' && s.enabled !== false)?.id ?? null
      end.value = network.value.stations.find(s => s.name === '重庆北站南广场' && s.enabled !== false)?.id ?? null
    }
    if (start.value && (!stations.value.has(start.value) || stations.value.get(start.value)?.enabled === false)) start.value = null
    if (end.value && (!stations.value.has(end.value) || stations.value.get(end.value)?.enabled === false)) end.value = null
    ++requestId; ++stationRequestId
    routes.value = []; detail.value = null; busy.value = false
  } catch (e) {
    networkError.value = (e as Error).message
  } finally { isLoading.value = false }
}
onMounted(load)

async function inspect(id: number) {
  const request = ++stationRequestId
  stationError.value = ''
  try {
    const result = await api<StationDetail>(`/api/stations/${id}`)
    if (request === stationRequestId) detail.value = result
  } catch (e) { if (request === stationRequestId) stationError.value = (e as Error).message }
}

function setEndpoint(side: 'start' | 'end', id: number) {
  if (stations.value.get(id)?.enabled === false) { routeError.value = '该站点已停用'; return }
  if (side === 'start') start.value = id
  else end.value = id
  pick.value = null
  page.value = 'route'
}

function mapStation(id: number) {
  if (pick.value) setEndpoint(pick.value, id)
  else void inspect(id)
}

function swap() { const original = start.value; start.value = end.value; end.value = original }

async function calculate(compare = false) {
  if (start.value == null || end.value == null) { routeError.value = '请从搜索结果或地图选择起点和终点'; return }
  const request = ++requestId
  busy.value = true; routeError.value = ''
  try {
    const startCode = stations.value.get(start.value)?.station_codes?.[0]
    const endCode = stations.value.get(end.value)?.station_codes?.[0]
    const params = {
      ...(startCode ? { start_station_code: startCode } : { start_station_id: start.value }),
      ...(endCode ? { end_station_code: endCode } : { end_station_id: end.value }),
      mode: mode.value, algorithm: algorithm.value,
    }
    const result = compare ? (await api<{ routes: Route[] }>('/api/route/compare', params)).routes : [await api<Route>('/api/route', params)]
    if (request !== requestId) return
    if (result.some(item => item.graph_version !== network.value?.graph_version)) {
      await load()
      routeError.value = '数据版本已更新，请重新查询'
      return
    }
    routes.value = result
  } catch (e) { if (request === requestId) routeError.value = (e as Error).message }
  finally { if (request === requestId) busy.value = false }
}

function objective(route: Route) {
  const m = route.totals
  if (!m) return '不可达'
  switch (route.mode) {
    case 'distance': return km(m.distance_m)
    case 'time': return minutes(m.time_s)
    case 'transfers': return `${m.transfers} 次`
  }
}

function fareText(route: Route) {
  if (route.fare_yuan != null) return `${route.fare_yuan} 元`
  return route.fare_note ?? '—'
}

function edgeWeights(route: Route, edgeId: number) { return route.edges.find(edge => edge.id === edgeId)?.weights }
</script>

<template>
  <header class="header">
    <div class="header-inner">
      <button class="brand" aria-label="重庆轨道导航首页" @click="page = 'route'"><span class="brand-icon"><Icon name="metro" :size="23" /></span><span>重庆轨道导航<small>CHONGQING METRO</small></span></button>
      <nav aria-label="主导航"><button v-for="item in pages" :key="item.id" :class="{ active: page === item.id }" :aria-current="page === item.id ? 'page' : undefined" @click="page = item.id; pick = null"><Icon :name="item.icon" :size="17" />{{ item.label }}</button></nav>
      <div class="app-version"><i />数据结构实验 <span>V1.0</span></div>
    </div>
  </header>

  <main>
    <div v-if="networkError" class="notice error global-error" role="alert">{{ networkError }} <button class="link-button" @click="load">重新连接</button></div>
    <div v-if="!network && isLoading" class="loading" role="status">正在载入重庆轨道线网…</div>
    <template v-if="network">
      <div v-if="page === 'route'" class="dashboard">
        <aside class="sidebar">
          <div class="route-heading"><div class="heading-context"><span /> 重庆市轨道交通</div><h1>路线规划</h1><p>查询距离、时间、换乘次数和单程参考票价。</p></div>
          <form class="card planner" @submit.prevent="calculate()">
            <div class="section-title planner-title"><h2>选择起终点</h2><Icon name="pin" :size="18" /></div>
            <div class="picker-stack">
              <StationPicker v-model="start" :stations="network.stations" label="起点" kind="start" />
              <button type="button" class="swap" aria-label="交换起终点" title="交换起终点" @click="swap"><Icon name="swap" :size="17" /></button>
              <StationPicker v-model="end" :stations="network.stations" label="终点" kind="end" />
            </div>
            <div class="map-pick"><button type="button" class="link-button" :class="{ armed: pick === 'start' }" @click="pick = pick === 'start' ? null : 'start'"><Icon name="target" :size="14" />地图选起点</button><button type="button" class="link-button" :class="{ armed: pick === 'end' }" @click="pick = pick === 'end' ? null : 'end'"><Icon name="target" :size="14" />地图选终点</button></div>
            <p v-if="pick" class="inline-hint" role="status">请在地图上点选{{ pick === 'start' ? '起点' : '终点' }}。</p>
            <hr />
            <div class="field-label">规划策略</div>
            <div class="modes">
              <button v-for="item in modes" :key="item.id" type="button" :disabled="busy" :class="{ selected: item.id === mode }" :aria-pressed="item.id === mode" @click="mode = item.id"><Icon :name="item.icon" :size="17" />{{ item.name }}</button>
            </div>
            <div class="algorithm-row"><span class="field-label">路径算法</span><div class="switcher"><button type="button" :class="{ selected: algorithm === 'dijkstra' }" @click="algorithm = 'dijkstra'">Dijkstra</button><button type="button" :class="{ selected: algorithm === 'floyd' }" @click="algorithm = 'floyd'">Floyd</button></div></div>
            <button class="primary find" type="submit" :disabled="busy">{{ busy ? '正在计算…' : '查询路线' }} <Icon name="arrow" :size="21" /></button>
            <button class="secondary compare" type="button" :disabled="busy" @click="calculate(true)"><Icon name="branch" :size="17" />三维路线对比</button>
            <p v-if="routeError" class="notice error" role="alert">{{ routeError }}</p>
          </form>
          <article v-if="routes.length > 1" class="card result-card compare-card"><div class="section-title"><h2>三维路线</h2><Icon name="branch" :size="17" /></div><button v-for="route in routes" :key="route.mode" class="comparison-row" :class="{ current: route.mode === mode }" @click="mode = route.mode"><span>{{ modes.find(item => item.id === route.mode)?.name }}</span><strong>{{ objective(route) }}</strong><Icon name="chevron" :size="14" /><small v-if="route.totals">{{ km(route.totals.distance_m) }} · {{ minutes(route.totals.time_s) }} · {{ fareText(route) }} · {{ route.totals.transfers }} 次换乘</small></button></article>
          <article v-if="current" class="card result-card" aria-live="polite">
            <div class="section-title"><h2>{{ modes.find(item => item.id === current?.mode)?.name }}</h2><span class="subtle-tag">{{ current.algorithm === 'dijkstra' ? 'Dijkstra' : 'Floyd' }}</span></div>
            <p v-if="!current.reachable || !current.edges.length" class="notice" :class="!current.reachable && 'error'">{{ current.message }}</p>
            <template v-if="current.totals">
              <div class="metrics"><div><small>轨道里程</small><strong>{{ km(current.totals.distance_m) }}</strong></div><div><small>估算时间</small><strong>{{ minutes(current.totals.time_s) }}</strong></div><div><small>单程参考票价</small><strong>{{ fareText(current) }}</strong><small v-if="current.fare_distance_m != null">计费里程 {{ km(current.fare_distance_m) }}</small></div><div><small>换乘次数</small><strong>{{ current.totals.transfers }} 次</strong></div></div>
              <div v-if="current.edges.length" class="itinerary">
                <details v-for="(segment, index) in current.segments" :key="`${segment.type}-${index}`">
                  <summary v-if="segment.type === 'ride'"><i class="line-dot" :style="{ background: lines.get(segment.line_id)?.color }" /><span><strong>{{ lineName(segment.line_id) }}</strong><small>{{ stationName(segment.station_ids[0]) }} → {{ stationName(segment.station_ids[segment.station_ids.length - 1]) }} · {{ segment.edge_ids.length }} 站</small></span></summary>
                  <summary v-else><Icon name="switch" :size="15" /><span><strong>{{ stationName(segment.station_id) }}换乘</strong><small>{{ lineName(segment.from_line_id) }} → {{ lineName(segment.to_line_id) }}</small></span></summary>
                  <template v-if="segment.type === 'ride'"><div class="edge-weights" v-for="(id, i) in segment.edge_ids" :key="id"><span>{{ stationName(segment.station_ids[i]) }} → {{ stationName(segment.station_ids[i + 1]) }}</span><small v-if="edgeWeights(current, id)">{{ km(edgeWeights(current, id)!.distance_m) }} · {{ minutes(edgeWeights(current, id)!.time_s) }}</small></div></template>
                  <div v-else class="edge-weights"><small>换乘约 {{ minutes(edgeWeights(current, segment.edge_ids[0])!.time_s) }}</small></div>
                </details>
              </div>
            </template>
          </article>
          <p class="source-note"><Icon name="info" :size="16" /><span>乘车按 40 公里/小时估算，每次换乘 4 分钟。单程票价按城市轨道网内最短里程分档。</span></p>
        </aside>

        <div class="map-column">
          <MetroMap :network="network" :route="current" :start="start" :end="end" @station="mapStation" />
          <article v-if="detail || stationError" class="map-detail card"><div class="section-title"><h2>{{ detail?.name ?? '站点查询' }}</h2><button class="icon-button" aria-label="关闭站点详情" @click="++stationRequestId; detail = null; stationError = ''"><Icon name="close" :size="18" /></button></div><p v-if="stationError" class="notice error">{{ stationError }}</p><template v-if="detail"><div class="line-badges"><span v-for="line in detailLines" :key="line.line_id" :style="{ color: lines.get(line.line_id)?.color }">{{ lineName(line.line_id) }} {{ line.station_code }}</span></div><p>{{ detail.description || '暂无简介' }}</p><div class="form-actions"><button class="secondary compact" :disabled="detail.enabled === false" @click="setEndpoint('start', detail.id); detail = null">设为起点</button><button class="secondary compact" :disabled="detail.enabled === false" @click="setEndpoint('end', detail.id); detail = null">设为终点</button></div></template></article>
        </div>
      </div>

      <section v-else-if="page === 'stations'" class="subpage">
        <div class="page-heading"><div><h1>站点查询</h1><p>查找线网中的车站、相邻区间和附件标注的设施。</p></div><span class="subtle-tag">{{ network.stations.length }} 座站点</span></div>
        <div class="work-grid">
          <article class="card work-table">
            <div class="table-tools"><label class="filter-input"><Icon name="search" :size="17" /><input v-model="stationTerm" placeholder="输入站名或五位编号" /></label></div>
            <div class="station-list"><button v-for="s in shownStations" :key="s.id" :aria-label="s.name" :class="{ current: detail?.id === s.id }" @click="inspect(s.id)"><Icon name="pin" :size="17" /><strong>{{ s.name }}</strong><small>{{ s.station_codes?.join(' · ') }}</small><small v-if="s.enabled === false">停用</small><Icon name="chevron" :size="15" /></button></div>
            <p v-if="!shownStations.length" class="notice">没有匹配的站点。</p>
            <div class="pagination"><span>共 {{ filtered.length }} 座</span><button class="secondary compact" :disabled="stationPage === 0" @click="stationPage--">上一页</button><span>{{ stationPage + 1 }} / {{ Math.max(1, Math.ceil(filtered.length / stationPageSize)) }}</span><button class="secondary compact" :disabled="(stationPage + 1) * stationPageSize >= filtered.length" @click="stationPage++">下一页</button></div>
          </article>
          <article class="card edit-panel">
            <p v-if="stationError" class="notice error" role="alert">{{ stationError }}</p>
            <template v-if="detail"><div class="section-title"><h2>{{ detail.name }}</h2><span v-if="detail.enabled === false" class="subtle-tag">停用</span></div><div class="line-badges"><span v-for="line in detailLines" :key="line.line_id" :style="{ color: lines.get(line.line_id)?.color }">{{ lineName(line.line_id) }} {{ line.station_code }}</span></div><p>{{ detail.description || '暂无简介。' }}</p><div class="form-actions"><button class="secondary compact" :disabled="detail.enabled === false" @click="setEndpoint('start', detail.id); detail = null">设为起点</button><button class="secondary compact" :disabled="detail.enabled === false" @click="setEndpoint('end', detail.id); detail = null">设为终点</button></div><hr /><h3>周边设施</h3><ul v-if="detail.facilities.length"><li v-for="facility in detail.facilities" :key="facility">{{ facility }}</li></ul><p v-else class="muted">附件资料暂无设施记录。</p><h3>相邻乘车区间</h3><div v-for="edge in uniqueNeighbors" :key="edge.id" class="neighbor"><strong>{{ stationName(edge.to.station_id) }}</strong><small>{{ lineName(edge.to.line_id) }} · {{ km(edge.weights.distance_m) }} · {{ minutes(edge.weights.time_s) }}</small></div><p v-if="!uniqueNeighbors.length" class="muted">没有启用的相邻区间。</p></template>
            <div v-else class="maintenance-guide"><Icon name="pin" :size="24" /><h2>选择站点</h2><p>点击列表中的站点查看详情。</p></div>
          </article>
        </div>
      </section>
      <Management v-else-if="page === 'manage'" :network="network" @saved="load" />
    </template>
  </main>
</template>
