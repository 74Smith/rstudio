import React from "react"
import ReactMarkdown from "react-markdown"

function LinkRenderer({ href, children }: React.HTMLProps<HTMLAnchorElement>) {
  return (
    <a href={href} target="_blank" rel="noreferrer">
      {children}
    </a>
  )
}

function CodeRenderer({ children, className, ...rest }: React.HTMLProps<HTMLElement>) {
  // eslint-disable-next-line @typescript-eslint/no-base-to-string
  const text = children?.toString() ?? ""
  if (text.includes("\n")) {
    return <code className={className} children={children} />
  }

  return (
    <code className="bg-input-light not-prose rounded border px-2 py-1" {...rest}>
      {text.replace(/^`(.*)`$/, "$1")}
    </code>
  )
}

export function Markdown({ children, ...props }: { children: string | null | undefined }) {
  return (
    <ReactMarkdown
      children={children}
      components={{
        a: LinkRenderer,
        code: CodeRenderer
      }}
      {...props}
    />
  )
}
