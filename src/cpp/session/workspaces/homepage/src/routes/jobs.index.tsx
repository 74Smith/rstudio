import { createFileRoute, Link } from "@tanstack/react-router"

export const Route = createFileRoute("/jobs/")({
  component: RouteComponent
})

function RouteComponent() {
  return (
    <div>
      <p>Hello "/jobs"!</p>
      <p>
        <Link
          to="/jobs/$jobId"
          params={{ jobId: "example" }}
          search={"ff"}
          mask={{ to: "/", search: { jobId: "example" } }}
          className="cursor-pointer underline"
        >
          Link to /jobs/example
        </Link>
      </p>
    </div>
  )
}
