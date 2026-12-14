import { ref, watch } from 'vue'
import { api, session, type Mode, type Algorithm } from './api'

export type Journey = {
  id?: number; start: number; end: number; mode: Mode; algorithm: Algorithm
  queried?: number; total_time_sec?: number; estimated_fare?: number; result_status?: string
}

export function useJourneys() {
  const history = ref<Journey[]>([])
  const favorites = ref<Journey[]>([])
  const error = ref('')
  const page = ref(0)
  const more = ref(false)
  const pending = ref(false)
  let sequence = 0

  async function refresh(index = 0) {
    const check = ++sequence
    error.value = ''
    if (!session.value.user) { history.value = []; favorites.value = []; return }
    try {
      const [recent, saved] = await Promise.all([api<Journey[]>('/api/history?page=' + index),api<Journey[]>('/api/favorites')])
      if (sequence !== check) return
      history.value = recent.slice(0,20)
      more.value = recent.length > 20
      page.value = index
      favorites.value = saved
    } catch (e) { error.value = (e as Error).message }
  }
  watch(() => session.value.user?.id, () => refresh())
  const match = (item: Journey) => favorites.value.find(j => j.start === item.start && j.end === item.end && j.mode === item.mode)
  async function toggle(item: Journey) {
    if (pending.value) return
    pending.value = true
    error.value = ''
    const saved = match(item)
    try {
      favorites.value = await (saved ? api<Journey[]>('/api/favorites/' + saved.id, {}, 'DELETE')
        : api<Journey[]>('/api/favorites', {start:item.start,end:item.end,mode:item.mode}))
    } catch (e) { error.value = (e as Error).message }
    finally { pending.value = false }
  }
  return { history, favorites, error, page, more, refresh, toggle, isFavorite: (item: Journey) => !!match(item) }
}
