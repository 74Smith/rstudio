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
#include <core/Exec.hpp>
#include <core/FileSerializer.hpp>
#include <core/text/TemplateFilter.hpp>

#include <core/system/PosixSystem.hpp>
#include <core/system/Environment.hpp>

#include <server/ServerProcessMonitor.hpp>

#include <server/ServerOptionsOverlay.hpp>

using namespace core;

namespace server {
namespace nginx {

namespace {

#ifndef __APPLE__
Error createDir(const std::string& dir)
{
   return FilePath(dir).ensureDirectory();
}
#endif

const char * const kMimeTypes = "mime.types";
const char * const kNginxConf = "rserver-nginx.conf";


} // anonymous namespace

Error initialize()
{
   // auto-create /var/*/rstudio-server directories (allows make install
   // to work correctly -- these directories are typically created by
   // post-install scripts). note that we don't fail if an error occurs
   // since this is merly a convenience
#ifndef __APPLE__
   if (core::system::effectiveUserIsRoot())
   {
      ExecBlock dirBlock;
      dirBlock.addFunctions()
         (boost::bind(createDir, "/var/run/rstudio-server"))
         (boost::bind(createDir, "/var/lock/rstudio-server"))
         (boost::bind(createDir, "/var/log/rstudio-server"))
         (boost::bind(createDir, "/var/lib/rstudio-server"))
         (boost::bind(createDir, "/var/lib/rstudio-server/conf"))
         (boost::bind(createDir, "/var/lib/rstudio-server/body"))
         (boost::bind(createDir, "/var/lib/rstudio-server/proxy"));
      Error error = dirBlock.execute();
      if (error)
         LOG_ERROR(error);
   }
#endif

   // get paths
   FilePath nginxPath = getServerPathOption(kServerNginxPathOption);
   FilePath confTemplatePath = getServerPathOption(
                                          kServerNginxConfTemplatePathOption);
   FilePath confPath = getServerPathOption(kServerNginxConfPathOption);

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
   bool sslEnabled = getServerBoolOption(kSslEnabled);
   vars["www-address"] = options.wwwAddress();
   std::string wwwPort = options.wwwPort(sslEnabled);
   vars["www-port"] = wwwPort;
   vars["ssl"] = "";
   vars["ssl-redirect-http"] = "";
   vars["ssl-directives"] = "";
   vars["ssl-headers"] = "";
   if (sslEnabled)
   {
      std::string ssl = "ssl";

      // no spdy support until we update to 1.4+ (which is currently
      // incompatible with nginx_lua, see:
      // https://github.com/chaoslawful/lua-nginx-module/issues/173
      // bool spdyEnabled = getServerBoolOption(kSpdyEnabled);
      bool spdyEnabled = false;

      if (spdyEnabled)
         ssl += " spdy";
      vars["ssl"] = ssl;

      if (getServerBoolOption(kSslRedirectHttp) && (wwwPort=="443"))
      {
         std::ostringstream ostr;
         ostr << "server {" << std::endl
                 << "   listen " << options.wwwAddress() << ":80;" << std::endl
                 << "   return 301 https://$host$request_uri;" << std::endl
                 << "}";
         vars["ssl-redirect-http"] = ostr.str();
      }

      std::ostringstream ostr;
      std::string indent(8, ' ');
      ostr << "ssl_certificate " << getServerPathOption(kSslCertificate)
           << ";" << std::endl
           << indent << "ssl_certificate_key "
           << getServerPathOption(kSslCertificateKey)
           << ";" << std::endl;
      if (spdyEnabled)
      {
         boost::format fmt("spdy_headers_comp %1%;");
         ostr << indent
              << boost::str(fmt % getServerIntOption(kSpdyHeadersComp, 0))
              << std::endl;
      }

      vars["ssl-directives"] = ostr.str();
      vars["ssl-headers"] = "proxy_set_header X-Forwarded-Proto https;";
   }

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

   // run the stop command in case there is an existing instance running
#ifndef __APPLE__
   if (FilePath("/var/run/rstudio-server/rserver-nginx.pid").exists())
   {
      std::vector<std::string> args;
      args.push_back("-s");
      args.push_back("stop");
      core::system::ProcessResult result;
      error = core::system::runProgram(nginxPath.absolutePath(),
                                       args,
                                       std::string(),
                                       core::system::ProcessOptions(),
                                       &result);
      if (error)
         LOG_ERROR(error);
   }
#endif

   // check for ld-library-path
   core::system::Options nginxOptions;
   FilePath ldPath = getServerPathOption(kServerNginxLdLibraryPathOption);
   if (!ldPath.empty())
   {
      nginxOptions.push_back(std::make_pair("LD_LIBRARY_PATH",
                                            ldPath.absolutePath()));
   }

   // register the nginx executable with the process monitor
   processMonitor().registerProcess(nginxPath,
                                    std::vector<std::string>(),
                                    nginxOptions,
                                    true);
   
   return Success();
}

} // namespace nginx
} // namespace server

