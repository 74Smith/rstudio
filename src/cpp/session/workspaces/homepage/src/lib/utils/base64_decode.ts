export function decodeBase64(base64String: string): string {
  try {
    const binaryString = atob(base64String) // Decode Base64 to binary string
    const binaryArray = Uint8Array.from(binaryString, (char) => char.charCodeAt(0))
    return new TextDecoder().decode(binaryArray) // Decode binary to text
  } catch (_err) {
    return base64String.length > 256 ? `${base64String.slice(0, 256)}...` : base64String
  }
}
