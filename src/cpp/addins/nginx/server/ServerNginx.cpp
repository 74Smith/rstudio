/*
 * ServerNginx.cpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */

#include <vector>

#include <boost/format.hpp>

#include <core/Error.hpp>
#include <core/Log.hpp>
#include <core/FilePath.hpp>
#include <core/FileSerializer.hpp>
#include <core/text/TemplateFilter.hpp>

#include <core/system/PosixSystem.hpp>

#include <server/ServerProcessMonitor.hpp>

#include <server/ServerOptionsOverlay.hpp>

using namespace core;

namespace server {
namespace addins {
namespace nginx {
      
namespace {

FilePath getPathOption(const std::string& name)
{
   std::string optionValue = server::options().getOverlayOption(name);

   FilePath pathOption(optionValue);
   Error error = core::system::realPath(optionValue, &pathOption);
   if (error)
      LOG_ERROR(error);

   return pathOption;
}

const char * const kMimeTypes = "mime.types";
const char * const kNginxConf = "rserver-nginx.conf";


} // anonymous namespace

Error initialize()
{
   // get paths
   FilePath nginxPath = getPathOption(kServerNginxPathOption);
   FilePath confTemplatePath = getPathOption(kServerNginxConfTemplatePathOption);
   FilePath confPath = getPathOption(kServerNginxConfPathOption);

   // copy the config files to the target directory
   FilePath mimeTypesPath = confPath.childPath(kMimeTypes);
   Error error = mimeTypesPath.removeIfExists();
   if (error)
      return error;
   error = confTemplatePath.childPath(kMimeTypes).copy(
                 mimeTypesPath);
   if (error)
      return error;

   // process the main config file template
   const server::Options& options = server::options();
   std::map<std::string,std::string> vars;
   vars["www-address"] = options.wwwAddress();
   vars["www-port"] = options.wwwPort();
   vars["rserver-socket"] = "http://unix:/tmp/rstudio-rserver/rserver.socket:/";
   if (!options.serverUser().empty())
   {
      boost::format fmt("user %1% %1%;");
      vars["user-directive"] = boost::str(fmt % options.serverUser());
   }
   else
   {
      vars["user-directive"] = "";
   }

   std::string nginxConfig;
   error = core::readStringFromFile(confTemplatePath.childPath(kNginxConf),
                                    text::TemplateFilter(vars),
                                    &nginxConfig);
   if (error)
      return error;

   // write it to the destination
   error = core::writeStringToFile(confPath.childPath(kNginxConf), nginxConfig);
   if (error)
      return error;

   // register the nginx path with the process monitor
   std::vector<std::string> args;
   processMonitor().registerProcess(nginxPath, args, true);
   
   return Success();
}

} // namespace nginx
} // namespace addins
} // namespace server

