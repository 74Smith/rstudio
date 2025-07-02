import React from "react"

export const AuditedJobIcon: React.FC<React.SVGProps<SVGSVGElement>> = (props) => {
  return (
    <svg
      xmlns="http://www.w3.org/2000/svg"
      version="1.1"
      viewBox="0 0 16 16"
      height="24"
      width="24"
      fill="currentColor"
      {...props} // Allow passing additional props like className, style, etc.
    >
      <g id="audited">
        <g id="Layer_3">
          <path d="M11,12v1c0,.6-.4,1-1,1H3c-.6,0-1-.4-1-1V3c0-.6.4-1,1-1h7c.6,0,1,.4,1,1.5v1h1v-1.5c0-1.1-.9-2-2-2H3c-1.1,0-2,.9-2,2v10c0,1.1.9,2,2,2h7c1.1,0,2-.9,2-2v-1h-1Z" />
          <rect x="3" y="3" width="6" height="1" />
          <rect x="3" y="5" width="4" height="1" />
          <rect x="3" y="7" width="3" height="1" />
          <rect x="3" y="9" width="3" height="1" />
          <rect x="3" y="11" width="5" height="1" />
        </g>
        <g id="Layer_2">
          <path d="M11,5c-1.7,0-3,1.3-3,3s1.3,3,3,3,3-1.3,3-3-1.3-3-3-3ZM11,10c-1.1,0-2-.9-2-2s.9-2,2-2,2,.9,2,2-.9,2-2,2Z" />
          <rect x="13.6" y="9.4" width="1" height="3" transform="translate(-3.6 13.2) rotate(-45)" />
        </g>
      </g>
    </svg>
  )
}
