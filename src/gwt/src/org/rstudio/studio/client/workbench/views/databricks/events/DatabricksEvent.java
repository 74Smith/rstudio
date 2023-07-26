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
package org.rstudio.studio.client.workbench.views.databricks.events;

import org.rstudio.studio.client.workbench.views.databricks.model.DatabricksState;

import com.google.gwt.event.shared.EventHandler;
import com.google.gwt.event.shared.GwtEvent;

public class DatabricksEvent extends GwtEvent<DatabricksEvent.Handler>
{
   public interface Handler extends EventHandler
   {
      // TODO
   }

   public DatabricksEvent(DatabricksState state)
   {
      // state.<Event>();
      state_ = state;
   }

   public DatabricksState state()
   {
      return state_;
   }

   @Override
   public Type<Handler> getAssociatedType()
   {
      return TYPE;
   }

   @Override
   protected void dispatch(Handler handler)
   {
      // handler.<Event>(this);
   }

   private final DatabricksState state_;

   public static final Type<Handler> TYPE = new Type<>();
}
