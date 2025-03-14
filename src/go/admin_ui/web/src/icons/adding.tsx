import { Icon, IconProps } from "@/components/ui/icon"
import { cn } from "@/lib/utils"

export function Adding(props: IconProps) {
  return (
    <Icon {...props} w={72} className={cn("w-[72px]", props.className)}>
      <path d="M7.477,16L23,16M58,9L65,16L58,23M49,16L65,16" vectorEffect="non-scaling-stroke" strokeLinecap="round" />
      <path d="M40,16L32,16M36,20L36,12" vectorEffect="non-scaling-stroke" strokeLinecap="round" />
      <circle vectorEffect="non-scaling-stroke" cx="36" cy="16" r="8" strokeLinecap="round" />
    </Icon>
  )
}
