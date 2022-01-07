/*
 * SAMLConstants.hpp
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

#ifndef SERVER_SAML_CONSTANTS_HPP
#define SERVER_SAML_CONSTANTS_HPP

#define kSamlNameIdFormatUnspecified  "unspecified"
#define kSamlNameIdFormatEmailAddress "emailaddress"
#define kSamlNameIdFormatPersistent   "persistent"
#define kSamlNameIdFormatTransient    "transient"

#define kSamlSsoInitiationIdp         "idp"
#define kSamlSsoInitiationSp          "sp"

#define kSamlRequestSigningSha1       "sha1"
#define kSamlRequestSigningSha256     "sha256"
#define kSamlRequestSigningSha512     "sha512"

#define kSamlNameId                   "NameID"

#endif // SERVER_SAML_CONSTANTS_HPP
