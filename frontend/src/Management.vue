<script setup lang="ts">
import { ref, watch, computed, defineAsyncComponent } from 'vue'
import { api, beijing, type Network } from './api'
import NetworkEditor from './NetworkEditor.vue'
import Icon from './Icon.vue'
const OverviewChart=defineAsyncComponent(()=>import('./OverviewChart.vue'))
const props=defineProps<{network:Network}>()
const emit=defineEmits<{ saved:[] }>()
const tabs=[
  ['statistics','管理总览','chart'],['network','路网维护','map'],['interruptions','停运管理','alert'],
  ['fare-rules','票价规则','coin'],['users','用户管理','user'],['logs','操作审计','history']
] as const
const cards=[['queries','历史查询','route'],['segments','可通行区间','metro'],['interruptions','停运方向','alert'],['users','启用账号','user']]
type Row=Record<string,any>
const active=ref<typeof tabs[number]>(tabs[0])
const tab=computed(()=>active.value[0])
const rows=ref<Row[]>([])
const stats=ref<{counts:Row;trend:{label:string;total:number}[];popular:Row[]}>()
const working=ref(false)
const loading=ref(false)
const error=ref('')
const notice=ref('')
const page=ref(0)
const state=ref('')
const meters=ref(6500)
const estimate=ref<number>()
const filter=ref<number>()
const edges=computed(()=>props.network.ride_edges.filter(e=>e.available && (!filter.value || e.line_id===filter.value)))
const station=computed(()=>new Map(props.network.stations.map(s=>[s.id,s.name])))
const lines=computed(()=>new Map(props.network.lines.map(l=>[l.id,l.name])))
function edgeLabel(id:number) {
  const e=props.network.ride_edges.find(x=>x.id===id)
  return e ? lines.value.get(e.line_id)+' · '+station.value.get(e.from_station)+' → '+station.value.get(e.to_station) : '区间 '+id
}
const dateInput=(delta:number)=>new Date(Date.now()+28800000+delta).toISOString().slice(0,16)
const closure=ref({segment_id:undefined as number|undefined,start:dateInput(0),end:dateInput(3600000),reason:'',both:true})
let sequence=0
async function read() {
  const request=++sequence
  loading.value=true; error.value=''; rows.value=[]; stats.value=undefined
  try {
    if(tab.value==='network') return
    const data=await api<any>('/api/admin/'+tab.value+'?page='+page.value)
    if(request!==sequence) return
    if(tab.value==='statistics') stats.value=data
    else rows.value=data
  } catch(e) {if(request===sequence) error.value=(e as Error).message}
  finally {if(request===sequence) loading.value=false}
}
watch(tab,()=>{page.value=0;notice.value='';estimate.value=undefined;void read()},{immediate:true})
async function save(path:string,data:unknown,prompt:string,method='PUT') {
  if(working.value || !confirm(prompt)) return
  working.value=true;error.value='';notice.value=''
  try{
    await api('/api/admin/'+path,data,method)
    notice.value='已保存并记录审计日志'
    emit('saved')
    await read()
  }catch(e){error.value=(e as Error).message}
  finally{working.value=false}
}
function publish(){
  const c=closure.value
  void save('interruptions',{...c,graph_version:props.network.graph_version,
    start:Date.parse(c.start+'+08:00')/1000,end:Date.parse(c.end+'+08:00')/1000},
    '确认发布'+(c.both?'双向':'单向')+'停运？','POST')
}
async function preview(){
  try{estimate.value=(await api<{price:number}>('/api/admin/fare-rules/estimate?meters='+meters.value)).price}
  catch(e){error.value=(e as Error).message}
}
</script>

