/*
 * tests.rs
 *
 * Copyright (C) 2023 by Posit Software, PBC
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

use super::*;

extern crate serial_test;

use httpmock::prelude::*;
use libnss::interop::NssStatus;
use serde_json::json;

/*
Using the parking_lot crate here because we need a mutex that
doesn't poison when a thread panics, since we might expect unit
tests to panic on failure and we don't want other tests to fail
*/
use serial_test::serial;

lazy_static! {
    // Set up a mutex for synchronizing use of the base url
    static ref USERS_ALL_RESPONSE_BODY_FOUND: serde_json::Value = json!(
        {
            "schemas": [
                "urn:ietf:params:scim:api:messages:2.0:ListResponse"
            ],
            "totalResults": 2,
            "startIndex": 0,
            "itemsPerPage": 2,
            "Resources": [
                {
                    "schemas": [
                        "urn:ietf:params:scim:schemas:core:2.0:User",
                        "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User"
                    ],
                    "id": "6d898581-289d-4a89-92f0-e27ffecfcfb0",
                    "meta": {
                        "resourceType": "User",
                        "created": "2023-06-21T15:55:30",
                        "lastModified": "2023-06-21T15:55:30",
                        "location": "/Users/6d898581-289d-4a89-92f0-e27ffecfcfb0",
                        "version": "W/\"63b9b6bbbe9a37c46fc0d5a9bab7d3b75b2bb55a\""
                    },
                    "userName": "test.user@okta.local",
                    "displayName": "Test User",
                    "active": true,
                    "emails": [
                        {
                            "value": "test.user@okta.local",
                            "type": "work",
                            "primary": true
                        }
                    ],
                    "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
                        "admin": false,
                        "posixUserId": 1001,
                        "posixUserName": "test.user"
                    }
                },
                {
                    "schemas": [
                        "urn:ietf:params:scim:schemas:core:2.0:User",
                        "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User"
                    ],
                    "id": "6d898581-289d-4a89-92f0-e27ffecfcfb0",
                    "meta": {
                        "resourceType": "User 2",
                        "created": "2023-06-21T15:55:30",
                        "lastModified": "2023-06-21T15:55:30",
                        "location": "/Users/6d898581-289d-4a89-92f0-e27ffecfcfb0",
                        "version": "W/\"63b9b6bbbe9a37c46fc0d5a9bab7d3b75b2bb55a\""
                    },
                    "userName": "test.user2@okta.local",
                    "displayName": "Test User 2",
                    "active": true,
                    "emails": [
                        {
                            "value": "test.user2@okta.local",
                            "type": "work",
                            "primary": true
                        }
                    ],
                    "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
                        "admin": false,
                        "posixUserId": 1002,
                        "posixUserName": "test.user2"
                    }
                }
            ]
        }
    );

    static ref USER_1001_RESPONSE_BODY_FOUND: serde_json::Value = json!(
        {
            "schemas": [
                "urn:ietf:params:scim:api:messages:2.0:ListResponse"
            ],
            "totalResults": 1,
            "startIndex": 0,
            "itemsPerPage": 1,
            "Resources": [
                {
                    "schemas": [
                        "urn:ietf:params:scim:schemas:core:2.0:User",
                        "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User"
                    ],
                    "id": "6d898581-289d-4a89-92f0-e27ffecfcfb0",
                    "meta": {
                        "resourceType": "User",
                        "created": "2023-06-21T15:55:30",
                        "lastModified": "2023-06-21T15:55:30",
                        "location": "/Users/6d898581-289d-4a89-92f0-e27ffecfcfb0",
                        "version": "W/\"63b9b6bbbe9a37c46fc0d5a9bab7d3b75b2bb55a\""
                    },
                    "userName": "test.user@okta.local",
                    "displayName": "Test User",
                    "active": true,
                    "emails": [
                        {
                            "value": "test.user@okta.local",
                            "type": "work",
                            "primary": true
                        }
                    ],
                    "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
                        "admin": false,
                        "posixUserId": 1001,
                        "posixUserName": "test.user"
                    }
                }
            ]
        }
    );

    static ref USER_RESPONSE_BODY_EMPTY: serde_json::Value = json!(
        {
            "schemas": [
                "urn:ietf:params:scim:api:messages:2.0:ListResponse"
            ],
            "totalResults": 0,
            "startIndex": 0,
            "itemsPerPage": 0,
        }
    );

    static ref GROUP_ALL_RESPONSE_BODY_FOUND: serde_json::Value = json!(
        {
            "schemas": [
                "urn:ietf:params:scim:api:messages:2.0:ListResponse"
            ],
            "totalResults": 2,
            "startIndex": 1,
            "itemsPerPage": 2,
            "Resources": [
                {
                    "schemas": [
                        "urn:ietf:params:scim:schemas:core:2.0:User",
                        "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User"
                    ],
                    "id": "6d898581-289d-4a89-92f0-e27ffecfcfb0",
                    "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
                        "posixUserId": 1001,
                        "posixUserName": "test.user"
                    }
                },
                {
                    "schemas": [
                        "urn:ietf:params:scim:schemas:core:2.0:User",
                        "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User"
                    ],
                    "id": "6a572f0c-9808-44f1-b0b0-8f5caa4efa16",
                    "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
                        "posixUserId": 1002,
                        "posixUserName": "test.user2"
                    }
                }
            ]
        }
    );

    static ref GROUP_1001_RESPONSE_BODY_FOUND: serde_json::Value = json!(
        {
            "schemas": [
                "urn:ietf:params:scim:api:messages:2.0:ListResponse"
            ],
            "totalResults": 1,
            "startIndex": 1,
            "itemsPerPage": 1,
            "Resources": [
                {
                    "schemas": [
                        "urn:ietf:params:scim:schemas:core:2.0:User",
                        "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User"
                    ],
                    "id": "6d898581-289d-4a89-92f0-e27ffecfcfb0",
                    "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
                        "posixUserId": 1001,
                        "posixUserName": "test.user"
                    }
                }
            ]
        }
    );

    static ref GROUP_RESPONSE_BODY_EMPTY: serde_json::Value = json!(
        {
            "schemas": [
                "urn:ietf:params:scim:api:messages:2.0:ListResponse"
            ],
            "totalResults": 0,
            "startIndex": 0,
            "itemsPerPage": 0,
        }
    );

    static ref SHADOW_ALL_RESPONSE_BODY_FOUND: serde_json::Value = json!(
        {
            "schemas": [
                "urn:ietf:params:scim:api:messages:2.0:ListResponse"
            ],
            "totalResults": 2,
            "startIndex": 1,
            "itemsPerPage": 2,
            "Resources": [
                {
                    "schemas": [
                        "urn:ietf:params:scim:schemas:core:2.0:User",
                        "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User"
                    ],
                    "id": "6d898581-289d-4a89-92f0-e27ffecfcfb0",
                    "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
                        "posixUserName": "test.user",
                        "shadowPassword": "$6$/dc1OxkCC7ZFn4D/$Dglw6wcqOGSiWi3TPCVfPY/oWgdRlUXJly0fxnBNwSgxoE9r3ko48.c47ALyEtkMCjr3sUSEMiWdIY4SIIQ2G/"
                    }
                },
                {
                    "schemas": [
                        "urn:ietf:params:scim:schemas:core:2.0:User",
                        "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User"
                    ],
                    "id": "6a572f0c-9808-44f1-b0b0-8f5caa4efa16",
                    "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
                        "posixUserName": "test.user2",
                        "shadowPassword": "$6$BfklMZP8SRk86dIC$U7gKtO6lntcREmaMfL9GZaEyYUDU5FYQhimFToKc1Rlh6wa8JiEOdGA4koMf/X6wgsoFLtbqbjrV5GZSwiF.P1"
                    }
                }
            ]
        }
    );

    static ref SHADOW_1001_RESPONSE_BODY_FOUND: serde_json::Value = json!(
        {
            "schemas": [
                "urn:ietf:params:scim:api:messages:2.0:ListResponse"
            ],
            "totalResults": 2,
            "startIndex": 1,
            "itemsPerPage": 2,
            "Resources": [
                {
                    "schemas": [
                        "urn:ietf:params:scim:schemas:core:2.0:User",
                        "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User"
                    ],
                    "id": "6d898581-289d-4a89-92f0-e27ffecfcfb0",
                    "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
                        "posixUserName": "test.user",
                        "shadowPassword": "$6$/dc1OxkCC7ZFn4D/$Dglw6wcqOGSiWi3TPCVfPY/oWgdRlUXJly0fxnBNwSgxoE9r3ko48.c47ALyEtkMCjr3sUSEMiWdIY4SIIQ2G/"
                    }
                }
            ]
        }
    );

    static ref SHADOW_RESPONSE_BODY_EMPTY: serde_json::Value = json!(
        {
            "schemas": [
                "urn:ietf:params:scim:api:messages:2.0:ListResponse"
            ],
            "totalResults": 0,
            "startIndex": 0,
            "itemsPerPage": 0,
        }
    );
}

