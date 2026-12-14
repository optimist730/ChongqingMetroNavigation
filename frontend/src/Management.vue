<script setup lang="ts">
import { computed, nextTick, ref, watch } from 'vue'
import { api, type Network } from './api'
import Icon from './Icon.vue'

const props = defineProps<{ network: Network }>()
const emit = defineEmits<{ saved: [] }>()
type Collection = 'stations' | 'lines' | 'line_stations' | 'ride_edges' | 'transfer_edges'
type Value = string | number | boolean | null | undefined
type Row = Record<string, Value>
type Field = { key: string; name: string; type: 'text' | 'area' | 'number' | 'color' | 'station' | 'line' }
const tabs: { id: Collection; label: string; icon: string }[] = [
  { id: 'stations', label: '站点', icon: 'pin' },
  { id: 'lines', label: '线路', icon: 'metro' },
  { id: 'line_stations', label: '站点归属', icon: 'layers' },
  { id: 'ride_edges', label: '乘车区间', icon: 'route' },
  { id: 'transfer_edges', label: '换乘关系', icon: 'switch' },
]
const fields: Record<Collection, Field[]> = {
  stations: [{ key: 'name', name: '站名', type: 'text' }, { key: 'description', name: '简介', type: 'area' },
             { key: 'map_x', name: '示意图 X（0–2000，可留空）', type: 'number' }, { key: 'map_y', name: '示意图 Y（0–1838，可留空）', type: 'number' }],
  lines: [{ key: 'name', name: '线路名称', type: 'text' }, { key: 'color', name: '线路颜色', type: 'color' }],
  line_stations: [{ key: 'station_id', name: '站点', type: 'station' }, { key: 'line_id', name: '线路', type: 'line' }],
  ride_edges: [{ key: 'line_id', name: '线路', type: 'line' }, { key: 'from_station', name: '出发站', type: 'station' },
               { key: 'to_station', name: '到达站', type: 'station' }, { key: 'distance_m', name: '距离（米）', type: 'number' }],
  transfer_edges: [{ key: 'station_id', name: '换乘站', type: 'station' }, { key: 'from_line_id', name: '换出线路', type: 'line' },
                   { key: 'to_line_id', name: '换入线路', type: 'line' }, { key: 'note', name: '换乘说明', type: 'text' }],
}
const collection = ref<Collection>('stations')
const keyword = ref('')
const lineFilter = ref<number | null>(null)
const editor = ref<HTMLElement>()
const table = ref<HTMLElement>()
const page = ref(0)
const draft = ref<Row | null>(null)
const editing = ref(false)
const deleting = ref(false)
const cascade = ref(false)
const result = ref('')
const failure = ref('')
const busy = ref(false)
const editingVersion = ref(0)
const pageSize = 10
const stations = computed(() => new Map(props.network.stations.map(s => [s.id, s.name])))
const lines = computed(() => new Map(props.network.lines.map(s => [s.id, s.name])))
const title = computed(() => tabs.find(item => item.id === collection.value)!.label)
const rowKey = (row: Row) => String(row.id ?? `${row.station_id}-${row.line_id}`)

function name(row: Row, field: string, group: 'station' | 'line') {
  const id = Number(row[field])
  return (group === 'station' ? stations.value : lines.value).get(id) ?? '—'
}
function rowLabel(row: Row) {
  switch (collection.value) {
    case 'stations': case 'lines': return String(row.name)
    case 'line_stations': return `${name(row, 'station_id', 'station')} · ${name(row, 'line_id', 'line')}`
    case 'ride_edges': return `${name(row, 'from_station', 'station')} → ${name(row, 'to_station', 'station')}`
    case 'transfer_edges': return `${name(row, 'station_id', 'station')} · ${name(row, 'from_line_id', 'line')} → ${name(row, 'to_line_id', 'line')}`
  }
}
function secondary(row: Row) {
  switch (collection.value) {
    case 'stations': return [props.network.stations.find(s => s.id === row.id)?.station_codes?.join(' · '), row.description].filter(Boolean).join(' · ') || '—'
    case 'lines': return `线号 ${row.line_code ?? '—'} · ${row.color}`
    case 'line_stations': return row.station_code ?? '—'
    case 'ride_edges': return `${name(row, 'line_id', 'line')} · ${row.distance_m} 米 · 估算 ${row.time_s} 秒`
    case 'transfer_edges': return `换乘 ${row.time_s} 秒${row.note ? ` · ${row.note}` : ''}`
  }
}
const rows = computed(() => {
  const term = keyword.value.toLowerCase().trim()
  return (props.network[collection.value] as Row[]).filter(row => {
    if (lineFilter.value != null) {
      const related = collection.value === 'stations'
        ? props.network.line_stations.some(m => m.station_id === row.id && m.line_id === lineFilter.value)
        : [row.line_id, row.from_line_id, row.to_line_id].includes(lineFilter.value)
      if (!related) return false
    }
    return `${rowLabel(row)} ${secondary(row)}`.toLowerCase().includes(term)
  })
})
const pages = computed(() => Math.max(1, Math.ceil(rows.value.length / pageSize)))
const visible = computed(() => rows.value.slice(page.value * pageSize, (page.value + 1) * pageSize))
watch(collection, () => { draft.value = null; keyword.value = ''; lineFilter.value = null; page.value = 0; result.value = ''; failure.value = '' })
watch([keyword, lineFilter], () => { page.value = 0 })
watch(pages, value => { page.value = Math.min(page.value, value - 1) })

