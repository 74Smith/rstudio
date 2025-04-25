import { cn } from "@/lib/utils"
import { env } from "@/env"

const links = [
  { title: "Dashboard", target: "_self", href: `admin/dashboard` },
  { title: "Sessions", target: "_self", href: `admin/sessions` },
  { title: "Users", target: "_self", href: `admin/users` },
  { title: "Stats", target: "_self", href: `admin/stats` },
  { title: "Logs", target: "_self", href: `admin/logs` },
  { title: "Server", target: "_self", href: `admin/server` },
  { title: "Config", target: "_self", href: `config/editor` }
]

export function TopNav({
  active,
  base = import.meta.env.BASE_URL,
  className,
  ...props
}: { active: string; base: string } & React.HTMLProps<HTMLDivElement>) {
  return (
    <div {...props} className={cn("mb-3 flex justify-start p-1", className)}>
      {links.map((link) => (
        <a
          key={link.href}
          className={cn(
            "border-b-input border-b-2 px-6 py-1",
            active === link.title && "border-b-primary pointer-events-none font-bold"
          )}
          href={`${base.endsWith("/") ? base : `${base}/`}${link.href}`}
          target={link.target}
        >
          {link.title}
        </a>
      ))}
    </div>
  )
}
