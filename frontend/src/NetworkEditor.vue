<script setup lang="ts">
import { computed, ref } from 'vue'
import { ElDialog } from 'element-plus'
import 'element-plus/es/components/dialog/style/css'
import { api, type Network } from './api'
import Icon from './Icon.vue'

const props = defineProps<{ network: Network }>()
const emit = defineEmits<{ saved: [] }>()
type Row = Record<string, any>
const tabs = [
  { key: 'stations', api: 'stations', label: '车站', icon: 'pin' },
  { key: 'lines', api: 'lines', label: '线路', icon: 'metro' },
  { key: 'line_stations', api: 'line-stations', label: '线路站序', icon: 'layers' },
  { key: 'ride_edges', api: 'segments', label: '有向区间', icon: 'route' },
  { key: 'transfer_edges', api: 'transfers', label: '换乘关系', icon: 'switch' }
] as const
const tab = ref<typeof tabs[number]>(tabs[0])
const open = ref(false)
const draft = ref<Row>({})
const inserting = ref(false)
const busy = ref(false)
const message = ref('')
const error = ref('')
const filter = ref<number>()
const term = ref('')
const page = ref(0)
const source = computed(() => props.network[tab.value.key] as Row[])
const lines = computed(() => new Map(props.network.lines.map(l=>[l.id,l.name])))
const stations = computed(() => new Map(props.network.stations.map(s=>[s.id,s.name])))
const members = computed(() => props.network.line_stations)
const from = computed(() => members.value.find(x=>x.id===draft.value.a))
const to = computed(() => members.value.find(x=>x.id===draft.value.b))
const candidates = computed(() => members.value.filter(m=> {
  const a=from.value
  if(!a || !m.available) return false
  if(tab.value.key==='transfer_edges') return a.station_id===m.station_id && a.line_id!==m.line_id
  const delta = Math.abs(a.station_order-m.station_order)
  return a.line_id===m.line_id && (delta===1 || ((props.network.lines.find(l=>l.id===m.line_id) as Row)?.is_loop
    && delta===members.value.filter(r=>r.line_id===m.line_id).length-1))
}))
const title = computed(() => inserting.value ? '区间插站' : (draft.value.id ? '编辑' : '新增')+tab.value.label)
const directions = {ac:'A → 新站',ca:'新站 → A',cb:'新站 → B',bc:'B → 新站'}
function label(r:Row) {
  switch(tab.value.key) {
    case 'stations': return [r.name,r.station_codes.join(' · ') || r.station_code,r.description]
    case 'lines': return [r.name,r.line_code,r.is_loop?'环线':'普通线路']
    case 'line_stations': return [stations.value.get(r.station_id),lines.value.get(r.line_id),'第 '+r.station_order+' 站 · '+r.station_code]
    case 'ride_edges': return [stations.value.get(r.from_station)+' → '+stations.value.get(r.to_station),lines.value.get(r.line_id),r.distance_m+' 米 · '+r.time_s+' 秒']
    case 'transfer_edges': return [stations.value.get(r.station_id),lines.value.get(r.from_line_id)+' → '+lines.value.get(r.to_line_id),r.time_s+' 秒 · '+(r.note||'换乘')]
  }
}
const filtered = computed(()=>source.value.filter(r=>{
  if(filter.value && !(tab.value.key==='stations'
    ? members.value.some(m=>m.station_id===r.id && m.line_id===filter.value)
    : [r.line_id,r.from_line_id,r.to_line_id].includes(filter.value))) return false
  return label(r).join(' ').toLowerCase().includes(term.value.trim().toLowerCase())
}))
const shown = computed(()=>filtered.value.slice(page.value*10,page.value*10+10))
function edit(r?:Row,insert=false) {
  error.value=''; message.value=''; inserting.value=insert
  draft.value=insert && r ? { line_id:r.line_id, a:r.from_line_station_id,b:r.to_line_station_id,station_id:null }
    : r ? {...r} : {enabled:true,color:'#008866',line_id:filter.value,time_s:tab.value.key==='transfer_edges'?240:undefined}
  draft.value.graph_version=props.network.graph_version
  if(insert && from.value && to.value) {
    if (from.value.station_order>to.value.station_order) [draft.value.a,draft.value.b]=[draft.value.b,draft.value.a]
    const a=props.network.stations.find(s=>s.id===from.value?.station_id)
    const b=props.network.stations.find(s=>s.id===to.value?.station_id)
    if(a?.map_x!=null && b?.map_x!=null && a.map_y!=null && b.map_y!=null) {
      draft.value.map_x=Number(((a.map_x+b.map_x)/2).toFixed(3))
      draft.value.map_y=Number(((a.map_y+b.map_y)/2).toFixed(3))
    }
  }
  open.value=true
}
async function save() {
  if(busy.value) return
  const d=draft.value
  if((inserting.value || !d.enabled) && !confirm(inserting.value?'原双向区间将停用，确认插入新站？':'停用后会影响导航，确认保存？')) return
  busy.value=true; error.value=''
  const endpoint=inserting.value?'line-stations/insert-between':tab.value.api+(d.id?'/'+d.id:'')
  try {
    await api('/api/admin/'+endpoint, d, d.id?'PUT':'POST')
    message.value=title.value+'成功，路网已更新'
    open.value=false
    emit('saved')
  } catch(e) {error.value=(e as Error).message}
  finally {busy.value=false}
}
</script>

