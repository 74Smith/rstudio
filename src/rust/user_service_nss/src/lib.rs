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

mod config;
mod token;

use std::fs;
use std::path::Path;
use std::sync::RwLock;
use std::time::Duration;

use config::Config;
use libc;
use libnss::group::{Group, GroupHooks};
use libnss::interop::Response;
use libnss::passwd::{Passwd, PasswdHooks};
use libnss::shadow::{Shadow, ShadowHooks};
use libnss::{libnss_group_hooks, libnss_passwd_hooks, libnss_shadow_hooks};
use serde_json;
use token::NSS_TOKEN;
use ureq;
use url::Url;

const HOMEDIR: &str = "/home";
const SHELL: &str = "/bin/bash";
/// The extension schema containing passwd & shadow-related attributes.
const SCHEMA: &str = "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User";
const WORKBENCH_NSS_CONFIG_PATH: &str = "/etc/rstudio/workbench_nss.conf";

/// Get the users API URL from the config file.
///
/// # Arguments
///
/// * `path` - The path to the config file
///
/// # Returns
///
/// * `Option<Url>` - The users API URL, or None if the config file doesn't exist or is invalid
fn get_users_api_url(path: &str) -> Option<Url> {
    let path = Path::new(path);
    if !path.exists() {
        return None;
    }

    match fs::read_to_string(path) {
        Ok(contents) => match Config::new(&contents) {
            Ok(config) => {
                match Url::parse(&format!(
                    "{}/scim/v2/Users",
                    config
                        .workbench_server_address
                        .trim()
                        .trim_end_matches('/')
                )) {
                    Ok(url) => Some(url),
                    Err(_) => None,
                }
            }
            Err(_) => None,
        },
        Err(_) => None,
    }
}

lazy_static! {
    static ref BASE_URL: RwLock<Option<Url>> =
        RwLock::new(get_users_api_url(WORKBENCH_NSS_CONFIG_PATH));
    static ref AGENT: ureq::Agent = ureq::builder()
        .middleware(auth_middleware)
        .timeout(Duration::from_secs(3))
        .user_agent("nss/0.1")
        .build();
}

// TODO: Set auth-related headers correctly.
fn auth_middleware(
    req: ureq::Request,
    next: ureq::MiddlewareNext,
) -> Result<ureq::Response, ureq::Error> {
    next.handle(req.set("Authorization", &format!("Bearer {}", NSS_TOKEN)))
}

struct PwbPassword;
libnss_passwd_hooks!(pwb, PwbPassword);

impl PasswdHooks for PwbPassword {
    fn get_all_entries() -> Response<Vec<Passwd>> {
        let read_lock = BASE_URL.read().unwrap();
        if let Some(mut url) = read_lock.clone() {
            let mut entries = vec![];
            // FIXME: Implement paging.

            url.set_query(Some(&format!(
                "count=100&startIndex=1&filter={}:posixUserId ne -1",
                SCHEMA
            )));
            match make_req::<Vec<Passwd>>(&url) {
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
                Err(code) => code,
            }
        } else {
            Response::Unavail
        }
    }

    fn get_entry_by_uid(uid: libc::uid_t) -> Response<Passwd> {
        let read_lock = BASE_URL.read().unwrap();
        if let Some(mut url) = read_lock.clone() {
            url.set_query(Some(&format!("filter={}:posixUserId eq {}", SCHEMA, uid)));
            match make_req::<Passwd>(&url) {
                Ok(resp) => match to_passwd(&resp["Resources"][0]) {
                    Some(p) => Response::Success(p),
                    None => Response::NotFound,
                },
                Err(code) => code,
            }
        } else {
            Response::Unavail
        }
    }

    fn get_entry_by_name(name: String) -> Response<Passwd> {
        let read_lock = BASE_URL.read().unwrap();
        if let Some(mut url) = read_lock.clone() {
            let query = if name.contains("@") {
                format!("filter=userName eq \"{}\"", name)
            } else {
                format!("filter={}:posixUserName eq \"{}\"", SCHEMA, name)
            };
            url.set_query(Some(&query));
            match make_req::<Passwd>(&url) {
                Ok(resp) => match to_passwd(&resp["Resources"][0]) {
                    Some(p) => Response::Success(p),
                    None => Response::NotFound,
                },
                Err(code) => code,
            }
        } else {
            Response::Unavail
        }
    }
}

