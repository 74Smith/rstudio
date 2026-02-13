/*
 * ServerNginx.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#include <vector>
#include <sstream>

#include <boost/format.hpp>
#include <boost/foreach.hpp>
#include <boost/asio/ip/address.hpp>
#include <boost/algorithm/string/predicate.hpp>

#include <shared_core/Error.hpp>
#include <core/Log.hpp>
#include <core/Algorithm.hpp>
#include <shared_core/FilePath.hpp>
#include <core/Exec.hpp>
#include <core/FileSerializer.hpp>
#include <core/http/URL.hpp>
#include <core/text/TemplateFilter.hpp>

#include <core/system/PosixSystem.hpp>
#include <core/system/PosixUser.hpp>
#include <core/system/PosixGroup.hpp>
#include <core/system/Environment.hpp>
#include <core/system/Xdg.hpp>

#include <server/ServerConstants.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerPaths.hpp>
#include <server/ServerProcessMonitor.hpp>

#include <server_core/ServerLicense.hpp>

#include "load_balancer/LoadBalancer.hpp"

#include "server-config.h"

#define Q(x) #x
#define kVarsWwwAddress "www-address"
#define kVarsWwwPort "www-port"
#define kVarsSsl "ssl"
#define kVarsSslRedirectHttp "ssl-redirect-http"
#define kVarsSslDirectives "ssl-directives"
#define kVarsHeaders "headers"
#define kVarsRServerSocket "rserver-socket"
#define kVarsUserDirective "user-directive"
#define kVarsPidDirective "pid-directive"
#define kVarsIpRules "ip-rules"
#define kVarsLoadBalancerIpRules "load-balancer-ip-rules"
#define kVarsAuthProxyUserHeader "auth-proxy-user-header"
#define kVarsAccessLog "access-log"
#define kVarsErrorLog "error-log"
#define kVarsHttpDirectives "http-directives"
#define kVarsServerDirectives "server-directives"
#define kVarsSiteDirectives "site-directives"
#define kVarsWorkerConnections "worker-connections"
#define kVarsMetricsBlockDirectives "metrics-block-directives"
#define kVarsMetricsServerDirectives "metrics-server-directives"
#define kVarsStaticDirectives "static-directives"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace nginx {

namespace {

bool s_startedWithRoot = false;

bool validateRule(const std::string& rule)
{
   // split
   boost::regex re("^(?:allow|deny)\\s+([^/]+)(/\\d+)?$");
   boost::smatch match;
   if (boost::regex_match(rule, match, re))
   {
      std::string ipAddress = match[1];
      if (ipAddress == "all")
      {
         return true;
      }
      else
      {
         boost::system::error_code ec;
         boost::asio::ip::make_address(ipAddress, ec);
         return !ec;
      }
   }
   else
   {
      return false;
   }
}

std::vector<std::string> readIpRules()
{
   std::vector<std::string> noRules;
   FilePath ipRulesPath = core::system::xdg::findSystemConfigFile(
         "IP access restrictions", "ip-rules");
   if (ipRulesPath.exists())
   {
      // license check for professional
      if (!server_core::license::isProfessionalEdition())
      {
         LOG_WARNING_MESSAGE(
             "IP rules specified in " + ipRulesPath.getAbsolutePath() +
             " however this version of RStudio Server does not support"
             " restricting access by IP address. IP rules will not"
             " be enforced.");
         return noRules;
      }

      std::vector<std::string> rawRules;
      Error error = core::readStringVectorFromFile(ipRulesPath, &rawRules);
      if (error)
      {
         LOG_ERROR(error);
         return noRules;
      }

      std::vector<std::string> rules;
      BOOST_FOREACH(const std::string& rule, rawRules)
      {
         // skip comments
         if (boost::algorithm::starts_with(rule, "#"))
            continue;

         std::string errMsg;
         if (validateRule(rule))
            rules.push_back(rule);
         else
            LOG_WARNING_MESSAGE("Invalid ip rule: " + rule);
      }
      return rules;
   }
   else
   {
      return noRules;
   }
}

Error createDir(const std::string& dir,
                bool recursivelyChown)
{
   FilePath directory(dir);

   Error error = directory.ensureDirectory();
   if (error)
      return error;

   system::User serverUser;
   error = system::User::getUserFromIdentifier(options().serverUser(), serverUser);
   if (error)
      return error;

   return directory.changeOwnership(serverUser, recursivelyChown);
}

std::string loadBalancerIpRules()
{
   std::ostringstream ostr;
   std::set<std::string> addresses = load_balancer::ipAddresses();
   BOOST_FOREACH(const std::string& address, addresses)
   {
      ostr << "allow " << address << ";" << std::endl;
      ostr << "                ";
   }
   return ostr.str();
}

FilePath nginxPidFile()
{
   // We can't write to /var/run/rserver-http.pid (the configure-time default)
   // if we aren't root, so write into the server-data-dir instead.
   return options().serverDataDir().completeChildPath("rserver-http.pid");
}

const char * const kMimeTypes = "mime.types";
const char * const kNginxConf = "rserver-http.conf";

Error writeNginxConfigFile()
{
   // get paths
   FilePath nginxPath = getServerPathOption(kServerNginxPathOption);
   FilePath confTemplatePath = getServerPathOption(
                                          kServerNginxConfTemplatePathOption);
   FilePath confPath = getServerPathOption(kServerNginxConfPathOption);

   // copy the config files to the target directory
   FilePath mimeTypesPath = confPath.completeChildPath(kMimeTypes);
   Error error = mimeTypesPath.removeIfExists();
   if (error)
      return error;
   error = confTemplatePath.completeChildPath(kMimeTypes).copy(
                 mimeTypesPath);
   if (error)
      return error;

   // process the main config file template
   std::string indent(8, ' ');
   std::string halfindent(4, ' ');
   const server::Options& options = server::options();
   std::map<std::string,std::string> vars;
   std::string rootPath = options.wwwRootPath();
   bool sslEnabled = getServerBoolOption(kSslEnabled);
   vars[kVarsWwwAddress] = core::http::URL::formatHost(options.wwwAddress());
   std::string wwwPort = options.wwwPort(sslEnabled);
   vars[kVarsWwwPort] = wwwPort;
   vars[kVarsSsl] = "";
   vars[kVarsSslRedirectHttp] = "";
   vars[kVarsSslDirectives] = "";

   std::ostringstream headers;
   vars["headers"] = "";
   if (rootPath != kRequestDefaultRootPath)
   {
      // Set a header indicating the originated root path (for http downstream)
      // NOTE: By doing this the operation done by rootPathRequestFilter in ServerMain
      // becomes a no-op because the presence of this header supercedes the filter. That
      // filter only exists because there's no nginx in open source to do this.
      headers << "proxy_set_header X-RStudio-Root-Path " << rootPath << ";" << std::endl;
   }

   if (sslEnabled)
   {
      std::string ssl = "ssl";
      vars[kVarsSsl] = ssl;

      if (getServerBoolOption(kSslRedirectHttp) && (wwwPort=="443"))
      {
         std::ostringstream ostr;
         ostr << "server {" << std::endl
                 << indent << "listen " << core::http::URL::formatHostPort(options.wwwAddress(), "80") << ";" << std::endl
                 << indent << "return 308 https://$host$request_uri;" << std::endl
                 << halfindent << "}";
         vars[kVarsSslRedirectHttp] = ostr.str();
      }

      std::ostringstream ostr;
      ostr << "ssl_protocols " << getServerStringOption(kSslProtocols)
           << ";" << std::endl
           << indent << "ssl_certificate " << getServerPathOption(kSslCertificate)
           << ";" << std::endl
           << indent << "ssl_certificate_key "
           << getServerPathOption(kSslCertificateKey)
           << ";" << std::endl
           << indent << "proxy_buffering off;" << std::endl;

      vars[kVarsSslDirectives] = ostr.str();

      // Set a header indicating that we originated as HTTPS (for http downstream)
      headers << "proxy_set_header X-Forwarded-Proto https;" << std::endl;

      // Turn on HSTS if desired (ensures no HTTP access)
      if (getServerBoolOption(kSslHsts))
      {
         headers << indent << halfindent << "add_header Strict-Transport-Security \"max-age="
                 << getServerStringOption(kSslHstsMaxAge);
         if (getServerBoolOption(kSslHstsIncludeSubdomains))
         {
            headers << "; includeSubDomains";
         }

         headers << "\";";
      }
   }
   vars["headers"] = headers.str();

   vars[kVarsRServerSocket] = "http://unix:" + serverLocalSocketPath().getAbsolutePath() + ":/";
   if (!options.serverUser().empty() && s_startedWithRoot)
   {
      // default group name to username
      std::string groupName = options.serverUser();
      core::system::User user;
      error = core::system::User::getUserFromIdentifier(options.serverUser(), user);
      if (error)
      {
         LOG_ERROR(error);
      }
      else
      {
         // attempt to find the user's primary group
         core::system::group::Group group;
         error = core::system::group::groupFromId(user.getGroupId(), &group);
         if (error)
         {
            LOG_ERROR(error);
         }
         else
         {
            // found primary group, use its name
            groupName = group.name;
         }
      }
      boost::format fmt("user \"%1%\" \"%2%\";");
      vars[kVarsUserDirective] = boost::str(fmt % options.serverUser()
                                              % groupName);
   }
   else
   {
      vars[kVarsUserDirective] = "";
   }

   vars[kVarsPidDirective] = "pid \"" + nginxPidFile().getAbsolutePath() + "\";";

   // include ip access rules
   std::ostringstream ipOstr;
   std::vector<std::string> ipRules = readIpRules();
   BOOST_FOREACH(const std::string& ipRule, ipRules)
   {
      ipOstr << indent << ipRule << ";";
   }
   vars[kVarsIpRules] = ipOstr.str();

   // load-balancer ip access rules
   vars[kVarsLoadBalancerIpRules] = loadBalancerIpRules();

   // auth-proxy user header
   std::string userHeader = getServerStringOption(kAuthProxyUserHeader);
   userHeader = string_utils::toLower(userHeader);
   boost::algorithm::replace_all(userHeader, "-", "_");
   vars[kVarsAuthProxyUserHeader] = userHeader;

   // access log
   if (!getServerBoolOption(kServerNginxAccessLog))
   {
      vars[kVarsAccessLog] = "access_log off;";
   }
   else
   {
#ifdef RSTUDIO_DEVELOPMENT
      std::string path = "/tmp/rserver-http-access.log";
#else
      std::string path = "/var/log/rstudio/rstudio-server/rserver-http-access.log";
#endif
      vars[kVarsAccessLog] = "access_log " + path + " rstudio;";
   }

   // error log - use the rserver log level and set the nginx one to match
   std::string nginxLevel = getServerStringOption(kServerNginxErrorLogLevel);
   vars[kVarsErrorLog] = nginxLevel == "" || nginxLevel == "off" ? "error_log /dev/null crit;\n" : "error_log /var/log/rstudio/rstudio-server/rserver-http-error.log " + nginxLevel + ";";

   // user-override directives
   FilePath httpDirectivesFile = getServerPathOption(kServerNginxHttpDirectivesPathOption);
   FilePath serverDirectivesFile = getServerPathOption(kServerNginxServerDirectivesPathOption);
   FilePath siteDirectivesFile = getServerPathOption(kServerNginxSiteDirectivesPathOption);
   FilePath workerConnectionsFile = getServerPathOption(kServerNginxWorkerConnectionsPathOption);
   FilePath staticDirectivesFile = getServerPathOption(kServerNginxStaticDirectivesPathOption);
   FilePath metricsServerFile = getServerPathOption(kMetricsNginxDirectivesPathOption);

   vars[kVarsHttpDirectives] = "";
   vars[kVarsServerDirectives] = "";
   vars[kVarsSiteDirectives] = "";
   vars[kVarsWorkerConnections] = "worker_processes 1;\n\nworker_rlimit_nofile 4096;\n\nevents {\n    worker_connections  2048;\n}";
   vars[kVarsMetricsBlockDirectives] = "";
   vars[kVarsMetricsServerDirectives] = "";

   if (httpDirectivesFile.exists())
   {
      std::string httpDirectives;
      error = core::readStringFromFile(httpDirectivesFile,
                                       &httpDirectives);
      if (error)
         LOG_ERROR(error);
      else
         vars[kVarsHttpDirectives] = httpDirectives;
   }

   if (serverDirectivesFile.exists())
   {
      std::string serverDirectives;
      error = core::readStringFromFile(serverDirectivesFile,
                                       &serverDirectives);
      if (error)
         LOG_ERROR(error);
      else
         vars[kVarsServerDirectives] = serverDirectives;
   }

   if (siteDirectivesFile.exists())
   {
      std::string siteDirectives;
      error = core::readStringFromFile(siteDirectivesFile,
                                       &siteDirectives);
      if (error)
         LOG_ERROR(error);
      else
         vars[kVarsSiteDirectives] = siteDirectives;
   }

   if (workerConnectionsFile.exists())
   {
      std::string workerConnections;
      error = core::readStringFromFile(workerConnectionsFile,
                                       &workerConnections);
      if (error)
         LOG_ERROR(error);
      else
         vars[kVarsWorkerConnections] = workerConnections;
   }

   bool metricsEnabled = getServerBoolOption(kMetricsEnabled);
   int metricsPort = getServerIntOption(kMetricsPort, 8989);
   std::string metricsAddress = getServerStringOption(kMetricsAddress);

   std::string metricsSsl;
   bool haveMetricAddress = !metricsAddress.empty();
   if (!haveMetricAddress)
   {
      metricsAddress = options.wwwAddress();
      metricsSsl = sslEnabled ? " ssl" : "";
   }
   else
   {
      metricsSsl = boost::algorithm::starts_with(metricsAddress, "https") ? " ssl" : "";
      boost::algorithm::replace_first(metricsAddress, "https://", "");
      boost::algorithm::replace_first(metricsAddress, "http://", "");
   }
   
   bool serveMetricsFromMain = metricsAddress == options.wwwAddress() && std::to_string(metricsPort) == options.wwwPort(sslEnabled);
   bool haveMetricsServerFile = metricsServerFile.exists();
   if (!metricsEnabled || !serveMetricsFromMain || haveMetricsServerFile)
   {
         std::ostringstream metricsBlockOstr;
         metricsBlockOstr << "location ^~ /metrics {" << std::endl
                           << indent << indent << "return 404;" << std::endl
                           << indent << halfindent << "}" << std::endl;
         vars[kVarsMetricsBlockDirectives] = metricsBlockOstr.str();      
   }

   if (metricsEnabled)
   {
      if (metricsServerFile.exists())
      {
         LOG_DEBUG_MESSAGE("Reading metrics server directives from file: " + metricsServerFile.getAbsolutePath());
         std::string metricsServer;
         error = core::readStringFromFile(metricsServerFile,
                                          &metricsServer);
         if (error)
            LOG_ERROR(error);
         else
            vars[kVarsMetricsServerDirectives] = metricsServer;
      }
      else if (!serveMetricsFromMain)
      {
         LOG_DEBUG_MESSAGE("No metrics server directives file found, using default");
         std::ostringstream metricsOstr;
         metricsOstr << "server {" << std::endl
                     << indent << "listen " << core::http::URL::formatHostPort(metricsAddress, std::to_string(metricsPort)) << metricsSsl << ";" << std::endl;

         if (!metricsSsl.empty())
            metricsOstr << std::endl << indent << vars[kVarsSslDirectives] << std::endl << std::endl;

         metricsOstr << indent << "location = / {" << std::endl
                     << indent << halfindent << "return 301 /metrics/;" << std::endl
                     << indent << "}" << std::endl << std::endl
                     << indent << "location ^~ /metrics {" << std::endl
                     << indent << halfindent << "proxy_pass " << vars[kVarsRServerSocket] << "metrics/;" << std::endl
                     << indent << halfindent << "proxy_set_header Host $http_host;" << std::endl
                     << indent << halfindent << vars["headers"] << std::endl
                     << indent << halfindent << "proxy_redirect " << vars[kVarsRServerSocket] << "metrics/ $scheme://$host:" << metricsPort << "/metrics/;" << std::endl
                     << indent << halfindent << "proxy_http_version 1.1;" << std::endl
                     << indent << halfindent << "proxy_set_header Upgrade $http_upgrade;" << std::endl
                     << indent << halfindent << "proxy_set_header Connection $connection_upgrade;" << std::endl
                     << indent << halfindent << "proxy_read_timeout 20d;" << std::endl
                     << indent << "}" << std::endl
                     << halfindent << "}";

         vars[kVarsMetricsServerDirectives] = metricsOstr.str();
      }
   }

   bool staticDirectivesSet = false;
   if (staticDirectivesFile.exists())
   {
      std::string staticDirectives;
      error = core::readStringFromFile(staticDirectivesFile, &staticDirectives);
      if (error)
         LOG_ERROR(error);
      else
      {
         vars[kVarsStaticDirectives] = staticDirectives;
         staticDirectivesSet = true;
      }
   }

   // Generate nginx conf for directly serving static assets
   if (!staticDirectivesSet)
   {
      const char* wwwPaths[] = {"images", "css", "rstudio"};
      std::ostringstream staticOstr;
      staticOstr << indent << halfindent << "# Begin section for serving static files by nginx. Override with nginx.static.conf" << std::endl
                 << indent << halfindent << "location ~ ^/rstudio/rstudio.nocache.js$ {" << std::endl
                 << indent << indent << "root " << options.wwwLocalPath() << "/rstudio/;" << std::endl
                 << indent << indent << "add_header Pragma no-cache;" << std::endl
                 << indent << indent << "add_header Cache-Control \"no-cache, no-store, max-age=0, must-revalidate\";" << std::endl
                 << indent << indent << "try_files /rstudio.nocache.js =404 /rstudio.nocache.js;" << std::endl
                 << indent << halfindent << "}" << std::endl << std::endl
                 << indent << halfindent << "location ~ ^/rstudio.css$ {" << std::endl
                 << indent << indent << "root " << options.wwwLocalPath() << "/;" << std::endl
                 << indent << indent << "try_files /rstudio.css =404 /rstudio.css;" << std::endl
                 << indent << halfindent << "}" << std::endl << std::endl;

      bool first = true;
      for (const char* path : wwwPaths)
      {
         if (!first)
            staticOstr << std::endl;
         else
            first = false;

         // Matches /<path>/* and looks for files in /www/<path>/*
         staticOstr << indent << halfindent << "location ~ ^/" << path << "/?(?<relFilePath>.+)$ {" << std::endl
                    << indent << indent << "root " << options.wwwLocalPath() << "/" << path << "/;" << std::endl
                    << indent << indent <<  "try_files /$relFilePath =404 /$relFilePath;" << std::endl 
                    << indent << halfindent << "}" << std::endl;
      }

      staticOstr << std::endl
                 << indent << halfindent << "location ~ ^/launcher/?(?<relFilePath>.+)$ {" << std::endl
                 << indent << indent << "root " << getServerPathOption(kLauncherWwwPath).getAbsolutePath() << "/;" << std::endl
                 << indent << indent << "try_files /$relFilePath =404 /$relFilePath;" << std::endl
                 << indent << halfindent << "}" << std::endl << std::endl
                 // TODO: [new-homepage] new location will be "/asstes/" and NOT "/static/"
                 << indent << halfindent << "location ~ ^/n/[0-9a-z]*/workspaces/static/?(?<relFilePath>.+)$ {" << std::endl
                 << indent << indent << "root " << getServerPathOption(kWorkspacesWwwPath).getAbsolutePath() << "/static/;" << std::endl
                 << indent << indent << "try_files /$relFilePath =404 /$relFilePath;" << std::endl
                 << indent << halfindent << "}" << std::endl << std::endl
                 // TODO: [new-homepage] eliminate extra directive before releasing!!!
                 << indent << halfindent << "location ~ ^/s/[0-9a-z]*/workspaces/assets/?(?<relFilePath>.+)$ {" << std::endl
                 << indent << indent << "root " << getServerPathOption(kWorkspacesWwwPath).completePath("../homepage/dist").getAbsolutePath() << "/assets/;" << std::endl
                 << indent << indent << "try_files /$relFilePath =404 /$relFilePath;" << std::endl
                 << indent << halfindent << "}" << std::endl
                 << indent << halfindent << "# End static file section" << std::endl;    

      vars[kVarsStaticDirectives] = staticOstr.str();
   }

   std::string nginxConfig;
   error = core::readStringFromFile(confTemplatePath.completeChildPath(kNginxConf),
                                    text::TemplateFilter(vars),
                                    &nginxConfig);
   if (error)
      return error;

   // write it to the destination
   FilePath nginxConfFile = confPath.completeChildPath(kNginxConf);
   return core::writeStringToFile(nginxConfFile, nginxConfig);
}

} // anonymous namespace

