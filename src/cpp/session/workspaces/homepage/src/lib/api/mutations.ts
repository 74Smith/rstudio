import type { ZodModel, ZodSession } from "@/lib/api/schemas"
import { useMutation, useQueryClient } from "@tanstack/react-query"
import { produce } from "immer"
import { useApiClient } from "./api_client_provider"
import { canShutdownSession, canSuspendSession } from "./permissions"

function createDelayedFunction<TArgs extends unknown[], TReturn>(
  fn: (...args: TArgs) => Promise<TReturn> | TReturn,
  delay = 400
) {
  return async (...args: TArgs) => {
    const start = Date.now()
    const result = await fn(...args)
    const end = Date.now()

    const elapsedTime = end - start

    if (elapsedTime < delay) {
      const remainingTime = delay - elapsedTime
      await new Promise((resolve) => setTimeout(resolve, remainingTime))
    }

    return result
  }
}

export const useSuspendSessions = () => {
  const apiClient = useApiClient()
  const queryClient = useQueryClient()

  return useMutation({
    mutationKey: ["row-action", "suspendSessions"],
    mutationFn: (sessions: ZodSession[]) => {
      const filteredIds = sessions.filter((s) => canSuspendSession(s)).map((s) => s.id)
      if (filteredIds.length > 0) {
        return apiClient.suspendSession(filteredIds)
      }

      return Promise.resolve()
    },
    onMutate: (sessions: ZodSession[]) => {
      // TODO: clear the unused indicator on the session if it is set
      // Optimistically update the status of the sessions
      queryClient.setQueryData<ZodModel>(["model"], (old) => {
        if (old) {
          const sessionIds = new Set(sessions.map((s) => s.id))
          return produce(old, (draft) => {
            draft.sessions
              .filter((s) => canSuspendSession(s))
              .filter((s) => sessionIds.has(s.id))
              // Mutate the activity state to "suspending"
              .forEach((s) => (s.activity_state = "suspending"))
          })
        }
      })
    },
    onError: (_error, variables, _context) => {
      // Revert the optimistic update if the mutation fails
      queryClient.setQueryData<ZodModel>(["model"], (old) => {
        if (old) {
          return produce(old, (draft) => {
            variables.forEach((session) => {
              const s = draft.sessions.find((s) => s.id === session.id)
              if (s) {
                s.activity_state = session.activity_state
              }
            })
          })
        }
      })
    },
    onSettled: () => {
      // Invalidating the query will cancel any ongoing polling and refetch the data
      queryClient.invalidateQueries({ queryKey: ["model"] })
    }
  })
}

export const useQuitSessions = () => {
  const apiClient = useApiClient()
  const queryClient = useQueryClient()

  return useMutation({
    mutationKey: ["row-action", "quitSessions"],
    mutationFn: createDelayedFunction((sessions: ZodSession[]) => {
      const filteredIds = sessions.filter((s) => canShutdownSession(s)).map((s) => s.id)
      if (filteredIds.length > 0) {
        return apiClient.quitSessions(filteredIds)
      }

      return Promise.resolve()
    }),
    onMutate: (sessions: ZodSession[]) => {
      // TODO: clear the unused indicator on the session if it is set
      // Optimistically update the status of the sessions
      queryClient.setQueryData<ZodModel>(["model"], (old) => {
        if (old) {
          return produce(old, (draft) => {
            const sessionIds = new Set(sessions.map((s) => s.id))
            draft.sessions
              .filter((s) => canShutdownSession(s))
              .filter((s) => sessionIds.has(s.id))
              // Mutate the activity state to "shutting_down"
              .forEach((s) => (s.activity_state = "shutting_down"))
          })
        }
      })
    },
    onError: (_error, variables, _context) => {
      // Revert the optimistic update if the mutation fails
      queryClient.setQueryData<ZodModel>(["model"], (old) => {
        if (old) {
          return produce(old, (draft) => {
            variables.forEach((session) => {
              const s = draft.sessions.find((s) => s.id === session.id)
              if (s) {
                s.activity_state = session.activity_state
              }
            })
          })
        }
      })
    },
    onSettled: () => {
      // Invalidating the query will cancel any ongoing polling and refetch the data
      queryClient.invalidateQueries({ queryKey: ["model"] })
    }
  })
}

export const useKillSession = () => {
  const apiClient = useApiClient()
  const queryClient = useQueryClient()

  return useMutation({
    mutationKey: ["killSessions"],
    mutationFn: createDelayedFunction((session: ZodSession) => {
      return apiClient.killSession(session.id)
    }),
    onMutate: (session: ZodSession) => {
      // TODO: clear the unused indicator on the session if it is set
      // Optimistically update the status of the sessions
      queryClient.setQueryData<ZodModel>(["model"], (old) => {
        if (old) {
          return produce(old, (draft) => {
            draft.sessions
              .filter((s) => s.id === session.id)
              // Mutate the activity state to "quitting"
              .forEach((s) => (s.activity_state = "quitting"))
          })
        }
      })
    },
    onSettled: () => {
      // Invalidating the query will cancel any ongoing polling and refetch the data
      queryClient.invalidateQueries({ queryKey: ["model"] })
    }
  })
}

export const useRenameSession = () => {
  const apiClient = useApiClient()
  const queryClient = useQueryClient()

  return useMutation({
    mutationKey: ["row-action", "renameSession"],
    mutationFn: createDelayedFunction(({ id, name }: { id: string; name: string }) => {
      return apiClient.renameSession(id, name)
    }),
    onMutate: ({ id, name }: { id: string; name: string }) => {
      // Optimistically update the label and display_name of the session
      queryClient.setQueryData<ZodModel>(["model"], (old) => {
        if (old) {
          return produce(old, (draft) => {
            const session = draft.sessions.find((s) => s.id === id)
            if (!session) return
            session.display_name = name
            session.label = name
          })
        }
      })
    },
    onSettled: () => {
      // Invalidating the query will cancel any ongoing polling and refetch the data
      queryClient.invalidateQueries({ queryKey: ["model"] })
    }
  })
}
