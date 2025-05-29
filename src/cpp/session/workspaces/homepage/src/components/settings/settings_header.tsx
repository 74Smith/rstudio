import React from "react"

export function SettingsHeader({ children }: { children: React.ReactNode }) {
  return (
    <>
      <h2 className="mb-6 text-2xl font-bold">{children}</h2>
    </>
  )
}
