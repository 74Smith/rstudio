export function LockCircleFill(props: React.SVGProps<SVGSVGElement>) {
  return (
    <svg
      version="1.1"
      style={{
        fillRule: "evenodd",
        clipRule: "evenodd",
        strokeLinejoin: "round",
        strokeMiterlimit: "2"
      }}
      viewBox="0 0 16 16"
      {...props}
    >
      <path
        id="lock-circle-fill"
        d="M8,16C3.611,16 0,12.389 0,8C-0,3.611 3.611,0 8,0C12.389,0 16,3.611 16,8C16,12.389 12.389,16 8,16ZM10.816,6.002L10.816,4.316C10.816,2.771 9.545,1.5 8,1.5C6.455,1.5 5.184,2.771 5.184,4.316L5.184,6.002C4.224,6 3.5,6.778 3.5,7.71L3.5,11.802C3.5,12.734 4.266,13.5 5.198,13.5L10.802,13.5C11.734,13.5 12.5,12.734 12.5,11.802L12.5,7.71C12.5,6.778 11.782,6 10.816,6.002ZM8,3C8.717,3 9.308,3.59 9.308,4.308L9.308,6C9.308,6 6.692,6 6.692,6L6.692,4.308C6.692,3.59 7.283,3 8,3Z"
      />
    </svg>
  )
}
