// Used to store a deferred result in a Map or other data structure
export class Deferred<T, E = unknown> implements PromiseLike<T> {
  fulfilled = false
  current?: T
  private promise!: Promise<T>
  private _resolve: (value: T | PromiseLike<T>) => void = () => null
  private _reject: (reason?: E) => void = () => null

  constructor() {
    this.init();
  }

  then<TResult1 = T, TResult2 = never>(
    onfulfilled?: ((value: T) => TResult1 | PromiseLike<TResult1>) | null | undefined,
    onrejected?: ((reason: E) => TResult2 | PromiseLike<TResult2>) | null | undefined
  ): PromiseLike<TResult1 | TResult2> {
    return this.promise.then(onfulfilled).catch(onrejected);
  }

  init() {
    this.fulfilled = false;
    this.promise = new Promise<T>((resolve, reject) => {
      this._resolve = resolve;
      this._reject = reject;
    });
  }

  // if a value is supplied, then immediately resolve,
  // otherwise wait for "resolve"
  resolve(value: T) {
    this.fulfilled = true;
    this.current = value;
    this._resolve(value);
  }

  reject(value?: E) {
    this._reject(value);
  }
}
