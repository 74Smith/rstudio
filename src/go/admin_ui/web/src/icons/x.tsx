import { Icon, IconProps } from "@/components/ui/icon"

export function X(props: IconProps) {
  return (
    <Icon {...props}>
      <path
        vectorEffect="non-scaling-stroke"
        strokeLinecap="round"
        d="M8.916,8.926L23.084,23.074M23.084,8.923L8.916,23.077"
      />
    </Icon>
  )
}
