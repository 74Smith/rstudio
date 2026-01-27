import { useMutation, useQueryClient } from "@tanstack/react-query"
import { produce } from "immer"
import { useShallow } from "zustand/shallow"
import { Positron, RStudio, VSCode } from "../workbenches"
import { useApiClient } from "./api_client"
import { clearDatabasesWithPrefix } from "./code_oss_db"
import { canShutdownSession, canSuspendSession } from "./permissions"
import { useModel } from "./queries"
import type { ZodGetInfoResult, ZodResourceLimit } from "./launcher_schemas"
import type { ZodModel, ZodSession } from "@/lib/api/schemas"
import { useCanStartSession, useLauncherStore, useLaunchSpec, useWorkbench } from "@/launcher/launcher_store"
import { isResourceLimitDisabled } from "@/launcher/utils"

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

export const useLaunchSession = (info: ZodGetInfoResult) => {
  const apiClient = useApiClient()
  const queryClient = useQueryClient()
  const { data: model } = useModel()

  const { project, session } = useLauncherStore(useShallow((state) => state))
  const workbench = useWorkbench(info)
  const spec = useLaunchSpec(info, workbench)
  const canStartSession = useCanStartSession(info, workbench)

  return useMutation({
    mutationKey: ["launchSession"],
    mutationFn: createDelayedFunction(async () => {
      if (!workbench) {
        throw new Error("A workbench is required")
      }

      if (!model) {
        throw new Error("Model data is not available")
      }

      if (!canStartSession) {
        throw new Error("Cannot start session with the current configuration")
      }

      // clean the limits of all optinal values
      spec.resource_limits = spec.resource_limits.map((limit) => {
        const result: ZodResourceLimit = {
          type: limit.type
        }
        if (!isResourceLimitDisabled(limit)) {
          result.value = limit.value
        }
        return result
      })

      if (session?.id) {
        await apiClient.updateSessionLaunchParams(spec, session.id)
      }

      const projectId =
        project?.ids.get(workbench === RStudio ? RStudio : "Extension") ?? project?.id ?? model.empty_project_id

      const workingDir = project?.path ?? "~"
      const username = model.username

      const newSession = session
        ? {
            project_id: projectId,
            name: spec.name,
            ...session,
            when: Date.now()
          }
        : await apiClient.newSessionUrl({
            launch_parameters: spec,
            workbench: workbench,
            project_id: projectId,
            working_directory: workingDir
          })

      if (!newSession.when) {
        newSession.when = Date.now()
      }

      // Launch the session
      await apiClient.launchSession(spec, newSession.url, username)

      return newSession
    }),
    onSettled: () => {
      // Invalidating the query will cancel any ongoing polling and refetch the data
      queryClient.invalidateQueries({ queryKey: ["model"] })
    }
  })
}

export const useDownloadAuditedJobDetails = (id: string) => {
  const apiClient = useApiClient()
  return useMutation({
    mutationKey: ["downloadAuditedJobDetails", id],
    mutationFn: async () => {
      const blob = await apiClient.downloadAuditedJobDetails(id)
      const url = window.URL.createObjectURL(blob)

      // Create a temporary link element to trigger the download
      const a = document.createElement("a")
      a.style.display = "none" // Make it invisible
      a.href = url
      a.download = `audited_job_details_${id}.zip`
      a.click()

      // Clean up the URL object after the download

      setTimeout(() => {
        window.URL.revokeObjectURL(url)
      }, 100)
      return blob
    },
    retry: 2
  })
}

// -------- Code OSS Database Management --------
export const useClearCodeOssDb = (type: typeof VSCode | typeof Positron) => {
  return useMutation({
    mutationKey: ["clearCodeOssDb", type],
    mutationFn: async () => {
      return clearDatabasesWithPrefix(type === VSCode ? "vscode-web" : "positron-web")
    }
  })
}

export const useClearCodeOssDbs = () => {
  const { data: model } = useModel()
  const { mutateAsync: clearVscodeDb } = useClearCodeOssDb(VSCode)
  const { mutateAsync: clearPositronDb } = useClearCodeOssDb(Positron)

  return async () => {
    if (!model || model.clear_vscode_db_on_logout !== false) {
      await clearVscodeDb()
    }
    if (!model || model.clear_positron_db_on_logout !== false) {
      await clearPositronDb()
    }
  }
}

// -------- Project Management --------
export const useRemoveProject = (projectId: string) => {
  const apiClient = useApiClient()
  return useMutation({
    mutationKey: ["closeProject", projectId],
    mutationFn: createDelayedFunction(() => {
      return apiClient.removeProject(projectId)
    })
  })
}
