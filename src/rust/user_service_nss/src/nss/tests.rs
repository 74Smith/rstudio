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

use std::sync::atomic::{AtomicUsize, Ordering};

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

pub struct MemoryTokenReader {
    tokens: Vec<Option<String>>,
    num_calls: AtomicUsize,
}
impl MemoryTokenReader {
    pub fn new(tokens: Vec<Option<String>>) -> MemoryTokenReader {
        MemoryTokenReader {
            tokens,
            num_calls: AtomicUsize::new(0),
        }
    }
    pub fn new_with_token(token: Option<String>) -> MemoryTokenReader {
        MemoryTokenReader {
            tokens: vec![token],
            num_calls: AtomicUsize::new(0),
        }
    }
}
impl TokenReader for MemoryTokenReader {
    fn get_token(&self, _: &Option<Config>) -> Option<String> {
        let num = self.num_calls.fetch_add(1, Ordering::SeqCst);
        if self.tokens.len() > num {
            let token = self.tokens[num].clone();
            token
        } else {
            None
        }
    }
}

pub struct MemoryConfigReader {
    configs: Vec<Option<Config>>,
    num_calls: AtomicUsize,
}

impl MemoryConfigReader {
    pub fn new(config: Option<Config>) -> MemoryConfigReader {
        MemoryConfigReader {
            configs: vec![config],
            num_calls: AtomicUsize::new(0),
        }
    }
    pub fn new_with_configs(configs: Vec<Option<Config>>) -> MemoryConfigReader {
        MemoryConfigReader {
            configs,
            num_calls: AtomicUsize::new(0),
        }
    }
}

impl ConfigReader for MemoryConfigReader {
    fn read_config(&mut self) -> Option<Config> {
        let num = self.num_calls.fetch_add(1, Ordering::SeqCst);
        if self.configs.len() > num {
            self.configs[num].clone()
        } else {
            None
        }
    }
}

#[test]
#[serial]
fn test_passwd_get_all_entries_valid_data() {
    let test_token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", test_token))
            .query_param("filter", format!("{}:posixUserId ne -1", SCHEMA));
        then.status(200)
            .header("content-type", "application/json")
            .json_body(USERS_ALL_RESPONSE_BODY_FOUND.clone());
    });

    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let token_reader = MemoryTokenReader::new_with_token(Some(test_token));
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));

    let response = match pwb_nss.get_all_passwd_entries() {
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
    let test_token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", test_token))
            .query_param("filter", format!("{}:posixUserId ne -1", SCHEMA));
        then.status(200)
            .header("content-type", "application/json")
            .json_body(USER_RESPONSE_BODY_EMPTY.clone());
    });

    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let token_reader = MemoryTokenReader::new_with_token(Some(test_token));
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_all_passwd_entries() {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::NotFound);

    mock_request.assert();
}

#[test]
#[serial]
fn test_passwd_get_all_entries_404_not_found() {
    let test_token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", test_token))
            .query_param("filter", format!("{}:posixUserId ne -1", SCHEMA));
        then.status(404);
    });

    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let token_reader = MemoryTokenReader::new_with_token(Some(test_token));
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_all_passwd_entries() {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Unavail);
    mock_request.assert();
}

#[test]
#[serial]
fn test_passwd_get_all_entries_invalid_url() {
    let config = Config::new("server-address=invalid_url").unwrap();
    let token_reader = MemoryTokenReader::new_with_token(None);
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_all_passwd_entries() {
        response => response.to_status(),
    };
    assert_eq!(response, NssStatus::Unavail);
}

#[test]
#[serial]
fn test_passwd_get_all_entries_reload_config() {
    // tests that an empty config returns Unavail, and subsequent calls attempt to reload the config
    let test_token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", test_token))
            .query_param("filter", format!("{}:posixUserId ne -1", SCHEMA));
        then.status(200)
            .header("content-type", "application/json")
            .json_body(USERS_ALL_RESPONSE_BODY_FOUND.clone());
    });

    let token_reader = MemoryTokenReader::new_with_token(Some(test_token));
    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let config_reader = MemoryConfigReader::new_with_configs(vec![None, None, Some(config)]);
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_all_passwd_entries() {
        response => response.to_status(),
    };
    assert_eq!(response, NssStatus::Unavail);

    let response = match pwb_nss.get_all_passwd_entries() {
        response => response.to_status(),
    };
    assert_eq!(response, NssStatus::Success);
    mock_request.assert_hits(1);
}