fn set_url(mock_server_base_url: String) {
    let mut url = BASE_URL.write().unwrap();
    *url = Some(Url::parse(&(mock_server_base_url + "/Users")).unwrap());
}

#[test]
#[serial]
fn test_passwd_get_all_entries_valid_data() {
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/Users")
            .query_param("filter", format!("{}:posixUserId ne -1", SCHEMA));
        then.status(200)
            .header("content-type", "application/json")
            .json_body(USERS_ALL_RESPONSE_BODY_FOUND.clone());
    });

    set_url(mock_server.base_url());
    let response = match <PwbPassword as PasswdHooks>::get_all_entries() {
        Response::Success(entries) => {
            assert_eq!(entries.len(), 2);
            let user = entries.iter().find(|e| e.name == "test.user").unwrap();
            assert_eq!(user.name, "test.user");
            assert_eq!(user.passwd, "x");
            assert_eq!(user.uid, 1001);
            assert_eq!(user.gid, 1001);
            assert_eq!(user.gecos, "Test User");
            assert_eq!(user.dir, "/home/test.user");
            assert_eq!(user.shell, "/bin/bash");
            let user2 = entries.iter().find(|e| e.name == "test.user2").unwrap();
            assert_eq!(user2.name, "test.user2");
            assert_eq!(user2.passwd, "x");
            assert_eq!(user2.uid, 1002);
            assert_eq!(user2.gid, 1002);
            assert_eq!(user2.gecos, "Test User 2");
            assert_eq!(user2.dir, "/home/test.user2");
            assert_eq!(user2.shell, "/bin/bash");
            NssStatus::Success
        }
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Success);

    mock_request.assert();
}

