/*
 * ActivationCommands.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include "ActivationCommands.hpp"

#include <iostream>

#include <core/Error.hpp>

#include <limelm/TurboActivate.h>

using namespace core ;

namespace activation {

void setProxy(const std::string& proxy)
{
   HRESULT hr = ::SetCustomProxy(proxy.c_str());
   if (hr != TA_OK)
   {
      std::cerr << "Error setting proxy to " << proxy
                << std::endl << std::endl;
      std::cerr << "Proxy should be specified in the form: "
                << "http://username:password@host:port/"
                << std::endl << std::endl
                << "Example 1 (just a host): http://127.0.0.1/"
                << std::endl
                << "Example 2 (host and port): http://127.0.0.1:8080/"
                << std::endl
                << "Example 3 (all 3): http://user:pass@127.0.0.1:8080/"
                << std::endl << std::endl
                << "If the port is not specified it will default to 1080"
                << std::endl;
   }
}

int initialize()
{
   return EXIT_SUCCESS;
}

int status()
{

   return EXIT_SUCCESS;
}

int activate(const std::string& key)
{
   return EXIT_SUCCESS;
}

int activateOffline(const std::string& key)
{

   return EXIT_SUCCESS;
}

int deactivate()
{

   return EXIT_SUCCESS;
}

int deactivateOffline()
{
   return EXIT_SUCCESS;
}

int extendEvaluation(const std::string& key)
{
   return EXIT_SUCCESS;
}

int extendEvaluationOffline(const std::string& key)
{
   return EXIT_SUCCESS;
}


} // namespace activation
