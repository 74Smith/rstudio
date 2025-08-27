import { Toaster as Sonner, ToasterProps } from "sonner"
import { useTheme } from "@/components/theme_context"

const Toaster = ({ ...props }: ToasterProps) => {
  const { theme = "system" } = useTheme()

  return (
    <Sonner
      theme={theme as ToasterProps["theme"]}
      className="toaster group"
      toastOptions={{
        classNames: {
          description: "!whitespace-pre-line"
        }
      }}
      style={
        {
          "--normal-bg": "var(--popover)",
          "--normal-text": "var(--popover-foreground)",
          "--normal-border": "var(--border)",
          "--success-border": "var(--success)",
          "--error-border": "var(--error)"
        } as React.CSSProperties
      }
      {...props}
    />
  )
}

export { Toaster }
