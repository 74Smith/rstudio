import { FieldSchemaType } from "./api"
import { DraftNode, fieldValueToString, isDraftField, isDraftSection, nodeTitle, schemaNodeIsField } from "./utils"

export interface DiffAction {
  path: string[]
  title: string[]
  action: "add" | "remove" | "update" | "rename"
  type?: FieldSchemaType
  description?: string
  exclude?: boolean
  target: DraftNode
}

export function diffNode(target: DraftNode, parent: { key: string; title: string }[] = []): DiffAction[] {
  const { source, schema } = target
  const targetName = target.rename ?? target.key
  const targetTitle = nodeTitle(target)

  const path = [...parent, { key: targetName, title: targetTitle }]

  const schemaType = schemaNodeIsField(schema) ? schema.type : undefined

  // DraftFields that have no value or version are client-side only and can be ignored
  if (isDraftField(target) && target.version === undefined && target.value === null) {
    return []
  }

  if (!source) {
    if (target.remove) {
      console.warn("Trying to remove a non-existing node")
      return []
    }
    if (isDraftField(target)) {
      return [
        {
          target,
          path: path.map((x) => x.key),
          title: path.map((x) => x.title),
          action: "add",
          type: schemaType,
          description: `Field "${targetName}" will be added and set to "${fieldValueToString(schemaType ?? "string", target.value)}"`
        }
      ]
    } else if (isDraftSection(target)) {
      const result: DiffAction[] = [
        {
          target,
          path: path.map((x) => x.key),
          title: path.map((x) => x.title),
          action: "add",
          type: schemaType,
          description: `${schema.name} "${targetName}" will be added`
        }
      ]
      return result
    }
    return []
  }

  // If the types are different, we can't compare them
  if (source.type !== target.type) {
    return []
  }

  // this applies to any config node
  if (target.remove) {
    if (isDraftField(target)) {
      return [
        {
          target,
          path: path.map((x) => x.key),
          title: path.map((x) => x.title),
          action: "remove",
          type: schemaType,
          description: `${target.key} will be cleared`
        }
      ]
    } else if (isDraftSection(target)) {
      return [
        {
          target,
          path: path.map((x) => x.key),
          title: path.map((x) => x.title),
          action: "remove",
          type: schemaType,
          description: `${schema.name} "${targetName}" and its fields will be removed`
        }
      ]
    }
    return []
  }

  const result: DiffAction[] = []

  const sourceName = source.rename ?? source.key
  if (sourceName !== targetName) {
    result.push({
      target,
      path: path.map((x) => x.key),
      title: path.map((x) => x.title),
      action: "rename",
      type: schemaType,
      description: `"${sourceName}" will be renamed to "${targetName}"`
    })
  }

  if (isDraftField(source) && isDraftField(target)) {
    if (source.value !== target.value) {
      result.push({
        target,
        path: path.map((x) => x.key),
        title: path.map((x) => x.title),
        action: "update",
        type: schemaType,
        description: `${source.key} will be updated to "${fieldValueToString(schemaType ?? "string", target.value)}"`
      })
    }
  }

  return result
}

export function diffConfig(target: DraftNode, parent: { key: string; title: string }[] = []): DiffAction[] {
  const targetName = target.rename ?? target.key
  const targetTitle = nodeTitle(target)

  const path = [...parent, { key: targetName, title: targetTitle }]

  const result = diffNode(target, parent)
  if (isDraftSection(target)) {
    const diffs: DiffAction[] = []
    for (const item of target.fields ?? []) {
      diffs.push(...diffConfig(item, path))
    }
    for (const item of target.sections ?? []) {
      diffs.push(...diffConfig(item, path))
    }
    // only stub for multiValued sections with child diffs
    // do not stub an action if diff from current section has diffs already
    if (diffs.length && !result.length && target.schema.multiValued) {
      result.push({
        path: path.map((x) => x.key),
        title: path.map((x) => x.title),
        action: "update",
        target,
        description: `Section "${targetName}" contains changes`,
        exclude: true
      })
    }
    result.push(...diffs)
  }

  return result
}
