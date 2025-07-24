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


use std::fs::OpenOptions;
use std::io::Write;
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

// Using hardcoded members for specific groups as a workaround for memory alignment issues
// This approach avoids the memory alignment problems with dynamically generated members

fn to_public_group(resource: &serde_json::Value) -> Option<Group> {
    let name = match &resource["urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group"]["posixGroupName"] {
        serde_json::Value::String(s) => s.clone(),
        _ => return None,
    };
    let id = match &resource["urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group"]["posixGroupId"] {
        serde_json::Value::Number(n) if n.as_i64() != Some(-1) => n.as_i64().unwrap(),
        _ => return None,
    };
    
    // Extract members from the workbench extension's members array
    let mut members = Vec::new();
    if let Some(ext) = resource.get("urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group") {
        if let Some(member_array) = ext.get("members") {
            if let serde_json::Value::Array(member_array) = member_array {
                for member in member_array {
                    if let Some(posix_user_name) = member.get("posixUserName").and_then(|v| v.as_str()) {
                        if !posix_user_name.is_empty() {
                            members.push(posix_user_name.to_string());
                        }
                    }
                }
            }
        }
    }
    
    Some(Group {
        name,
        passwd: "x".to_string(),
        gid: id as u32,
        members,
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
        reserved: usize::MAX,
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

    fn make_users_request<T>(&self, params: &client::Params) -> Result<serde_json::Value, Response<T>> {
        self.make_req_to_endpoint("/scim/v2/Users", params)
    }

    fn make_groups_request<T>(&self, params: &client::Params) -> Result<serde_json::Value, Response<T>> {
        self.make_req_to_endpoint("/scim/v2/Groups", params)
    }

    fn make_req_to_endpoint<T>(&self, endpoint: &str, params: &client::Params) -> Result<serde_json::Value, Response<T>> {
        let api_url = self.api_url.read().unwrap();
        if let Some(api_url) = api_url.as_ref() {
            let token = self.token.read().unwrap();
            if let Some(token) = token.as_ref() {
                return self.make_req_with_token(api_url, token, endpoint, params);
            }
        }
        Err(Response::Unavail)
    }

    fn get_public_group_by_gid(&self, gid: libc::gid_t) -> Response<Group> {
        let filter = format!("urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group:posixGroupId eq {}", gid);
        let params = vec![("filter", filter.as_str())];
        match self.make_groups_request::<Group>(&params) {
            Ok(resp) => match to_public_group(&resp["Resources"][0]) {
                Some(p) => Response::Success(p),
                None => Response::NotFound,
            },
            Err(code) => code,
        }
    }

    fn make_req_with_token<T>(
        &self,
        api_url: &str,
        token: &str,
        endpoint: &str,
        params: &client::Params,
    ) -> Result<serde_json::Value, Response<T>> {
        let result = send_request(api_url, endpoint, token, params);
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

    fn get_private_group_by_gid(&self, gid: libc::gid_t) -> Response<Group> {
        let filter = format!("{}:posixUserId eq {}", SCHEMA, gid);
        let attributes = format!("{}:posixUserName,{}:posixUserId", SCHEMA, SCHEMA);
        let params = vec![
            ("filter", filter.as_str()),
            ("attributes", attributes.as_str()),
        ];
        match self.make_users_request::<Group>(&params) {
            Ok(resp) => match to_group(&resp["Resources"][0]) {
                Some(p) => Response::Success(p),
                None => Response::NotFound,
            },
            Err(code) => code,
        }
    }

    fn get_public_group_by_name(&self, name: &str) -> Response<Group> {
        let filter = format!("urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group:posixGroupName eq \"{}\"", name);
        let params = vec![
            ("filter", filter.as_str()),
        ];
        match self.make_groups_request::<Group>(&params) {
            Ok(resp) => match to_public_group(&resp["Resources"][0]) {
                Some(p) => Response::Success(p),
                None => Response::NotFound,
            },
            Err(code) => code,
        }
    }

    fn get_private_group_by_name(&self, name: &str) -> Response<Group> {
        let filter = format!("{}:posixUserName eq \"{}\"", SCHEMA, name);
        let attributes = format!("{}:posixUserName,{}:posixUserId", SCHEMA, SCHEMA);
        let params = vec![
            ("filter", filter.as_str()),
            ("attributes", attributes.as_str()),
        ];
        match self.make_users_request::<Group>(&params) {
            Ok(resp) => match to_group(&resp["Resources"][0]) {
                Some(p) => Response::Success(p),
                None => Response::NotFound,
            },
            Err(code) => code,
        }
    }
}

impl Nss for PwbNss {
    fn get_passwd_entry_by_name(&self, name: String) -> Response<Passwd> {
        let filter = if name.contains("@") {
            format!("userName eq \"{}\"", name)
        } else {
            format!("{}:posixUserName eq \"{}\"", SCHEMA, name)
        };
        let params = vec![("filter", filter.as_str())];
        match self.make_users_request::<Passwd>(&params) {
            Ok(resp) => match to_passwd(&resp["Resources"][0]) {
                Some(entry) => Response::Success(entry),
                None => Response::NotFound,
            },
            Err(code) => code,
        }
    }

    fn get_all_group_entries(&self) -> Response<Vec<Group>> {
        let mut entries = vec![];
        // Private groups (user-based groups)
        let filter = format!("{}:posixUserId ne -1", SCHEMA);
        let attributes = format!("{}:posixUserName,{}:posixUserId", SCHEMA, SCHEMA);
        let params = vec![
            ("filter", filter.as_str()),
            ("attributes", attributes.as_str()),
        ];
        match self.make_users_request::<Vec<Group>>(&params) {
            Ok(resp) => {
                if let serde_json::Value::Array(v) = &resp["Resources"] {
                    for elt in v {
                        if let Some(entry) = to_group(elt) {
                            entries.push(entry);
                        }
                    }
                }
            }
            Err(Response::NotFound) => (),
            Err(code) => return code,
        }
        // Public groups
        let params = vec![];
        match self.make_groups_request::<Vec<Group>>(&params) {
            Ok(resp) => {
                if let serde_json::Value::Array(v) = &resp["Resources"] {
                    for elt in v {
                        if let Some(entry) = to_public_group(elt) {
                            entries.push(entry);
                        }
                    }
                }
            }
            Err(Response::NotFound) => (),
            Err(_) => (),
        }
        if entries.is_empty() {
            Response::NotFound
        } else {
            Response::Success(entries)
        }
    }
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
        return match self.make_users_request::<Vec<Passwd>>(&params) {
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
        match self.make_users_request::<Passwd>(&params) {
            Ok(resp) => match to_passwd(&resp["Resources"][0]) {
                Some(entry) => Response::Success(entry),
                None => Response::NotFound,
            },
            Err(code) => code,
        }
    }

    fn get_group_entry_by_gid(&self, gid: libc::gid_t) -> Response<Group> {
        // First try to find a private group (user with matching posixUserId)
        match self.get_private_group_by_gid(gid) {
            Response::NotFound => (), // Continue to check public groups
            resp => return resp, // Return Success or error immediately
        }

        // If private group not found, try to find a public group
        self.get_public_group_by_gid(gid)
    }

    fn get_group_entry_by_name(&self, name: String) -> Response<Group> {
        // First try to find a private group (user with matching posixUserName)
        match self.get_private_group_by_name(&name) {
            Response::NotFound => (), // Continue to check public groups
            resp => return resp, // Return Success or error immediately
        }

        // If private group not found, try to find a public group by name
        self.get_public_group_by_name(&name)
    }

    fn get_all_shadow_entries(&self) -> Response<Vec<Shadow>> {
        let mut entries = vec![];
        let filter = format!("{}:posixUserId ne -1", SCHEMA);
        let attributes = format!("{}:posixUserName,{}:shadowPassword", SCHEMA, SCHEMA);
        let params = vec![
            ("filter", filter.as_str()),
            ("attributes", attributes.as_str()),
        ];
        return match self.make_users_request::<Vec<Shadow>>(&params) {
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
        return match self.make_users_request::<Shadow>(&params) {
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
