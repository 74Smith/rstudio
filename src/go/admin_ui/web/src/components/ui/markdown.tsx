import * as ReactMarkdown from "react-markdown"

function LinkRenderer({ href, children }: React.HTMLProps<HTMLAnchorElement>) {
  return (
    <a href={href} target="_blank" rel="noreferrer">
      {children}
    </a>
  )
}

export function Markdown({ children, ...props }: { children: string | null | undefined }) {
  return (
    <ReactMarkdown.default components={{ a: LinkRenderer }} {...props}>
      {children}
    </ReactMarkdown.default>
  )
}