function edit(row?: Row) {
  result.value = ''; failure.value = ''; deleting.value = false; cascade.value = false
  editingVersion.value = props.network.graph_version
  editing.value = Boolean(row)
  draft.value = row ? { ...row, enabled: row.enabled !== false } : { enabled: true, color: '#168674', line_id: lineFilter.value ?? undefined }
  nextTick(() => editor.value?.scrollIntoView({ block: 'nearest' }))
}

async function save(remove = false) {
  if (!draft.value) return
  const row = draft.value
  const isMembership = collection.value === 'line_stations'
  const hasRow = editing.value
  const url = `/api/${collection.value.replaceAll('_', '-')}${hasRow && !isMembership ? `/${row.id}` : ''}`
  const values: Row = { graph_version: editingVersion.value }
  failure.value = ''; result.value = ''
  if (!remove && hasRow && isMembership) { failure.value = '归属已存在，修改时请先删除原归属。'; return }
  for (const field of fields[collection.value]) {
    const value = row[field.key]
    if (field.type === 'number' && (value === '' || value == null)) values[field.key] = null
    else values[field.key] = value
  }
  if (!isMembership) values.enabled = row.enabled
  if (remove) values.cascade = cascade.value
  busy.value = true
  try {
    const updated = await api<{ graph_version: number }>(url, values, remove ? 'DELETE' : hasRow ? 'PUT' : 'POST')
    draft.value = null
    result.value = `${remove ? '已删除' : '已保存'}，数据版本 ${updated.graph_version}`
    emit('saved')
    nextTick(() => table.value?.scrollIntoView({ block: 'nearest' }))
  } catch (error) {
    failure.value = (error as Error).message
  } finally {
    busy.value = false
  }
}
</script>

