export function getTruncatedString(str:string):string {
  const max = 24;
  let truncName = str.substring(0, Math.min(str.length, max));
  if (str.length > truncName.length) {
    truncName = truncName + "...";
  }
  return truncName;
}
