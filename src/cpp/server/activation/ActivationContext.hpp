/*
 * ActivationContext.hpp
 *
 * Copyright (C) 2009-16 by RStudio, Inc.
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

#ifndef RSTUDIO_ACTIVATION_CONTEXT_HPP
#define RSTUDIO_ACTIVATION_CONTEXT_HPP

#include <string>
#include <core/json/Json.hpp>

typedef int32_t HRESULT;
typedef unsigned int uint32_t;

namespace rstudio {
namespace activation {

class ActivationContext : public boost::noncopyable 
{
public:
   bool loadData(const core::FilePath& dataDir);
   virtual ~ActivationContext();

protected: 
   uint32_t handle();
   int reportError(const std::string& action, HRESULT hr);
   std::string getLicenseField(const std::string& name,
                               const std::string& defaultValue = std::string());
   double expirationTime();
   std::string computeActivatedStatus(bool toLower = false);
   void reportActivatedStatus();
   core::json::Object buildActivatedStatus();

   template <typename T>
   void printField(const std::string& name, const T& value)
   {
      std::cout << name << ": " << value << std::endl;
   }

   void maybePrintLicenseField(const std::string& name);
   void maybeAddLicenseField(const std::string& name, 
         core::json::Object* pStatusJson);

   virtual uint32_t obtainHandle() = 0;
   virtual HRESULT pdetsFromPath(const char* path) = 0;
   virtual int getFeatureValue(const char* name, char* buffer, int bufSize) = 0;
   virtual std::string errorMessage(HRESULT status) = 0;
   virtual std::string getProductKey() = 0;

private:
   uint32_t handle_;
};

} // namespace rstudio
} // namespace activation

#endif

