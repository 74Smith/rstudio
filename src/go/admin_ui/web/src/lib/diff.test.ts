import { test, describe, expect, vitest } from "vitest"
import { diffConfig, diffNode } from "./diff"
import { FieldSchema, SectionSchema } from "./api"
import { DraftField, DraftSection } from "./utils"

const fieldSchema = (): FieldSchema => ({
  name: "field",
  description: "this is a field",
  type: "string",
  default: null
})

const newField = (): DraftField => ({
  cid: "a",
  version: null,
  type: "field",
  value: null,
  key: "",
  schema: fieldSchema(),
  errors: []
})

const existingField = (): DraftField => ({
  type: "field",
  cid: "a",
  key: "field",
  version: "1",
  schema: fieldSchema(),
  value: "value",
  errors: [],
  source: {
    type: "field",
    cid: "a",
    key: "field",
    version: "1",
    schema: fieldSchema(),
    value: "value",
    errors: []
  }
})

describe("field diffs", () => {
  describe("newly-added field - no source and no key", () => {
    test("new field with null value - no diff", () => {
      const diff = diffNode(newField())
      expect(diff).toEqual([])
    })

    test("new field with a value - add", () => {
      const field: DraftField = {
        ...newField(),
        rename: "new",
        value: "new value"
      }

      const [diff, ...rest] = diffNode(field)
      expect(rest).toEqual([])
      expect(diff.action).toBe("add")
      expect(diff.path).toEqual(["new"])
    })

    test("new field with removed - no diff", () => {
      const warn = vitest.spyOn(console, "warn")

      const field: DraftField = {
        ...newField(),
        value: "new value",
        remove: true
      }

      expect(diffNode(field)).toEqual([])
      expect(warn).toHaveBeenCalled()
    })
  })

  describe("existing field", () => {
    test("existing field with no value - no diff", () => {
      const field: DraftField = {
        ...newField(),
        key: "field",
        version: "1",
        value: null
      }
      field.source = { ...field }

      const diff = diffNode(field)
      expect(diff).toEqual([])
    })

    test("existing field without change to value - no diff", () => {
      const diff = diffNode(existingField())
      expect(diff).toEqual([])
    })

    test("existing field with change to value - update", () => {
      const field: DraftField = {
        ...existingField(),
        value: "new value"
      }

      const [diff, ...rest] = diffNode(field)
      expect(rest).toEqual([])
      expect(diff.action).toBe("update")
      expect(diff.path).toEqual(["field"])
    })

    test("existing field with remove but no value change - remove", () => {
      const field: DraftField = {
        ...existingField(),
        remove: true
      }

      const [diff, ...rest] = diffNode(field)
      expect(rest).toEqual([])
      expect(diff.action).toBe("remove")
      expect(diff.path).toEqual(["field"])
    })

    test("existing field with remove and value change - remove", () => {
      const field: DraftField = {
        ...existingField(),
        remove: true,
        value: "new value"
      }

      const [diff, ...rest] = diffNode(field)
      expect(rest).toEqual([])
      expect(diff.action).toBe("remove")
      expect(diff.path).toEqual(["field"])
    })

    test("existing field with remove and rename - remove", () => {
      const field: DraftField = {
        ...existingField(),
        remove: true,
        rename: "renamed",
        value: "new value"
      }
      field.source = { ...field, value: "old value" }

      const [diff, ...rest] = diffNode(field)
      expect(rest).toEqual([])
      expect(diff.action).toBe("remove")
      expect(diff.path).toEqual(["renamed"])
    })

    test("existing field with no value change and rename - rename", () => {
      const field: DraftField = {
        ...existingField(),
        rename: "renamed"
      }

      const [diff, ...rest] = diffNode(field)
      expect(rest).toEqual([])
      expect(diff.action).toBe("rename")
      expect(diff.path).toEqual(["renamed"])
    })

    test("existing field with value change and rename - rename, update", () => {
      const field: DraftField = {
        ...existingField(),
        value: "new value",
        rename: "renamed"
      }

      const [diffRename, diffUpdate, ...rest] = diffNode(field)
      expect(rest).toEqual([])
      expect(diffRename.action).toBe("rename")
      expect(diffRename.path).toEqual(["renamed"])

      expect(diffUpdate.action).toBe("update")
      expect(diffUpdate.path).toEqual(["renamed"])
    })
  })
})