#[test]
#[serial]
fn test_password_get_all_entries_invalid_token_retry_success() {
    let tokens = vec![
        Some("invalid_token".to_string()),
        Some("valid_token".to_string()),
    ];
    let mock_server = MockServer::start();
    let mock_request_unauthorized = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header(
                "Authorization",
                format!("Bearer {}", tokens[0].clone().unwrap()),
            )
            .query_param("filter", format!("{}:posixUserId ne -1", SCHEMA));
        then.status(401);
    });
    let mock_request_valid = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header(
                "Authorization",
                format!("Bearer {}", tokens[1].clone().unwrap()),
            )
            .query_param("filter", format!("{}:posixUserId ne -1", SCHEMA));
        then.status(200)
            .header("content-type", "application/json")
            .json_body(USERS_ALL_RESPONSE_BODY_FOUND.clone());
    });

    let token_reader = Box::new(MemoryTokenReader::new(tokens));
    let token_reader_raw: *const MemoryTokenReader = (&*token_reader) as *const _;
    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), token_reader);
    let response = match pwb_nss.get_all_passwd_entries() {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Success);
    mock_request_unauthorized.assert();
    mock_request_valid.assert();
    // once for the initial call, once for the retry
    unsafe {
        assert_eq!((*token_reader_raw).num_calls.load(Ordering::SeqCst), 2);
    }
}

#[test]
#[serial]
fn test_password_get_all_entries_none_token() {
    let test_token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", test_token))
            .query_param("filter", format!("{}:posixUserId ne -1", SCHEMA));
        then.status(200);
    });

    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let token_reader = MemoryTokenReader::new_with_token(None);
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_all_passwd_entries() {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Unavail);
    mock_request.assert_hits(0);
}

#[test]
#[serial]
fn test_password_get_all_entries_none_token_reload() {
    let tokens = vec![None, None, Some("test_token".to_string())];
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header(
                "Authorization",
                format!("Bearer {}", tokens[2].clone().unwrap()),
            )
            .query_param("filter", format!("{}:posixUserId ne -1", SCHEMA));
        then.status(200)
            .header("content-type", "application/json")
            .json_body(USERS_ALL_RESPONSE_BODY_FOUND.clone());
    });

    let token_reader = MemoryTokenReader::new(tokens);
    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_all_passwd_entries() {
        response => response.to_status(),
    };
    assert_eq!(response, NssStatus::Unavail);
    // Without a token, the request should not be made
    mock_request.assert_hits(0);

    // The second request should succeed when make_req reloads the token
    let response = match pwb_nss.get_all_passwd_entries() {
        response => response.to_status(),
    };
    assert_eq!(response, NssStatus::Success);
    mock_request.assert_hits(1);
}

#[test]
#[serial]
fn test_password_get_all_entries_invalid_token_retry_fail() {
    // should give up after 1 retry
    let tokens = vec![
        Some("invalid_token".to_string()),
        Some("invalid_token".to_string()),
    ];
    let mock_server = MockServer::start();
    let mock_request_unauthorized = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header(
                "Authorization",
                format!("Bearer {}", tokens[0].clone().unwrap()),
            )
            .query_param("filter", format!("{}:posixUserId ne -1", SCHEMA));
        then.status(401);
    });
    let token_reader = MemoryTokenReader::new(tokens);
    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_all_passwd_entries() {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Unavail);
    mock_request_unauthorized.assert_hits(2);
}

#[test]
#[serial]
fn test_password_get_all_entries_invalid_token_then_none() {
    let tokens = vec![Some("invalid_token".to_string()), None];
    let mock_server = MockServer::start();
    let mock_request_unauthorized = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header(
                "Authorization",
                format!("Bearer {}", tokens[0].clone().unwrap()),
            )
            .query_param("filter", format!("{}:posixUserId ne -1", SCHEMA));
        then.status(401);
    });
    let token_reader = MemoryTokenReader::new(tokens);
    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_all_passwd_entries() {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Unavail);
    mock_request_unauthorized.assert_hits(1);
}

#[test]
#[serial]
fn test_passwd_get_entry_by_uid_found() {
    let token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", token))
            .query_param("filter", format!("{}:posixUserId eq 1001", SCHEMA));
        then.status(200)
            .json_body(USER_1001_RESPONSE_BODY_FOUND.clone());
    });

    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let token_reader = MemoryTokenReader::new_with_token(Some(token));
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_passwd_entry_by_uid(1001) {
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
    let token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", token))
            .query_param("filter", format!("{}:posixUserId eq 1002", SCHEMA));
        then.status(200).json_body(USER_RESPONSE_BODY_EMPTY.clone());
    });

    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let token_reader = MemoryTokenReader::new_with_token(Some(token));
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_passwd_entry_by_uid(1002) {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::NotFound);
    mock_request.assert();
}