<template>
  <section class="console">
    <aside class="rail-menu">
      <h2><Icon name="database"/>管理工作台</h2>
      <button v-for="t in tabs" :key="t[0]" :disabled="working" :class="{on:t[0]===tab}" @click="active=t"><Icon :name="t[2]" :size="18"/>{{t[1]}}</button>
    </aside>
    <div class="console-body">
      <div class="page-heading">
        <div><h1>{{active[1]}}</h1><p>重庆轨道交通 · 路网版本 {{network.graph_version}}</p></div>
        <button class="secondary compact" :disabled="working || loading" @click="emit('saved'); read()"><Icon name="refresh" :size="16"/>刷新</button>
      </div>
      <p v-if="error" class="notice error" role="alert">{{error}}</p>
      <p v-if="notice" class="notice success" role="status">{{notice}}</p>
      <p v-if="loading" class="empty">正在读取数据…</p>
      <template v-else-if="tab==='statistics' && stats">
        <div class="summary-grid">
          <article class="card" v-for="[key,name,icon] in cards" :key="key">
            <span><Icon :name="icon"/>{{name}}</span><strong>{{stats.counts[key]}}</strong>
          </article>
        </div>
        <div class="insights">
          <article class="card"><h2>近七日查询趋势</h2><p>按北京时间统计登录用户的查询次数</p>
            <OverviewChart :data="stats.trend"/></article>
          <article class="card"><h2>热门出发站</h2><p>累计查询次数，仅反映系统内使用情况</p>
            <div class="ranking" v-for="(r,i) in stats.popular" :key="i"><b>{{r.position}}</b>{{r.name}}<span>{{r.total}} 次</span></div>
            <div v-if="!stats.popular.length" class="empty"><Icon name="chart" :size="32"/>暂无登录用户查询记录</div>
          </article>
        </div>
        <article class="card shortcuts"><h2>路网与运营</h2>
          <button v-for="t in tabs.slice(1,4)" :key="t[0]" @click="active=t">
            <Icon :name="t[2]"/>{{t[1]}}<Icon name="chevron" :size="15"/>
          </button>
        </article>
      </template>
      <NetworkEditor v-else-if="tab==='network'" :network="network" @saved="emit('saved')"/>
      <article v-else-if="tab==='interruptions'" class="card work-table">
        <h2>发布区间停运</h2><p>时间采用北京时间。双向发布生成两条记录，可独立撤销。</p>
        <form class="operations" @submit.prevent="publish">
          <label class="form-field">筛选线路<select v-model="filter" @change="closure.segment_id=undefined">
            <option :value="undefined">全部线路</option><option v-for="l in network.lines" :key="l.id" :value="l.id">{{l.name}}</option>
          </select></label>
          <label class="form-field">区间方向<select required v-model="closure.segment_id">
            <option v-for="e in edges" :key="e.id" :value="e.id">{{edgeLabel(e.id)}}</option>
          </select></label>
          <label class="form-field">开始时间<input type="datetime-local" v-model="closure.start" required/></label>
          <label class="form-field">结束时间<input type="datetime-local" v-model="closure.end" required/></label>
          <label class="form-field">原因<input v-model.trim="closure.reason" maxlength="255" required/></label>
          <label class="checkbox"><input type="checkbox" v-model="closure.both"/>同时停运反方向</label>
          <button class="primary compact" :disabled="working">发布停运</button>
        </form>
        <div class="table-tools"><select v-model="state" aria-label="停运状态"><option value="">全部状态</option>
          <option v-for="s in ['生效中','待开始','已结束','已撤销']" :key="s">{{s}}</option>
        </select></div>
        <table><thead><tr><th>区间</th><th>停运时段</th><th>原因 / 发布人</th><th>状态</th><th>操作</th></tr></thead>
          <tbody><tr v-for="r in rows.filter(r=>!state||r.state===state)" :key="r.id">
            <td>{{edgeLabel(r.segment_id)}}</td><td>{{beijing(r.begins)}}<br/>{{beijing(r.ends)}}</td><td>{{r.reason}} · {{r.actor}}</td>
            <td><span class="state" :class="{off:r.state==='生效中'}">{{r.state}}</span></td>
            <td><button v-if="['生效中','待开始'].includes(r.state)" class="link-button" :disabled="working" @click="save('interruptions/'+r.id+'/cancel',{},'确认撤销这个方向的停运？')">撤销</button></td>
          </tr></tbody>
        </table>
        <div v-if="!rows.some(r=>!state||r.state===state)" class="empty">暂无匹配停运记录</div>
      </article>
      <article v-else-if="tab==='fare-rules'" class="card work-table">
        <h2>参考票价</h2><p>按可通行最短里程取对应下限档位。同站 0 元，票价不得递减。</p>
        <form class="form-actions" @submit.prevent="preview">
          <label class="filter-input"><input type="number" v-model.number="meters" min="0" required/>米</label>
          <button class="secondary compact">按已保存规则试算</button><b v-if="estimate!=null">¥ {{estimate}}</b>
        </form>
        <form @submit.prevent="save('fare-rules',rows,'确认整体更新票价规则？历史票价不会改变。')">
          <div class="tier" v-for="(r,i) in rows" :key="i">
            <label>下限（米）<input type="number" v-model.number="r.meters" required min="0" :disabled="!i"/></label>
            <label>票价（元）<input type="number" v-model.number="r.price" required min="0" step="0.01"/></label>
            <button type="button" class="link-button danger" :disabled="!i" @click="rows.splice(i,1)">移除</button>
          </div>
          <div class="form-actions">
            <button type="button" class="secondary" @click="rows.push({meters:Number(rows.at(-1)?.meters??0)+1000,price:rows.at(-1)?.price??0})">添加档位</button>
            <button class="primary" :disabled="working">保存档位</button>
          </div>
        </form>
      </article>
      <article v-else class="card work-table">
        <table v-if="tab==='users'"><thead><tr><th>账号</th><th>角色</th><th>注册时间</th><th>状态</th><th>操作</th></tr></thead>
          <tbody><tr v-for="r in rows" :key="r.id"><td>{{r.username}}</td><td>{{r.role==='ADMIN'?'管理员':'乘客'}}</td><td>{{beijing(r.created)}}</td>
            <td><span class="state" :class="{off:!r.enabled}">{{r.enabled?'启用':'停用'}}</span></td>
            <td><button v-if="r.role==='USER'" :disabled="working" class="link-button" @click="save('users/'+r.id,{enabled:!r.enabled},'确认修改账号状态？')">{{r.enabled?'停用':'启用'}}</button></td>
          </tr></tbody>
        </table>
        <template v-else>
          <table><thead><tr><th>时间</th><th>操作人</th><th>操作与对象</th><th>详情</th></tr></thead>
            <tbody><tr v-for="r in rows.slice(0,20)" :key="r.id"><td>{{beijing(r.created)}}</td><td>{{r.actor}}</td>
              <td>{{r.action}} · {{r.target}}<br/><small>{{r.item}}</small></td><td>{{JSON.parse(r.detail).summary}}</td></tr></tbody>
          </table>
          <p v-if="!rows.length" class="empty">暂无维护记录</p>
          <div class="pagination"><button :disabled="!page" @click="page--;read()">上一页</button>第 {{page+1}} 页<button :disabled="rows.length<=20" @click="page++;read()">下一页</button></div>
        </template>
      </article>
    </div>
  </section>
