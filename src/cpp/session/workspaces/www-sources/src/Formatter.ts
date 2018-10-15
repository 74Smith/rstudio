/*
 * format.ts
 *
 * Copyright (C) 2018 by RStudio, Inc.
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

export default class Formatter {
   private readonly ctx: CanvasRenderingContext2D;

   constructor() {
      const canvas: HTMLCanvasElement = document.createElement("canvas");
      const ctx = canvas.getContext("2d");;
      if (ctx !== null) {
         this.ctx = ctx;
      }
   }

   // formats a path rendered in a font so that its width doesn't exceed the given
   // upper bound. 
   public formatPath(path: string, font: string, width: number): string {
      // non-strings are formatted as empty strings
      if (typeof(path) !== "string") {
         return "";
      }

      // easy shortcut: if the path is a tilde, use (Home) to align with RStudio proper
      if (path === "~") {
         return "(Home)";
      }

      // set the font to use while testing paths
      this.ctx.font = font;
    
      // measure initial size and split path into pieces (consider: we could make
      // this smarter, but slower, by measuring each piece and biasing the removal
      // of longer path segments first)
      let measuredWidth = this.ctx.measureText(path).width;
      const parts = path.split("/");
    
      // remove pieces until the path is small enough
      let ellipsis = 0;
      while (measuredWidth > width) {
         // position to insert ellipsis
         if (parts.length > 4) {
           // if there are more than four segments, remove from the middle (leaving
           // leading segments and ending segments alone)
           ellipsis = 2;
         } else if (parts.length > 2) {
           // if there are two or three segments, remove second-to-outer segments
           ellipsis = 1;
         } else if (parts.length === 2) {
           // if there are only two segments, leave the last
           ellipsis = 0;
         } else {
           // don't remove the last segment
           break;
         }
    
         // replace the segment with a Unicode ellipsis and create the new path
         parts.splice(ellipsis, 1, "\u2026");
         path = parts.join("/");
    
         // remove the ellipsis itself for next iteration
         parts.splice(ellipsis, 1);
    
         // remeasure newly shortened path
         measuredWidth = this.ctx.measureText(path).width;
      }

      // if only have one segment and we're still over, just use that
      if (measuredWidth > width && parts.length === 1) {
        path = parts[0];
      }

      return path;
   }

   // formats time (in ms since epoch) to a friendly string
   public formatTime(ms: number, inSeconds: boolean): string {
      // convert fractional seconds to ms
      const now = new Date();
      const then = new Date(inSeconds ? ms * 1000 : ms);
      if (then.toLocaleDateString() === now.toLocaleDateString()) {
         return then.toLocaleTimeString();
      } else {
         return then.toLocaleDateString();
      }
   }

   // indicates whether the given time is in the current day
   public formatToday(ms: number): boolean {
      const now = new Date();
      const then = new Date(ms);
      if (then.toLocaleDateString() === now.toLocaleDateString()) {
         return true;
      } else {
         return false;
      }
   }

   public formatSize(bytes: number): string {
      const labels = [ "B", "KB", "MB", "GB", "TB", "PB" ];
      let i = 0; 
      let divisor = 1;
      for (; (bytes / divisor) > 1024 && i < labels.length; i++) {
         divisor *= 1024;
      }
      return Math.round(bytes / divisor) + " " + labels[i]; 
   }

   public formatISODate(date: string): string {
      const d = new Date(date);
      return d.toLocaleDateString() + " " + d.toLocaleTimeString();
   }

   // applies a formatting function over an array of objects
   public apply(model: IModel, key: string, inputKey: string, outputKey: string, fun: any, args: any) {
      for (const entry of model[key]) {
         if (entry[inputKey]) {
           entry[outputKey] = fun.apply(this, [entry[inputKey]].concat(args));
         }
      }
   }
}