#[test]
#[serial]
fn test_passwd_get_entry_by_uid_404_not_found() {
    let token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", token))
            .query_param("filter", format!("{}:posixUserId eq 1001", SCHEMA));
        then.status(404);
    });

    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let token_reader = MemoryTokenReader::new_with_token(Some(token));
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_passwd_entry_by_uid(1001) {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Unavail);
    mock_request.assert();
}

#[test]
#[serial]
fn test_passwd_get_entry_by_uid_invalid_url() {
    let config = Config::new("server-address=invalid_url").unwrap();
    let token_reader = MemoryTokenReader::new_with_token(None);
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_passwd_entry_by_uid(1001) {
        response => response.to_status(),
    };
    assert_eq!(response, NssStatus::Unavail);
}

#[test]
#[serial]
fn test_passwd_get_entry_by_user_name_found() {
    let token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", token))
            .query_param("filter", "userName eq \"test.user@okta.local\"");
        then.status(200)
            .json_body(USER_1001_RESPONSE_BODY_FOUND.clone());
    });

    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let token_reader = MemoryTokenReader::new_with_token(Some(token));
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_passwd_entry_by_name("test.user@okta.local".to_string()) {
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
    let token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", token))
            .query_param("filter", "userName eq \"test.user@okta.local\"");
        then.status(200).json_body(USER_RESPONSE_BODY_EMPTY.clone());
    });

    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let token_reader = MemoryTokenReader::new_with_token(Some(token));
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_passwd_entry_by_name("test.user@okta.local".to_string()) {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::NotFound);
    mock_request.assert();
}

#[test]
#[serial]
fn test_passwd_get_entry_by_user_name_404_not_found() {
    let token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", token))
            .query_param("filter", "userName eq \"test.user@okta.local\"");
        then.status(404);
    });

    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let token_reader = MemoryTokenReader::new_with_token(Some(token));
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_passwd_entry_by_name("test.user@okta.local".to_string()) {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Unavail);
    mock_request.assert();
}

#[test]
#[serial]
fn test_passwd_get_entry_by_user_name_invalid_url() {
    let config = Config::new("server-address=invalid_url").unwrap();
    let token_reader = MemoryTokenReader::new_with_token(None);
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_passwd_entry_by_name("test.user@okta.local".to_string()) {
        response => response.to_status(),
    };
    assert_eq!(response, NssStatus::Unavail);
}

#[test]
#[serial]
fn test_passwd_get_entry_by_posix_name_found() {
    let token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", token))
            .query_param(
                "filter",
                format!("{}:posixUserName eq \"test.user\"", SCHEMA),
            );
        then.status(200)
            .json_body(USER_1001_RESPONSE_BODY_FOUND.clone());
    });

    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let token_reader = MemoryTokenReader::new_with_token(Some(token));
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_passwd_entry_by_name("test.user".to_string()) {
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
    let token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", token))
            .query_param(
                "filter",
                format!("{}:posixUserName eq \"test.user\"", SCHEMA),
            );
        then.status(200).json_body(USER_RESPONSE_BODY_EMPTY.clone());
    });

    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let token_reader = MemoryTokenReader::new_with_token(Some(token));
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_passwd_entry_by_name("test.user".to_string()) {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::NotFound);
    mock_request.assert();
}

#[test]
#[serial]
fn test_passwd_get_entry_by_posix_name_404_not_found() {
    let token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", token))
            .query_param(
                "filter",
                format!("{}:posixUserName eq \"test.user\"", SCHEMA),
            );
        then.status(404);
    });

    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let token_reader = MemoryTokenReader::new_with_token(Some(token));
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_passwd_entry_by_name("test.user".to_string()) {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Unavail);
    mock_request.assert();
}

#[test]
#[serial]
fn test_group_get_all_entries_found() {
    let test_token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", test_token))
            .query_param(
                "attributes",
                format!("{}:posixUserName,{}:posixUserId", SCHEMA, SCHEMA),
            )
            .query_param("filter", format!("{}:posixUserId ne -1", SCHEMA));
        then.status(200)
            .header("content-type", "application/json")
            .json_body(GROUP_ALL_RESPONSE_BODY_FOUND.clone());
    });

    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let token_reader = MemoryTokenReader::new_with_token(Some(test_token));
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));

    let response = match pwb_nss.get_all_group_entries() {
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
    let test_token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", test_token))
            .query_param(
                "attributes",
                format!("{}:posixUserName,{}:posixUserId", SCHEMA, SCHEMA),
            )
            .query_param("filter", format!("{}:posixUserId ne -1", SCHEMA));
        then.status(200)
            .header("content-type", "application/json")
            .json_body(GROUP_RESPONSE_BODY_EMPTY.clone());
    });

    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let token_reader = MemoryTokenReader::new_with_token(Some(test_token));
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_all_group_entries() {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::NotFound);

    mock_request.assert();
}

