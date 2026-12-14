import axios from 'axios'
import { ref } from 'vue'
export type Mode = 'distance' | 'time' | 'transfers'
export type Algorithm = 'dijkstra' | 'floyd'
export type Station = { id: number; name: string; station_code?: string; station_codes?: string[]; description?: string; map_x?: number | null; map_y?: number | null; enabled?: boolean }
export type Line = { is_loop?: boolean; id: number; name: string; color: string; line_code?: string; enabled?: boolean }
export type Membership = { station_id: number; line_id: number }
export type Ride = { from_line_station_id: number; to_line_station_id: number; interrupted: boolean; available: boolean; id: number; line_id: number; from_station: number; to_station: number; distance_m: number; time_s: number; enabled?: boolean; distance_source?: string; time_source?: string }
export type Transfer = { id: number; station_id: number; from_line_id: number; to_line_id: number; time_s: number; enabled?: boolean; note?: string; time_source?: string }
export type Network = { graph_version: number; stations: Station[]; lines: Line[]; line_stations: (Membership & { id: number; station_order: number; enabled: boolean; available: boolean; station_code?: string })[]; ride_edges: Ride[]; transfer_edges: Transfer[] }
export type Metrics = { distance_m: number; time_s: number; transfers: number }
export type RouteEdge = { id: number; type: 'ride' | 'transfer'; from: Membership; to: Membership; weights: Metrics }
export type Segment = { type: 'ride'; station_ids: number[]; edge_ids: number[]; line_id: number } |
  { type: 'transfer'; station_id: number; from_line_id: number; to_line_id: number; edge_ids: number[] }
export type Route = { graph_version: number; mode: Mode; algorithm: Algorithm; reachable: boolean; message: string; totals: Metrics | null; fare_yuan: number | null; fare_distance_m: number | null; fare_note?: string; edges: RouteEdge[]; station_sequence: number[]; segments: Segment[]; warning?: string }
export type StationDetail = Station & { line_ids: number[]; facilities: string[]; neighbors: RouteEdge[] }

export const modes: { id: Mode; name: string; short: string; icon: string; unit: string }[] = [
  { id: 'time', name: '最短时间', short: '时间', icon: 'clock', unit: '秒' },
  { id: 'transfers', name: '最少换乘', short: '换乘', icon: 'switch', unit: '次' },
  { id: 'distance', name: '最短距离', short: '距离', icon: 'ruler', unit: '米' },
]

export type User = { id: number; username: string; role: 'USER' | 'ADMIN' }
export type Session = { user: User | null; csrf: string }
export const session = ref<Session>({ user: null, csrf: '' })
export async function api<T>(path: string, body?: unknown, method = 'POST'): Promise<T> {
  try {
    const response = await axios.request<T>({
      url: path, method: body === undefined ? 'GET' : method, data: body,
      headers: { 'X-CSRF-Token': session.value.csrf }, timeout: 30000
    })
    if (!String(response.headers['content-type']).includes('application/json')) throw new Error('服务未返回 JSON 数据')
    return response.data
  } catch (error) {
    if (!axios.isAxiosError(error)) throw error
    if (error.response?.status === 401) session.value.user = null
    throw new Error(error.response?.data?.error ?? (error.response ? '请求失败，请检查参数和服务状态' : '无法连接导航服务，请检查 Java 后端'))
  }
}
export const beijing = (ms: number) => new Date(ms).toLocaleString('zh-CN',{timeZone:'Asia/Shanghai',hour12:false})
export const km = (meters: number) => `${Number((meters / 1000).toFixed(3))} km`
export const minutes = (seconds: number) => seconds < 60 ? `${seconds} 秒` : `${Math.floor(seconds / 60)} 分 ${seconds % 60} 秒`

export function matchesStation(station: Station, keyword: string) {
  const text = keyword.trim().toLowerCase()
  return station.name.toLowerCase().includes(text) || station.station_code?.toLowerCase().includes(text) || station.station_codes?.some(code => code.toLowerCase().includes(text)) === true
}
