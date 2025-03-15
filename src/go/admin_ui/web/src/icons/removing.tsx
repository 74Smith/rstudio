import { Icon, IconProps } from "@/components/ui/icon"
import { cn } from "@/lib/utils"

export function Removing(props: IconProps) {
  return (
    <Icon {...props} w={72} className={cn("w-[72px]", props.className)}>
      <path d="M7.477,16L23,16M58,9L65,16L58,23M49,16L65,16" strokeLinecap="round" vectorEffect="non-scaling-stroke" />
      <path
        d="M38.828,13.172L33.172,18.828M38.828,18.828L33.172,13.172"
        strokeLinecap="round"
        vectorEffect="non-scaling-stroke"
      />
      <circle vectorEffect="non-scaling-stroke" strokeLinecap="round" cx="36" cy="16" r="8" />
    </Icon>
  )
}
