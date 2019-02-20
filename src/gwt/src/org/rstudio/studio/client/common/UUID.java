/*
 * Copyright (c) 2003, 2013, Oracle and/or its affiliates. All rights reserved.
 * DO NOT ALTER OR REMOVE COPYRIGHT NOTICES OR THIS FILE HEADER.
 *
 * This code is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 only, as
 * published by the Free Software Foundation.  Oracle designates this
 * particular file as subject to the "Classpath" exception as provided
 * by Oracle in the LICENSE file that accompanied this code.
 *
 * This code is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 * version 2 for more details (a copy is included in the LICENSE file that
 * accompanied this code).
 *
 * You should have received a copy of the GNU General Public License version
 * 2 along with this work; if not, write to the Free Software Foundation,
 * Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301 USA.
 *
 * Please contact Oracle, 500 Oracle Parkway, Redwood Shores, CA 94065 USA
 * or visit www.oracle.com if you need additional information or have any
 * questions.
 */

package org.rstudio.studio.client.common;

import com.google.gwt.user.client.Random;

public final class UUID implements Comparable<UUID>
{
   private final long mostSigBits;
   private final long leastSigBits;

   public UUID(byte[] data)
   {
      long msb = 0;
      long lsb = 0;
      assert data.length == 16 : "data must be 16 bytes in length";
      for (int i=0; i<8; i++)
         msb = (msb << 8) | (data[i] & 0xff);
      for (int i=8; i<16; i++)
         lsb = (lsb << 8) | (data[i] & 0xff);
      this.mostSigBits = msb;
      this.leastSigBits = lsb;
   }

   public UUID(long mostSigBits, long leastSigBits)
   {
      this.mostSigBits = mostSigBits;
      this.leastSigBits = leastSigBits;
   }

   /**
    * Static factory to retrieve a type 4 (pseudo randomly generated) UUID.
    *
    * @return  A randomly generated {@code UUID}
    */
   public static UUID randomUUID()
   {
      byte[] randomBytes = new byte[16];

      for (int i = 0; i < 16; ++i)
      {
         int val = Random.nextInt(256);
         randomBytes[i] = (byte)val;
      }

      randomBytes[6]  &= 0x0f;  /* clear version        */
      randomBytes[6]  |= 0x40;  /* set to version 4     */
      randomBytes[8]  &= 0x3f;  /* clear variant        */
      randomBytes[8]  |= 0x80;  /* set to IETF variant  */
      return new UUID(randomBytes);
   }

   /**
    * Creates a {@code UUID} from the string standard representation as
    * described in the {@link #toString} method.
    *
    * @param  name
    *         A string that specifies a {@code UUID}
    *
    * @return  A {@code UUID} with the specified value
    *
    * @throws  IllegalArgumentException
    *          If name does not conform to the string representation as
    *          described in {@link #toString}
    *
    */
   public static UUID fromString(String name)
   {
      String[] components = name.split("-");
      if (components.length != 5)
         throw new IllegalArgumentException("Invalid UUID string: "+name);
      for (int i=0; i<5; i++)
         components[i] = "0x"+components[i];

      long mostSigBits = Long.decode(components[0]).longValue();
      mostSigBits <<= 16;
      mostSigBits |= Long.decode(components[1]).longValue();
      mostSigBits <<= 16;
      mostSigBits |= Long.decode(components[2]).longValue();

      long leastSigBits = Long.decode(components[3]).longValue();
      leastSigBits <<= 48;
      leastSigBits |= Long.decode(components[4]).longValue();

      return new UUID(mostSigBits, leastSigBits);
   }

   // Field Accessor Methods

   /**
    * Returns the least significant 64 bits of this UUID's 128 bit value.
    *
    * @return  The least significant 64 bits of this UUID's 128 bit value
    */
   public long getLeastSignificantBits()
   {
      return leastSigBits;
   }

   /**
    * Returns the most significant 64 bits of this UUID's 128 bit value.
    *
    * @return  The most significant 64 bits of this UUID's 128 bit value
    */
   public long getMostSignificantBits()
   {
      return mostSigBits;
   }

   /**
    * The version number associated with this {@code UUID}.  The version
    * number describes how this {@code UUID} was generated.
    *
    * The version number has the following meaning:
    * <ul>
    * <li>1    Time-based UUID
    * <li>2    DCE security UUID
    * <li>3    Name-based UUID
    * <li>4    Randomly generated UUID
    * </ul>
    *
    * @return  The version number of this {@code UUID}
    */
   public int version()
   {
      // Version is bits masked by 0x000000000000F000 in MS long
      return (int)((mostSigBits >> 12) & 0x0f);
   }