const sectionSchema = (key = "section"): SectionSchema => ({
  key,
  name: "Section",
  description: "this is a section",
  fields: [],
  sections: []
})

const newSection = (): DraftSection => ({
  cid: "a",
  version: null,
  type: "section",
  key: "",
  fields: [],
  sections: [],
  schema: sectionSchema(),
  errors: []
})

const existingSection = (key = "section"): DraftSection => ({
  type: "section",
  cid: "b",
  key,
  version: "1",
  schema: sectionSchema(key),
  fields: [],
  sections: [],
  errors: [],
  source: {
    type: "section",
    cid: "b",
    key,
    version: "1",
    schema: sectionSchema(key),
    fields: [],
    sections: [],
    errors: []
  }
})

describe("section diffs", () => {
  describe("newly-added section", () => {
    test("no key - add", () => {
      const [diff, ...rest] = diffNode(newSection())
      expect(rest).toEqual([])
      expect(diff.action).toBe("add")
      expect(diff.path).toEqual([""])
    })

    test("rename - add", () => {
      const section: DraftSection = {
        ...newSection(),
        rename: "new"
      }
      const [diff, ...rest] = diffNode(section)
      expect(rest).toEqual([])
      expect(diff.action).toBe("add")
      expect(diff.path).toEqual(["new"])
    })
  })

  describe("existing section", () => {
    test("no rename, no remove - no diff", () => {
      expect(diffNode(existingSection())).toEqual([])
    })

    test("rename - rename", () => {
      const section: DraftSection = {
        ...existingSection(),
        rename: "new"
      }
      const [diff, ...rest] = diffNode(section)
      expect(rest).toEqual([])
      expect(diff.action).toBe("rename")
      expect(diff.path).toEqual(["new"])
    })

    test("remove - remove", () => {
      const section: DraftSection = {
        ...existingSection(),
        remove: true
      }
      const [diff, ...rest] = diffNode(section)
      expect(rest).toEqual([])
      expect(diff.action).toBe("remove")
      expect(diff.path).toEqual(["section"])
    })

    test(`remove and rename - remove, but key is "rename"`, () => {
      const section: DraftSection = {
        ...existingSection(),
        remove: true,
        rename: "renamed"
      }
      const [diff, ...rest] = diffNode(section)
      expect(rest).toEqual([])
      expect(diff.action).toBe("remove")
      expect(diff.path).toEqual(["renamed"])
    })
  })
})

describe("config diffs", () => {
  test("diffs generated for config with nested changes", () => {
    const config: DraftSection = {
      ...existingSection(),
      sections: [
        {
          ...newSection(),
          rename: "child section",
          fields: [{ ...newField(), key: "field", value: "new value" }]
        }
      ]
    }

    const [addedSection, addedField, ...rest] = diffConfig(config)

    expect(rest).toEqual([])

    expect(addedSection.action).toBe("add")
    expect(addedSection.path).toEqual(["section", "child section"])

    expect(addedField.action).toBe("add")
    expect(addedField.path).toEqual(["section", "child section", "field"])
  })

  test("diff includes stub for (multi-valued) sections with nested changes", () => {
    const childSection: DraftSection = {
      ...existingSection("child section"),
      fields: [{ ...newField(), key: "field", value: "new value" }]
    }

    childSection.schema.multiValued = true
    childSection.source = { ...childSection }

    const config: DraftSection = {
      ...existingSection(),
      sections: [childSection]
    }

    const [addedSection, addedField, ...rest] = diffConfig(config)

    expect(rest).toEqual([])

    expect(addedSection.action).toBe("update")
    expect(addedSection.path).toEqual(["section", "child section"])

    expect(addedField.action).toBe("add")
    expect(addedField.path).toEqual(["section", "child section", "field"])
  })
})
