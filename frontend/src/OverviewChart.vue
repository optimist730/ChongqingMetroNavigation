<script setup lang="ts">
import { onMounted, onUnmounted, ref } from 'vue'
import { use, init } from 'echarts/core'
import { LineChart } from 'echarts/charts'
import { GridComponent, TooltipComponent } from 'echarts/components'
import { CanvasRenderer } from 'echarts/renderers'
use([LineChart,GridComponent,TooltipComponent,CanvasRenderer])
const props=defineProps<{data:{label:string;total:number}[]}>()
const element=ref<HTMLDivElement>()
let chart:ReturnType<typeof init>
const observer=new ResizeObserver(()=>chart?.resize())
onMounted(()=>{
  chart=init(element.value!)
  chart.setOption({
    grid:{left:35,right:26,top:20,bottom:30},
    tooltip:{trigger:'axis'},
    xAxis:{type:'category',data:props.data.map(d=>d.label),boundaryGap:false,axisLine:{show:false}},
    yAxis:{type:'value',minInterval:1,splitLine:{lineStyle:{color:'#edf2f1'}}},
    series:[{name:'查询次数',type:'line',smooth:0.25,symbolSize:8,data:props.data.map(d=>d.total),color:'#2563eb',areaStyle:{color:'#dbeafe'}}]
  })
  observer.observe(element.value!)
})
onUnmounted(()=>{observer.disconnect();chart?.dispose()})
</script>
<template><div ref="element" style="height:265px;width:100%" aria-label="近七日登录查询趋势"/></template>