#[test]
#[serial]
fn test_group_get_all_entries_404_not_found() {
    let test_token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", test_token))
            .query_param(
                "attributes",
                format!("{}:posixUserName,{}:posixUserId", SCHEMA, SCHEMA),
            )
            .query_param("filter", format!("{}:posixUserId ne -1", SCHEMA));
        then.status(404);
    });

    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let token_reader = MemoryTokenReader::new_with_token(Some(test_token));
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_all_group_entries() {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Unavail);
    mock_request.assert();
}

#[test]
#[serial]
fn test_group_get_all_entries_invalid_url() {
    let config = Config::new("server-address=invalid_url").unwrap();
    let token_reader = MemoryTokenReader::new_with_token(None);
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_all_group_entries() {
        response => response.to_status(),
    };
    assert_eq!(response, NssStatus::Unavail);
}

#[test]
#[serial]
fn test_group_get_entry_by_gid_found() {
    let test_token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", test_token))
            .query_param("filter", format!("{}:posixUserId eq 1001", SCHEMA))
            .query_param(
                "attributes",
                format!("{}:posixUserName,{}:posixUserId", SCHEMA, SCHEMA),
            );
        then.status(200)
            .json_body(GROUP_1001_RESPONSE_BODY_FOUND.clone());
    });

    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let token_reader = MemoryTokenReader::new_with_token(Some(test_token));
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));

    let response = match pwb_nss.get_group_entry_by_gid(1001) {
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
    let test_token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", test_token))
            .query_param("filter", format!("{}:posixUserId eq 1001", SCHEMA))
            .query_param(
                "attributes",
                format!("{}:posixUserName,{}:posixUserId", SCHEMA, SCHEMA),
            );
        then.status(200)
            .json_body(GROUP_RESPONSE_BODY_EMPTY.clone());
    });

    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let token_reader = MemoryTokenReader::new_with_token(Some(test_token));
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_group_entry_by_gid(1001) {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::NotFound);
    mock_request.assert();
}

#[test]
#[serial]
fn test_group_get_entry_by_gid_404_not_found() {
    let test_token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", test_token))
            .query_param("filter", format!("{}:posixUserId eq 1001", SCHEMA))
            .query_param(
                "attributes",
                format!("{}:posixUserName,{}:posixUserId", SCHEMA, SCHEMA),
            );
        then.status(404);
    });

    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let token_reader = MemoryTokenReader::new_with_token(Some(test_token));
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_group_entry_by_gid(1001) {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Unavail);
    mock_request.assert();
}

#[test]
#[serial]
fn test_group_get_entry_by_gid_invalid_url() {
    let config = Config::new("server-address=invalid_url").unwrap();
    let token_reader = MemoryTokenReader::new_with_token(None);
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_group_entry_by_gid(1001) {
        response => response.to_status(),
    };
    assert_eq!(response, NssStatus::Unavail);
}

#[test]
#[serial]
fn test_group_get_entry_by_name_found() {
    let test_token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", test_token))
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

    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let token_reader = MemoryTokenReader::new_with_token(Some(test_token));
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));

    let response = match pwb_nss.get_group_entry_by_name("test.user".to_owned()) {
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
    let test_token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", test_token))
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

    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let token_reader = MemoryTokenReader::new_with_token(Some(test_token));
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_group_entry_by_name("test.user".to_owned()) {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::NotFound);
    mock_request.assert();
}

#[test]
#[serial]
fn test_group_get_entry_by_name_404_not_found() {
    let test_token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", test_token))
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

    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let token_reader = MemoryTokenReader::new_with_token(Some(test_token));
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_group_entry_by_name("test.user".to_owned()) {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Unavail);
    mock_request.assert();
}

#[test]
#[serial]
fn test_group_get_entry_by_name_invalid_url() {
    let config = Config::new("server-address=invalid_url").unwrap();
    let token_reader = MemoryTokenReader::new_with_token(None);
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_group_entry_by_name("test.user".to_owned()) {
        response => response.to_status(),
    };
    assert_eq!(response, NssStatus::Unavail);
}

