export type Mode = 'distance' | 'time' | 'transfers'
export type Algorithm = 'dijkstra' | 'floyd'
export type Station = { id: number; name: string; station_codes?: string[]; description?: string; map_x?: number | null; map_y?: number | null; enabled?: boolean }
export type Line = { id: number; name: string; color: string; line_code?: string; enabled?: boolean }
export type Membership = { station_id: number; line_id: number }
export type Ride = { id: number; line_id: number; from_station: number; to_station: number; distance_m: number; time_s: number; enabled?: boolean; distance_source?: string; time_source?: string }
export type Transfer = { id: number; station_id: number; from_line_id: number; to_line_id: number; time_s: number; enabled?: boolean; note?: string; time_source?: string }
export type Network = { graph_version: number; stations: Station[]; lines: Line[]; line_stations: (Membership & { station_code?: string })[]; ride_edges: Ride[]; transfer_edges: Transfer[] }
export type Metrics = { distance_m: number; time_s: number; transfers: number }
export type RouteEdge = { id: number; type: 'ride' | 'transfer'; from: Membership; to: Membership; weights: Metrics }
export type Segment = { type: 'ride'; station_ids: number[]; edge_ids: number[]; line_id: number } |
  { type: 'transfer'; station_id: number; from_line_id: number; to_line_id: number; edge_ids: number[] }
export type Prepared = { graph_version: number; matrix_bytes: number; preparation_ms: number; cached: boolean }
export type Route = { graph_version: number; mode: Mode; algorithm: Algorithm; reachable: boolean; message: string; totals: Metrics | null; fare_yuan: number | null; fare_distance_m: number | null; fare_note?: string; edges: RouteEdge[]; station_sequence: number[]; segments: Segment[]; objective_weight: number | null; timing: { search_ms: number; recovery_ms: number; search_and_recovery_ms?: number; floyd?: Prepared } }
export type StationDetail = Station & { line_ids: number[]; facilities: string[]; neighbors: RouteEdge[] }

export const modes: { id: Mode; name: string; short: string; icon: string; unit: string }[] = [
  { id: 'time', name: '最短时间', short: '时间', icon: 'clock', unit: '秒' },
  { id: 'transfers', name: '最少换乘', short: '换乘', icon: 'switch', unit: '次' },
  { id: 'distance', name: '最短距离', short: '距离', icon: 'ruler', unit: '米' },
]

export async function api<T>(path: string, body?: unknown, method = 'POST'): Promise<T> {
  const response = await fetch(path, body === undefined ? undefined : {
    method, headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body),
  }).catch(() => { throw new Error("无法连接轨道服务，请检查后端是否已启动。") })
  if (!response.headers.get('Content-Type')?.includes('application/json')) {
    throw new Error(`服务未返回数据（HTTP ${response.status}）`)
  }
  const result = await response.json()
  if (!response.ok) throw new Error(result.error || `请求失败（HTTP ${response.status}）`)
  return result as T
}

export const km = (meters: number) => `${Number((meters / 1000).toFixed(3))} km`
export const minutes = (seconds: number) => seconds < 60 ? `${seconds} 秒` : `${Math.floor(seconds / 60)} 分 ${seconds % 60} 秒`

export function matchesStation(station: Station, keyword: string) {
  const text = keyword.trim().toLowerCase()
  return station.name.toLowerCase().includes(text) || station.station_codes?.some(code => code.includes(text)) === true
}
