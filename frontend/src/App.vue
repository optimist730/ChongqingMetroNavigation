<script setup lang="ts">
import { computed, defineAsyncComponent, nextTick, onMounted, onUnmounted, ref, watch } from 'vue'
import { api, session, beijing, type Session, modes, type Algorithm, type Mode, type Network, type Route, type StationDetail } from './api'
import Icon from './Icon.vue'
import MetroMap from './MetroMap.vue'
import StationPicker from './StationPicker.vue'
import Chongqing from './Chongqing.vue'
import Directory from './Directory.vue'
import RouteDetails from './RouteDetails.vue'
import StationInfo from './StationInfo.vue'
import { useJourneys, type Journey } from './journeys'
import Account from './Account.vue'
const Management = defineAsyncComponent(() => import('./Management.vue'))
const account = ref<InstanceType<typeof Account>>()

const pages = [
  { id: 'route', label: '路线规划', icon: 'route' },
  { id: 'lines', label: '线路查询', icon: 'map' },
  { id: 'stations', label: '站点查询', icon: 'pin' },
  { id: 'journeys', label: '我的出行', icon: 'heart' },
] as const
const page = ref<typeof pages[number]['id'] | 'manage'>('route')
const network = ref<Network | null>(null)
const start = ref<number | null>(null)
const end = ref<number | null>(null)
const mode = ref<Mode>('time')
const algorithm = ref<Algorithm>('dijkstra')
const pick = ref<'start' | 'end' | null>(null)
const routes = ref<Route[]>([])
const detail = ref<StationDetail | null>(null)
const activeLine = ref<number | null>(null)
const sidebar = ref<HTMLElement>()
const mapPanel = ref<HTMLElement>()
const expanded = ref(false)
const inspecting = ref(false)
const quickPage = ref(0)
const savedTab = ref(false)
const { history, favorites, error: tripError, refresh, more, page: historyPage, toggle, isFavorite } = useJourneys()
function toggleFavorite(item: Journey) {
  if (!session.value.user) account.value?.show()
  else void toggle(item)
}
watch(() => session.value.user, user => {
  if (page.value === 'manage' && user?.role !== 'ADMIN') navigate('route')
})
const stationError = ref('')
const networkError = ref('')
const routeError = ref('')
const busy = ref(false)
const isLoading = ref(true)
let requestId = 0
let stationRequestId = 0

const stations = computed(() => new Map(network.value?.stations.map(s => [s.id, s])))
const stationName = (id: number) => stations.value.get(id)?.name ?? '未知站点'
const current = computed(() => routes.value.find(item => item.mode === mode.value) ?? null)
const quickPicks = [
  ['观音桥', 'building'], ['沙坪坝', 'metro'], ['大坪', 'pin'],
  ['磁器口', 'landmark'], ['李子坝', 'metro'], ['大学城', 'landmark'],
  ['重庆西站', 'metro'], ['红旗河沟', 'pin'], ['南坪', 'building'], ['北碚', 'leaf'],
  ['西南大学', 'landmark'], ['中央公园', 'leaf'],
]
const quickStops = computed(() => quickPicks.flatMap(([name, icon]) => {
  const station = network.value?.stations.find(s => s.name === name && s.enabled !== false)
  return station ? [{ station, icon }] : []
}))
const quickVisible = computed(() => quickStops.value.slice(quickPage.value * 6, quickPage.value * 6 + 6))
const journey = computed<Journey | null>(() => start.value == null || end.value == null ? null : {
  start: start.value, end: end.value, mode: mode.value, algorithm: algorithm.value,
})
const editingEnd = ref(false)
const quickTarget = computed(() => pick.value ?? (start.value != null && (end.value == null || editingEnd.value) ? 'end' : 'start'))

function closeDetail() {
  ++stationRequestId
  detail.value = null
  stationError.value = ''
  inspecting.value = false
}

function navigate(to: typeof page.value) {
  closeDetail()
  pick.value = null
  activeLine.value = null
  expanded.value = false
  page.value = to
  if (to === 'journeys') void refresh()
  nextTick(() => sidebar.value?.scrollTo(0, 0))
}

function chooseOnMap(side: 'start' | 'end') {
  closeDetail()
  pick.value = pick.value === side ? null : side
  if (pick.value) mapPanel.value?.scrollIntoView({ block: 'nearest' })
}