#[test]
#[serial]
fn test_shadow_get_all_entries_found() {
    let test_token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", test_token))
            .query_param(
                "attributes",
                format!("{}:posixUserName,{}:shadowPassword", SCHEMA, SCHEMA),
            )
            .query_param("filter", format!("{}:posixUserId ne -1", SCHEMA));
        then.status(200)
            .header("content-type", "application/json")
            .json_body(SHADOW_ALL_RESPONSE_BODY_FOUND.clone());
    });

    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let token_reader = MemoryTokenReader::new_with_token(Some(test_token));
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_all_shadow_entries() {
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
    let test_token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", test_token))
            .query_param(
                "attributes",
                format!("{}:posixUserName,{}:shadowPassword", SCHEMA, SCHEMA),
            )
            .query_param("filter", format!("{}:posixUserId ne -1", SCHEMA));
        then.status(200)
            .header("content-type", "application/json")
            .json_body(SHADOW_RESPONSE_BODY_EMPTY.clone());
    });

    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let token_reader = MemoryTokenReader::new_with_token(Some(test_token));
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_all_shadow_entries() {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::NotFound);
    mock_request.assert();
}

#[test]
#[serial]
fn test_shadow_get_all_entries_404_not_found() {
    let test_token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", test_token))
            .query_param(
                "attributes",
                format!("{}:posixUserName,{}:shadowPassword", SCHEMA, SCHEMA),
            )
            .query_param("filter", format!("{}:posixUserId ne -1", SCHEMA));
        then.status(404);
    });

    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let token_reader = MemoryTokenReader::new_with_token(Some(test_token));
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_all_shadow_entries() {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Unavail);
    mock_request.assert();
}

#[test]
#[serial]
fn test_shadow_get_all_entries_invalid_url() {
    let config = Config::new("server-address=invalid_url").unwrap();
    let token_reader = MemoryTokenReader::new_with_token(None);
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_all_shadow_entries() {
        response => response.to_status(),
    };
    assert_eq!(response, NssStatus::Unavail);
}

#[test]
#[serial]
fn test_shadow_get_entry_by_name_found() {
    let test_token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", test_token))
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

    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let token_reader = MemoryTokenReader::new_with_token(Some(test_token));
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_shadow_entry_by_name("test.user".to_owned()) {
        Response::Success(entry) => {
            assert_eq!(entry.name, "test.user");
            assert_eq!(entry.passwd, "$6$/dc1OxkCC7ZFn4D/$Dglw6wcqOGSiWi3TPCVfPY/oWgdRlUXJly0fxnBNwSgxoE9r3ko48.c47ALyEtkMCjr3sUSEMiWdIY4SIIQ2G/");
            assert_eq!(entry.last_change, 19046);
            assert_eq!(entry.change_min_days, 0);
            assert_eq!(entry.change_max_days, 99999);
            assert_eq!(entry.change_warn_days, 7);
            assert_eq!(entry.change_inactive_days, -1);
            assert_eq!(entry.expire_date, -1);
            assert_eq!(entry.reserved, u64::MAX);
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
    let test_token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", test_token))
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

    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let token_reader = MemoryTokenReader::new_with_token(Some(test_token));
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_shadow_entry_by_name("test.user".to_owned()) {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::NotFound);
    mock_request.assert();
}

#[test]
#[serial]
fn test_shadow_get_entry_by_name_404_not_found() {
    let test_token = "test_token".to_string();
    let mock_server = MockServer::start();
    let mock_request = mock_server.mock(|when, then| {
        when.method(GET)
            .path("/scim/v2/Users")
            .header("Authorization", format!("Bearer {}", test_token))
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

    let config =
        Config::new(format!("server-address={}", mock_server.base_url()).as_str()).unwrap();
    let token_reader = MemoryTokenReader::new_with_token(Some(test_token));
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_shadow_entry_by_name("test.user".to_owned()) {
        response => response.to_status(),
    };

    assert_eq!(response, NssStatus::Unavail);
    mock_request.assert();
}

#[test]
#[serial]
fn test_shadow_get_entry_by_name_invalid_url() {
    let config = Config::new("server-address=invalid_url").unwrap();
    let token_reader = MemoryTokenReader::new_with_token(None);
    let config_reader = MemoryConfigReader::new(Some(config));
    let mut pwb_nss = PwbNss::new(Box::new(config_reader), Box::new(token_reader));
    let response = match pwb_nss.get_shadow_entry_by_name("test.user".to_owned()) {
        response => response.to_status(),
    };
    assert_eq!(response, NssStatus::Unavail);
}
