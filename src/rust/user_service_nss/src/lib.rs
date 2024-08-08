/*
 * lib.rs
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

#[macro_use]
extern crate lazy_static;
extern crate native_tls;

mod client;
mod config;
mod nss;
mod nss_handler;
mod token_reader;

use crate::nss::PwbNss;
use libc;
use libnss::group::{Group, GroupHooks};
use libnss::interop::Response;
use libnss::passwd::{Passwd, PasswdHooks};
use libnss::shadow::{Shadow, ShadowHooks};
use libnss::{libnss_group_hooks, libnss_passwd_hooks, libnss_shadow_hooks};
use nss_handler::PwbNssHandler;
use nss_handler::{NssRequest, NssResponse};
use std::boxed::Box;

const WORKBENCH_NSS_CONFIG_PATH: &str = "/etc/rstudio/workbench-nss.conf";
const CONFIG_READ_TIMEOUT: std::time::Duration = std::time::Duration::from_secs(30);

lazy_static! {
    static ref PWB_NSS_HANDLER: PwbNssHandler = {
        let config_reader =
            config::FileConfigReader::new(WORKBENCH_NSS_CONFIG_PATH, CONFIG_READ_TIMEOUT);
        let token_reader = token_reader::FileTokenReader::new(unsafe { libc::geteuid() == 0 });
        let pwb_nss = PwbNss::new(None, None);
        PwbNssHandler::new(
            Box::new(config_reader),
            Box::new(token_reader),
            Box::new(pwb_nss),
        )
    };
}

struct PwbPassword;
libnss_passwd_hooks!(pwb, PwbPassword);

impl PasswdHooks for PwbPassword {
    fn get_all_entries() -> Response<Vec<Passwd>> {
        match PWB_NSS_HANDLER.handle_request(NssRequest::PasswdGetAll) {
            NssResponse::Passwd(response) => response,
            _ => Response::Unavail,
        }
    }

    fn get_entry_by_uid(uid: libc::uid_t) -> Response<Passwd> {
        match PWB_NSS_HANDLER.handle_request(NssRequest::PasswdGetByUid(uid)) {
            NssResponse::PasswdEntry(response) => response,
            _ => Response::Unavail,
        }
    }

    fn get_entry_by_name(name: String) -> Response<Passwd> {
        match PWB_NSS_HANDLER.handle_request(NssRequest::PasswdGetByName(name)) {
            NssResponse::PasswdEntry(response) => response,
            _ => Response::Unavail,
        }
    }
}

struct PwbGroup;
libnss_group_hooks!(pwb, PwbGroup);

impl GroupHooks for PwbGroup {
    fn get_all_entries() -> Response<Vec<Group>> {
        match PWB_NSS_HANDLER.handle_request(NssRequest::GroupGetAll) {
            NssResponse::Group(response) => response,
            _ => Response::Unavail,
        }
    }

    fn get_entry_by_gid(gid: libc::gid_t) -> Response<Group> {
        match PWB_NSS_HANDLER.handle_request(NssRequest::GroupGetByGid(gid)) {
            NssResponse::GroupEntry(response) => response,
            _ => Response::Unavail,
        }
    }

    fn get_entry_by_name(name: String) -> Response<Group> {
        match PWB_NSS_HANDLER.handle_request(NssRequest::GroupGetByName(name)) {
            NssResponse::GroupEntry(response) => response,
            _ => Response::Unavail,
        }
    }
}

struct PwbShadow;
libnss_shadow_hooks!(pwb, PwbShadow);

impl ShadowHooks for PwbShadow {
    fn get_all_entries() -> Response<Vec<Shadow>> {
        match PWB_NSS_HANDLER.handle_request(NssRequest::ShadowGetAll) {
            NssResponse::Shadow(response) => response,
            _ => Response::Unavail,
        }
    }

    fn get_entry_by_name(name: String) -> Response<Shadow> {
        match PWB_NSS_HANDLER.handle_request(NssRequest::ShadowGetByName(name)) {
            NssResponse::ShadowEntry(response) => response,
            _ => Response::Unavail,
        }
    }
}

#[cfg(test)]
mod tests {
    // Integration-level tests that test the multi-threaded capabilities of the NSS handler
    use crate::nss::SCHEMA;
    use httpmock::prelude::*;
    use libnss::interop::Response;
    use serde_json::json;
    use std::{
        io::{Seek, Write},
        sync::Arc,
    };
    use tempfile::NamedTempFile;

    fn set_mock_server_response(mock_server: &MockServer, token: &str, invalid_token: &str) {
        mock_server.mock(|when, then| {
            when.method(GET)
                .path("/scim/v2/Users")
                .header("Authorization", format!("Bearer {}", invalid_token))
                .query_param("filter", format!("{}:posixUserId ne -1", SCHEMA));
            then.status(401);
        });
        mock_server.mock(|when, then| {
            when.method(GET)
                .path("/scim/v2/Users")
                .header("Authorization", format!("Bearer {}", token))
                .query_param("filter", format!("{}:posixUserId ne -1", SCHEMA));
            then.status(200)
                .header("Content-Type", "application/json")
                .body(
                    json!({
                        "schemas": [
                            "urn:ietf:params:scim:api:messages:2.0:ListResponse"
                        ],
                        "totalResults": 2,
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
                    })
                    .to_string(),
                );
        });
    }

    #[test]
    fn test_multi_threaded_nss_handler() {
        let mock_server = MockServer::start();
        let token = "test-token";

        set_mock_server_response(&mock_server, token, "");

        // write token to file
        let mut token_file = NamedTempFile::new().unwrap();
        token_file.write_all(token.as_bytes()).unwrap();

        let config = format!(
            "server-address={}\nadmin-token-path={}\nuser-token-path={}",
            mock_server.base_url(),
            token_file.path().to_str().unwrap(),
            token_file.path().to_str().unwrap()
        );

        let mut file = NamedTempFile::new().unwrap();
        file.write_all(config.as_bytes()).unwrap();

        let handler = Arc::new(super::PwbNssHandler::new(
            Box::new(super::config::FileConfigReader::new(
                file.path().to_str().unwrap(),
                std::time::Duration::from_secs(0),
            )),
            Box::new(super::token_reader::FileTokenReader::new(false)),
            Box::new(super::nss::PwbNss::new(None, None)),
        ));

        // spawn threads to simulate simultaneous NSS requests
        let mut threads = Vec::new();
        for _ in 0..100 {
            let handler = Arc::clone(&handler);
            threads.push(std::thread::spawn(move || {
                let response = handler.handle_request(super::nss_handler::NssRequest::PasswdGetAll);
                match response {
                    super::nss_handler::NssResponse::Passwd(Response::Success(entries)) => {
                        assert_eq!(entries.len(), 2);
                    }
                    _ => panic!("Unexpected response"),
                }
            }));
        }

        for thread in threads {
            thread.join().unwrap();
        }
    }

    #[test]
    fn test_multi_threaded_nss_handler_dynamic_config() {
        // Test that the NSS handler can handle dynamically loading the configuration file
        // in a multi-threaded environment. This tests a different code path than
        // test_multi_threaded_nss_handler, since the configuration file won't be read until
        // `handler.handle_request` is called. Thus this test  ensures that the handler's read/write 
        // mutexes are working correctly, since all 10 threads in the test will be racing to get the write 
        // lock to update the config, while also acquiring read locks to actually make the request.
        //
        // The real-world scenario this test mimics is user provisioning being turned on 
        // and the NSS module already loaded by a long-running process (like rserver-launcher) 
        // loads the newly created config file without restarting the process.

        let mock_server = MockServer::start();
        let token = "test-token";

        set_mock_server_response(&mock_server, token, "");

        // write token to file
        let mut token_file = NamedTempFile::new().unwrap();
        token_file.write_all(token.as_bytes()).unwrap();

        let config = format!(
            "server-address={}\nadmin-token-path={}\nuser-token-path={}",
            mock_server.base_url(),
            token_file.path().to_str().unwrap(),
            token_file.path().to_str().unwrap()
        );
        let mut config_file = NamedTempFile::new().unwrap();
        // Not writing the config file to disk yet

        let handler = Arc::new(super::PwbNssHandler::new(
            Box::new(super::config::FileConfigReader::new(
                config_file.path().to_str().unwrap(),
                std::time::Duration::from_secs(0),
            )),
            Box::new(super::token_reader::FileTokenReader::new(false)),
            Box::new(super::nss::PwbNss::new(None, None)),
        ));

        // Write the config file to disk now.
        // It won't be read until the first NSS request is made
        config_file.write_all(config.as_bytes()).unwrap();

        // spawn threads to simulate simultaneous NSS requests
        let mut threads = Vec::new();
        for _ in 0..100 {
            let handler = Arc::clone(&handler);
            threads.push(std::thread::spawn(move || {
                let response = handler.handle_request(super::nss_handler::NssRequest::PasswdGetAll);
                match response {
                    super::nss_handler::NssResponse::Passwd(Response::Success(entries)) => {
                        assert_eq!(entries.len(), 2);
                    }
                    _ => panic!("Unexpected response"),
                }
            }));
        }

        for thread in threads {
            thread.join().unwrap();
        }
    }

    #[test]
    fn test_multi_threaded_nss_handler_retry_success() {
        // Test that the NSS handler can handle a successful retry of a request
        // in a multi-threaded environment

        let mock_server = MockServer::start();

        // Note: the token lengths need to be the same
        // because we don't truncate the file when writing the new token
        let token = "valid-token";
        let invalid_token = "inval-token";

        set_mock_server_response(&mock_server, token, invalid_token);

        // write invalid token to file first
        let mut token_file = NamedTempFile::new().unwrap();
        token_file.write_all(invalid_token.as_bytes()).unwrap();

        let config = format!(
            "server-address={}\nadmin-token-path={}\nuser-token-path={}",
            mock_server.base_url(),
            token_file.path().to_str().unwrap(),
            token_file.path().to_str().unwrap()
        );
        let mut config_file = NamedTempFile::new().unwrap();
        config_file.write_all(config.as_bytes()).unwrap();

        let handler = Arc::new(super::PwbNssHandler::new(
            Box::new(super::config::FileConfigReader::new(
                config_file.path().to_str().unwrap(),
                std::time::Duration::from_secs(0),
            )),
            Box::new(super::token_reader::FileTokenReader::new(false)),
            Box::new(super::nss::PwbNss::new(None, None)),
        ));

        // Write the valid token to the token file
        let _ = token_file.rewind();
        token_file.write_all(token.as_bytes()).unwrap();

        // spawn threads to simulate simultaneous NSS requests
        let mut threads = Vec::new();

        for i in 0..100 {
            let handler = Arc::clone(&handler);
            threads.push(std::thread::spawn(move || {
                let response = handler.handle_request(super::nss_handler::NssRequest::PasswdGetAll);
                match response {
                    super::nss_handler::NssResponse::Passwd(Response::Success(entries)) => {
                        assert_eq!(entries.len(), 2);
                    }
                    super::nss_handler::NssResponse::Retry => {
                        assert!(false, "Unexpected retry in thread {}", i)
                    }
                    _ => panic!("Unexpected response in thread {}", i),
                }
            }));
        }

        for thread in threads {
            thread.join().unwrap();
        }
    }

    #[test]
    fn test_socket() {
        // time to use the real thing
        let token = "test-token";
        let mut token_file = NamedTempFile::new().unwrap();
        token_file.write_all(token.as_bytes()).unwrap();

        let config = format!(
            "server-address=unix:/var/run/rstudio-server/rstudio-rserver/user-service.socket\nadmin-token-path={}\nuser-token-path={}",
            token_file.path().to_str().unwrap(),
            token_file.path().to_str().unwrap()
        );
        let mut config_file = NamedTempFile::new().unwrap();
        config_file.write_all(config.as_bytes()).unwrap();

        let handler = Arc::new(super::PwbNssHandler::new(
            Box::new(super::config::FileConfigReader::new(
                config_file.path().to_str().unwrap(),
                std::time::Duration::from_secs(0),
            )),
            Box::new(super::token_reader::FileTokenReader::new(false)),
            Box::new(super::nss::PwbNss::new(None, None)),
        ));

        let response = handler.handle_request(super::nss_handler::NssRequest::PasswdGetAll);
        match response {
            super::nss_handler::NssResponse::Passwd(Response::Success(entries)) => {
               println!("Found {} entries", entries.len());
            }
            _ => panic!("Unexpected response"),
        }
    }
}