</template>

<style scoped>
.console {--ink:#0f172a;--green:#2563eb;--wash:#eff6ff;--muted:#526581;color:var(--ink);max-width:1550px;padding:var(--space) var(--gutter);margin:auto;display:grid;grid-template-columns:204px minmax(0,1fr);gap:25px}
.rail-menu {background:linear-gradient(#162a4e,#0f172a);border-radius:20px;padding:23px 13px;color:#fff;min-height:calc(100vh - 135px)}
.rail-menu h2,.rail-menu button,.summary-grid span,.shortcuts button,.ranking {display:flex;align-items:center;gap:11px}
.rail-menu h2 {margin:5px 12px 30px;font-size:18px}
.rail-menu button {border-radius:11px;color:#d5e3ff;width:100%;padding:14px 16px;margin-bottom:6px}
.rail-menu button:hover,.rail-menu button.on {background:#2563eb;color:white}
.console-body {min-width:0}
.console-body :deep(.primary) {background:#2563eb;box-shadow:0 4px 10px #2563eb22}
.console-body :deep(.secondary) {color:#1d4ed8;background:#eff6ff;border-color:#dbeafe}
.console-body :deep(.state.off) {color:#b91c1c;background:#fef2f2}
.page-heading h1 {font-size:26px}
.console-body h2 {font-size:17px}
.console-body article>p {font-size:13px;color:var(--muted);margin:8px 0 15px}
.console-body>.notice {margin:0 0 14px}
.summary-grid,.insights {display:grid;gap:16px;margin-bottom:20px}
.summary-grid {grid-template-columns:repeat(4,1fr)}
.summary-grid article,.insights article,.shortcuts {padding:22px;min-width:0}
.summary-grid span {color:var(--muted)}
.summary-grid svg,.ranking b,.shortcuts svg {color:var(--green)}
.summary-grid strong {font-size:32px;display:block;margin-top:14px}
.insights {grid-template-columns:1.6fr 1fr}
.ranking {padding:10px 0;border-bottom:1px solid var(--line)}
.ranking span {margin-left:auto}
.shortcuts,.operations,.tier {display:flex;align-items:center;flex-wrap:wrap;gap:12px}
.shortcuts button {padding:12px 16px;background:var(--wash);border-radius:10px}
.operations {align-items:end;border-bottom:1px solid var(--line);padding-bottom:18px;margin-bottom:16px}
.operations label {flex:1 1 215px}
.operations .checkbox {padding:10px}
.tier {padding:10px 0;border-bottom:1px solid var(--line);font-size:13px}
.tier input {width:100px;padding:6px;border:1px solid var(--line);border-radius:6px}
td:last-child {white-space:normal;overflow-wrap:anywhere;width:32%}
@media(max-width:1100px){.console{display:block}.rail-menu{display:flex;overflow:auto;min-height:0;gap:6px;padding:9px;margin-bottom:16px}.rail-menu h2{display:none}.rail-menu button{white-space:nowrap;margin:0;justify-content:center;padding:10px}}
@media(max-width:800px){.summary-grid{grid-template-columns:1fr 1fr}.insights{grid-template-columns:1fr}.summary-grid article{padding:15px}.work-table table{min-width:560px}.console{padding:12px}}
</style>
