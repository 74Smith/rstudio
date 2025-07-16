export class HttpError extends Error {
  status = 500
  details?: unknown

  constructor(details?: unknown) {
    super("Http error")
    this.name = "HttpError"
    this.details = details
  }
}

export class NotFoundError extends HttpError {
  status = 404
  details?: unknown

  constructor(details?: unknown) {
    super("Not found")
    this.name = "NotFoundError"
    this.details = details
  }
}

export class UnauthorizedError extends HttpError {
  status = 403
  details?: unknown

  constructor(details?: unknown) {
    super("Unauthorized")
    this.name = "UnauthorizedError"
    this.details = details
  }
}

export class BadRequestError extends HttpError {
  status = 400
  details?: unknown

  constructor(details?: unknown) {
    super("Bad request")
    this.name = "BadRequestError"
    this.details = details
  }
}

export class ConflictError extends HttpError {
  status = 409
  details?: unknown

  constructor(details?: unknown) {
    super("Conflict")
    this.name = "ConflictError"
    this.details = details
  }
}
