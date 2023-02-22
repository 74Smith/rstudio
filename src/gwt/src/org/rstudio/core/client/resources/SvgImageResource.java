/*
 * SvgImageResource.java
 *
 * Copyright (C) 2023 by Posit Software, PBC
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

package org.rstudio.core.client.resources;

import com.google.gwt.resources.client.DataResource;
import com.google.gwt.resources.client.ImageResource;
import com.google.gwt.safehtml.shared.SafeHtml;
import com.google.gwt.safehtml.shared.SafeHtmlBuilder;
import com.google.gwt.safehtml.shared.SafeUri;
import org.rstudio.core.client.StringUtil;

public class SvgImageResource implements ImageResource
{
   public SvgImageResource(DataResource ref)
   {
      ref_ = ref;
   }

   public SvgImageResource(DataResource ref, int width, int height)
   {
      ref_ = ref;
      width_ = width;
      height_ = height;
   }

   private DataResource getResource()
   {
      return ref_;
   }

   @Override
   public String getName()
   {
      return getResource().getName();
   }

   @Override
   public int getHeight()
   {
      return height_;
   }

   @Override
   public int getLeft()
   {
      return 0;
   }

   @Override
   public SafeUri getSafeUri()
   {
      return getResource().getSafeUri();
   }

   @Override
   public int getTop()
   {
      return 0;
   }

   @Deprecated
   @Override
   public String getURL()
   {
      return getResource().getUrl();
   }

   @Override
   public int getWidth()
   {
      return width_;
   }

   @Override
   public boolean isAnimated()
   {
      return false;
   }

   public SafeHtml getSafeHtml(String altText)
   {
      if (html_ == null)
      {
         SafeHtmlBuilder sb = new SafeHtmlBuilder();

         sb.appendHtmlConstant("<img src=\"");
         sb.appendHtmlConstant(getSafeUri().asString());
         sb.appendHtmlConstant("\" width=\"");
         sb.appendHtmlConstant(Integer.valueOf(getWidth()).toString());
         sb.appendHtmlConstant("\" height=\"");
         sb.appendHtmlConstant(Integer.valueOf(getHeight()).toString());
         if (StringUtil.isNullOrEmpty(altText))
         {
            sb.appendHtmlConstant("\" alt");
         }
         else
         {
            sb.appendHtmlConstant("\" alt=\"");
            sb.appendEscaped(altText);
            sb.appendHtmlConstant("\"");
         }
         sb.appendHtmlConstant(">");

         html_ = sb.toSafeHtml();
      }

      return html_;
   }

   public SafeHtml getSafeHtml()
   {
      return getSafeHtml(null);
   }

   private DataResource ref_;
   private int width_ = 64;
   private int height_ = 64;
   private SafeHtml html_;
}
