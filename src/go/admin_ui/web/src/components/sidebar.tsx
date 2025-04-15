import { ConfigSchema, SectionSchema } from "@/lib/api"
import { useDataStore, useIsSectionDirty } from "@/lib/store"
import { cn, findDraft } from "@/lib/utils"
import { Link, useLocation, useSearchParams } from "react-router"

interface SidebarProps {
  schema: ConfigSchema
}

/**
 * Returns whether the given key is active in the editor.
 */
const useIsActiveEditorKey = (key: string[]) => {
  const location = useLocation()
  const [searchParams] = useSearchParams()

  // Use this value to know this is the actively selected key.
  return location.pathname === "/editor" && searchParams.get("key") === key.join(".")
}

export const useActiveSidebar = () => {
  const { config } = useDataStore()
  const [searchParams] = useSearchParams()
  const key = searchParams.get("key")
  if (key) {
    const active = findDraft(config, key.split("."))
    return active
  }

  return undefined
}

function SidebarSection({ parentKey = [], section }: { parentKey?: string[]; section: SectionSchema }) {
  // Reconstruct key for this node.
  const key = parentKey.concat(section.key)

  const isActive = useIsActiveEditorKey(key)
  const isDirty = useIsSectionDirty(section)

  const sections = section.sections?.filter((s) => !s.multiValued) ?? []

  return (
    <>
      <div className="relative m-1">
        <Link
          to={`/editor?key=${key.join(".")}`}
          className={cn("border-b-2 border-b-transparent", isActive && "border-b-primary font-bold")}
        >
          {section.name}
        </Link>
        <div
          className={cn(
            "bg-changed absolute -left-2 bottom-[2px] top-[2px] w-[2px] opacity-0",
            isDirty && "opacity-100"
          )}
        />
      </div>
      {sections.length > 0 && (
        <div className="relative pl-4">
          {sections.map((s) => (
            <SidebarSection section={s} key={s.key} parentKey={key} />
          ))}
        </div>
      )}
    </>
  )
}

/**
 * Sidebar navigation is generated programmatically given the ConfigSchema.
 */
export function Sidebar({ schema }: SidebarProps) {
  const sections = schema.sections?.filter((s) => !s.multiValued) ?? []
  return (
    <div>
      {sections.map((section) => (
        <SidebarSection key={section.key} section={section} parentKey={[schema.key]} />
      ))}
    </div>
  )
}