#[test]
#[serial]
fn test_passwd_get_all_entries_empty_response() {
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/Users")
            .query_param("filter", format!("{}:posixUserId ne -1", SCHEMA));
        then.status(200)
            .header("content-type", "application/json")
            .json_body(USER_RESPONSE_BODY_EMPTY.clone());
    });

    set_url(mock_server.base_url());
    let response = match <PwbPassword as PasswdHooks>::get_all_entries() {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::NotFound);

    mock_request.assert();
}

#[test]
#[serial]
fn test_passwd_get_all_entries_404_not_found() {
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/Users")
            .query_param("filter", format!("{}:posixUserId ne -1", SCHEMA));
        then.status(404);
    });

    set_url(mock_server.base_url());
    let response = match <PwbPassword as PasswdHooks>::get_all_entries() {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Unavail);
    mock_request.assert();
}

#[test]
#[serial]
fn test_passwd_get_entry_by_uid_found() {
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/Users")
            .query_param("filter", format!("{}:posixUserId eq 1001", SCHEMA));
        then.status(200)
            .json_body(USER_1001_RESPONSE_BODY_FOUND.clone());
    });

    set_url(mock_server.base_url());
    let response = match <PwbPassword as PasswdHooks>::get_entry_by_uid(1001) {
        Response::Success(entry) => {
            assert_eq!(entry.name, "test.user");
            assert_eq!(entry.passwd, "x");
            assert_eq!(entry.uid, 1001);
            assert_eq!(entry.gid, 1001);
            assert_eq!(entry.gecos, "Test User");
            assert_eq!(entry.dir, "/home/test.user");
            assert_eq!(entry.shell, "/bin/bash");
            NssStatus::Success
        }
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Success);
    mock_request.assert();
}

#[test]
#[serial]
fn test_passwd_get_entry_by_uid_empty_response() {
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/Users")
            .query_param("filter", format!("{}:posixUserId eq 1002", SCHEMA));
        then.status(200).json_body(USER_RESPONSE_BODY_EMPTY.clone());
    });

    set_url(mock_server.base_url());
    let response = match <PwbPassword as PasswdHooks>::get_entry_by_uid(1002) {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::NotFound);
    mock_request.assert();
}

#[test]
#[serial]
fn test_passwd_get_entry_by_uid_404_not_found() {
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/Users")
            .query_param("filter", format!("{}:posixUserId eq 1001", SCHEMA));
        then.status(404);
    });

    set_url(mock_server.base_url());
    let response = match <PwbPassword as PasswdHooks>::get_entry_by_uid(1001) {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Unavail);
    mock_request.assert();
}