function replay(item: Journey) {
  navigate('route')
  start.value = stations.value.get(item.start)?.enabled === false ? null : item.start
  end.value = stations.value.get(item.end)?.enabled === false ? null : item.end
  mode.value = item.mode
  algorithm.value = item.algorithm
  if (start.value == null || end.value == null) {
    routeError.value = '原行程的站点已停用，请重新选择。'
    return
  }
  nextTick(() => calculate())
}

watch([start, end, algorithm], () => { ++requestId; routes.value = []; routeError.value = ''; busy.value = false }, { flush: 'sync' })

async function load() {
  isLoading.value = true; networkError.value = ''
  try {
    if (!session.value.csrf) session.value = await api<Session>('/api/auth/session')
    const first = !network.value
    network.value = await api<Network>('/api/network')
    if (first) {
      start.value = network.value.stations.find(s => s.name === '朝天门' && s.enabled !== false)?.id ?? null
      end.value = network.value.stations.find(s => s.name === '重庆北站南广场' && s.enabled !== false)?.id ?? null
    }
    if (start.value && (!stations.value.has(start.value) || stations.value.get(start.value)?.enabled === false)) start.value = null
    if (end.value && (!stations.value.has(end.value) || stations.value.get(end.value)?.enabled === false)) end.value = null
    ++requestId; closeDetail(); quickPage.value = 0
    routes.value = []; detail.value = null; busy.value = false
  } catch (e) {
    networkError.value = (e as Error).message
  } finally { isLoading.value = false }
}
// A scheduled closure can start or expire without changing the database version.
let timer: number
let checking = false
async function checkStatus() {
  if (!network.value || isLoading.value || busy.value || checking || document.hidden || page.value === 'manage') return
  checking = true
  try {
    const current = network.value
    const status = await api<{graph_version:number;interrupted:number[]}>('/api/network/status')
    if (network.value !== current || isLoading.value || busy.value) return
    const closures = new Set(status.interrupted)
    if (status.graph_version !== current.graph_version ||
        current.ride_edges.some(e => e.interrupted !== closures.has(e.id))) {
      const hadRoute = routes.value.length > 0
      await load()
      if (hadRoute) routeError.value = '运营状态已变化，请重新规划路线。'
    }
  } catch { networkError.value = '暂时无法更新运营状态，请检查连接。' }
  finally { checking = false }
}
onMounted(() => {
  void load()
  timer = window.setInterval(checkStatus, 20000)
  document.addEventListener('visibilitychange', checkStatus)
})
onUnmounted(() => {
  clearInterval(timer)
  document.removeEventListener('visibilitychange', checkStatus)
})

async function inspect(id: number) {
  detail.value = null
  inspecting.value = true
  const request = ++stationRequestId
  stationError.value = ''
  try {
    const result = await api<StationDetail>(`/api/stations/${id}`)
    if (request === stationRequestId) detail.value = result
  } catch (e) { if (request === stationRequestId) stationError.value = (e as Error).message }
  finally { if (request === stationRequestId) inspecting.value = false }
}

function setEndpoint(side: 'start' | 'end', id: number) {
  if (stations.value.get(id)?.enabled === false) { routeError.value = '该站点已停用'; return }
  if (side === 'start') start.value = id
  else end.value = id
  editingEnd.value = side === 'start'
  navigate('route')
  nextTick(() => sidebar.value?.scrollIntoView({ block: 'nearest' }))
}

function mapStation(id: number) {
  if (pick.value && stations.value.get(id)?.enabled !== false) setEndpoint(pick.value, id)
  else void inspect(id)
}

function swap() { const original = start.value; start.value = end.value; end.value = original }

async function calculate(compare = false) {
  if (busy.value) return
  if (start.value == null || end.value == null) { routeError.value = '请从搜索结果或地图选择起点和终点'; return }
  closeDetail()
  pick.value = null
  activeLine.value = null
  const request = ++requestId
  busy.value = true; routeError.value = ''
  try {
    const params = { start_station_id: start.value, end_station_id: end.value,
      mode: mode.value, algorithm: algorithm.value, compare }
    const url = '/api/routes/plan'
    const result = compare ? (await api<{ routes: Route[] }>(url, params)).routes : [await api<Route>(url, params)]
    if (request !== requestId) return
    if (result.some(item => item.graph_version !== network.value?.graph_version)) {
      await load()
      routeError.value = '数据版本已更新，请重新查询'
      return
    }
    routes.value = result
    await nextTick()
    sidebar.value?.scrollTo(0, 0)
  } catch (e) { if (request === requestId) routeError.value = (e as Error).message }
  finally { if (request === requestId) busy.value = false }
}

