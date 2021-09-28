export function getTruncatedString(str:string):string {
   const max = 28;
   if (str.length <= max) {
      return str;
   }

   let truncName = str.substring(str.length - max, str.length);
   truncName = "..." + truncName;
   return truncName;
}