#[test]
#[serial]
fn test_passwd_get_entry_by_user_name_found() {
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/Users")
            .query_param("filter", "userName eq \"test.user@okta.local\"");
        then.status(200)
            .json_body(USER_1001_RESPONSE_BODY_FOUND.clone());
    });

    set_url(mock_server.base_url());
    let response =
        match <PwbPassword as PasswdHooks>::get_entry_by_name("test.user@okta.local".to_owned()) {
            Response::Success(entry) => {
                assert_eq!(entry.name, "test.user");
                assert_eq!(entry.passwd, "x");
                assert_eq!(entry.uid, 1001);
                assert_eq!(entry.gid, 1001);
                assert_eq!(entry.gecos, "Test User");
                assert_eq!(entry.dir, "/home/test.user");
                assert_eq!(entry.shell, "/bin/bash");
                NssStatus::Success
            }
            response => response.to_status(),
        };

    assert_eq!(response, NssStatus::Success);
    mock_request.assert();
}

#[test]
#[serial]
fn test_passwd_get_entry_by_user_name_empty_response() {
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/Users")
            .query_param("filter", "userName eq \"test.user@okta.local\"");
        then.status(200).json_body(USER_RESPONSE_BODY_EMPTY.clone());
    });

    set_url(mock_server.base_url());
    let response =
        match <PwbPassword as PasswdHooks>::get_entry_by_name("test.user@okta.local".to_owned()) {
            response => response.to_status(),
        };

    assert_eq!(response, NssStatus::NotFound);
    mock_request.assert();
}

#[test]
#[serial]
fn test_passwd_get_entry_by_user_name_404_not_found() {
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/Users")
            .query_param("filter", "userName eq \"test.user@okta.local\"");
        then.status(404);
    });

    set_url(mock_server.base_url());
    let response =
        match <PwbPassword as PasswdHooks>::get_entry_by_name("test.user@okta.local".to_owned()) {
            response => response.to_status(),
        };

    assert_eq!(response, NssStatus::Unavail);
    mock_request.assert();
}

#[test]
#[serial]
fn test_passwd_get_entry_by_posix_name_found() {
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET).path("/Users").query_param(
            "filter",
            format!("{}:posixUserName eq \"test.user\"", SCHEMA),
        );
        then.status(200)
            .json_body(USER_1001_RESPONSE_BODY_FOUND.clone());
    });

    set_url(mock_server.base_url());
    let response = match <PwbPassword as PasswdHooks>::get_entry_by_name("test.user".to_owned()) {
        Response::Success(entry) => {
            assert_eq!(entry.name, "test.user");
            assert_eq!(entry.passwd, "x");
            assert_eq!(entry.uid, 1001);
            assert_eq!(entry.gid, 1001);
            assert_eq!(entry.gecos, "Test User");
            assert_eq!(entry.dir, "/home/test.user");
            assert_eq!(entry.shell, "/bin/bash");
            NssStatus::Success
        }
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Success);
    mock_request.assert();
}

#[test]
#[serial]
fn test_passwd_get_entry_by_posix_name_empty_response() {
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET).path("/Users").query_param(
            "filter",
            format!("{}:posixUserName eq \"test.user\"", SCHEMA),
        );
        then.status(200).json_body(USER_RESPONSE_BODY_EMPTY.clone());
    });

    set_url(mock_server.base_url());
    let response = match <PwbPassword as PasswdHooks>::get_entry_by_name("test.user".to_owned()) {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::NotFound);
    mock_request.assert();
}

#[test]
#[serial]
fn test_passwd_get_entry_by_posix_name_404_not_found() {
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET).path("/Users").query_param(
            "filter",
            SCHEMA.to_owned() + ":posixUserName eq \"test.user\"",
        );
        then.status(404);
    });

    set_url(mock_server.base_url());
    let response = match <PwbPassword as PasswdHooks>::get_entry_by_name("test.user".to_owned()) {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Unavail);
    mock_request.assert();
}

