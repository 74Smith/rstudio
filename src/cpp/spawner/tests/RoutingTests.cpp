/*
 * RoutingTests.cpp
 *
 * Copyright (C) 2018 by RStudio, Inc.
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

#include <spawner/Routing.hpp>
#include <tests/TestThat.hpp>
#include <server_core/http/ConnectionContext.hpp>

namespace rstudio {
namespace spawner {

void staticV1Handler(boost::shared_ptr<server_core::http::ConnectionContext> pContext, int* pVersion)
{
   *pVersion = 1;
}

void staticV2Handler(boost::shared_ptr<server_core::http::ConnectionContext> pContext, int* pVersion)
{
   *pVersion = 2;
}

void dynamicV1Handler(boost::shared_ptr<server_core::http::ConnectionContext> pContext,
                      const PathParams& params, PathParams* pParams, int* pVersion)
{
   *pParams = params;
   *pVersion = 1;
}

void dynamicV2Handler(boost::shared_ptr<server_core::http::ConnectionContext> pContext,
                      const PathParams& params, PathParams* pParams, int* pVersion)
{
   *pParams = params;
   *pVersion = 2;
}

context("RoutingTests")
{
   test_that("RestUri matches static uri")
   {
      RestUri uri("/test/static/path", "GET");
      RestUri requestUri("/test/static/path", "GET");

      PathParams params;
      CHECK(uri.requestUriMatches(requestUri, &params));
      CHECK(params.size() == 0);
   }

   test_that("RestUri matches dynamic uri")
   {
      RestUri uri("/test/{var1}/dynamic/{var2}/uri", "GET");
      RestUri requestUri("/test/1/dynamic/2/uri", "GET");

      PathParams params;
      CHECK(uri.requestUriMatches(requestUri, &params));
      CHECK(params.size() == 2);

      CHECK(params.getParam("var1") == "1");
      CHECK(params.getParam("var2") == "2");
   }

   test_that("RestUri does not match across HTTP verbs")
   {
      RestUri uri("/test/{var1}/dynamic/{var2}/uri", "GET");
      RestUri requestUri("/test/1/dynamic/2/uri", "POST");

      PathParams params;
      REQUIRE_FALSE(uri.requestUriMatches(requestUri, &params));
   }

   test_that("RestUriHandlers calls correct static version handler")
   {
      RestUriHandlers handlers;

      RestUri uri("/test/path", "GET");

      int version = 0;
      StaticVersionedEndpointHandler v1Handler(1, boost::bind(staticV1Handler, _1, &version));
      StaticVersionedEndpointHandler v2Handler(2, boost::bind(staticV2Handler, _1, &version));

      StaticRestUriHandler handler1(uri, v1Handler);
      StaticRestUriHandler handler2(uri, v2Handler);

      handlers.addStatic(handler1);
      handlers.addStatic(handler2);

      AsyncRestUriHandlerFunction func = handlers.handlerFor("GET", "/test/path", 1);
      func(boost::shared_ptr<server_core::http::ConnectionContext>());
      CHECK(version == 1);

      func = handlers.handlerFor("GET", "/test/path", 2);
      func(boost::shared_ptr<server_core::http::ConnectionContext>());
      CHECK(version == 2);
   }

   test_that("RestUriHandlers calls correct dynamic version handler")
   {
      RestUriHandlers handlers;

      RestUri uri("/test/{dynamic}/path", "GET");

      int version = 0;
      PathParams params;
      DynamicVersionedEndpointHandler v1Handler(1, boost::bind(dynamicV1Handler, _1, _2, &params, &version));
      DynamicVersionedEndpointHandler v2Handler(2, boost::bind(dynamicV2Handler, _1, _2, &params, &version));

      DynamicRestUriHandler handler1(uri, v1Handler);
      DynamicRestUriHandler handler2(uri, v2Handler);

      handlers.addDynamic(handler1);
      handlers.addDynamic(handler2);

      AsyncRestUriHandlerFunction func = handlers.handlerFor("GET", "/test/5/path", 1);
      func(boost::shared_ptr<server_core::http::ConnectionContext>());
      CHECK(version == 1);
      CHECK(params.size() == 1);
      CHECK(params.getParam("dynamic") == "5");

      func = handlers.handlerFor("GET", "/test/25/path", 2);
      func(boost::shared_ptr<server_core::http::ConnectionContext>());
      CHECK(version == 2);
      CHECK(params.size() == 1);
      CHECK(params.getParam("dynamic") == "25");
   }
}

} // namespace spawner
} // namespace rstudio
