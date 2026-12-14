import { computed, ref } from 'vue'
import { modes, type Mode, type Algorithm } from './api'

export type Journey = { start: number; end: number; mode: Mode; algorithm: Algorithm }
const storageKey = 'metro-cq.journeys.v1'

export function journeyKey(item: Journey) {
  return [item.start, item.end, item.mode, item.algorithm].join('-')
}

function valid(item: Journey) {
  return item && Number.isSafeInteger(item.start) && Number.isSafeInteger(item.end)
    && modes.some(m => m.id === item.mode) && ['dijkstra', 'floyd'].includes(item.algorithm)
}

export function useJourneys() {
  const history = ref<Journey[]>([])
  const favorites = ref<Journey[]>([])
  const temporary = ref(false)
  try {
    const data = JSON.parse(localStorage.getItem(storageKey) ?? '{}')
    if (Array.isArray(data.history)) history.value = data.history.filter(valid)
    if (Array.isArray(data.favorites)) favorites.value = data.favorites.filter(valid)
  } catch { temporary.value = true }

  function save() {
    try {
      localStorage.setItem(storageKey, JSON.stringify({ history: history.value, favorites: favorites.value }))
      temporary.value = false
    } catch { temporary.value = true }
  }

  const keys = computed(() => new Set(favorites.value.map(journeyKey)))
  const isFavorite = (item: Journey) => keys.value.has(journeyKey(item))

  function toggleFavorite(item: Journey) {
    if (isFavorite(item)) favorites.value = favorites.value.filter(j => journeyKey(j) !== journeyKey(item))
    else favorites.value.unshift(item)
    save()
  }

  function remember(item: Journey) {
    history.value = [item, ...history.value.filter(j => journeyKey(j) !== journeyKey(item))].slice(0, 30)
    save()
  }

  function clearHistory() {
    if (window.confirm('清空本机的查询历史？已收藏的路线会保留。')) {
      history.value = []
      save()
    }
  }
  return { history, favorites, temporary, clearHistory, remember, isFavorite, toggleFavorite }
}
