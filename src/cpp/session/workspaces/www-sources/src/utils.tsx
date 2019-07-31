export function getTruncatedString(str:string):string {
  const max = 24;
  if (str.length <= max) {
    return str;
  }

  let truncName = str.substring(0, Math.min(str.length, max));
  truncName = truncName + "...";
  return truncName;
}
