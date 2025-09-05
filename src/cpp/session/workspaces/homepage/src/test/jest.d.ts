declare namespace jest {
  interface Matchers<R> {
    toLinkTo(expected: string): R
  }
}