bool reloadConfiguration()
{
   LOG_INFO_MESSAGE("Reloading rserver-http configuration...");

   Error error = writeNginxConfigFile();
   if (error)
   {
      LOG_ERROR_MESSAGE("Failed to reload rserver-http configuration");
      LOG_ERROR(error);
      return false;
   }

   if (nginxPidFile().exists())
   {
      std::vector<std::string> args;
      args.push_back("-s");
      args.push_back("reload");
      core::system::ProcessResult result;
      FilePath nginxPath = getServerPathOption(kServerNginxPathOption);
      error = core::system::runProgram(nginxPath.getAbsolutePath(),
                                       args,
                                       std::string(),
                                       core::system::ProcessOptions(),
                                       &result);
      if (error)
      {
         LOG_ERROR_MESSAGE("Failed to reload rserver-http configuration - failure invoking nginx");
         LOG_ERROR(error);
         return false;
      }
   }
   else
   {
      LOG_ERROR_MESSAGE("Failed to reload rserver-http configuration - "
                        "rserver-http does not appear to be running");
      return false;
   }

   LOG_INFO_MESSAGE("Successfully reloaded rserver-http configuration");
   return true;
}

Error initialize()
{
   // auto-create /var/*/rstudio-server directories (allows make install
   // to work correctly -- these directories are typically created by
   // post-install scripts). note that we don't fail if an error occurs
   // since this is merly a convenience
   if (core::system::effectiveUserIsRoot())
   {
      // keep track of whether the first init is root since privs are lowered later
      s_startedWithRoot = true;

      // create directories, and update their owner to the server user
      // only the log directory is recursively chowned because it only contains
      // files within the directory that should be updated - other directories
      // may have files that need to be owned by users themselves
      ExecBlock dirBlock;
      dirBlock.addFunctions()
         (boost::bind(createDir, "/var/lock/rstudio-server", false))
         (boost::bind(createDir, "/var/log/rstudio/rstudio-server", true))
         (boost::bind(createDir, "/var/lib/rstudio-server", false))
         (boost::bind(createDir, "/var/lib/rstudio-server/conf", false))
         (boost::bind(createDir, "/var/lib/rstudio-server/body", false))
         (boost::bind(createDir, "/var/lib/rstudio-server/proxy", false));
      Error error = dirBlock.execute();
      if (error)
         LOG_ERROR(error);
   }

   Error error = writeNginxConfigFile();
   if (error)
      return error;

   system::User serverUser;
   error = system::User::getUserFromIdentifier(options().serverUser(), serverUser);
   if (error)
      return error;

   // chown the file to the server user to make sure we can reload configuration while running
   FilePath confPath = getServerPathOption(kServerNginxConfPathOption);
   FilePath nginxConfFile = confPath.completeChildPath(kNginxConf);
   error = nginxConfFile.changeOwnership(serverUser);
   if (error)
   {
      error.addProperty("description",
                        "Could not change owner for path " + nginxConfFile.getAbsolutePath() +
                           ". Is root squash enabled?");
      LOG_ERROR(error);
   }

   // run the stop command in case there is an existing instance running
   FilePath nginxPath = getServerPathOption(kServerNginxPathOption);
#ifndef __APPLE__
   if (nginxPidFile().exists())
   {
      std::vector<std::string> args;
      args.push_back("-s");
      args.push_back("stop");
      core::system::ProcessResult result;
      error = core::system::runProgram(nginxPath.getAbsolutePath(),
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
   std::string ldPath = getServerStringOption(kServerNginxLdLibraryPathOption);
   if (!ldPath.empty())
      nginxOptions.push_back(std::make_pair("LD_LIBRARY_PATH", ldPath));

   // register the nginx executable with the process monitor; run as root if we have privilege
   processMonitor().registerProcess(nginxPath,
                                    std::vector<std::string>(),
                                    nginxOptions,
                                    core::system::realUserIsRoot());
   
   return Success();
}

} // namespace nginx
} // namespace server
} // namespace rstudio

