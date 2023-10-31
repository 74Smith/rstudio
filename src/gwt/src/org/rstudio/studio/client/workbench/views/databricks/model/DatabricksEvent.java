/*
 * DatabricksEvent.java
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
package org.rstudio.studio.client.workbench.views.databricks.model;


import com.google.gwt.event.shared.EventHandler;
import com.google.gwt.event.shared.GwtEvent;

public class DatabricksEvent extends GwtEvent<DatabricksEvent.Handler>
{
   public static enum DatabricksEventType
   {
      DATABRICKS_UI_REQUEST,
      DATABRICKS_UI_REQUEST_CANCELLED,
      DATABRICKS_UI_REQUEST_ERROR,
   }

   public DatabricksEvent(DatabricksEventType type, Object data)
   {
      type_ = type;
      data_ = data;
   }

   public DatabricksEvent(DatabricksEventType type)
   {
      this(type, null);
   }

   public DatabricksEventType getType()
   {
      return type_;
   }
   
   public Object getData()
   {
      return data_;
   }

   // Boilerplate ----
   public interface Handler extends EventHandler
   {
      void onDatabricksUi(DatabricksEvent event);
   }

   @Override
   public Type<Handler> getAssociatedType()
   {
      return TYPE;
   }

   @Override
   protected void dispatch(Handler handler)
   {
      handler.onDatabricksUi(this);
   }

   private final DatabricksEventType type_;
   private final Object data_;
   public static final Type<Handler> TYPE = new Type<>();
}
