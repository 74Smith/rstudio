import React from "react"

export const VSCodeIcon = (props: React.HTMLProps<SVGSVGElement>) => {
  const id1 = React.useId()
  const id2 = React.useId()
  const id3 = React.useId()

  return (
    <svg xmlns="http://www.w3.org/2000/svg" height="24" width="24" viewBox="0 0 64 64" {...props}>
      <defs>
        <linearGradient id={id1} x1={44.2} x2={33.5} y1={23.1} y2={44.4} gradientUnits="userSpaceOnUse">
          <stop offset={0} stopColor="#006cb1" />
          <stop offset={1} stopColor="#07b" />
        </linearGradient>
        <linearGradient id={id2} x1={21.1} x2={30.9} y1={23.7} y2={46.3} gradientUnits="userSpaceOnUse">
          <stop offset={0} stopColor="#22a4f1" />
          <stop offset={1} stopColor="#26b2f3" />
        </linearGradient>
        <filter id={id3} filterUnits="userSpaceOnUse">
          <feOffset dx={1} />
          <feGaussianBlur result="blur" stdDeviation={1} />
          <feFlood floodColor="#000" floodOpacity={0.2} />
          <feComposite in2="blur" operator="in" />
          <feComposite in="SourceGraphic" />
        </filter>
      </defs>
      <circle cx={32} cy={32} r={32} fill="#fff" data-name="Layer 4" />
      <path fill={`url(#${id1})`} d="M40.8 20.4h7.6L36.9 47.1l-.3.2-9.2-.3 13.4-26.6z" data-name="Layer 3" />
      <path
        fill={`url(#${id2})`}
        d="M14.1 20.5h10l10.7 25.2s.4 1 .9 1.4 1.2 0 1.2 0-.2.4-.6.6c-.7.4-1.6.4-1.6.4h-7.3s-.5-.2-.9-.5c-.9-.6-2-2.6-2-2.6L14 20.5Z"
        data-name="Layer 2"
        filter={`url(#${id3})`}
      />
    </svg>
  )
}
