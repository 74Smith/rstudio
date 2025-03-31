import { expect, test } from "vitest"
import { FieldSchema, Section, SectionSchema } from "./api"
import { filterDefined, findDraftField, findDraftSection, isDraftField, mapSection } from "./utils"
import { mergeValidate } from "./merge_validate"
import { findErrorNodes } from "./store"

test("merge validation result with draft config", () => {
  const values: Section = {
    key: "workbench",
    sections: [
      {
        key: "profiles",
        errors: [{ type: "any", level: "error", message: "existential threat detected" }],
        sections: [
          {
            key: "@posit-super-user",
            fields: [
              {
                key: "cpus",
                value: 50,
                version: "baz",
                errors: [
                  { type: "constraint", level: "warning", message: "valid value but it might be a little too large" }
                ]
              },
              { key: "mem", value: 1024, version: "buz" }
            ]
          },
          {
            key: "*",
            fields: [
              {
                key: "cpus",
                value: 50,
                version: "baz",
                errors: []
              },
              { key: "mem", value: 1024, version: "buz" }
            ]
          }
        ]
      }
    ]
  }

  const cpusSchema: FieldSchema = { name: "cpus", description: "Number of cpus", type: "float", default: 0 }
  const memSchema: FieldSchema = { name: "mem", description: "Number of mem", type: "float", default: 0 }
  const profileSchema: SectionSchema = {
    multiValued: true,
    name: "Profile Schema",
    key: "",
    fields: [cpusSchema, memSchema]
  }
  const profilesSchema: SectionSchema = {
    key: "profiles",
    name: "Profiles Section",
    sections: [profileSchema]
  }
  const rootSchema: SectionSchema = {
    key: "workbench",
    name: "Workbench Configuration",
    sections: [profilesSchema]
  }

  const removeErrs = (node: Section): Section => {
    const newSection = { ...node }
    delete newSection.errors
    newSection.sections = (node.sections ?? []).map(removeErrs)
    newSection.fields = (node.fields ?? []).map((field) => {
      const newField = { ...field }
      delete newField.errors
      return newField
    })
    return newSection
  }

  const draft = mapSection(removeErrs(values), rootSchema)

  const willHaveErrors = [
    findDraftSection(draft, ["workbench", "profiles"]),
    findDraftField(draft, ["workbench", "profiles", "@posit-super-user", "cpus"])
  ].filter(filterDefined)

  const willNotHaveErrors = [
    findDraftField(draft, ["workbench", "profiles", "@posit-super-user", "mem"]),
    findDraftSection(draft, ["workbench", "profiles", "*"]),
    findDraftField(draft, ["workbench", "profiles", "*", "mem"])
  ].filter(filterDefined)

  const previousCids = willNotHaveErrors.map((node) => node.cid)

  const merged = mergeValidate(values, draft)

  const allErrors = findErrorNodes(merged)
  expect(allErrors.length).toBe(willHaveErrors.length)
  for (const [index, node] of willHaveErrors.entries()) {
    const errorNode = allErrors[index]
    expect(errorNode.cid).toBe(node.cid)
    expect(errorNode.key).toBe(node.key)
    expect(errorNode.rename).toBe(node.rename)
    expect(errorNode.remove).toBe(node.remove)
    expect(errorNode.dirty).toBe(node.dirty)
    if (isDraftField(errorNode) && isDraftField(node)) {
      expect(errorNode.value).toBe(node.value)
    }
  }

  expect(willNotHaveErrors.length).toBe(3)
  for (const [index, node] of willNotHaveErrors.entries()) {
    expect(node.errors).toBeUndefined()
    expect(node.cid).toBe(previousCids[index])
    expect(allErrors.find((err) => err.cid === node.cid)).toBeUndefined()
  }
})
