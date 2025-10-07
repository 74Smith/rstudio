import { Link, linkOptions } from "@tanstack/react-router"
import { cn } from "@/lib/utils"

export function SettingsSidebar({ className, ...props }: React.HTMLProps<HTMLDivElement>) {
  const links = linkOptions([
    {
      label: "General",
      to: "/settings"
    },
    {
      label: "Managed Credentials",
      to: "/settings/credentials"
    }
  ])

  return (
    <div {...props} className={cn("flex min-w-52 flex-col gap-1", className)}>
      {links.map((link) => (
        <Link
          key={link.label}
          to={link.to}
          activeOptions={{ exact: true }}
          className={cn(
            "flex h-9 cursor-pointer items-center rounded-sm px-3",
            "[&.active]:bg-input/50 [&.active]:font-medium",
            "hover:bg-input/30",
            "high-c:[&.active]:bg-accent high-c:[&.active]:text-accent-foreground"
          )}
        >
          {link.label}
        </Link>
      ))}
    </div>
  )
}