<template>
  <div class="line-tabs">
    <button v-for="t in tabs" :key="t.key" :class="{selected:t.key===tab.key}" @click="tab=t; filter=undefined; term=''; page=0; message=''">
      <span><Icon :name="t.icon"/></span><span>{{ t.label }}<strong>{{ network[t.key].length }}</strong></span>
    </button>
  </div>
  <article class="card work-table">
    <div class="table-tools">
      <label class="filter-input"><Icon name="search" :size="16"/><input v-model="term" type="search" :placeholder="'搜索'+tab.label" @input="page=0"/></label>
      <select v-if="tab.key!=='lines'" aria-label="筛选线路" v-model="filter" @change="page=0">
        <option :value="undefined">全部线路</option><option v-for="l in network.lines" :key="l.id" :value="l.id">{{l.name}}</option>
      </select>
      <button class="primary compact" @click="edit()"><Icon name="plus" :size="16"/>新增{{tab.label}}</button>
    </div>
    <p v-if="message" class="notice success">{{message}}</p>
    <table><thead><tr><th>{{tab.label}}</th><th>关联与编号</th><th>详情</th><th>状态</th><th>操作</th></tr></thead>
      <tbody><tr v-for="r in shown" :key="r.id">
        <td><i v-if="r.color" class="line-dot" :style="{background:r.color}"/> <b>{{label(r)[0]}}</b></td>
        <td>{{label(r)[1]}}</td><td>{{label(r)[2]}}</td>
        <td><span class="state" :class="{off:!r.enabled || r.interrupted || r.available===false}">{{r.interrupted?'停运':!r.enabled?'停用':r.available===false?'关联停用':'启用'}}</span></td>
        <td><button class="link-button" @click="edit(r)"><Icon name="edit" :size="14"/>编辑</button>
          <button class="link-button insert" v-if="tab.key==='ride_edges' && r.available && !r.interrupted && !network.lines.find(l=>l.id===r.line_id)?.is_loop" @click="edit(r,true)">插站</button>
        </td>
      </tr></tbody>
    </table>
    <p v-if="!shown.length" class="empty">没有匹配的记录</p>
    <div class="pagination"><span>共 {{filtered.length}} 条</span>
      <button :disabled="!page" @click="page--">上一页</button>{{page+1}} / {{Math.max(1,Math.ceil(filtered.length/10))}}
      <button :disabled="(page+1)*10>=filtered.length" @click="page++">下一页</button>
    </div>
  </article>
  <ElDialog v-model="open" :title="title" width="min(490px,94vw)" :close-on-click-modal="false" destroy-on-close>
    <form @submit.prevent="save">
      <template v-if="inserting">
        <p class="muted">{{lines.get(draft.line_id)}} · A {{stations.get(from?.station_id||0)}} → B {{stations.get(to?.station_id||0)}}</p>
        <label class="form-field">插入车站<select v-model="draft.station_id">
          <option :value="null">创建新车站</option>
          <option v-for="s in network.stations.filter(s=>s.enabled && !members.some(m=>m.line_id===draft.line_id && m.station_id===s.id))" :key="s.id" :value="s.id">{{s.name}}</option>
        </select></label>
        <div class="weight-row" v-for="(name,key) in directions" :key="key"><b>{{name}}</b>
          <label class="form-field">距离（米）<input v-model.number="draft[key]" required type="number" min="1"/></label>
          <label class="form-field">时间（秒）<input v-model.number="draft[key+'_sec']" required type="number" min="1"/></label>
        </div>
      </template>
      <template v-if="tab.key==='stations' || (inserting && !draft.station_id)">
        <label class="form-field">站名<input v-model.trim="draft.name" required maxlength="100"/></label>
        <div class="pair">
          <label class="form-field" v-for="axis in ['x','y']" :key="axis">示意图 {{axis.toUpperCase()}}
            <input v-model.number="draft['map_'+axis]" type="number" min="0" :max="axis==='x'?2000:1838" step="0.001"/>
          </label>
        </div>
        <template v-if="!inserting">
          <label class="form-field">所属区县<input v-model="draft.district" maxlength="64"/></label>
          <label class="form-field">车站简介<textarea v-model="draft.description" maxlength="512"/></label>
        </template>
      </template>
      <template v-if="!inserting">
        <template v-if="tab.key==='lines'">
          <label class="form-field">线路名<input v-model="draft.name" required maxlength="64"/></label>
          <label class="form-field">稳定编码<input v-model="draft.line_code" required :disabled="!!draft.id" maxlength="32"/></label>
          <label class="form-field">标识色<input type="color" v-model="draft.color"/></label>
          <label class="checkbox"><input type="checkbox" :disabled="!!draft.id" v-model="draft.is_loop"/>环线</label>
        </template>
        <p class="muted" v-if="draft.id && !draft.name">{{label(draft).join(' · ')}}</p>
        <template v-if="!draft.id && tab.key==='line_stations'">
          <label class="form-field">追加到线路末尾<select v-model="draft.line_id" required><option v-for="l in network.lines" :value="l.id" :key="l.id">{{l.name}}</option></select></label>
          <label class="form-field">关联车站<select v-model="draft.station_id" required><option v-for="s in network.stations" :value="s.id" :key="s.id">{{s.name}}</option></select></label>
        </template>
        <template v-if="tab.key==='ride_edges' || tab.key==='transfer_edges'">
          <template v-if="!draft.id">
            <label class="form-field">出发线路站<select v-model="draft.a" required @change="draft.b=undefined">
              <option v-for="m in members.filter(m=>m.available)" :key="m.id" :value="m.id">{{lines.get(m.line_id)}} · {{stations.get(m.station_id)}}</option>
            </select></label>
            <label class="form-field">到达线路站<select v-model="draft.b" required>
              <option v-for="m in candidates" :key="m.id" :value="m.id">{{lines.get(m.line_id)}} · {{stations.get(m.station_id)}}</option>
            </select></label>
          </template>
          <label v-if="tab.key==='ride_edges'" class="form-field">距离（米）<input v-model.number="draft.distance_m" type="number" min="1" required/></label>
          <label v-else class="form-field">换乘说明<input v-model="draft.note" maxlength="255"/></label>
          <label class="form-field">预计时间（秒）<input v-model.number="draft.time_s" type="number" min="1" required/></label>
        </template>
        <label class="checkbox"><input type="checkbox" v-model="draft.enabled"/>启用并参与导航</label>
      </template>
      <p v-if="error" class="notice error" role="alert">{{error}}</p>
      <div class="form-actions"><button type="submit" :disabled="busy" class="primary">{{busy?'提交中…':'保存'}}</button>
        <button type="button" class="secondary" @click="open=false">取消</button></div>
    </form>
  </ElDialog>
</template>

<style scoped>
.weight-row,.pair { display:grid; grid-template-columns:1fr 1fr; gap:10px; align-items:center; }
.weight-row {grid-template-columns: 110px 1fr 1fr;}
.weight-row b{font-size:13px;margin-top:20px;}
.insert {margin-left:15px;}
.checkbox { margin:16px 15px 5px 0; }
.form-actions {justify-content:end; margin-top:22px}
@media(max-width:600px){.work-table table{min-width:570px}.weight-row{grid-template-columns:80px 1fr 1fr}}
</style>
