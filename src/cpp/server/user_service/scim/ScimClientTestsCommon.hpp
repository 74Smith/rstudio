/*
 * ScimClientTestsCommon.hpp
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

#ifndef SERVER_USER_SERVICE_SCIM_SCIM_CLIENT_TESTS_COMMON_HPP
#define SERVER_USER_SERVICE_SCIM_SCIM_CLIENT_TESTS_COMMON_HPP

#include <algorithm>
#include <boost/algorithm/string.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/DateTime.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include "ScimClient.hpp"
#include "ScimClientErrors.hpp"

namespace rstudio {
namespace server {
namespace user_service {

using namespace rstudio::core;

// Common test data - Response bodies and request bodies
static constexpr const char* responseBody = R"(
{
  "schemas": ["urn:ietf:params:scim:api:messages:2.0:ListResponse"],
  "totalResults": 1,
  "Resources": [
    {
      "id": "4",
      "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": 
      {
        "posixUserName": "testuser"
      }
    }
  ]
})";

static constexpr const char* emptyResponseBody = R"(
{
  "schemas": ["urn:ietf:params:scim:api:messages:2.0:ListResponse"],
  "totalResults": 0,
  "Resources": [
  ]
})";

static constexpr const char* multipleResponseBody = R"(
{
  "schemas": ["urn:ietf:params:scim:api:messages:2.0:ListResponse"],
  "totalResults": 2,
  "Resources": [
    {
      "id": "4",
      "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": 
      {
        "posixUserName": "testuser"
      }
    },
    {
      "id": "5",
      "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": 
      {
        "posixUserName": "testuser2"
      }
    }
  ]
})";

static constexpr const char* responseBodyIncorrectUsername = R"(
{
  "schemas": ["urn:ietf:params:scim:api:messages:2.0:ListResponse"],
  "totalResults": 1,
  "Resources": [
    {
      "id": "4",
      "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": 
      {
        "posixUserName": "testuser2"
      }
    }
  ]
})";

// Group schema responses
static constexpr const char* emptyGroupResponseBody = R"(
{
  "schemas": ["urn:ietf:params:scim:api:messages:2.0:ListResponse"],
  "totalResults": 0,
  "Resources": [
  ]
})";

static constexpr const char* groupExistsResponseBody = R"(
{
  "schemas": ["urn:ietf:params:scim:api:messages:2.0:ListResponse"],
  "totalResults": 1,
  "Resources": [
    {
      "id": "3",
      "meta": {
        "resourceType": "Group",
        "created": "2024-06-25T13:11:15",
        "lastModified": "2024-06-25T13:11:15",
        "location": "/Groups/3",
        "version": "cea2c5deff652a90"
      },
      "displayName": "testgroup",
      "members": [
        {
          "value": "user1",
          "display": "User One"
        }
      ],
      "urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group": {
        "posixGroupId": 2001,
        "posixGroupName": "testgroup"
      }
    }
  ]
})";

static constexpr const char* groupCreatedResponseBody = R"(
{
  "schemas": [
    "urn:ietf:params:scim:schemas:core:2.0:Group",
    "urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group"
  ],
  "id": "3",
  "meta": {
    "resourceType": "Group",
    "created": "2024-06-25T13:11:15",
    "lastModified": "2024-06-25T13:11:15",
    "location": "/Groups/3",
    "version": "cea2c5deff652a90"
  },
  "displayName": "testgroup",
  "members": [
    {
      "value": "testuser",
      "display": "Test User"
    }
  ],
  "urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group": {
    "posixGroupId": 2001,
    "posixGroupName": "testgroup"
  }
})";

static constexpr const char* multipleGroupsResponseBody = R"(
{
  "schemas": ["urn:ietf:params:scim:api:messages:2.0:ListResponse"],
  "totalResults": 2,
  "Resources": [
    {
      "id": "3",
      "displayName": "testgroup"
    },
    {
      "id": "4",
      "displayName": "testgroup"
    }
  ]
})";

// Response body with testuser already in members list
static constexpr const char* groupWithUserResponseBody = R"(
{
  "schemas": ["urn:ietf:params:scim:api:messages:2.0:ListResponse"],
  "totalResults": 1,
  "Resources": [
    {
      "id": "3",
      "displayName": "testgroup",
      "members": [
        {
          "value": "2",
          "display": "Test User"
        }
      ]
    }
  ]
})";

static constexpr const char* responseBodyUserExists = R"(
{
  "schemas": ["urn:ietf:params:scim:api:messages:2.0:ListResponse"],
  "totalResults": 1,
  "Resources": [
   {
      "id": "2",
      "meta": {
         "resourceType": "User",
         "created": "2024-06-25T13:11:15",
         "lastModified": "2024-06-25T13:11:15",
         "location": "/Users/2",
         "version": "cea2c5deff652a90"
      },
      "userName": "testuser@test.com",
      "active": true,
      "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
         "admin": false,
         "posixUserId": 1001,
         "posixUserName": "testuser",
         "homeDirectory": "/home/testuser",
         "locked": false,
         "lastSignIn": ""
      }
   }]
})";

static constexpr const char* reponseBodyCreateUser = R"(
{
  "schemas": [
    "urn:ietf:params:scim:schemas:core:2.0:User",
    "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User"
  ],
  "id": "2",
  "meta": {
    "resourceType": "User",
    "created": "2024-06-25T13:11:15",
    "lastModified": "2024-06-25T13:11:15",
    "location": "/Users/2",
    "version": "cea2c5deff652a90"
  },
  "userName": "testuser@test.com",
  "active": true,
  "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
    "admin": false,
    "posixUserId": 1001,
    "posixUserName": "testuser",
    "homeDirectory": "/home/testuser",
    "locked": false,
    "lastSignIn": ""
  }
}
)";

static constexpr const char* responseBodyOidcUserCreated = R"(
{
   "schemas": [
      "urn:ietf:params:scim:schemas:core:2.0:User",
      "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User"
   ],
   "id": "2",
   "meta": {
      "resourceType": "User",
      "created": "2024-06-25T13:11:15",
      "lastModified": "2024-06-25T13:11:15",
      "location": "/Users/2",
      "version": "cea2c5deff652a90"
   },
   "userName": "test.user@test.com",
   "active": true,
   "emails": [
      {
         "type": "work",
         "primary": true,
         "value": "test.user@test.com"
      }
   ],
   "displayName": "Test User",
   "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
      "admin": false,
      "posixUserId": 1001,
      "posixUserName": "testuser",
      "homeDirectory": "/home/testuser",
      "locked": false,
      "lastSignIn": ""
   }
})";

static constexpr const char* responseBodyOidcUserExists = R"(
{
   "schemas": [
      "urn:ietf:params:scim:schemas:core:2.0:User",
      "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User"
   ],
   "totalResults": 1,
   "Resources": [
      {
         "id": "2",
         "meta": {
            "resourceType": "User",
            "created": "2024-06-25T13:11:15",
            "lastModified": "2024-06-25T13:11:15",
            "location": "/Users/2",
            "version": "cea2c5deff652a90"
         },
         "userName": "test.user@test.com",
         "active": true,
         "emails": [
            {
               "type": "work",
               "primary": true,
               "value": "test.user@test.com"
            }
         ],
         "displayName": "Test User",
         "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
            "admin": false,
            "posixUserId": 1001,
            "posixUserName": "testuser",
            "homeDirectory": "/home/testuser",
            "locked": false,
            "lastSignIn": ""
         }
      }
   ]
})";

// Helper functions
inline std::string encodeFilter(std::string filterString)
{
   boost::replace_all(filterString, " ", "%20");
   boost::replace_all(filterString, "\"", "%22");
   return filterString;
}

inline std::string getGroupFilterUri(const std::string& groupName)
{
   return encodeFilter("/scim/v2/Groups?filter=displayName eq \"" + groupName + "\"");
}

inline std::string getGroupPostBody(const std::string& groupName, const std::string& memberName)
{
   return R"({
  "schemas": [
    "urn:ietf:params:scim:schemas:core:2.0:Group",
    "urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group"
  ],
  "displayName": ")" + groupName + R"(",
  "members": [
    {
      "value": ")" + memberName + R"("
    }
  ]
})";
}

inline std::string getGroupPatchBody(const std::string& memberName)
{
   return R"(
{
   "schemas": ["urn:ietf:params:scim:api:messages:2.0:PatchOp"],
   "Operations": [
      {
         "op": "add",
         "path": "members",
         "value": [
            {
               "value": ")" + memberName + R"("
            }
         ]
      }
   ]
})";
}

// OpenID/SAML request bodies
inline std::string getOidcUserRequestBody(const std::string& email)
{
   return R"(
{
   "schemas": [
      "urn:ietf:params:scim:schemas:core:2.0:User",
      "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User"
   ],
   "userName": ")" + email + R"(",
   "emails": [
      {
         "type": "work",
         "primary": true,
         "value": ")" + email + R"("
      }
   ],
   "displayName": "Test User",
   "active": true,
   "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
      "locked": false
   }
})";
}

inline std::string getOidcUserWithExtensionRequestBody(const std::string& email)
{
   return R"(
{
   "schemas": [
      "urn:ietf:params:scim:schemas:core:2.0:User",
      "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User"
   ],
   "userName": ")" + email + R"(",
   "emails": [
      {
         "type": "work",
         "primary": true,
         "value": ")" + email + R"("
      }
   ],
   "displayName": "Test User",
   "active": true,
   "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
      "posixUserId": 1001,
      "posixUserName": "testuser",
      "homeDirectory": "/home/testuser",
      "locked": false
   }
})";
}

// Common request setup helper functions
inline void expectedGetUserIdRequest(http::Request& expectedGetRequest)
{
   expectedGetRequest.setMethod("GET");
   expectedGetRequest.setUri(
       encodeFilter("/scim/v2/Users?filter=" + std::string(kUserExtSchema) +
                    ":posixUserName eq \"testuser\""));
   expectedGetRequest.setHeader("Content-Type", "application/json");
   expectedGetRequest.setHeader("Accept", "application/json");
}

inline void expectedDeleteUserIdRequest(http::Request& expectedGetRequest,
                             const std::string& userId)
{
   expectedGetRequest.setMethod("DELETE");
   expectedGetRequest.setUri(
       encodeFilter("/scim/v2/Users/" + userId));
   expectedGetRequest.setHeader("Content-Type", "application/json");
   expectedGetRequest.setHeader("Accept", "application/json");
}

inline void expectedLockPatchRequest(http::Request& expectedPatchRequest,
                              const std::string& userId,
                              const bool locked)
{
   expectedPatchRequest.setMethod("PATCH");
   expectedPatchRequest.setUri("/scim/v2/Users/" + userId);
   expectedPatchRequest.setHeader("Content-Type", "application/json");
   expectedPatchRequest.setHeader("Accept", "application/json");
   const std::string lockedString = locked ? "true" : "false";
   expectedPatchRequest.setBody(R"({
   "schemas": ["urn:ietf:params:scim:api:messages:2.0:PatchOp"],
   "Operations": [
      {
         "op": "replace",
         "path": ")" + std::string(kUserExtSchema) + R"(:locked",
         "value": )" + lockedString + R"(
      }
   ]
})");
}

inline void expectedAdminPatchRequest(http::Request& expectedPatchRequest,
                              const std::string& userId,
                              const bool admin)
{
   expectedPatchRequest.setMethod("PATCH");
   expectedPatchRequest.setUri("/scim/v2/Users/" + userId);
   expectedPatchRequest.setHeader("Content-Type", "application/json");
   expectedPatchRequest.setHeader("Accept", "application/json");
   const std::string adminString = admin ? "true" : "false";
   expectedPatchRequest.setBody(R"({
   "schemas": ["urn:ietf:params:scim:api:messages:2.0:PatchOp"],
   "Operations": [
      {
         "op": "replace",
         "path": ")" + std::string(kUserExtSchema) + R"(:admin",
         "value": )" + adminString + R"(
      }
   ]
})");
}

inline void expectedLastSignInRequest(http::Request& expectedPatchRequest,
                              const std::string& userId,
                              const boost::posix_time::ptime& signInTime)
{
   expectedPatchRequest.setMethod("PATCH");
   expectedPatchRequest.setUri("/scim/v2/Users/" + userId);
   expectedPatchRequest.setHeader("Content-Type", "application/json");
   expectedPatchRequest.setHeader("Accept", "application/json");
   std::string time = date_time::format(signInTime, date_time::kIso8601Format);
   expectedPatchRequest.setBody(R"(
{
  "schemas": ["urn:ietf:params:scim:api:messages:2.0:PatchOp"],
  "Operations": [
    {
      "op": "replace",
      "value": {
         ")" + std::string(kUserExtSchema) +
                               R"(": {
            "lastSignIn": ")" + time +
                               R"("
         }
      }
    }
  ]
})");
}

inline void expectedGetUserRequest(http::Request& expectedGetRequest,
                           const std::string& username)
{
   expectedGetRequest.setMethod("GET");
   expectedGetRequest.setUri(
       encodeFilter("/scim/v2/Users?filter=userName eq \"" + username + "\""));
   expectedGetRequest.setHeader("Content-Type", "application/json");
   expectedGetRequest.setHeader("Accept", "application/json");
}

inline void expectedPostUserRequest(http::Request& expectedPostRequest,
                            const std::string& username)
{
   expectedPostRequest.setMethod("POST");
   expectedPostRequest.setUri("/scim/v2/Users");
   expectedPostRequest.setHeader("Content-Type", "application/json");
   expectedPostRequest.setHeader("Accept", "application/json");
   expectedPostRequest.setBody(R"(
{
  "schemas": ["urn:ietf:params:scim:schemas:core:2.0:User", ")" +
                              std::string(kUserExtSchema) + R"("],
  "userName": ")" + username + R"(",
  "active": true,
   ")" + std::string(kUserExtSchema) +
                              R"(": {
      "locked": false
   }
})");
}

inline void expectedPatchUserRequest(http::Request& expectedPatchRequest)
{
   expectedPatchRequest.setMethod("PATCH");
   expectedPatchRequest.setUri("/scim/v2/Users/2");
   expectedPatchRequest.setHeader("Content-Type", "application/json");
   expectedPatchRequest.setHeader("Accept", "application/json");
}

inline void expectedGetGroupRequest(http::Request& expectedGetRequest,
                          const std::string& groupName)
{
   expectedGetRequest.setMethod("GET");
   expectedGetRequest.setUri(
       encodeFilter("/scim/v2/Groups?filter=displayName eq \"" + groupName + "\""));
   expectedGetRequest.setHeader("Content-Type", "application/json");
   expectedGetRequest.setHeader("Accept", "application/json");
}

inline void expectedCreateGroupRequest(http::Request& expectedPostRequest,
                             const std::string& groupName,
                             const std::string& memberName)
{
   expectedPostRequest.setMethod("POST");
   expectedPostRequest.setUri("/scim/v2/Groups");
   expectedPostRequest.setHeader("Content-Type", "application/json");
   expectedPostRequest.setHeader("Accept", "application/json");
   expectedPostRequest.setBody(R"({
  "schemas": [
    "urn:ietf:params:scim:schemas:core:2.0:Group",
    "urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group"
  ],
  "displayName": ")" + groupName + R"(",
  "members": [
    {
      "value": ")" + memberName + R"("
    }
  ]
})");
}

inline void expectedPatchGroupRequest(http::Request& expectedPatchRequest,
                            const std::string& groupId,
                            const std::string& memberName)
{
   expectedPatchRequest.setMethod("PATCH");
   expectedPatchRequest.setUri("/scim/v2/Groups/" + groupId);
   expectedPatchRequest.setHeader("Content-Type", "application/json");
   expectedPatchRequest.setHeader("Accept", "application/json");
   expectedPatchRequest.setBody(R"(
{
   "schemas": ["urn:ietf:params:scim:api:messages:2.0:PatchOp"],
   "Operations": [
      {
         "op": "add",
         "path": "members",
         "value": [
            {
               "value": ")" + memberName + R"("
            }
         ]
      }
   ]
})");
}

} // namespace user_service
} // namespace server
} // namespace rstudio

#endif // SERVER_USER_SERVICE_SCIM_SCIM_CLIENT_TESTS_COMMON_HPP
