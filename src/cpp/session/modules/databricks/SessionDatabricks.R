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
   # First, look for the Databricks token managed by Workbench. If there is
   # none, fall back to checking DATABRICKS_TOKEN for a PAT.
   token <- .rs.api.getDatabricksToken()
   if (length(token) == 0)
   {
      token <- Sys.getenv("DATABRICKS_TOKEN")
   }
   cluster <- Sys.getenv("DATABRICKS_HOST")
   sparkUA <- Sys.getenv("SPARK_CONNECT_USER_AGENT")
   if (startsWith(apiPath, "/")) apiPath <- substr(apiPath, 2, nchar(apiPath))
   if (!endsWith(cluster, "/")) cluster <- paste(cluster, "/", sep = "")
   h <- curl::new_handle()
   # set HTTP 1.1, 2 is the enum for 1.1
   curl::handle_setopt(h, http_version = 2)
   curl::handle_setheaders(h,
     "User-Agent" = sparkUA,
     "Authorization" = paste("Bearer", token)
   )
   curl::handle_setopt(h, customrequest = apiType)
   curl::handle_setopt(h, postfields = params)
   req <- curl::curl_fetch_memory(paste(cluster, apiPath, sep = ""), handle = h)
   rawToChar(req$content)
})

.rs.addApiFunction("getDatabricksToken", function(host = Sys.getenv("DATABRICKS_HOST"))
{
   if (nchar(host) == 0)
   {
      return(character(0))
   }
   # Check for a Workbench-managed Databricks configuration file.
   if (!grepl("workbench", Sys.getenv("DATABRICKS_CONFIG_FILE"), fixed = TRUE))
   {
      return(character(0))
   }
   cfg <- readLines(Sys.getenv("DATABRICKS_CONFIG_FILE"))
   # Check that the configuration actually applies to this host.
   if (!any(grepl(host, cfg, fixed = TRUE)))
   {
      return(character(0))
   }
   line <- grepl("token = ", cfg, fixed = TRUE)
   token <- gsub("token = ", "", cfg[line])
   token
})