<template>
  <section class="subpage">
    <div class="page-heading">
      <div><h1>路网管理工作台</h1><p>维护线路、站点与区间，保存后同步更新导航数据。</p></div>
      <span class="subtle-tag"><Icon name="database" :size="15" />路网版本 {{ network.graph_version }}</span>
    </div>
    <div class="line-tabs">
      <button v-for="tab in tabs" :key="tab.id" :class="{ selected: collection === tab.id }" :aria-pressed="collection === tab.id" :disabled="busy" @click="collection = tab.id">
        <span><Icon :name="tab.icon" /></span>
        <span>{{ tab.label }}<strong>{{ network[tab.id].length }}</strong></span>
      </button>
    </div>
    <div class="work-grid">
      <article ref="table" class="card work-table">
        <div class="table-tools">
          <label class="filter-input"><Icon name="search" :size="16" /><input type="search" v-model="keyword" :placeholder="`搜索${title}`" /></label>
          <select v-if="collection !== 'lines'" v-model="lineFilter" aria-label="线路筛选">
            <option :value="null">全部线路</option>
            <option v-for="line in network.lines" :key="line.id" :value="line.id">{{ line.name }}</option>
          </select>
          <button class="primary compact" :disabled="busy" @click="edit()"><Icon name="plus" :size="17" />新增{{ title }}</button>
        </div>
        <p v-if="result" class="notice success" role="status">{{ result }}</p>
        <table><thead><tr><th>{{ title }}</th><th>详情</th><th>状态</th><th>操作</th></tr></thead><tbody>
          <tr v-for="row in visible" :key="rowKey(row)" :class="{ active: editing && draft && rowKey(draft) === rowKey(row) }">
            <td><i v-if="collection === 'lines'" class="line-dot" :style="{ background: String(row.color) }" /> <strong>{{ rowLabel(row) }}</strong></td>
            <td>{{ secondary(row) }}</td>
            <td><span class="state" :class="{ off: row.enabled === false }">{{ collection === 'line_stations' ? '已关联' : row.enabled === false ? '停用' : '启用' }}</span></td>
            <td><button class="link-button" :disabled="busy" @click="edit(row)"><Icon name="edit" :size="14" />{{ collection === 'line_stations' ? '管理' : '编辑' }}</button></td>
          </tr>
          <tr v-if="!visible.length"><td colspan="4">没有匹配的记录</td></tr>
        </tbody></table>
        <div class="pagination"><span>共 {{ rows.length }} 条</span><button class="secondary compact" :disabled="page === 0" @click="page--">上一页</button><span>{{ page + 1 }} / {{ pages }}</span><button class="secondary compact" :disabled="page + 1 >= pages" @click="page++">下一页</button></div>
      </article>
      <article ref="editor" class="card edit-panel" v-if="draft">
        <div class="section-title"><h2><Icon :name="editing ? 'edit' : 'plus'" :size="18" />{{ editing ? '维护' : '新增' }}{{ title }}</h2><button class="icon-button" aria-label="关闭编辑" :disabled="busy" @click="draft = null"><Icon name="close" :size="17" /></button></div>
        <form @submit.prevent="save()">
          <label v-for="field in fields[collection]" :key="field.key" class="form-field">{{ field.name }}
            <select v-if="field.type === 'station' || field.type === 'line'" v-model.number="draft[field.key]" :disabled="collection === 'line_stations' && editing" required><option disabled :value="undefined">请选择</option><option v-for="item in field.type === 'station' ? network.stations : network.lines" :key="item.id" :value="item.id">{{ item.name }}</option></select>
            <textarea v-else-if="field.type === 'area'" :value="String(draft[field.key] ?? '')" @input="draft[field.key] = ($event.target as HTMLTextAreaElement).value" rows="3" />
            <input v-else-if="field.type === 'number'" v-model.number="draft[field.key]" type="number" :min="field.key.startsWith('map_') ? 0 : 1" :max="field.key === 'map_x' ? 2000 : field.key === 'map_y' ? 1838 : undefined" :step="field.key.startsWith('map_') ? 'any' : 1" :required="!field.key.startsWith('map_')" />
            <input v-else v-model="draft[field.key]" :type="field.type" :required="field.key === 'name'" />
          </label>
          <label v-if="collection !== 'line_stations'" class="checkbox"><input v-model="draft.enabled" type="checkbox" /> 参与导航计算</label>
          <p v-if="failure" class="notice error" role="alert">{{ failure }}</p>
          <div class="form-actions">
            <button type="submit" class="primary compact" :disabled="busy || deleting || (collection === 'line_stations' && editing)"><Icon name="check" :size="16" />{{ busy ? '提交中…' : '保存' }}</button>
            <button v-if="editing" type="button" class="secondary danger compact" :disabled="busy" @click="deleting = true"><Icon name="trash" :size="15" />删除</button>
          </div>
          <div v-if="deleting" class="delete-box">
            <p>删除 {{ rowLabel(draft) }}？</p>
            <label v-if="['stations', 'lines', 'line_stations'].includes(collection)" class="checkbox"><input v-model="cascade" type="checkbox" /> 同时删除关联数据</label>
            <div class="form-actions"><button type="button" class="danger-button compact" :disabled="busy" @click="save(true)">确认删除</button><button type="button" class="secondary compact" :disabled="busy" @click="deleting = false">取消</button></div>
          </div>
        </form>
      </article>
      <article v-else class="card edit-panel maintenance-guide"><h2><Icon name="bulb" /> 维护提示</h2><p>把站点加入线路后会自动分配五位编号。新增乘车区间前，先把两端站点加入该线路。</p><p>关闭「参与导航计算」可模拟临时停运。站点、线路和区间恢复后会重新参与导航。</p></article>
    </div>
  </section>
</template>
