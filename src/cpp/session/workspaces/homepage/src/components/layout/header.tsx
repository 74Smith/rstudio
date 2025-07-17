import { Link } from "@tanstack/react-router"
import { ChevronDownIcon, SettingsIcon } from "lucide-react"
import { useState, type SVGProps } from "react"
import { DropdownMenuItemSignOut } from "@/components/settings/sign_out_button"
import { Button } from "@/components/ui/button"
import {
  DropdownMenu,
  DropdownMenuContent,
  DropdownMenuGroup,
  DropdownMenuItem,
  DropdownMenuTrigger
} from "@/components/ui/dropdown_menu"
import { getUsername } from "@/lib/utils/model"
import { cn } from "@/lib/utils"
import { useModel } from "@/lib/api/queries"

const PositIcon = (props: SVGProps<SVGSVGElement>) => {
  return (
    <svg
      xmlns="http://www.w3.org/2000/svg"
      xmlSpace="preserve"
      height={184}
      width={182.5}
      x={0}
      y={0}
      viewBox="0 0 184 182.5"
      {...props}
    >
      <style>{".st0{fill:#ee6331}.st1{fill:#447099}"}</style>
      <g id="posit-logo">
        <path
          id="fullLogo-8"
          d="m38 73.1 8.2-3.6 36.7-16.2 8-3.6 88.8-39.2v47.3l-35.9 15.3-8.1-3.6 37.5-16v-33L98.9 53.3l-8 3.5L54.3 73l-8.1 3.6L20.3 88v8.5l25.5 11.3 8.1 3.6L91.5 128l8 3.5 73.7 32.6v-33.4l-37.1-15.8 8.1-3.6 35.5 15.1V174l-88.2-38.9-7.9-3.5-37.8-16.7-8.2-3.6-23.8-10.6V83.8z"
          className="st0"
        />
        <path d="m99.2 92.1 36.4-15.5-8.1-3.6-44.9 19.1 45.3 19.3 8.1-3.6z" className="st0" />
        <path id="fullLogo-9" d="m45.8 107.8 8.1 3.6 37-15.8-8.2-3.5z" className="st1" />
        <path id="fullLogo-10" d="m54.3 73-8.1 3.6 36.5 15.5 8.2-3.5z" className="st1" />
        <path
          id="fullLogo-11"
          d="m143.8 73.1-8.1-3.6-36.8-16.2-8-3.6L2.1 10.5v47.3L38 73.1l8.2-3.6-37.6-16v-33l74.3 32.8 8 3.5L127.5 73l8.1 3.6 26 11.4v8.5l-25.5 11.3-8.2 3.6L90.4 128l-8 3.5-73.8 32.6v-33.4l37.2-15.8-8.2-3.6-35.5 15.1V174l88.2-38.9 8-3.5 37.8-16.7 8.1-3.6 23.8-10.6V83.8z"
          className="st1"
        />
      </g>
    </svg>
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

const Controls = ({ username }: { username: string }) => {
  const [open, setOpen] = useState(false)
  return (
    <DropdownMenu open={open} onOpenChange={setOpen}>
      <DropdownMenuTrigger asChild>
        <Button variant={"outline"} id="current-user" onClick={() => setOpen(!open)}>
          {username}
          <ChevronDownIcon className={cn("size-3 transition-transform", open && "rotate-180")} />
        </Button>
      </DropdownMenuTrigger>
      <DropdownMenuContent className="w-56" align="start">
        <DropdownMenuGroup>
          <DropdownMenuItem>
            <Link
              to="/settings"
              className="flex w-full cursor-pointer items-center gap-2 [&.active]:font-semibold"
              onClick={() => setOpen(false)}
            >
              <SettingsIcon className="size-4" /> Settings
            </Link>
          </DropdownMenuItem>
          <DropdownMenuItem>
            <DropdownMenuItemSignOut />
          </DropdownMenuItem>
        </DropdownMenuGroup>
      </DropdownMenuContent>
    </DropdownMenu>
  )
}

export const Header = () => {
  const { data: model } = useModel()
  const links = [
    {
      name: "Projects",
      path: "/"
    },
    {
      name: "Jobs",
      path: "/jobs"
    }
  ]
  return (
    <div className="flex items-center justify-between px-8 py-4">
      <Link to="/" className="cursor-pointer">
        <PositIcon
          className="size-8"
          onClick={() => {
            console.log("Logo clicked")
          }}
        />
      </Link>
      <Navigation links={links} />
      <Controls username={getUsername(model)} />
    </div>
  )
}
