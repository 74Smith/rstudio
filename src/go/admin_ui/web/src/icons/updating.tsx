import { Icon, IconProps } from "@/components/ui/icon"
import { cn } from "@/lib/utils"

export function Updating(props: IconProps) {
  return (
    <Icon {...props} w={72} className={cn("w-[72px]", props.className)}>
      <path strokeLinecap="round" vectorEffect={"non-scaling-stroke"} id="arrow" d="M7.477,16L65,16M58,9L65,16L58,23" />
    </Icon>
  )
}
