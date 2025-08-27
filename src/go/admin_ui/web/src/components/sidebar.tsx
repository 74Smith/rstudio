import { ConfigSchema, SectionSchema } from "@/lib/api"
import { useIsSectionDirty } from "@/lib/store"
import { cn } from "@/lib/utils"
import { Link } from "@tanstack/react-router"

interface SidebarProps {
  schema: ConfigSchema
  searchKey?: string
}

function SidebarSection({
  parentKey = [],
  section,
  searchKey
}: {
  parentKey?: string[]
  section: SectionSchema
  searchKey?: string
}) {
  // Reconstruct key for this node.
  const key = parentKey.concat(section.key)

  const isActive = searchKey === key.join(".")
  const isDirty = useIsSectionDirty(section)

  const sections = section.sections?.filter((s) => !s.multiValued) ?? []

  return (
    <>
      <div className="relative m-1">
        <Link
          to={"/editor"}
          search={{ key: key.join(".") }}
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
            <SidebarSection section={s} key={s.key} parentKey={key} searchKey={searchKey} />
          ))}
        </div>
      )}
    </>
  )
}

/**
 * Sidebar navigation is generated programmatically given the ConfigSchema.
 */
export function Sidebar({ schema, searchKey }: SidebarProps) {
  const sections = schema.sections?.filter((s) => !s.multiValued) ?? []
  return (
    <div>
      {sections.map((section) => (
        <SidebarSection key={section.key} section={section} parentKey={[schema.key]} searchKey={searchKey} />
      ))}
    </div>
  )
}
