import { createServer } from "@mswjs/http-middleware"
import { handlers } from "./handlers"

// There is a type mismatch between mswjs and mswjs/http-middleware causing eslint errors
// https://github.com/mswjs/http-middleware/issues/48#issue-2546093188

// eslint-disable-next-line @typescript-eslint/no-unsafe-assignment
const httpServer = createServer(...handlers)

// eslint-disable-next-line @typescript-eslint/no-unsafe-call, @typescript-eslint/no-unsafe-member-access
httpServer.listen(3043)
console.log("Mock server is running at http://localhost:3043")
