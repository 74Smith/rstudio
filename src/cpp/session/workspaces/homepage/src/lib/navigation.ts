/*
 * navigation.ts
 *
 * Copyright (C) 2025 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

import type { ZodJob } from "./api/schemas"
import { ROOT } from "@/lib/api/api_client"
import { env } from "@/env"

// perform an interface merge with the existing Window interface
declare global {
  interface Window {
    JOB_WINDOW_HANDLE: Window | null
  }
}

export function navigate(url: string, newTab = false): Window | undefined {
  const target = new URL(url, ROOT)
  if (!newTab) {
    window.location.assign(target)
  } else {
    return window.open(target, "_blank") ?? undefined
  }
}

export function handle401(response: Response | XMLHttpRequest) {
  if (response.status === 401) {
    navigate(env.PUBLIC_AUTH_SIGN_IN_PATH)
  }
}

export function openJobDetails(job: ZodJob, newTab = false) {
  let href

  if (job.tags.includes("pwb-audited-job:true")) {
    href = ROOT + "?auditedJob=" + encodeURIComponent(job.id)
  } else {
    href = ROOT + "?job=" + encodeURIComponent(job.id)
  }

  if (newTab) {
    if (window.JOB_WINDOW_HANDLE == null || window.JOB_WINDOW_HANDLE.closed) {
      window.JOB_WINDOW_HANDLE = window.open(href, "_blank")
    } else {
      window.JOB_WINDOW_HANDLE.location.assign(href)
    }
  } else {
    window.history.pushState({}, "", href)
  }
}