#[test]
#[serial]
fn test_group_get_all_entries_found() {
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/Users")
            .query_param(
                "attributes",
                format!("{}:posixUserName,{}:posixUserId", SCHEMA, SCHEMA),
            )
            .query_param("filter", format!("{}:posixUserId ne -1", SCHEMA));
        then.status(200)
            .json_body(GROUP_ALL_RESPONSE_BODY_FOUND.clone());
    });

    set_url(mock_server.base_url());
    let response = match <PwbGroup as GroupHooks>::get_all_entries() {
        Response::Success(entries) => {
            assert_eq!(entries.len(), 2);
            let group1 = entries.iter().find(|e| e.name == "test.user").unwrap();
            assert_eq!(group1.name, "test.user");
            assert_eq!(group1.gid, 1001);
            assert!(group1.members.is_empty());
            assert_eq!(group1.passwd, "x");
            let group2 = entries.iter().find(|e| e.name == "test.user2").unwrap();
            assert_eq!(group2.name, "test.user2");
            assert_eq!(group2.gid, 1002);
            assert!(group2.members.is_empty());
            assert_eq!(group2.passwd, "x");

            NssStatus::Success
        }
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Success);
    mock_request.assert();
}

#[test]
#[serial]
fn test_group_get_all_entries_empty_response() {
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/Users")
            .query_param(
                "attributes",
                format!("{}:posixUserName,{}:posixUserId", SCHEMA, SCHEMA),
            )
            .query_param("filter", format!("{}:posixUserId ne -1", SCHEMA));
        then.status(200)
            .json_body(GROUP_RESPONSE_BODY_EMPTY.clone());
    });

    set_url(mock_server.base_url());
    let response = match <PwbGroup as GroupHooks>::get_all_entries() {
        response => response.to_status(),
    };

    mock_request.assert();
    assert_eq!(response, NssStatus::NotFound);
}

#[test]
#[serial]
fn test_group_get_all_entries_404_not_found() {
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/Users")
            .query_param(
                "attributes",
                format!("{}:posixUserName,{}:posixUserId", SCHEMA, SCHEMA),
            )
            .query_param("filter", format!("{}:posixUserId ne -1", SCHEMA));
        then.status(404);
    });

    set_url(mock_server.base_url());
    let response = match <PwbGroup as GroupHooks>::get_all_entries() {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Unavail);
    mock_request.assert();
}

#[test]
#[serial]
fn test_group_get_entry_by_gid_found() {
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/Users")
            .query_param("filter", format!("{}:posixUserId eq 1001", SCHEMA))
            .query_param(
                "attributes",
                format!("{}:posixUserName,{}:posixUserId", SCHEMA, SCHEMA),
            );
        then.status(200)
            .json_body(GROUP_1001_RESPONSE_BODY_FOUND.clone());
    });

    set_url(mock_server.base_url());
    let response = match <PwbGroup as GroupHooks>::get_entry_by_gid(1001) {
        Response::Success(entry) => {
            assert_eq!(entry.name, "test.user");
            assert_eq!(entry.gid, 1001);
            assert!(entry.members.is_empty());
            assert_eq!(entry.passwd, "x");
            NssStatus::Success
        }
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Success);
    mock_request.assert();
}

#[test]
#[serial]
fn test_group_get_entry_by_gid_empty_response() {
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/Users")
            .query_param("filter", format!("{}:posixUserId eq 1001", SCHEMA))
            .query_param(
                "attributes",
                format!("{}:posixUserName,{}:posixUserId", SCHEMA, SCHEMA),
            );
        then.status(200)
            .json_body(GROUP_RESPONSE_BODY_EMPTY.clone());
    });

    set_url(mock_server.base_url());
    let response = match <PwbGroup as GroupHooks>::get_entry_by_gid(1001) {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::NotFound);
    mock_request.assert();
}

#[test]
#[serial]
fn test_group_get_entry_by_gid_404_not_found() {
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/Users")
            .query_param("filter", format!("{}:posixUserId eq 1001", SCHEMA))
            .query_param(
                "attributes",
                format!("{}:posixUserName,{}:posixUserId", SCHEMA, SCHEMA),
            );
        then.status(404);
    });

    set_url(mock_server.base_url());
    let response = match <PwbGroup as GroupHooks>::get_entry_by_gid(1001) {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Unavail);
    mock_request.assert();
}

