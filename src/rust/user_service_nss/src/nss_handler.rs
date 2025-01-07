/*
 * nss_handler.rs
 *
 * Copyright (C) 2024 by Posit Software, PBC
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

use libnss::{group::Group, interop::Response, passwd::Passwd, shadow::Shadow};

use crate::nss::Nss;

pub enum NssRequest {
    PasswdGetAll,
    PasswdGetByUid(libc::uid_t),
    PasswdGetByName(String),
    GroupGetAll,
    GroupGetByGid(libc::gid_t),
    GroupGetByName(String),
    ShadowGetAll,
    ShadowGetByName(String),
}

pub enum NssResponse {
    Passwd(Response<Vec<Passwd>>),
    PasswdEntry(Response<Passwd>),
    Group(Response<Vec<Group>>),
    GroupEntry(Response<Group>),
    Shadow(Response<Vec<Shadow>>),
    ShadowEntry(Response<Shadow>),
    Retry,
}

fn map_request(request: &NssRequest, pwb_nss_reader: Option<&Box<dyn Nss>>) -> NssResponse {
    match request {
        NssRequest::PasswdGetAll => match pwb_nss_reader {
            Some(pwb_nss) => match pwb_nss.get_all_passwd_entries() {
                Response::TryAgain => NssResponse::Retry,
                response => NssResponse::Passwd(response),
            },
            None => NssResponse::Passwd(Response::Unavail),
        },
        NssRequest::PasswdGetByUid(uid) => match pwb_nss_reader {
            Some(pwb_nss) => match pwb_nss.get_passwd_entry_by_uid(*uid) {
                Response::TryAgain => NssResponse::Retry,
                response => NssResponse::PasswdEntry(response),
            },
            None => NssResponse::PasswdEntry(Response::Unavail),
        },
        NssRequest::PasswdGetByName(name) => match pwb_nss_reader {
            Some(pwb_nss) => match pwb_nss.get_passwd_entry_by_name(name.clone()) {
                Response::TryAgain => NssResponse::Retry,
                response => NssResponse::PasswdEntry(response),
            },
            None => NssResponse::PasswdEntry(Response::Unavail),
        },
        NssRequest::GroupGetAll => match pwb_nss_reader {
            Some(pwb_nss) => match pwb_nss.get_all_group_entries() {
                Response::TryAgain => NssResponse::Retry,
                response => NssResponse::Group(response),
            },
            None => NssResponse::Group(Response::Unavail),
        },
        NssRequest::GroupGetByGid(gid) => match pwb_nss_reader {
            Some(pwb_nss) => match pwb_nss.get_group_entry_by_gid(*gid) {
                Response::TryAgain => NssResponse::Retry,
                response => NssResponse::GroupEntry(response),
            },
            None => NssResponse::GroupEntry(Response::Unavail),
        },
        NssRequest::GroupGetByName(name) => match pwb_nss_reader {
            Some(pwb_nss) => match pwb_nss.get_group_entry_by_name(name.clone()) {
                Response::TryAgain => NssResponse::Retry,
                response => NssResponse::GroupEntry(response),
            },
            None => NssResponse::GroupEntry(Response::Unavail),
        },
        NssRequest::ShadowGetAll => match pwb_nss_reader {
            Some(pwb_nss) => match pwb_nss.get_all_shadow_entries() {
                Response::TryAgain => NssResponse::Retry,
                response => NssResponse::Shadow(response),
            },
            None => NssResponse::Shadow(Response::Unavail),
        },
        NssRequest::ShadowGetByName(name) => match pwb_nss_reader {
            Some(pwb_nss) => match pwb_nss.get_shadow_entry_by_name(name.clone()) {
                Response::TryAgain => NssResponse::Retry,
                response => NssResponse::ShadowEntry(response),
            },
            None => NssResponse::ShadowEntry(Response::Unavail),
        },
    }
}

pub struct PwbNssHandler {
    config_reader: Box<dyn crate::config::ConfigReader>,
    token_reader: Box<dyn crate::token_reader::TokenReader>,
    pwb_nss: Box<dyn crate::nss::Nss>,
}

impl PwbNssHandler {
    pub fn new(
        config_reader: Box<dyn crate::config::ConfigReader>,
        token_reader: Box<dyn crate::token_reader::TokenReader>,
        pwb_nss: Box<dyn crate::nss::Nss>,
    ) -> PwbNssHandler {
        if let Some(config) = config_reader.read_config() {
            pwb_nss.set_config(config);
            if let Some(token) = token_reader.get_token(&pwb_nss.get_config()) {
                pwb_nss.set_token(Some(token));
            }
        }
        PwbNssHandler {
            config_reader: config_reader,
            token_reader: token_reader,
            pwb_nss: pwb_nss,
        }
    }

    pub fn handle_request(&self, request: NssRequest) -> NssResponse {
        if self.pwb_nss.get_config().is_some() && self.pwb_nss.get_token().is_some() {
            let resp = map_request(&request, Some(&self.pwb_nss));
            // If we get a retry response, the NSS tokens may have changed
            if let NssResponse::Retry = resp {
                let token = self.token_reader.get_token(&self.pwb_nss.get_config());
                self.pwb_nss.set_token(token);
                if self.pwb_nss.get_token().is_some() {
                    return map_request(&request, Some(&self.pwb_nss));
                }
            } else {
                return resp;
            }
        } else {
            let mut retry = false;
            if self.pwb_nss.get_config().is_none() {
                if let Some(config) = self.config_reader.read_config() {
                    self.pwb_nss.set_config(config);
                    retry = true;
                }
            }
            if self.pwb_nss.get_token().is_none() && self.pwb_nss.get_config().is_some() {
                let token = self.token_reader.get_token(&self.pwb_nss.get_config());
                if token.is_some() {
                    self.pwb_nss.set_token(token);
                    retry = true;
                }
            }
            if retry {
                return map_request(&request, Some(&self.pwb_nss));
            }
        }
        map_request(&request, None)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::config::Config;
    use crate::config::MockConfigReader;
    use crate::nss::MockNss;
    use crate::token_reader::MockTokenReader;
    use mockall::Sequence;

    fn default_config() -> Option<Config> {
        Some(Config {
            workbench_server_address: String::from("https://localhost:8080"),
            admin_token_path: None,
            user_token_path: None,
            verify_certs: true,
        })
    }

    fn default_mock_expects(
        mock_pwb_nss: Option<&mut MockNss>,
        mock_config_reader: Option<&mut MockConfigReader>,
        mock_token_reader: Option<&mut MockTokenReader>,
    ) {
        if let Some(mock_pwb_nss) = mock_pwb_nss {
            mock_pwb_nss
                .expect_set_config()
                .withf(|config: &Config| config == &default_config().unwrap())
                .returning(|_| {});
            mock_pwb_nss
                .expect_set_token()
                .withf(|token: &Option<String>| token.as_ref().unwrap() == "test-token")
                .returning(|_| {});
            mock_pwb_nss
                .expect_get_token()
                .return_const(Some(String::from("test-token")));
            mock_pwb_nss
                .expect_get_config()
                .return_const(default_config());
        }
        if let Some(mock_config_reader) = mock_config_reader {
            mock_config_reader
                .expect_read_config()
                .return_const(default_config());
        }
        if let Some(mock_token_reader) = mock_token_reader {
            mock_token_reader
                .expect_get_token()
                .withf(|config: &Option<Config>| {
                    config.as_ref().unwrap() == &default_config().unwrap()
                })
                .return_const(Some(String::from("test-token")));
        }
    }

    #[test]
    fn test_handle_get_all_passwd_entries() {
        let mut mock_pwb_nss = MockNss::new();
        mock_pwb_nss.expect_get_all_passwd_entries().returning(|| {
            Response::Success(vec![Passwd {
                name: "test".to_string(),
                passwd: "x".to_string(),
                uid: 1000,
                gid: 1000,
                gecos: "Test User".to_string(),
                dir: "/home/test".to_string(),
                shell: "/bin/bash".to_string(),
            }])
        });
        let mut mock_config_reader = MockConfigReader::new();
        let mut mock_token_reader = MockTokenReader::new();
        default_mock_expects(
            Some(&mut mock_pwb_nss),
            Some(&mut mock_config_reader),
            Some(&mut mock_token_reader),
        );

        let pwb_nss_handler = PwbNssHandler::new(
            Box::new(mock_config_reader),
            Box::new(mock_token_reader),
            Box::new(mock_pwb_nss),
        );

        let response = pwb_nss_handler.handle_request(NssRequest::PasswdGetAll);

        match response {
            NssResponse::Passwd(Response::Success(entries)) => {
                assert_eq!(entries.len(), 1);
                let entry = &entries[0];
                assert_eq!(entry.name, "test");
                assert_eq!(entry.passwd, "x");
                assert_eq!(entry.uid, 1000);
                assert_eq!(entry.gid, 1000);
                assert_eq!(entry.gecos, "Test User");
                assert_eq!(entry.dir, "/home/test");
                assert_eq!(entry.shell, "/bin/bash");
            }
            _ => panic!("Unexpected response"),
        }
    }

    #[test]
    fn test_handle_request_dynamically_loads_config_and_token() {
        // Tests that:
        // 1. Config and token are initially None
        // 2. Config and token are loaded from readers when NSS request is made
        // 3. NSS request is made with loaded config and token

        // This covers the case where long-running NSS processes are started before the config and token are generated by Workbench
        let mut mock_pwb_nss = MockNss::new();
        let mut mock_config_reader = MockConfigReader::new();
        let mut mock_token_reader = MockTokenReader::new();
        let mut conf_seq = Sequence::new();
        mock_config_reader
            .expect_read_config()
            .times(1)
            .in_sequence(&mut conf_seq)
            .return_const(None);
        mock_pwb_nss
            .expect_get_config()
            .times(2)
            .in_sequence(&mut conf_seq)
            .return_const(None);
        mock_config_reader
            .expect_read_config()
            .times(1)
            .in_sequence(&mut conf_seq)
            .return_const(default_config());
        mock_pwb_nss
            .expect_set_config()
            .times(1)
            .in_sequence(&mut conf_seq)
            .withf(|config: &Config| config == &default_config().unwrap())
            .returning(|_| {});

        let mut tok_seq = Sequence::new();
        mock_pwb_nss
            .expect_get_token()
            .times(1)
            .in_sequence(&mut tok_seq)
            .return_const(None);
        mock_pwb_nss
            .expect_get_config()
            .times(2)
            .in_sequence(&mut conf_seq)
            .return_const(default_config());
        mock_token_reader
            .expect_get_token()
            .times(1)
            .in_sequence(&mut tok_seq)
            .withf(|config: &Option<Config>| config.as_ref().unwrap() == &default_config().unwrap())
            .return_const(String::from("test-token"));
        mock_pwb_nss
            .expect_set_token()
            .times(1)
            .in_sequence(&mut tok_seq)
            .withf(|token: &Option<String>| token.as_ref().unwrap() == "test-token")
            .returning(|_| {});

        mock_pwb_nss
            .expect_get_all_passwd_entries()
            .times(1)
            .returning(|| {
                Response::Success(vec![Passwd {
                    name: "test".to_string(),
                    passwd: "x".to_string(),
                    uid: 1000,
                    gid: 1000,
                    gecos: "Test User".to_string(),
                    dir: "/home/test".to_string(),
                    shell: "/bin/bash".to_string(),
                }])
            });

        let pwb_nss_handler = PwbNssHandler::new(
            Box::new(mock_config_reader),
            Box::new(mock_token_reader),
            Box::new(mock_pwb_nss),
        );

        let response = pwb_nss_handler.handle_request(NssRequest::PasswdGetAll);

        match response {
            NssResponse::Passwd(Response::Success(entries)) => {
                assert_eq!(entries.len(), 1);
                let entry = &entries[0];
                assert_eq!(entry.name, "test");
                assert_eq!(entry.passwd, "x");
                assert_eq!(entry.uid, 1000);
                assert_eq!(entry.gid, 1000);
                assert_eq!(entry.gecos, "Test User");
                assert_eq!(entry.dir, "/home/test");
                assert_eq!(entry.shell, "/bin/bash");
            }
            _ => panic!("Unexpected response"),
        }
    }

    #[test]
    fn test_handle_request_retry_with_success() {
        // Tests that:
        // 1. NSS implementation returns TryAgain
        // 2. Token is updated from token reader with a new token
        // 3. NSS implementation returns Success

        // This covers the case where the token is updated by Workbench after the NSS process has started
        let mut mock_pwb_nss = MockNss::new();
        let mut req_seq = Sequence::new();
        mock_pwb_nss
            .expect_set_config()
            .withf(|config: &Config| config == &default_config().unwrap())
            .returning(|_| {});
        mock_pwb_nss
            .expect_get_config()
            .return_const(default_config());
        mock_pwb_nss
            .expect_get_all_passwd_entries()
            .times(1)
            .in_sequence(&mut req_seq)
            .returning(|| Response::TryAgain);
        mock_pwb_nss
            .expect_get_all_passwd_entries()
            .times(1)
            .in_sequence(&mut req_seq)
            .returning(|| {
                Response::Success(vec![Passwd {
                    name: "test".to_string(),
                    passwd: "x".to_string(),
                    uid: 1000,
                    gid: 1000,
                    gecos: "Test User".to_string(),
                    dir: "/home/test".to_string(),
                    shell: "/bin/bash".to_string(),
                }])
            });
        let mut mock_token_reader = MockTokenReader::new();
        let mut tok_seq = Sequence::new();
        mock_token_reader
            .expect_get_token()
            .times(1)
            .in_sequence(&mut tok_seq)
            .return_const(String::from("invalid-token"));
        mock_pwb_nss
            .expect_set_token()
            .times(1)
            .in_sequence(&mut tok_seq)
            .withf(|token: &Option<String>| token.as_ref().unwrap() == "invalid-token")
            .returning(|_| {});
        mock_pwb_nss
            .expect_get_token()
            .times(1)
            .in_sequence(&mut tok_seq)
            .return_const(Some(String::from("invalid-token")));
        mock_token_reader
            .expect_get_token()
            .times(1)
            .in_sequence(&mut tok_seq)
            .return_const(Some(String::from("valid-token")));
        mock_pwb_nss
            .expect_set_token()
            .times(1)
            .in_sequence(&mut tok_seq)
            .withf(|token: &Option<String>| token.as_ref().unwrap() == "valid-token")
            .returning(|_| {});
        mock_pwb_nss
            .expect_get_token()
            .times(1)
            .in_sequence(&mut tok_seq)
            .return_const(Some(String::from("valid-token")));

        let mut mock_config_reader = MockConfigReader::new();
        default_mock_expects(None, Some(&mut mock_config_reader), None);

        let pwb_nss_handler = PwbNssHandler::new(
            Box::new(mock_config_reader),
            Box::new(mock_token_reader),
            Box::new(mock_pwb_nss),
        );

        let response = pwb_nss_handler.handle_request(NssRequest::PasswdGetAll);

        match response {
            NssResponse::Passwd(Response::Success(entries)) => {
                assert_eq!(entries.len(), 1);
                let entry = &entries[0];
                assert_eq!(entry.name, "test");
                assert_eq!(entry.passwd, "x");
                assert_eq!(entry.uid, 1000);
                assert_eq!(entry.gid, 1000);
                assert_eq!(entry.gecos, "Test User");
                assert_eq!(entry.dir, "/home/test");
                assert_eq!(entry.shell, "/bin/bash");
            }
            _ => panic!("Unexpected response"),
        }
    }

    #[test]
    fn test_handle_request_retry_none_token() {
        // Tests that:
        // 1. NSS implementation returns TryAgain
        // 2. Token is updated from token reader, which returns None (this indicates that the token has been revoked from the filesystem)
        // 3. Handler returns Unavail and does not retry

        // This covers the case where the token is revoked by Workbench (e.g. user provisioning is turned off) after the NSS process has started

        let mut mock_pwb_nss = MockNss::new();
        mock_pwb_nss
            .expect_get_all_passwd_entries()
            .times(1)
            .returning(|| Response::TryAgain);
        mock_pwb_nss
            .expect_set_config()
            .withf(|config: &Config| config == &default_config().unwrap())
            .returning(|_| {});
        mock_pwb_nss
            .expect_get_config()
            .return_const(default_config());

        let mut mock_config_reader = MockConfigReader::new();
        let mut mock_token_reader = MockTokenReader::new();
        let mut tok_seq = Sequence::new();
        mock_token_reader
            .expect_get_token()
            .times(1)
            .in_sequence(&mut tok_seq)
            .return_const(Some(String::from("invalid-token")));
        mock_pwb_nss
            .expect_set_token()
            .times(1)
            .in_sequence(&mut tok_seq)
            .withf(|token: &Option<String>| {
                if let Some(token) = token {
                    token == "invalid-token"
                } else {
                    false
                }
            })
            .returning(|_| {});
        mock_pwb_nss
            .expect_get_token()
            .times(1)
            .in_sequence(&mut tok_seq)
            .return_const(Some(String::from("invalid-token")));
        mock_token_reader
            .expect_get_token()
            .times(1)
            .in_sequence(&mut tok_seq)
            .return_const(None);
        mock_pwb_nss
            .expect_set_token()
            .times(1)
            .in_sequence(&mut tok_seq)
            .withf(|token: &Option<String>| token.is_none())
            .returning(|_| {});
        mock_pwb_nss
            .expect_get_token()
            .times(1)
            .in_sequence(&mut tok_seq)
            .return_const(None);

        default_mock_expects(None, Some(&mut mock_config_reader), None);

        let pwb_nss_handler = PwbNssHandler::new(
            Box::new(mock_config_reader),
            Box::new(mock_token_reader),
            Box::new(mock_pwb_nss),
        );

        let response = pwb_nss_handler.handle_request(NssRequest::PasswdGetAll);

        match response {
            NssResponse::Passwd(Response::Unavail) => {}
            _ => panic!("Unexpected response"),
        }
    }

    #[test]
    fn test_handle_request_none_config() {
        // Tests that: handler returns Unavail when config is None
        let mut mock_pwb_nss = MockNss::new();
        mock_pwb_nss
            .expect_get_all_passwd_entries()
            .returning(|| Response::Unavail);
        mock_pwb_nss.expect_get_config().return_const(None);
        mock_pwb_nss.expect_get_token().return_const(None);
        let mut mock_config_reader = MockConfigReader::new();
        let mock_token_reader = MockTokenReader::new();
        mock_config_reader.expect_read_config().return_const(None);

        let pwb_nss_handler = PwbNssHandler::new(
            Box::new(mock_config_reader),
            Box::new(mock_token_reader),
            Box::new(mock_pwb_nss),
        );

        let response = pwb_nss_handler.handle_request(NssRequest::PasswdGetAll);

        match response {
            NssResponse::Passwd(Response::Unavail) => {}
            _ => panic!("Unexpected response"),
        }
    }

    #[test]
    fn test_handle_request_none_token()
    // Tests that: handler returns Unavail when token is None
    {
        let mut mock_pwb_nss = MockNss::new();
        mock_pwb_nss.expect_get_token().return_const(None);
        mock_pwb_nss
            .expect_get_config()
            .return_const(default_config());
        mock_pwb_nss.expect_set_config().returning(|_| {});
        let mut mock_config_reader = MockConfigReader::new();
        mock_config_reader
            .expect_read_config()
            .return_const(default_config());
        let mut mock_token_reader = MockTokenReader::new();
        mock_token_reader.expect_get_token().return_const(None);

        let pwb_nss_handler = PwbNssHandler::new(
            Box::new(mock_config_reader),
            Box::new(mock_token_reader),
            Box::new(mock_pwb_nss),
        );

        let response = pwb_nss_handler.handle_request(NssRequest::PasswdGetAll);

        match response {
            NssResponse::Passwd(Response::Unavail) => {}
            _ => panic!("Unexpected response"),
        }
    }

    #[test]
    fn test_handle_get_passwd_entry_by_uid() {
        let mut mock_pwb_nss = MockNss::new();
        mock_pwb_nss
            .expect_get_passwd_entry_by_uid()
            .returning(|uid| {
                Response::Success(Passwd {
                    name: "test".to_string(),
                    passwd: "x".to_string(),
                    uid,
                    gid: 1000,
                    gecos: "Test User".to_string(),
                    dir: "/home/test".to_string(),
                    shell: "/bin/bash".to_string(),
                })
            });
        let mut mock_config_reader = MockConfigReader::new();
        let mut mock_token_reader = MockTokenReader::new();
        default_mock_expects(
            Some(&mut mock_pwb_nss),
            Some(&mut mock_config_reader),
            Some(&mut mock_token_reader),
        );

        let pwb_nss_handler = PwbNssHandler::new(
            Box::new(mock_config_reader),
            Box::new(mock_token_reader),
            Box::new(mock_pwb_nss),
        );

        let response = pwb_nss_handler.handle_request(NssRequest::PasswdGetByUid(1000));

        match response {
            NssResponse::PasswdEntry(Response::Success(entry)) => {
                assert_eq!(entry.name, "test");
                assert_eq!(entry.passwd, "x");
                assert_eq!(entry.uid, 1000);
                assert_eq!(entry.gid, 1000);
                assert_eq!(entry.gecos, "Test User");
                assert_eq!(entry.dir, "/home/test");
                assert_eq!(entry.shell, "/bin/bash");
            }
            _ => panic!("Unexpected response"),
        }
    }

    #[test]
    fn test_handle_get_passwd_entry_by_name() {
        let mut mock_pwb_nss = MockNss::new();
        mock_pwb_nss
            .expect_get_passwd_entry_by_name()
            .returning(|name| {
                Response::Success(Passwd {
                    name: name.clone(),
                    passwd: "x".to_string(),
                    uid: 1000,
                    gid: 1000,
                    gecos: "Test User".to_string(),
                    dir: "/home/test".to_string(),
                    shell: "/bin/bash".to_string(),
                })
            });
        let mut mock_config_reader = MockConfigReader::new();
        let mut mock_token_reader = MockTokenReader::new();
        default_mock_expects(
            Some(&mut mock_pwb_nss),
            Some(&mut mock_config_reader),
            Some(&mut mock_token_reader),
        );

        let pwb_nss_handler = PwbNssHandler::new(
            Box::new(mock_config_reader),
            Box::new(mock_token_reader),
            Box::new(mock_pwb_nss),
        );

        let response =
            pwb_nss_handler.handle_request(NssRequest::PasswdGetByName("test".to_string()));

        match response {
            NssResponse::PasswdEntry(Response::Success(entry)) => {
                assert_eq!(entry.name, "test");
                assert_eq!(entry.passwd, "x");
                assert_eq!(entry.uid, 1000);
                assert_eq!(entry.gid, 1000);
                assert_eq!(entry.gecos, "Test User");
                assert_eq!(entry.dir, "/home/test");
                assert_eq!(entry.shell, "/bin/bash");
            }
            _ => panic!("Unexpected response"),
        }
    }

    #[test]
    fn test_handle_get_all_group_entries() {
        let mut mock_pwb_nss = MockNss::new();
        mock_pwb_nss.expect_get_all_group_entries().returning(|| {
            Response::Success(vec![Group {
                name: "test".to_string(),
                passwd: "x".to_string(),
                gid: 1000,
                members: vec!["test".to_string()],
            }])
        });
        let mut mock_config_reader = MockConfigReader::new();
        let mut mock_token_reader = MockTokenReader::new();
        default_mock_expects(
            Some(&mut mock_pwb_nss),
            Some(&mut mock_config_reader),
            Some(&mut mock_token_reader),
        );

        let pwb_nss_handler = PwbNssHandler::new(
            Box::new(mock_config_reader),
            Box::new(mock_token_reader),
            Box::new(mock_pwb_nss),
        );

        let response = pwb_nss_handler.handle_request(NssRequest::GroupGetAll);

        match response {
            NssResponse::Group(Response::Success(entries)) => {
                assert_eq!(entries.len(), 1);
                let entry = &entries[0];
                assert_eq!(entry.name, "test");
                assert_eq!(entry.passwd, "x");
                assert_eq!(entry.gid, 1000);
                assert_eq!(entry.members, vec!["test".to_string()]);
            }
            _ => panic!("Unexpected response"),
        }
    }

    #[test]
    fn test_handle_get_group_entry_by_gid() {
        let mut mock_pwb_nss = MockNss::new();
        mock_pwb_nss
            .expect_get_group_entry_by_gid()
            .returning(|gid| {
                Response::Success(Group {
                    name: "test".to_string(),
                    passwd: "x".to_string(),
                    gid,
                    members: vec!["test".to_string()],
                })
            });
        let mut mock_config_reader = MockConfigReader::new();
        let mut mock_token_reader = MockTokenReader::new();
        default_mock_expects(
            Some(&mut mock_pwb_nss),
            Some(&mut mock_config_reader),
            Some(&mut mock_token_reader),
        );

        let pwb_nss_handler = PwbNssHandler::new(
            Box::new(mock_config_reader),
            Box::new(mock_token_reader),
            Box::new(mock_pwb_nss),
        );

        let response = pwb_nss_handler.handle_request(NssRequest::GroupGetByGid(1000));

        match response {
            NssResponse::GroupEntry(Response::Success(entry)) => {
                assert_eq!(entry.name, "test");
                assert_eq!(entry.passwd, "x");
                assert_eq!(entry.gid, 1000);
                assert_eq!(entry.members, vec!["test".to_string()]);
            }
            _ => panic!("Unexpected response"),
        }
    }

    #[test]
    fn test_handle_get_group_entry_by_name() {
        let mut mock_pwb_nss = MockNss::new();
        mock_pwb_nss
            .expect_get_group_entry_by_name()
            .returning(|name| {
                Response::Success(Group {
                    name: name.clone(),
                    passwd: "x".to_string(),
                    gid: 1000,
                    members: vec!["test".to_string()],
                })
            });
        let mut mock_config_reader = MockConfigReader::new();
        let mut mock_token_reader = MockTokenReader::new();
        default_mock_expects(
            Some(&mut mock_pwb_nss),
            Some(&mut mock_config_reader),
            Some(&mut mock_token_reader),
        );

        let pwb_nss_handler = PwbNssHandler::new(
            Box::new(mock_config_reader),
            Box::new(mock_token_reader),
            Box::new(mock_pwb_nss),
        );

        let response =
            pwb_nss_handler.handle_request(NssRequest::GroupGetByName("test".to_string()));

        match response {
            NssResponse::GroupEntry(Response::Success(entry)) => {
                assert_eq!(entry.name, "test");
                assert_eq!(entry.passwd, "x");
                assert_eq!(entry.gid, 1000);
                assert_eq!(entry.members, vec!["test".to_string()]);
            }
            _ => panic!("Unexpected response"),
        }
    }

    #[test]
    fn test_handle_get_all_shadow_entries() {
        let mut mock_pwb_nss = MockNss::new();
        mock_pwb_nss.expect_get_all_shadow_entries().returning(|| {
            Response::Success(vec![Shadow {
                name: "test".to_string(),
                passwd: "x".to_string(),
                last_change: 0,
                change_min_days: 0,
                change_max_days: 99999,
                change_warn_days: 7,
                change_inactive_days: -1,
                expire_date: -1,
                reserved: 0,
            }])
        });
        let mut mock_config_reader = MockConfigReader::new();
        let mut mock_token_reader = MockTokenReader::new();
        default_mock_expects(
            Some(&mut mock_pwb_nss),
            Some(&mut mock_config_reader),
            Some(&mut mock_token_reader),
        );

        let pwb_nss_handler = PwbNssHandler::new(
            Box::new(mock_config_reader),
            Box::new(mock_token_reader),
            Box::new(mock_pwb_nss),
        );

        let response = pwb_nss_handler.handle_request(NssRequest::ShadowGetAll);

        match response {
            NssResponse::Shadow(Response::Success(entries)) => {
                assert_eq!(entries.len(), 1);
                let entry = &entries[0];
                assert_eq!(entry.name, "test");
                assert_eq!(entry.passwd, "x");
                assert_eq!(entry.last_change, 0);
                assert_eq!(entry.change_min_days, 0);
                assert_eq!(entry.change_max_days, 99999);
                assert_eq!(entry.change_warn_days, 7);
                assert_eq!(entry.change_inactive_days, -1);
                assert_eq!(entry.expire_date, -1);
                assert_eq!(entry.reserved, 0);
            }
            _ => panic!("Unexpected response"),
        }
    }

    #[test]
    fn test_handle_get_shadow_entry_by_name() {
        let mut mock_pwb_nss = MockNss::new();
        mock_pwb_nss
            .expect_get_shadow_entry_by_name()
            .returning(|name| {
                Response::Success(Shadow {
                    name: name.clone(),
                    passwd: "x".to_string(),
                    last_change: 0,
                    change_min_days: 0,
                    change_max_days: 99999,
                    change_warn_days: 7,
                    change_inactive_days: -1,
                    expire_date: -1,
                    reserved: 0,
                })
            });
        let mut mock_config_reader = MockConfigReader::new();
        let mut mock_token_reader = MockTokenReader::new();
        default_mock_expects(
            Some(&mut mock_pwb_nss),
            Some(&mut mock_config_reader),
            Some(&mut mock_token_reader),
        );

        let pwb_nss_handler = PwbNssHandler::new(
            Box::new(mock_config_reader),
            Box::new(mock_token_reader),
            Box::new(mock_pwb_nss),
        );

        let response =
            pwb_nss_handler.handle_request(NssRequest::ShadowGetByName("test".to_string()));

        match response {
            NssResponse::ShadowEntry(Response::Success(entry)) => {
                assert_eq!(entry.name, "test");
                assert_eq!(entry.passwd, "x");
                assert_eq!(entry.last_change, 0);
                assert_eq!(entry.change_min_days, 0);
                assert_eq!(entry.change_max_days, 99999);
                assert_eq!(entry.change_warn_days, 7);
                assert_eq!(entry.change_inactive_days, -1);
                assert_eq!(entry.expire_date, -1);
                assert_eq!(entry.reserved, 0);
            }
            _ => panic!("Unexpected response"),
        }
    }
}
