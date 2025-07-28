import { type Workbench } from "./workbenches"

export const FAVORITE_WORKBENCHES = "favorite-workbenches"

export type FavoriteWorkbenches = Record<Workbench, number | undefined>

export const favoriteWorkbenches: FavoriteWorkbenches = JSON.parse(
  window.localStorage.getItem(FAVORITE_WORKBENCHES) ?? "{}"
) as FavoriteWorkbenches

export function getFavoriteWorkbench(availableWorkbenches: Workbench[] = []): Workbench | undefined {
  // empty array means all workbenches
  if (!availableWorkbenches.length) {
    availableWorkbenches = Object.keys(favoriteWorkbenches) as Workbench[]
  } else {
    availableWorkbenches = (Object.keys(favoriteWorkbenches) as Workbench[]).filter((workbench) =>
      availableWorkbenches.includes(workbench)
    )
  }

  const maxCountWorkbench: [Workbench | undefined, number] = [undefined, 0]
  for (const workbench of availableWorkbenches) {
    const timestamp = favoriteWorkbenches[workbench] ?? 0
    if (timestamp > maxCountWorkbench[1]) {
      maxCountWorkbench[0] = workbench
      maxCountWorkbench[1] = timestamp
    }
  }

  return maxCountWorkbench[0]
}
