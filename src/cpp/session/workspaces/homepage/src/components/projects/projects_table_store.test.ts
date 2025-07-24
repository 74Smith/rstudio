import { describe, test, expect } from "vitest"
import { createProjectsTableStore, defaultColumnVisibility } from "./projects_table_store"

describe("Zustand migrations", () => {
  test("migrates from version 0 to version 1", () => {
    const mockPersistedState = {
      version: 0,
      state: {
        rowSelection: { 1: true },
        sorting: [{ id: "name", desc: false }]
        // columnVisibility is missing in version 1
      }
    }

    const migrate = createProjectsTableStore().persist.getOptions().migrate

    if (!migrate) {
      throw new Error("Migration function is not defined")
    }

    const migratedState = migrate(mockPersistedState.state, mockPersistedState.version)

    expect(migratedState).toEqual({
      rowSelection: { 1: true },
      sorting: [{ id: "name", desc: false }],
      columnVisibility: {
        ...defaultColumnVisibility()
      } // Added during migration
    })
  })

  test("preserves columnVisibility on migration", () => {
    const mockPersistedState = {
      version: 0,
      state: {
        rowSelection: { 1: true },
        sorting: [{ id: "name", desc: false }],
        columnVisibility: { name: true, host: true }
      }
    }

    const migrate = createProjectsTableStore().persist.getOptions().migrate

    if (!migrate) {
      throw new Error("Migration function is not defined")
    }

    const migratedState = migrate(mockPersistedState.state, mockPersistedState.version)

    expect(migratedState).toEqual({
      rowSelection: { 1: true },
      sorting: [{ id: "name", desc: false }],
      columnVisibility: {
        ...defaultColumnVisibility(),
        name: true,
        host: true
      }
    }) // No changes
  })

  test("does not modify state if already on the latest version", () => {
    const mockPersistedState = {
      version: 1,
      state: {
        rowSelection: { 1: true },
        sorting: [{ id: "name", desc: false }],
        columnVisibility: { name: true }
      }
    }

    const migrate = createProjectsTableStore().persist.getOptions().migrate

    if (!migrate) {
      throw new Error("Migration function is not defined")
    }

    const migratedState = migrate(mockPersistedState.state, mockPersistedState.version)

    expect(migratedState).toEqual(mockPersistedState.state) // No changes
  })
})