function changeMode(next: Mode) {
  mode.value = next
  closeDetail()
  activeLine.value = null
}
</script>

<template>
  <header class="header">
    <div class="header-inner">
      <button class="brand" aria-label="山城轨道首页" @click="navigate('route')">
        <img src="/metro.svg" width="43" height="43" alt="" />
        <span>山城轨道<small>CHONGQING METRO</small></span>
      </button>
      <nav aria-label="主导航">
        <button v-for="item in pages" :key="item.id" :aria-current="page === item.id ? 'page' : undefined" @click="navigate(item.id)">
          <Icon :name="item.icon" :size="19" />{{ item.label }}
        </button>
      </nav>
      <div class="user-zone">
      <button v-if="session.user?.role === 'ADMIN'" class="workspace" @click="navigate(page === 'manage' ? 'route' : 'manage')">
        <Icon :name="page === 'manage' ? 'back' : 'grid'" :size="17" />
        {{ page === 'manage' ? '返回出行' : '管理工作台' }}
        <Icon v-if="page !== 'manage'" name="outbound" :size="15" />
      </button>
      <Account ref="account" @logout="navigate('route')" />
      </div>
    </div>
  </header>
  <main>
    <div v-if="networkError" class="notice error global-error" role="alert">{{ networkError }} <button class="link-button" @click="load">重新连接</button></div>
    <div v-if="!network && isLoading" class="loading" role="status">正在载入重庆轨道线网…</div>
    <template v-if="network">
      <Management v-if="page === 'manage'" :network="network" @saved="load" />
      <div v-else class="dashboard">
        <aside class="sidebar card" ref="sidebar">
          <template v-if="page === 'route'">
            <template v-if="!current">
              <div class="hero">
                <Chongqing />
                <h1>下一站，<em>出发！</em></h1>
                <p>穿行山城，轻松规划每一程</p>
              </div>
              <form class="planner" @submit.prevent="calculate()">
                <div class="picker-stack">
                  <StationPicker v-model="start" :stations="network.stations" label="起点" kind="start" @pick="chooseOnMap('start')" />
                  <button type="button" class="swap" aria-label="交换起终点" title="交换起终点" @click="swap"><Icon name="swap" :size="20" /></button>
                  <StationPicker v-model="end" :stations="network.stations" label="终点" kind="end" @pick="chooseOnMap('end')" />
                </div>
                <div class="section-title">
                  <h2><Icon name="settings" :size="19" />出行偏好</h2>
                  <label class="algorithm">算法
                    <select v-model="algorithm" aria-label="路径算法"><option value="dijkstra">Dijkstra</option><option value="floyd">Floyd</option></select>
                    <Icon name="down" :size="13" />
                  </label>
                </div>
                <div class="modes">
                  <button v-for="item in modes" :key="item.id" type="button" :disabled="busy" :aria-pressed="item.id === mode" @click="mode = item.id">
                    <Icon :name="item.icon" :size="22" />{{ item.name }}
                    <span v-if="item.id === mode"><Icon name="check" :size="12" /></span>
                  </button>
                </div>
                <div class="plan-actions">
                  <button class="primary" type="submit" :disabled="busy"><Icon name="navigation" />{{ busy ? '正在规划…' : '开始规划' }}</button>
                  <button class="secondary" type="button" :disabled="busy" title="对比三种规划策略" @click="calculate(true)"><Icon name="compare" :size="17" />方案对比</button>
                </div>
                <p v-if="routeError" class="notice error" role="alert">{{ routeError }}</p>
              </form>
              <section v-if="quickVisible.length" class="quick">
                <div class="section-title">
                  <h2><Icon name="bolt" :size="19" />快捷选站</h2>
                  <button v-if="quickStops.length > 6" class="link-button" @click="quickPage = (quickPage + 1) % Math.ceil(quickStops.length / 6)"><Icon name="refresh" :size="14" />换一批</button>
                </div>
                <div class="quick-list">
                  <button v-for="item in quickVisible" :key="item.station.id" :title="'设为' + (quickTarget === 'start' ? '起点' : '终点')" @click="setEndpoint(quickTarget, item.station.id)">
                    <Icon :name="item.icon" :size="16" />{{ item.station.name }}
                  </button>
                </div>
              </section>
              <p class="tip"><Icon name="bulb" :size="17" />{{ pick ? '请在地图上点选' + (pick === 'start' ? '起点' : '终点') : '点击地图站点，可查看详情或设为起终点' }}</p>
            </template>
            <div v-else class="results">
              <div class="section-title">
                <button class="link-button" @click="routes = []; closeDetail(); activeLine = null"><Icon name="back" :size="17" />修改行程</button>
                <button v-if="journey && current.reachable && journey.start !== journey.end" class="link-button" :class="{ starred: isFavorite(journey) }" @click="toggleFavorite(journey)">
                  <Icon name="star" :size="17"/>{{ isFavorite(journey) ? '已收藏' : '收藏' }}
                </button>
              </div>
              <h1 v-if="journey">{{ stationName(journey.start) }} <Icon name="arrow" /> {{ stationName(journey.end) }}</h1>
              <p class="notice error" v-if="tripError || current.warning">{{ tripError || current.warning }}</p>
              <RouteDetails :network="network" :route="current" :routes="routes" @select="changeMode" />
            </div>
          </template>
          <Directory v-else-if="page !== 'journeys'" :key="page" :page="page" :network="network" v-model:active-line="activeLine" @station="inspect" />
          <section v-else class="directory">
            <h1>我的出行</h1>
            <div class="empty" v-if="!session.user">
              <Icon name="user" :size="38" />登录后查看历史，并在不同设备使用收藏。
              <button class="primary" @click="account?.show()">登录或注册</button>
            </div>
            <template v-else>
            <p class="muted">历史显示当时的估算。重新规划使用当前路网。</p>
            <p class="notice error" v-if="tripError">{{ tripError }}</p>
            <div class="switcher">
              <button :class="{ selected: !savedTab }" @click="savedTab = false"><Icon name="history" :size="16" />查询历史</button>
              <button :class="{ selected: savedTab }" @click="savedTab = true"><Icon name="star" :size="16" />我的收藏</button>
            </div>
            <div v-for="item in (savedTab ? favorites : history)" :key="item.id" class="journey">
              <button :disabled="!stations.has(item.start) || !stations.has(item.end)" @click="replay(item)">
                <strong>{{ stationName(item.start) }} <Icon name="arrow" :size="15" /> {{ stationName(item.end) }}</strong>
                <small>{{ modes.find(m => m.id === item.mode)?.name }} · {{ item.algorithm === 'floyd' ? 'Floyd' : 'Dijkstra' }} · 重新规划</small>
                <small v-if="item.queried">{{ beijing(item.queried) }} · {{ item.result_status === 'SUCCESS' ? Math.ceil((item.total_time_sec ?? 0)/60) + ' 分钟 · ¥' + item.estimated_fare : '不可达' }}</small>
              </button>
              <button v-if="item.start !== item.end" class="icon-button" :class="{ starred: isFavorite(item) }" :aria-label="isFavorite(item) ? '取消收藏' : '收藏'" @click="toggleFavorite(item)"><Icon name="star" /></button>
            </div>
            <p v-if="!(savedTab ? favorites : history).length" class="empty"><Icon :name="savedTab ? 'star' : 'history'" :size="35" />{{ savedTab ? '在规划结果中点亮星标，收藏常用路线。' : '规划路线后，就能在这里重新查询。' }}</p>
            <div class="pagination" v-if="!savedTab && (historyPage || more)">
              <button :disabled="!historyPage" @click="refresh(historyPage - 1)">上一页</button>
              第 {{ historyPage + 1 }} 页 <button :disabled="!more" @click="refresh(historyPage + 1)">下一页</button>
            </div>
            </template>
          </section>
        </aside>
        <div class="map-column" ref="mapPanel" :class="{ expanded }" @keydown.esc="expanded = false">
          <MetroMap :network="network" :route="page === 'route' ? current : null" :start="page === 'route' ? start : null" :end="page === 'route' ? end : null"
            v-model:active-line="activeLine" v-model:expanded="expanded" :focus-id="detail?.id" @station="mapStation" />
          <div v-if="pick" class="pick-banner" role="status">
            <Icon name="target" :size="17" />请点选{{ pick === 'start' ? '起点' : '终点' }}
            <button class="link-button" @click="pick = null">取消</button>
          </div>
          <StationInfo v-if="detail || stationError || inspecting" :network="network" :detail="detail" :error="stationError" @close="closeDetail" @endpoint="setEndpoint" />
        </div>
      </div>
    </template>
  </main>
</template>
