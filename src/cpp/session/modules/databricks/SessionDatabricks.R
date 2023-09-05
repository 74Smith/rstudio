#
# SessionDatabricks.R
#
# Copyright (C) 2023 by Posit Software, PBC
#
# Unless you have received this program directly from Posit Software pursuant
# to the terms of a commercial license agreement with Posit Software, then
# this program is licensed to you under the terms of version 3 of the
# GNU Affero General Public License. This program is distributed WITHOUT
# ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
# MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
# AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
#
#

.rs.addFunction("performDatabricksRequest", function(apiPath, apiType = "GET", params = "{}")
{
   require(curl, quietly = FALSE)
   token <- "" #TODO: set an auth token
   cluster <- "https://rstudio-partner-posit-default.cloud.databricks.com/" #TODO: get the cluster URL
   h <- curl::new_handle()
   curl::handle_setheaders(h,
     "User-Agent" = "RStudio-Workbench",
     "Authorization" = paste("Bearer", token)
   )
   curl::handle_setopt(h, customrequest = apiType)
   curl::handle_setopt(h, postfields = params)
   req <- curl::curl_fetch_memory(paste(cluster, apiPath, sep = ""), handle = h)
   rawToChar(req$content)
})
