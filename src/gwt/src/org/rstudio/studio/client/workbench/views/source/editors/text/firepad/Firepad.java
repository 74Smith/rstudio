/*
 * Firepad.java
 *
 * Copyright (C) 2009-15 by RStudio, Inc.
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
package org.rstudio.studio.client.workbench.views.source.editors.text.firepad;

import org.rstudio.studio.client.workbench.views.source.editors.text.AceEditor;

import com.google.gwt.user.client.Command;

public class Firepad
{
   public Firepad(AceEditor host, FilebaseNative filebase, String userColor, 
         Command onReady)
   {
      onReady_ = onReady;
      filebaseNative_ = filebase;
      firepadNative_ = FirepadNative.create(this, filebase, 
            host.getWidget().getEditor(), userColor);
   }
   
   public FilebaseNative getFilebase()
   {
      return filebaseNative_;
   }
   
   public FirepadNative getFirepad()
   {
      return firepadNative_;
   }

   public void onReady()
   {
      if (onReady_ != null)
      {
         onReady_.execute();
      }
   }
   
   public void dispose()
   {
      if (firepadNative_ != null)
      {
         firepadNative_.dispose();
         firepadNative_ = null;
      }
      if (filebaseNative_ != null)
      {
         filebaseNative_.close();
         filebaseNative_ = null;
      }
   }
   
   private FirepadNative firepadNative_;
   private FilebaseNative filebaseNative_;
   private Command onReady_;
}
