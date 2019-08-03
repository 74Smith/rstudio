/*
 * RequestParserTests.cpp
 *
 * Copyright (C) 2019 by RStudio, Inc.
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

#include <cstdlib>

#include <boost/make_shared.hpp>

#include <core/http/RequestParser.hpp>
#include <core/SafeConvert.hpp>
#include <core/system/Crypto.hpp>

#include <tests/TestThat.hpp>

namespace rstudio {
namespace core {
namespace http {
namespace tests {

std::string simpleRequest()
{
   std::string bodyStr =
         "--boundary\r\n"
         "Content-Disposition: form-data; name=\"field1\"\r\n\r\n"
         "value1\r\n"
         "--boundary\r\n"
         "Content-Disposition: form-data; name=\"field2\"; filename=\"example.txt\"\r\n"
         "Content-Type: text/plain\r\n\r\n"
         "This is a simple text file\r\n"
         "--boundary--\r\n";

   std::string bodySizeStr = safe_convert::numberToString(bodyStr.size());

   std::string requestStr =
         "POST /test HTTP/1.1\r\n"
         "Host: foo.example\r\n"
         "Content-Type: multipart/form-data; boundary=boundary\r\n"
         "Content-Length: " + bodySizeStr + "\r\n\r\n" + bodyStr;

   return requestStr;
}

std::string generateRandomBytes()
{
   // generate a large random payload
   uint64_t payloadSize = 1024*1024*10; // 10 MB
   std::vector<unsigned char> fileVector;
   REQUIRE_FALSE(core::system::crypto::random(payloadSize, &fileVector));

   std::string fileBytes;
   std::copy(fileVector.begin(), fileVector.end(), std::back_inserter(fileBytes));

   return fileBytes;
}

std::string complexRequest(const std::string& fileBytes)
{
   std::string bodyStr =
         "--boundary\r\n"
         "Content-Disposition: form-data; name=\"field1\"\r\n\r\n"
         "value1\r\n"
         "--boundary\r\n"
         "Content-Disposition: form-data; name=\"field2\"; filename=\"example.txt\"\r\n"
         "Content-Type: application/octet-stream\r\n\r\n" +
         fileBytes + "\r\n"
         "--boundary--\r\n";

   std::string bodySizeStr = safe_convert::numberToString(bodyStr.size());

   std::string requestStr =
         "POST /test HTTP/1.1\r\n"
         "Host: foo.example\r\n"
         "Content-Type: multipart/form-data; boundary=boundary\r\n"
         "Content-Length: " + bodySizeStr + "\r\n\r\n" + bodyStr;

   return requestStr;
}

FormHandler simpleFormHandler()
{
   boost::shared_ptr<int> i = boost::make_shared<int>(0);

   auto formHandler = [=](const FormData& formData, bool complete) -> bool
   {
      if (*i == 0)
      {
         REQUIRE(formData.headers.size() == 1);
         REQUIRE(formData.headers[0].name == "Content-Disposition");
         REQUIRE(formData.headers[0].value == "form-data; name=\"field1\"");
         REQUIRE(formData.data == "value1");
         REQUIRE(formData.complete);
         REQUIRE_FALSE(complete);
      }
      else if (*i == 1)
      {
         REQUIRE(formData.headers.size() == 2);
         REQUIRE(formData.headers[0].name == "Content-Disposition");
         REQUIRE(formData.headers[0].value == "form-data; name=\"field2\"; filename=\"example.txt\"");
         REQUIRE(formData.headers[1].name == "Content-Type");
         REQUIRE(formData.headers[1].value == "text/plain");
         REQUIRE(formData.data == "This is a simple text file");
         REQUIRE(formData.complete);
         REQUIRE_FALSE(complete);
      }
      else if (*i == 2)
      {
         REQUIRE(formData.headers.empty());
         REQUIRE(formData.data.empty());
         REQUIRE(complete);
      }

      ++(*i);
      return true;
   };

   return formHandler;
}

FormHandler complexFormHandler(const std::string& expectedData)
{
   boost::shared_ptr<int> i = boost::make_shared<int>(0);
   boost::shared_ptr<std::string> data = boost::make_shared<std::string>();

   auto formHandler = [=](const FormData& formData, bool complete) -> bool
   {
      if (*i == 0)
      {
         REQUIRE(formData.headers.size() == 1);
         REQUIRE(formData.headers[0].name == "Content-Disposition");
         REQUIRE(formData.headers[0].value == "form-data; name=\"field1\"");
         REQUIRE(formData.data == "value1");
         REQUIRE(formData.complete);
         REQUIRE_FALSE(complete);
      }
      else if (*i > 0)
      {
         if (!formData.complete)
         {
            REQUIRE(formData.headers.size() == 2);
            REQUIRE(formData.headers[0].name == "Content-Disposition");
            REQUIRE(formData.headers[0].value == "form-data; name=\"field2\"; filename=\"example.txt\"");
            REQUIRE(formData.headers[1].name == "Content-Type");
            REQUIRE(formData.headers[1].value == "application/octet-stream");
         }

         *data += formData.data;

         if (formData.complete)
         {
            REQUIRE(*data == expectedData);
         }

         if (complete)
         {
            REQUIRE(formData.headers.empty());
            REQUIRE(formData.data.empty());
         }
      }

      ++(*i);
      return true;
   };

   return formHandler;
}

test_context("RequestParserTests")
{
   test_that("Simple form parsing works")
   {
      FormHandler formHandler = simpleFormHandler();

      RequestParser parser;
      parser.setFormHandler(formHandler);

      std::string requestStr = simpleRequest();
      Request request;

      RequestParser::status status = parser.parse(request, requestStr.c_str(), requestStr.c_str() + requestStr.size());
      REQUIRE(status == RequestParser::headers_parsed);

      status = parser.parse(request, requestStr.c_str(), requestStr.c_str() + requestStr.size());
      REQUIRE(status == RequestParser::form_complete);
   }

   test_that("Simple form parsing works, one byte at a time")
   {
      FormHandler formHandler = simpleFormHandler();

      RequestParser parser;
      parser.setFormHandler(formHandler);

      std::string requestStr = simpleRequest();
      Request request;

      RequestParser::status status;
      for (size_t i = 0; i < requestStr.size() - 1; ++i)
      {
         status = parser.parse(request, requestStr.c_str() + i, requestStr.c_str() + i + 1);
         REQUIRE((status == RequestParser::headers_parsed || status == RequestParser::incomplete));

         if (status == RequestParser::headers_parsed)
         {
            // need to pass the same buffer to resume
            i--;
         }
      }

      status = parser.parse(request, requestStr.c_str() + requestStr.size() - 1, requestStr.c_str() + requestStr.size());
      REQUIRE(status == RequestParser::form_complete);
   }

   test_that("Long, complicated form parsing works")
   {
      std::string fileBytes = generateRandomBytes();

      FormHandler formHandler = complexFormHandler(fileBytes);

      RequestParser parser;
      parser.setFormHandler(formHandler);

      std::string requestStr = complexRequest(fileBytes);
      Request request;

      RequestParser::status status = parser.parse(request, requestStr.c_str(), requestStr.c_str() + requestStr.size());
      REQUIRE(status == RequestParser::headers_parsed);

      status = parser.parse(request, requestStr.c_str(), requestStr.c_str() + requestStr.size());
      REQUIRE(status == RequestParser::form_complete);
   }

   test_that("Long, complicated form parsing works, one byte at a time")
   {
      std::string fileBytes = generateRandomBytes();

      FormHandler formHandler = complexFormHandler(fileBytes);

      RequestParser parser;
      parser.setFormHandler(formHandler);

      std::string requestStr = complexRequest(fileBytes);
      Request request;

      RequestParser::status status;
      for (size_t i = 0; i < requestStr.size() - 1; ++i)
      {
         status = parser.parse(request, requestStr.c_str() + i, requestStr.c_str() + i + 1);
         REQUIRE((status == RequestParser::headers_parsed || status == RequestParser::incomplete));

         if (status == RequestParser::headers_parsed)
         {
            // need to pass the same buffer to resume
            i--;
         }
      }

      status = parser.parse(request, requestStr.c_str() + requestStr.size() - 1, requestStr.c_str() + requestStr.size());
      REQUIRE(status == RequestParser::form_complete);
   }

   test_that("Long, complicated form parsing works, random byte boundaries")
   {
      std::string fileBytes = generateRandomBytes();

      FormHandler formHandler = complexFormHandler(fileBytes);

      RequestParser parser;
      parser.setFormHandler(formHandler);

      std::string requestStr = complexRequest(fileBytes);
      Request request;

      RequestParser::status status;
      for (size_t i = 0; i < requestStr.size();)
      {
         size_t byteAmount = rand() % 8192 + 1;
         if (byteAmount > requestStr.size() - i)
            byteAmount = requestStr.size() - i;

         status = parser.parse(request, requestStr.c_str() + i, requestStr.c_str() + i + byteAmount);
         REQUIRE((status == RequestParser::headers_parsed || status == RequestParser::incomplete || status == RequestParser::form_complete));

         if (status == RequestParser::headers_parsed)
         {
            // need to pass the same buffer to resume
            status = parser.parse(request, requestStr.c_str() + i, requestStr.c_str() + i + byteAmount);
            REQUIRE(status == RequestParser::incomplete);
         }
         else if (status == RequestParser::form_complete)
         {
            break;
         }

         i += byteAmount;
      }
   }
}

} // end namespace tests
} // end namespace http
} // end namespace core
} // end namespace rstudio

