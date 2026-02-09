import { Link } from "@tanstack/react-router"
import { ChevronDownIcon, SettingsIcon, UserIcon } from "lucide-react"
import { useState } from "react"
import { PositIcon } from "../icons/posit_icon"
import { PositTitle } from "../icons/posit_title"
import { DropdownMenuItemSignOut } from "@/components/settings/sign_out_button"
import { Button } from "@/components/ui/button"
import {
  DropdownMenu,
  DropdownMenuContent,
  DropdownMenuGroup,
  DropdownMenuItem,
  DropdownMenuTrigger
} from "@/components/ui/dropdown_menu"
import { useModel } from "@/lib/api/queries"
import { cn } from "@/lib/utils"
import { getUsername } from "@/lib/utils/model"

const Controls = ({ username }: { username: string }) => {
  const [open, setOpen] = useState(false)

  return (
    <DropdownMenu open={open} onOpenChange={setOpen}>
      <DropdownMenuTrigger asChild>
        <Button className="max-w-full justify-self-end" variant={"outline"} id="current-user">
          <UserIcon />
          <p className="truncate">{username}</p>
          <ChevronDownIcon className={cn("size-3 transition-transform", open && "rotate-180")} />
        </Button>
      </DropdownMenuTrigger>
      <DropdownMenuContent className="w-56" align="start">
        <DropdownMenuGroup>
          <DropdownMenuItem asChild>
            <Link to="/settings" className="flex w-full cursor-pointer items-center gap-2 [&.active]:font-semibold">
              <SettingsIcon className="size-4" /> Settings
            </Link>
          </DropdownMenuItem>
          <DropdownMenuItemSignOut />
        </DropdownMenuGroup>
      </DropdownMenuContent>
    </DropdownMenu>
  )
}

const Navigation = ({
  links
}: {
  links: { name: string; path: string }[]
  active?: string
  onNavigate?: (link: string) => void
}) => {
  return (
    <div className="flex">
      {links.map((link) => (
        <Link
          key={link.name}
          to={link.path}
          className={cn("cursor-pointer border-b-2 pr-2 pl-2", "[&.active]:border-b-gray-500 [&.active]:font-medium")}
        >
          {link.name}
        </Link>
      ))}
    </div>
  )
}

export const Header = () => {
  const { data: model } = useModel()
  const links = [
    {
      name: "Projects",
      path: "/projects"
    },
    {
      name: "Jobs",
      path: "/jobs"
    }
  ]
  return (
    <div className="grid grid-cols-3 items-center justify-items-center overflow-hidden px-8 py-4">
      <Link
        to="/projects"
        className="flex justify-self-start"
        title="Workbench projects"
        aria-label="Workbench projects"
      >
        <PositIcon className="size-8" />
        <PositTitle className="h-8 max-w-[30vw] fill-current opacity-0 transition-opacity sm:opacity-100" />
      </Link>
      <Navigation links={links} />
      <Controls username={getUsername(model)} />
    </div>
  )
}