#[test]
#[serial]
fn test_group_get_entry_by_name_found() {
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/Users")
            .query_param(
                "filter",
                format!("{}:posixUserName eq \"test.user\"", SCHEMA),
            )
            .query_param(
                "attributes",
                format!("{}:posixUserName,{}:posixUserId", SCHEMA, SCHEMA),
            );
        then.status(200)
            .json_body(GROUP_1001_RESPONSE_BODY_FOUND.clone());
    });

    set_url(mock_server.base_url());
    let response = match <PwbGroup as GroupHooks>::get_entry_by_name("test.user".to_owned()) {
        Response::Success(entry) => {
            assert_eq!(entry.name, "test.user");
            assert_eq!(entry.gid, 1001);
            assert!(entry.members.is_empty());
            assert_eq!(entry.passwd, "x");
            NssStatus::Success
        }
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Success);
    mock_request.assert();
}

#[test]
#[serial]
fn test_group_get_entry_by_name_empty_response() {
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/Users")
            .query_param(
                "filter",
                format!("{}:posixUserName eq \"test.user\"", SCHEMA),
            )
            .query_param(
                "attributes",
                format!("{}:posixUserName,{}:posixUserId", SCHEMA, SCHEMA),
            );
        then.status(200)
            .json_body(GROUP_RESPONSE_BODY_EMPTY.clone());
    });

    set_url(mock_server.base_url());
    let response = match <PwbGroup as GroupHooks>::get_entry_by_name("test.user".to_owned()) {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::NotFound);
    mock_request.assert();
}

#[test]
#[serial]
fn test_group_get_entry_by_name_404_not_found() {
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/Users")
            .query_param(
                "filter",
                format!("{}:posixUserName eq \"test.user\"", SCHEMA),
            )
            .query_param(
                "attributes",
                format!("{}:posixUserName,{}:posixUserId", SCHEMA, SCHEMA),
            );
        then.status(404);
    });

    set_url(mock_server.base_url());
    let response = match <PwbGroup as GroupHooks>::get_entry_by_name("test.user".to_owned()) {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Unavail);
    mock_request.assert();
}

#[test]
#[serial]
fn test_shadow_get_all_entries_found() {
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/Users")
            .query_param(
                "attributes",
                format!("{}:posixUserName,{}:shadowPassword", SCHEMA, SCHEMA),
            )
            .query_param("filter", format!("{}:posixUserId ne -1", SCHEMA));
        then.status(200)
            .json_body(SHADOW_ALL_RESPONSE_BODY_FOUND.clone());
    });

    set_url(mock_server.base_url());
    let response = match <PwbShadow as ShadowHooks>::get_all_entries() {
        Response::Success(entries) => {
            assert_eq!(entries.len(), 2);
            let shadow1 = entries.iter().find(|e| e.name == "test.user").unwrap();
            assert_eq!(shadow1.name, "test.user");
            assert_eq!(shadow1.passwd, "$6$/dc1OxkCC7ZFn4D/$Dglw6wcqOGSiWi3TPCVfPY/oWgdRlUXJly0fxnBNwSgxoE9r3ko48.c47ALyEtkMCjr3sUSEMiWdIY4SIIQ2G/");
            assert_eq!(shadow1.last_change, 19046);
            assert_eq!(shadow1.change_min_days, 0);
            assert_eq!(shadow1.change_max_days, 99999);
            assert_eq!(shadow1.change_warn_days, 7);
            assert_eq!(shadow1.change_inactive_days, -1);
            assert_eq!(shadow1.expire_date, -1);
            assert_eq!(shadow1.reserved, u64::MAX);
            let shadow2 = entries.iter().find(|e| e.name == "test.user2").unwrap();
            assert_eq!(shadow2.name, "test.user2");
            assert_eq!(shadow2.passwd, "$6$BfklMZP8SRk86dIC$U7gKtO6lntcREmaMfL9GZaEyYUDU5FYQhimFToKc1Rlh6wa8JiEOdGA4koMf/X6wgsoFLtbqbjrV5GZSwiF.P1");
            assert_eq!(shadow2.last_change, 19046);
            assert_eq!(shadow2.change_min_days, 0);
            assert_eq!(shadow2.change_max_days, 99999);
            assert_eq!(shadow2.change_warn_days, 7);
            assert_eq!(shadow2.change_inactive_days, -1);
            assert_eq!(shadow2.expire_date, -1);
            assert_eq!(shadow2.reserved, u64::MAX);
            NssStatus::Success
        }
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Success);
    mock_request.assert();
}

#[test]
#[serial]
fn test_shadow_get_all_entries_empty_response() {
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/Users")
            .query_param(
                "attributes",
                format!("{}:posixUserName,{}:shadowPassword", SCHEMA, SCHEMA),
            )
            .query_param("filter", format!("{}:posixUserId ne -1", SCHEMA));
        then.status(200)
            .json_body(SHADOW_RESPONSE_BODY_EMPTY.clone());
    });

    set_url(mock_server.base_url());
    let response = match <PwbShadow as ShadowHooks>::get_all_entries() {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::NotFound);
    mock_request.assert();
}

