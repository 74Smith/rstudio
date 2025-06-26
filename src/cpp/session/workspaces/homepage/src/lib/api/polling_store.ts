import { create } from "zustand"

export interface PollingStoreState {
  isQuerying: boolean
  lastErrorAt?: number
  errorCount: number
  retryDelay: number
}

export interface PollingStoreActions {
  incrementError: () => void
  resetError: () => void
  setRetryDelay: (delay: number) => void
  setIsQuerying: (isQuerying: boolean) => void
}

export type PollingStore = PollingStoreState & PollingStoreActions

/**
 * Zustand store for monitoring model polling state
 */
export const usePollingStore = create<PollingStore>()((set) => ({
  isQuerying: false,
  lastErrorAt: undefined,
  errorCount: 0,
  retryDelay: 1_000,
  incrementError: () =>
    set((state) => ({
      lastErrorAt: Date.now(),
      errorCount: state.errorCount + 1
    })),
  resetError: () =>
    set(() => ({
      lastErrorAt: undefined,
      errorCount: 0
    })),
  setIsQuerying: (isQuerying: boolean) =>
    set(() => ({
      isQuerying: isQuerying
    })),
  setRetryDelay: (delay: number) => {
    set(() => ({
      retryDelay: delay
    }))
  }
}))
