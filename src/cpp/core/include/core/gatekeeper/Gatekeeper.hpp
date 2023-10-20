/*
 * Gatekeeper.hpp
 *
 * Copyright (C) 2023 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#ifndef CORE_GATEKEEPER_HPP
#define CORE_GATEKEEPER_HPP

#include <core/activation/LicenseState.hpp>

namespace rstudio {
namespace core {
namespace gatekeeper {

class LicenseInterface
{
 public:
   virtual ~LicenseInterface() {}

   virtual activation::LicenseEdition getLicenseEdition() = 0;
};

class Gatekeeper
{
 public:
   Gatekeeper();
   virtual ~Gatekeeper();

   std::string getLicenseEditionFeatureString(activation::EditionFeature feature);
   bool isFeatureAllowed(activation::EditionFeature feature, bool logWarning);
   std::string getFeatureRestrictedWarning(
       activation::EditionFeature feature, activation::LicenseEdition minimumRequiredEdition);

 protected:
   std::unique_ptr<LicenseInterface> m_license;
};

} // namespace gatekeeper
} // namespace core
} // namespace rstudio

#endif // CORE_GATEKEEPER_HPP
