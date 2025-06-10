import { AWS } from "./aws"
import { useEffect, useState } from "react"

import logoUrl from "@/components/icons/aws_logo.svg?no-inline"
import { SelectContent, SelectGroup, SelectItem } from "@/components/ui/select"

export interface AwsControlProps {
  aws: AWS
  select?: boolean
  icon?: boolean
}

export function AwsControl({ aws, select }: AwsControlProps) {
  const [roles, setRoles] = useState([...aws.credentials])

  useEffect(() => {
    const onCredentials = (roles: string[]) => {
      setRoles([...roles])
    }

    aws.on("credentials", onCredentials)

    return () => {
      aws.off("credentials", onCredentials)
    }
  }, [aws])

  if (select) {
    return (
      <SelectContent position="popper" side="bottom" align="end">
        <SelectGroup>
          {roles.map((role) => (
            <SelectItem key={role} value={role}>
              {role}
            </SelectItem>
          ))}
        </SelectGroup>
      </SelectContent>
    )
  }

  return null
}

export const AwsLogo = ({ grey }: { grey?: boolean }) => (
  <svg style={{ filter: grey ? "saturate(0)" : undefined }} className="size-6" viewBox="0 0 304 182" aria-hidden="true">
    <use href={`${logoUrl}#text`} style={{ fill: "var(--foreground)" }} />
    <use href={`${logoUrl}#smile`} style={{ fill: "#FF9900" }} />
  </svg>
)
