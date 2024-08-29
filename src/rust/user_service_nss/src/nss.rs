/*
 * nss.rs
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

use crate::config::Config;

use crate::client::{self, send_request};
use libnss::group::Group;
use libnss::interop::Response;
use libnss::passwd::Passwd;
use libnss::shadow::Shadow;
use std::sync::RwLock;

#[cfg(test)]
use mockall::automock;

pub const SCHEMA: &str = "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User";
const HOMEDIR: &str = "/home";
const SHELL: &str = "/bin/bash";

pub type Token = Option<String>;

fn to_passwd(resource: &serde_json::Value) -> Option<Passwd> {
    let gecos = match &resource["displayName"] {
        serde_json::Value::String(s) => s.clone(),
        _ => "".to_string(),
    };
    let name = match &resource[SCHEMA]["posixUserName"] {
        serde_json::Value::String(s) => s.clone(),
        _ => return None,
    };
    let id = match &resource[SCHEMA]["posixUserId"] {
        serde_json::Value::Number(n) if n.as_i64() != Some(-1) => n.as_i64().unwrap(),
        _ => return None,
    };
    let homedir = match &resource[SCHEMA]["homeDirectory"] {
        serde_json::Value::String(s) => s.clone(),
        _ => format!("{}/{}", HOMEDIR, name),
    };
    Some(Passwd {
        name: name,
        passwd: "x".to_string(),
        uid: id as u32,
        gid: id as u32,
        gecos: gecos,
        dir: homedir,
        shell: SHELL.to_string(),
    })
}

fn to_group(resource: &serde_json::Value) -> Option<Group> {
    let name = match &resource[SCHEMA]["posixUserName"] {
        serde_json::Value::String(s) => s.clone(),
        _ => return None,
    };
    let id = match &resource[SCHEMA]["posixUserId"] {
        serde_json::Value::Number(n) if n.as_i64() != Some(-1) => n.as_i64().unwrap(),
        _ => return None,
    };
    Some(Group {
        name: name,
        passwd: "x".to_string(),
        gid: id as u32,
        members: vec![],
    })
}

fn to_shadow(resource: &serde_json::Value) -> Option<Shadow> {
    let name = match &resource[SCHEMA]["posixUserName"] {
        serde_json::Value::String(s) => s.clone(),
        _ => return None,
    };
    let pwd = match &resource[SCHEMA]["shadowPassword"] {
        serde_json::Value::String(s) => s.clone(),
        _ => return None,
    };
    Some(Shadow {
        name: name,
        passwd: pwd,
        // TODO: Compute this from meta.created.
        last_change: 19046,
        // The following imitates entries created by adduser.
        change_min_days: 0,
        change_max_days: 99999,
        change_warn_days: 7,
        change_inactive_days: -1,
        expire_date: -1,
        reserved: u64::MAX,
    })
}

pub struct PwbNss {
    config: RwLock<Option<Config>>,
    token: RwLock<Token>,
    api_url: RwLock<Option<String>>,
}

#[cfg_attr(test, automock)]

pub trait Nss: Send + Sync {
    fn get_config(&self) -> Option<Config>;
    fn set_config(&self, config: Config);
    fn get_token(&self) -> Token;
    fn set_token(&self, token: Token);
    fn get_all_passwd_entries(&self) -> Response<Vec<Passwd>>;
    fn get_passwd_entry_by_uid(&self, uid: libc::uid_t) -> Response<Passwd>;
    fn get_passwd_entry_by_name(&self, name: String) -> Response<Passwd>;
    fn get_all_group_entries(&self) -> Response<Vec<Group>>;
    fn get_group_entry_by_gid(&self, gid: libc::gid_t) -> Response<Group>;
    fn get_group_entry_by_name(&self, name: String) -> Response<Group>;
    fn get_all_shadow_entries(&self) -> Response<Vec<Shadow>>;
    fn get_shadow_entry_by_name(&self, name: String) -> Response<Shadow>;
}

impl PwbNss {
    pub fn new(config: Option<Config>, token: Token) -> PwbNss {
        let pwb_nss = PwbNss {
            config: RwLock::new(config),
            api_url: RwLock::new(None),
            token: RwLock::new(token),
        };
        pwb_nss.set_api_url();
        pwb_nss
    }

    fn set_api_url(&self) {
        let mut new_url: Option<String> = None;
        let config = self.get_config();
        if let Some(config) = config {
            new_url = Some(config.workbench_server_address.clone());
        }
        let mut api_url = self.api_url.write().unwrap();
        *api_url = new_url;
    }

    fn make_req<T>(&self, params: &client::Params) -> Result<serde_json::Value, Response<T>> {
        let api_url = self.api_url.read().unwrap();
        if let Some(api_url) = api_url.as_ref() {
            let token = self.token.read().unwrap();
            if let Some(token) = token.as_ref() {
                return self.make_req_with_token(api_url, token, params);
            }
        }
        Err(Response::Unavail)
    }

    fn make_req_with_token<T>(
        &self,
        api_url: &str,
        token: &str,
        params: &client::Params,
    ) -> Result<serde_json::Value, Response<T>> {
        let result = send_request(api_url, "/scim/v2/Users", token, params);
        match result {
            Ok(resp) => {
                if resp.status() != 200 {
                    if resp.status() == 401 {
                        return Err(Response::TryAgain);
                    }
                    return Err(Response::Unavail);
                }
                let decoded: serde_json::Value =
                    serde_json::from_str(resp.body()).map_err(|_| Response::Unavail)?;
                if decoded["totalResults"] == 0 {
                    return Err(Response::NotFound);
                }
                return Ok(decoded);
            }
            _ => {
                return Err(Response::Unavail);
            }
        }
    }
}

impl Nss for PwbNss {
    fn get_config(&self) -> Option<Config> {
        let config_reader = self.config.read().unwrap();
        config_reader.clone()
    }

    fn set_config(&self, config: Config) {
        let mut config_writer = self.config.write().unwrap();
        *config_writer = Some(config.clone());
        drop(config_writer);
        self.set_api_url();
    }

    fn get_token(&self) -> Token {
        let token_reader = self.token.read().unwrap();
        token_reader.clone()
    }

    fn set_token(&self, token: Token) {
        let mut token_writer = self.token.write().unwrap();
        *token_writer = token.clone();
    }

    fn get_all_passwd_entries(&self) -> Response<Vec<Passwd>> {
        let mut entries = vec![];
        let filter = format!("{}:posixUserId ne -1", SCHEMA);
        let params = vec![("filter", filter.as_str())];
        return match self.make_req::<Vec<Passwd>>(&params) {
            Ok(resp) => {
                if let serde_json::Value::Array(v) = &resp["Resources"] {
                    for elt in v {
                        match to_passwd(elt) {
                            Some(entry) => entries.push(entry),
                            None => (),
                        }
                    }
                    Response::Success(entries)
                } else {
                    Response::NotFound
                }
            }
            Err(code) => return code,
        };
    }

    fn get_passwd_entry_by_uid(&self, uid: libc::uid_t) -> Response<Passwd> {
        let filter = format!("{}:posixUserId eq {}", SCHEMA, uid);
        let params = vec![("filter", filter.as_str())];
        return match self.make_req::<Passwd>(&params) {
            Ok(resp) => match to_passwd(&resp["Resources"][0]) {
                Some(p) => Response::Success(p),
                None => Response::NotFound,
            },
            Err(code) => code,
        };
    }

    fn get_passwd_entry_by_name(&self, name: String) -> Response<Passwd> {
        let filter = if name.contains("@") {
            format!("userName eq \"{}\"", name)
        } else {
            format!("{}:posixUserName eq \"{}\"", SCHEMA, name)
        };
        let params = vec![("filter", filter.as_str())];
        return match self.make_req(&params) {
            Ok(resp) => match to_passwd(&resp["Resources"][0]) {
                Some(p) => Response::Success(p),
                None => Response::NotFound,
            },
            Err(code) => code,
        };
    }

    fn get_all_group_entries(&self) -> Response<Vec<Group>> {
        let mut entries = vec![];
        let filter = format!("{}:posixUserId ne -1", SCHEMA);
        let attributes = format!("{}:posixUserName,{}:posixUserId", SCHEMA, SCHEMA);
        let params = vec![
            ("filter", filter.as_str()),
            ("attributes", attributes.as_str()),
        ];
        return match self.make_req::<Vec<Group>>(&params) {
            Ok(resp) => {
                if let serde_json::Value::Array(v) = &resp["Resources"] {
                    for elt in v {
                        match to_group(elt) {
                            Some(entry) => entries.push(entry),
                            None => (),
                        }
                    }
                    Response::Success(entries)
                } else {
                    Response::NotFound
                }
            }
            Err(code) => code,
        };
    }

    fn get_group_entry_by_gid(&self, gid: libc::gid_t) -> Response<Group> {
        let filter = format!("{}:posixUserId eq {}", SCHEMA, gid);
        let attributes = format!("{}:posixUserName,{}:posixUserId", SCHEMA, SCHEMA);
        let params = vec![
            ("filter", filter.as_str()),
            ("attributes", attributes.as_str()),
        ];
        return match self.make_req::<Group>(&params) {
            Ok(resp) => match to_group(&resp["Resources"][0]) {
                Some(p) => Response::Success(p),
                None => Response::NotFound,
            },
            Err(code) => code,
        };
    }

    fn get_group_entry_by_name(&self, name: String) -> Response<Group> {
        let filter = format!("{}:posixUserName eq \"{}\"", SCHEMA, name);
        let attributes = format!("{}:posixUserName,{}:posixUserId", SCHEMA, SCHEMA);
        let params = vec![
            ("filter", filter.as_str()),
            ("attributes", attributes.as_str()),
        ];
        return match self.make_req::<Group>(&params) {
            Ok(resp) => match to_group(&resp["Resources"][0]) {
                Some(p) => Response::Success(p),
                None => Response::NotFound,
            },
            Err(code) => code,
        };
    }

    fn get_all_shadow_entries(&self) -> Response<Vec<Shadow>> {
        let mut entries = vec![];
        let filter = format!("{}:posixUserId ne -1", SCHEMA);
        let attributes = format!("{}:posixUserName,{}:shadowPassword", SCHEMA, SCHEMA);
        let params = vec![
            ("filter", filter.as_str()),
            ("attributes", attributes.as_str()),
        ];
        return match self.make_req::<Vec<Shadow>>(&params) {
            Ok(resp) => {
                if let serde_json::Value::Array(v) = &resp["Resources"] {
                    for elt in v {
                        match to_shadow(elt) {
                            Some(entry) => entries.push(entry),
                            None => (),
                        }
                    }
                    Response::Success(entries)
                } else {
                    Response::NotFound
                }
            }
            Err(code) => code,
        };
    }

    fn get_shadow_entry_by_name(&self, name: String) -> Response<Shadow> {
        let filter = if name.contains("@") {
            format!("userName eq \"{}\"", name)
        } else {
            format!("{}:posixUserName eq \"{}\"", SCHEMA, name)
        };
        let attributes = format!("{}:posixUserName,{}:shadowPassword", SCHEMA, SCHEMA);
        let params = vec![
            ("filter", filter.as_str()),
            ("attributes", attributes.as_str()),
        ];
        return match self.make_req::<Shadow>(&params) {
            Ok(resp) => match to_shadow(&resp["Resources"][0]) {
                Some(p) => Response::Success(p),
                None => Response::NotFound,
            },
            Err(code) => code,
        };
    }
}

#[cfg(test)]
mod tests;
