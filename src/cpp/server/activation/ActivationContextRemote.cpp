/*
 * ActivationContextRemote.cpp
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

#include "ActivationContextRemote.hpp"

#include <limelm/TurboFloat.h>

#include "limelm-config.h"

namespace rstudio {
namespace activation {

ActivationContextRemote::ActivationContextRemote()
{
}

ActivationContextRemote::~ActivationContextRemote()
{
}

uint32_t ActivationContextRemote::obtainHandle()
{
   uint32_t handle = ::TF_GetHandle(LIMELM_VERSION_GUID);
   if (handle == 0)
   {
      // if we still don't have a handle, emit an error for attribution in
      // downstream failures
      reportError("obtaining handle", TF_E_INVALID_HANDLE);
   }
   return handle;
}

HRESULT ActivationContextRemote::pdetsFromPath(const char* path)
{
   return ::TF_PDetsFromPath(path);
}

std::string ActivationContextRemote::errorMessage(HRESULT status)
{
   return "";
}

int ActivationContextRemote::getFeatureValue(
      const char* name, char* buffer, int bufSize)
{
   return 0;
}

std::string ActivationContextRemote::getProductKey()
{
   return "";
}

} // namespace rstudio
} // namespace activation