struct PwbGroup;
libnss_group_hooks!(pwb, PwbGroup);

impl GroupHooks for PwbGroup {
    fn get_all_entries() -> Response<Vec<Group>> {
        let read_lock = BASE_URL.read().unwrap();
        if let Some(mut url) = read_lock.clone() {
            let mut entries = vec![];
            // FIXME: Implement paging.
            url.set_query(Some(&format!(
            "count=100&startIndex=1&attributes={}:posixUserName,{}:posixUserId&filter={}:posixUserId ne -1",
            SCHEMA, SCHEMA, SCHEMA
            )));
            match make_req::<Vec<Group>>(&url) {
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
            }
        } else {
            Response::Unavail
        }
    }

    fn get_entry_by_gid(gid: libc::gid_t) -> Response<Group> {
        let read_lock = BASE_URL.read().unwrap();
        if let Some(mut url) = read_lock.clone() {
            url.set_query(Some(&format!(
                "attributes={}:posixUserName,{}:posixUserId&filter={}:posixUserId eq {}",
                SCHEMA, SCHEMA, SCHEMA, gid
            )));
            match make_req::<Group>(&url) {
                Ok(resp) => match to_group(&resp["Resources"][0]) {
                    Some(p) => Response::Success(p),
                    None => Response::NotFound,
                },
                Err(code) => code,
            }
        } else {
            Response::Unavail
        }
    }

    fn get_entry_by_name(name: String) -> Response<Group> {
        let read_lock = BASE_URL.read().unwrap();
        if let Some(mut url) = read_lock.clone() {
            url.set_query(Some(&format!(
                "attributes={}:posixUserName,{}:posixUserId&filter={}:posixUserName eq \"{}\"",
                SCHEMA, SCHEMA, SCHEMA, name
            )));
            match make_req::<Group>(&url) {
                Ok(resp) => match to_group(&resp["Resources"][0]) {
                    Some(p) => Response::Success(p),
                    None => Response::NotFound,
                },
                Err(code) => code,
            }
        } else {
            Response::Unavail
        }
    }
}

struct PwbShadow;
libnss_shadow_hooks!(pwb, PwbShadow);

impl ShadowHooks for PwbShadow {
    fn get_all_entries() -> Response<Vec<Shadow>> {
        let read_lock = BASE_URL.read().unwrap();
        if let Some(mut url) = read_lock.clone() {
            let mut entries = vec![];
            // FIXME: Implement paging.
            url.set_query(Some(&format!(
            "count=100&startIndex=1&attributes={}:posixUserName,{}:shadowPassword&filter={}:posixUserId ne -1",
            SCHEMA, SCHEMA, SCHEMA
            )));
            match make_req::<Vec<Shadow>>(&url) {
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
            }
        } else {
            Response::Unavail
        }
    }

    fn get_entry_by_name(name: String) -> Response<Shadow> {
        let read_lock = BASE_URL.read().unwrap();
        if let Some(mut url) = read_lock.clone() {
            let query = if name.contains("@") {
                format!(
                    "attributes={}:posixUserName,{}:shadowPassword&filter=userName eq \"{}\"",
                    SCHEMA, SCHEMA, name
                )
            } else {
                format!(
                "attributes={}:posixUserName,{}:shadowPassword&filter={}:posixUserName eq \"{}\"",
                SCHEMA, SCHEMA, SCHEMA, name
            )
            };
            url.set_query(Some(&query));
            match make_req::<Shadow>(&url) {
                Ok(resp) => match to_shadow(&resp["Resources"][0]) {
                    Some(p) => Response::Success(p),
                    None => Response::NotFound,
                },
                Err(code) => code,
            }
        } else {
            Response::Unavail
        }
    }
}

fn make_req<T>(url: &Url) -> Result<serde_json::Value, Response<T>> {
    if let Ok(resp) = AGENT.request_url("GET", &url).call() {
        if resp.status() != 200 {
            return Err(Response::Unavail);
        }
        let decoded: serde_json::Value = resp.into_json().map_err(|_| Response::Unavail)?;
        if decoded["totalResults"] == 0 {
            return Err(Response::NotFound);
        }
        Ok(decoded)
    } else {
        Err(Response::Unavail)
    }
}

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
        // _ => "$2a$10$E8SbRjDekancFhrtwVe49.XBwTXmPu139HGaI8QV1F8HjzPAEAKve".to_string(),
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

#[cfg(test)]
mod tests;
