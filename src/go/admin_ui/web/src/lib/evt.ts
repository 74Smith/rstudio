export type Evts<T> = {
  /* eslint-disable */
  [Key in keyof T]: (...args: any[]) => void | PromiseLike<void>
}

export class Evt<T extends Evts<T>> {
  listeners = new Map<string, T[keyof T][]>()

  on<Key extends string & keyof T>(name: Key, listener: T[Key]): () => void {
    let listeners = this.listeners.get(name)
    if (!listeners) {
      listeners = []
      this.listeners.set(name, listeners)
    }
    // re-adding the same listener does not repeat it.
    // if found, remove at that position and push it to the back
    const existingListenerIndex = listeners.indexOf(listener)
    if (existingListenerIndex !== -1) {
      listeners.splice(existingListenerIndex, 1)
    }
    listeners.push(listener)

    return () => {
      this.off(name, listener)
    }
  }

  once<Key extends string & keyof T>(name: Key, listener: T[Key]): () => void {
    const handler = ((...args: Parameters<T[Key]>) => {
      off()
      listener(...args)
    }) as T[Key]
    const off = this.on(name, handler)
    return off
  }

  off<Key extends string & keyof T>(name: Key, listener: T[Key]) {
    const listeners = this.listeners.get(name)
    if (!listeners) {
      return
    }

    const existingListenerIndex = listeners.indexOf(listener)
    if (existingListenerIndex !== -1) {
      listeners.splice(existingListenerIndex, 1)
    }
  }

  purge<Key extends string & keyof T>(name: Key) {
    this.listeners.delete(name)
  }

  fire<Key extends string & keyof T>(name: Key, ...args: Parameters<T[Key]>) {
    const listeners = [...(this.listeners.get(name) || [])]
    if (!listeners.length) {
      return
    }

    for (const listener of listeners) {
      listener(...args)
    }
  }

  waitFor<Key extends string & keyof T>(name: Key): Promise<Parameters<T[Key]>> {
    return new Promise((resolve) => {
      const handler = ((...args: Parameters<T[Key]>) => {
        off()
        resolve(args)
      }) as T[Key]
      const off = this.on(name, handler)
    })
  }
}