#[test]
#[serial]
fn test_shadow_get_all_entries_404_not_found() {
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/Users")
            .query_param(
                "attributes",
                format!("{}:posixUserName,{}:shadowPassword", SCHEMA, SCHEMA),
            )
            .query_param("filter", format!("{}:posixUserId ne -1", SCHEMA));
        then.status(404);
    });

    set_url(mock_server.base_url());
    let response = match <PwbShadow as ShadowHooks>::get_all_entries() {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Unavail);
    mock_request.assert();
}

#[test]
#[serial]
fn test_shadow_get_entry_by_name_found() {
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/Users")
            .query_param(
                "filter",
                format!("{}:posixUserName eq \"test.user\"", SCHEMA),
            )
            .query_param(
                "attributes",
                format!("{}:posixUserName,{}:shadowPassword", SCHEMA, SCHEMA),
            );
        then.status(200)
            .json_body(SHADOW_1001_RESPONSE_BODY_FOUND.clone());
    });

    set_url(mock_server.base_url());
    let response = match <PwbShadow as ShadowHooks>::get_entry_by_name("test.user".to_owned()) {
        Response::Success(shadow) => {
            assert_eq!(shadow.name, "test.user");
            assert_eq!(shadow.passwd, "$6$/dc1OxkCC7ZFn4D/$Dglw6wcqOGSiWi3TPCVfPY/oWgdRlUXJly0fxnBNwSgxoE9r3ko48.c47ALyEtkMCjr3sUSEMiWdIY4SIIQ2G/");
            assert_eq!(shadow.last_change, 19046);
            assert_eq!(shadow.change_min_days, 0);
            assert_eq!(shadow.change_max_days, 99999);
            assert_eq!(shadow.change_warn_days, 7);
            assert_eq!(shadow.change_inactive_days, -1);
            assert_eq!(shadow.expire_date, -1);
            assert_eq!(shadow.reserved, u64::MAX);
            NssStatus::Success
        }
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Success);
    mock_request.assert();
}

#[test]
#[serial]
fn test_shadow_get_entry_by_name_empty_response() {
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/Users")
            .query_param(
                "filter",
                format!("{}:posixUserName eq \"test.user\"", SCHEMA),
            )
            .query_param(
                "attributes",
                format!("{}:posixUserName,{}:shadowPassword", SCHEMA, SCHEMA),
            );
        then.status(200)
            .json_body(SHADOW_RESPONSE_BODY_EMPTY.clone());
    });

    set_url(mock_server.base_url());
    let response = match <PwbShadow as ShadowHooks>::get_entry_by_name("test.user".to_owned()) {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::NotFound);
    mock_request.assert();
}

#[test]
#[serial]
fn test_shadow_get_entry_by_name_404_not_found() {
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/Users")
            .query_param(
                "filter",
                format!("{}:posixUserName eq \"test.user\"", SCHEMA),
            )
            .query_param(
                "attributes",
                format!("{}:posixUserName,{}:shadowPassword", SCHEMA, SCHEMA),
            );
        then.status(404);
    });

    set_url(mock_server.base_url());
    let response = match <PwbShadow as ShadowHooks>::get_entry_by_name("test.user".to_owned()) {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Unavail);
    mock_request.assert();
}

#[test]
#[serial]
fn test_get_users_api_url_no_file() {
    assert_eq!(get_users_api_url(&None), None);
}

fn get_config(conf: &str) -> Option<config::Config> {
    match config::Config::new(conf) {
        Ok(config) => Some(config),
        Err(_) => None,
    }
}

#[test]
#[serial]
fn test_get_users_api_url_invalid_url() {
    let conf = get_config("invalid config");
    assert_eq!(get_users_api_url(&conf), None)
}

#[test]
#[serial]
fn test_get_users_api_url_valid_url() {
    let conf = get_config("server-address=http://localhost");
    assert_eq!(
        get_users_api_url(&conf).unwrap().as_str(),
        "http://localhost/scim/v2/Users"
    );
}

#[test]
#[serial]
fn test_get_users_api_url_valid_url_with_trailing_slash() {
    let conf = get_config("server-address=http://localhost/");
    assert_eq!(
        get_users_api_url(&conf).unwrap().as_str(),
        "http://localhost/scim/v2/Users"
    );
}

