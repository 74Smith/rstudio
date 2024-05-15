/*
 * Formatter.ts
 *
 * Copyright (C) 2022 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

import { 
  Formatted,
  Primitive,
  Indexable 
} from './Interface';

export default class Formatter {
   private readonly el: HTMLDivElement;

   constructor() {
     this.el = document.createElement('div');

     // create a new invisible div element that has no affect on the layout
     // this has to render, otherwise the range method won't work
     this.el.style.visibility = 'hidden';
     this.el.style.position = 'fixed';
   }

   // formats a path rendered in a font so that its width doesn't exceed the given
   // upper bound.
   public formatPath(font: string, width: number): (path: string) => string {
     // non-strings are formatted as empty strings
     return path => {
       // easy shortcut: if the path is a tilde, use (Home) to align with RStudio Pro proper
       if (path === '~') {
         return '(Home)';
       }

       // set the font to use while testing paths
       this.el.style.font = font;

       // measure initial size and split path into pieces (consider: we could make
       // this smarter, but slower, by measuring each piece and biasing the removal
       // of longer path segments first)
       let measuredWidth = width;
       try {
         const range = new Range();
         this.el.innerText = path;
         range.selectNodeContents(this.el);
         measuredWidth = range.getBoundingClientRect().width;
         range.detach();
       } catch (err) {
         // do nothing -- this will fail in jest tests, because jest doesn't
         // actually provide any layout functionality like this
       }
       const parts = path.split('/');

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
         parts.splice(ellipsis, 1, '\u2026');
         path = parts.join('/');

         // remove the ellipsis itself for next iteration
         parts.splice(ellipsis, 1);

         // remeasure newly shortened path
         this.el.innerText = path;
       }

       // if only have one segment and we're still over, just use that
       if (measuredWidth > width && parts.length === 1) {
         path = parts[0];
       }

       return path;
     };
   }

   // formats time (in ms since epoch) to a friendly string
   public formatTime(inSeconds = false, locale?: string): (ms: number | string) => string {
     // convert fractional seconds to ms
     return ms => {
       // return early if the input is nothing
       if (typeof ms === 'undefined' || ms === null) {
         return '';
       } else if (typeof ms === 'string' && !ms) {
         return '';
       }

       const now = new Date();
       // attempt to convert the input to a number
       const timestamp = Number(ms);
       let then: Date;
       if (!isNaN(timestamp)) {
         // only perform this step if timestamp is a valid number
         then = new Date(inSeconds ? timestamp * 1000 : timestamp);
       } else {
         // otherwise let the date class attempt to decode the string
         // and create a valid date from it
         then = new Date(ms);
       }
       if (then.toLocaleDateString(locale) === now.toLocaleDateString(locale)) {
         // the above comparison means "on the same day as"
         return then.toLocaleTimeString(locale);
       } else {
         return then.toLocaleDateString(locale);
       }
     };
   }

   // indicates whether the given time is in the current day
   public formatToday(): (ms: number) => boolean {
     return ms => {
       const now = new Date();
       const then = new Date(ms);
       if (then.toLocaleDateString() === now.toLocaleDateString()) {
         return true;
       } else {
         return false;
       }
     };
   }

   public formatSize(): (bytes: number) => string {
     return bytes => {
       if (typeof bytes !== 'number') { return ''; }

       const labels = [ 'B', 'KB', 'MB', 'GB', 'TB', 'PB' ];
       let i = 0;
       let divisor = 1;
       for (; bytes / divisor > 1024 && i < labels.length; i++) {
         divisor *= 1024;
       }
       return Math.round(bytes / divisor) + ' ' + labels[i];
     };
   }

   public formatISODate(locale?: string): (date: string) => string {
     return date => {
       const d = new Date(date);
       return d.toLocaleDateString(locale) + ' ' + d.toLocaleTimeString(locale);
     };
   }

   public apply<
      Type extends Formatted<Type>,
      Key extends string & keyof Type,
      ValType extends Type[Key]
   >(inData: Array<Type> = [], key: Key, formatter: (value: ValType) => Primitive) {
     for (const entry of inData) {
       const value = (entry as Indexable)[key];
       if (!(entry.formatted instanceof Map)) {
         entry.formatted = new Map<Key, Primitive>();
       }
       entry.formatted.set(key, formatter(value));
     }
   }
}

export function prettifyName (p: string) {
  return p.replace(/[-_]/g, ' ').replace(/(^|\s)\S/g, (t: string) => t.toUpperCase());
}
