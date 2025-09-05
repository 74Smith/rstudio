import { LoaderIcon } from "./icons/loader_icon"

export function StateLoading() {
  return (
    <div data-testid="loading" className="flex min-h-64 items-center justify-center">
      <LoaderIcon />
    </div>
  )
}