   /**
    * The variant number associated with this {@code UUID}.  The variant
    * number describes the layout of the {@code UUID}.
    *
    * The variant number has the following meaning:
    * <ul>
    * <li>0    Reserved for NCS backward compatibility
    * <li>2    <a href="http://www.ietf.org/rfc/rfc4122.txt">IETF&nbsp;RFC&nbsp;4122</a>
    * (Leach-Salz), used by this class
    * <li>6    Reserved, Microsoft Corporation backward compatibility
    * <li>7    Reserved for future definition
    * </ul>
    *
    * @return  The variant number of this {@code UUID}
    */
   public int variant()
   {
      // This field is composed of a varying number of bits.
      // 0    -    -    Reserved for NCS backward compatibility
      // 1    0    -    The IETF aka Leach-Salz variant (used by this class)
      // 1    1    0    Reserved, Microsoft backward compatibility
      // 1    1    1    Reserved for future definition.
      return (int) ((leastSigBits >>> (64 - (leastSigBits >>> 62)))
            & (leastSigBits >> 63));
   }

   // Object Inherited Methods

   /**
    * Returns a {@code String} object representing this {@code UUID}.
    *
    * <p> The UUID string representation is as described by this BNF:
    * <blockquote><pre>
    * {@code
    * UUID                   = <time_low> "-" <time_mid> "-"
    *                          <time_high_and_version> "-"
    *                          <variant_and_sequence> "-"
    *                          <node>
    * time_low               = 4*<hexOctet>
    * time_mid               = 2*<hexOctet>
    * time_high_and_version  = 2*<hexOctet>
    * variant_and_sequence   = 2*<hexOctet>
    * node                   = 6*<hexOctet>
    * hexOctet               = <hexDigit><hexDigit>
    * hexDigit               =
    *       "0" | "1" | "2" | "3" | "4" | "5" | "6" | "7" | "8" | "9"
    *       | "a" | "b" | "c" | "d" | "e" | "f"
    *       | "A" | "B" | "C" | "D" | "E" | "F"
    * }</pre></blockquote>
    *
    * @return  A string representation of this {@code UUID}
    */
   public String toString()
   {
      return (digits(mostSigBits >> 32, 8) + "-" +
            digits(mostSigBits >> 16, 4) + "-" +
            digits(mostSigBits, 4) + "-" +
            digits(leastSigBits >> 48, 4) + "-" +
            digits(leastSigBits, 12));
   }

   /** Returns val represented by the specified number of hex digits. */
   private static String digits(long val, int digits) {
      long hi = 1L << (digits * 4);
      return Long.toHexString(hi | (val & (hi - 1))).substring(1);
   }

   /**
    * Returns a hash code for this {@code UUID}.
    *
    * @return  A hash code value for this {@code UUID}
    */
   public int hashCode()
   {
      long hilo = mostSigBits ^ leastSigBits;
      return ((int)(hilo >> 32)) ^ (int) hilo;
   }

   /**
    * Compares this object to the specified object.  The result is {@code
    * true} if and only if the argument is not {@code null}, is a {@code UUID}
    * object, has the same variant, and contains the same value, bit for bit,
    * as this {@code UUID}.
    *
    * @param  obj
    *         The object to be compared
    *
    * @return  {@code true} if the objects are the same; {@code false}
    *          otherwise
    */
   public boolean equals(Object obj)
   {
      if ((null == obj) || (obj.getClass() != UUID.class))
         return false;
      UUID id = (UUID)obj;
      return (mostSigBits == id.mostSigBits &&
            leastSigBits == id.leastSigBits);
   }

   // Comparison Operations

   /**
    * Compares this UUID with the specified UUID.
    *
    * <p> The first of two UUIDs is greater than the second if the most
    * significant field in which the UUIDs differ is greater for the first
    * UUID.
    *
    * @param  val
    *         {@code UUID} to which this {@code UUID} is to be compared
    *
    * @return  -1, 0 or 1 as this {@code UUID} is less than, equal to, or
    *          greater than {@code val}
    *
    */
   public int compareTo(UUID val)
   {
      // The ordering is intentionally set up so that the UUIDs
      // can simply be numerically compared as two numbers
      return (this.mostSigBits < val.mostSigBits ? -1 :
            (this.mostSigBits > val.mostSigBits ? 1 :
                  (this.leastSigBits < val.leastSigBits ? -1 :
                        (this.leastSigBits > val.leastSigBits ? 1 :
                              0))));
   }
}