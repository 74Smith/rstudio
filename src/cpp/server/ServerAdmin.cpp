/*
 * ServerAdmin.cpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */

#include <server/ServerProcessMonitor.hpp>

#include <server/ServerOptionsOverlay.hpp>

using namespace core;

namespace server {
namespace admin {

namespace {


} // anonymous namespace

Error initialize()
{
   // register the admin executable with the process monitor
   FilePath adminPath = getServerPathOption(kServerAdminPathOption);
   processMonitor().registerProcess(adminPath,
                                    std::vector<std::string>(),
                                    false);
   
   return Success();
}

} // namespace admin
} // namespace server

