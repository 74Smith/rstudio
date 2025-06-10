const DETAIL_SECTION_EXPANDED = "detail-section-expanded"

export function getExpandedState(id: string) {
  if (!id) {
    return true
  }
  try {
    const state = JSON.parse(localStorage.getItem(DETAIL_SECTION_EXPANDED) ?? "{}") as Record<string, boolean>
    return state[id] ?? true
  } catch (_e) {
    return true
  }
}

export function setExpandedState(id: string, expanded: boolean) {
  if (!id) {
    return
  }
  try {
    const state = JSON.parse(localStorage.getItem(DETAIL_SECTION_EXPANDED) ?? "{}") as Record<string, boolean>
    if (expanded) {
      // eslint-disable-next-line @typescript-eslint/no-dynamic-delete
      delete state[id]
    } else {
      state[id] = expanded
    }
    localStorage.setItem(DETAIL_SECTION_EXPANDED, JSON.stringify(state))
  } catch (_e) {
    // ignore
  }
}
