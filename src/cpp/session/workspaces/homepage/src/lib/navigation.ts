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

import type { Job } from "@/lib/api/types"

export function navigate(url: string, newTab = false): Window | undefined {
  if (!newTab) {
    window.location.assign(url)
  } else {
    return window.open(url, "_blank") ?? undefined
  }
}

export function handle401(response: Response | XMLHttpRequest) {
  if (response.status === 401) {
    navigate("../../../auth-sign-in")
  }
}

export function openJobDetails(job: Job) {
  let href

  if (job.tags.includes("pwb-audited-job:true")) {
    href = window.location.pathname + "?auditedJob=" + encodeURIComponent(job.id)
  } else {
    href = window.location.pathname + "?job=" + encodeURIComponent(job.id)
  }

  if (window.JOB_WINDOW_HANDLE == null || window.JOB_WINDOW_HANDLE.closed) {
    window.JOB_WINDOW_HANDLE = window.open(href, "_blank")
  } else {
    window.JOB_WINDOW_HANDLE.location.assign(href)
  }
}