#[test]
#[serial]
fn test_get_users_api_url_valid_url_with_trailing_slashes() {
    let conf = get_config("server-address = http://localhost///");
    assert_eq!(
        get_users_api_url(&conf).unwrap().as_str(),
        "http://localhost/scim/v2/Users"
    );
}

#[test]
#[serial]
fn test_get_users_api_url_valid_url_with_path() {
    let conf = get_config("server-address=http://localhost/api");
    assert_eq!(
        get_users_api_url(&conf).unwrap().as_str(),
        "http://localhost/api/scim/v2/Users"
    );
}

#[test]
#[serial]
fn test_get_users_api_url_valid_url_with_path_and_trailing_slash() {
    let conf = get_config("server-address=http://localhost/api/");
    assert_eq!(
        get_users_api_url(&conf).unwrap().as_str(),
        "http://localhost/api/scim/v2/Users"
    );
}

#[test]
#[serial]
fn test_get_users_api_url_valid_url_with_path_and_trailing_slashes() {
    let conf = get_config("server-address=http://localhost/api///");
    assert_eq!(
        get_users_api_url(&conf).unwrap().as_str(),
        "http://localhost/api/scim/v2/Users"
    );
}

#[test]
#[serial]
fn test_get_users_api_url_invalid_url_with_empty_file() {
    let conf = get_config("");
    assert_eq!(get_users_api_url(&conf), None);
}

#[test]
#[serial]
fn test_get_users_api_url_valid_url_with_https() {
    let conf = get_config("server-address=https://localhost");
    assert_eq!(
        get_users_api_url(&conf).unwrap().as_str(),
        "https://localhost/scim/v2/Users"
    );
}

#[test]
#[serial]
fn test_get_users_api_url_valid_url_with_newlines() {
    let conf = get_config("server-address=http://localhost\ninvalidkey=invalidvalue");
    assert_eq!(
        get_users_api_url(&conf).unwrap().as_str(),
        "http://localhost/scim/v2/Users"
    );
}

#[test]
#[serial]
fn test_get_auth_token_none() {
    assert_eq!(get_auth_token_from_files(&None, false), None);
}

const USER_TOKEN_TEST_PATH: &str = "/tmp/user-token";
const ADMIN_TOKEN_TEST_PATH: &str = "/tmp/admin-token";

#[test]
#[serial]
fn test_get_auth_token_empty() {
    let conf = get_config("");
    assert_eq!(get_auth_token_from_files(&conf, false), None);
}

#[test]
#[serial]
fn test_get_user_token() {
    let conf = get_config("server-address=http://localhost\nuser-token-path=/tmp/user-token\nadmin-token-path=/tmp/admin-token");
    let _ = std::fs::remove_file(ADMIN_TOKEN_TEST_PATH);
    let _ = std::fs::write(ADMIN_TOKEN_TEST_PATH, "admin");
    let _ = std::fs::remove_file(USER_TOKEN_TEST_PATH);
    let _ = std::fs::write(USER_TOKEN_TEST_PATH, "user");
    assert_eq!(
        get_auth_token_from_files(&conf, false),
        Some("user".to_owned())
    );
}

#[test]
#[serial]
fn test_get_admin_token() {
    let conf = get_config("server-address=http://localhost\nadmin-token-path=/tmp/admin-token");
    let _ = std::fs::remove_file(ADMIN_TOKEN_TEST_PATH);
    let _ = std::fs::write(ADMIN_TOKEN_TEST_PATH, "admin");
    let _ = std::fs::remove_file(USER_TOKEN_TEST_PATH);
    let _ = std::fs::write(USER_TOKEN_TEST_PATH, "user");
    assert_eq!(
        get_auth_token_from_files(&conf, true),
        Some("admin".to_owned())
    );
}

#[test]
#[serial]
fn test_user_token_returned_for_root_if_no_admin_token() {
    let conf = get_config("server-address=http://localhost\nuser-token-path=/tmp/user-token");
    let _ = std::fs::remove_file(ADMIN_TOKEN_TEST_PATH);
    let _ = std::fs::remove_file(USER_TOKEN_TEST_PATH);
    let _ = std::fs::write(USER_TOKEN_TEST_PATH, "user");
    assert_eq!(
        get_auth_token_from_files(&conf, true),
        Some("user".to_owned())
    );
}
