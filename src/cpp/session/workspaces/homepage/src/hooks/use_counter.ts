import { useEffect, useState } from "react"

/**
 * Hook that provides a counter that increments at a specified interval.
 *
 * @example
 * // Basic usage
 * const counter = useCounter(); // Starts at 0, increments by 1 every 1000ms
 */
export const useCounter = (initial = 0, interval = 1000, increment = 1) => {
  const [count, setCount] = useState(initial)

  useEffect(() => {
    const timeout = setInterval(() => {
      setCount((prevCount) => prevCount + increment)
    }, interval)

    return () => clearInterval(timeout)
  }, [])

  return count
}
