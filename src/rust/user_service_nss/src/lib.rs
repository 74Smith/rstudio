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

mod config;

use std::fs;
use std::sync::{Arc, RwLock};
use std::time::Duration;

use config::Config;
use libc;
use libnss::group::{Group, GroupHooks};
use libnss::interop::Response;
use libnss::passwd::{Passwd, PasswdHooks};
use libnss::shadow::{Shadow, ShadowHooks};
use libnss::{libnss_group_hooks, libnss_passwd_hooks, libnss_shadow_hooks};
use serde_json;
use ureq;
use url::Url;

const HOMEDIR: &str = "/home";
const SHELL: &str = "/bin/bash";
/// The extension schema containing passwd & shadow-related attributes.
const SCHEMA: &str = "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User";
const WORKBENCH_NSS_CONFIG_PATH: &str = "/etc/rstudio/workbench-nss.conf";
const WORKBENCH_DEFAULT_ADMIN_TOKEN_PATH: &str = "/etc/rstudio/admin-token";
const WORKBENCH_DEFAULT_USER_TOKEN_PATH: &str = "/etc/rstudio/user-token";

lazy_static! {
    static ref BASE_URL: RwLock<Option<Url>> = RwLock::new(get_users_api_url(&CONFIG));
    static ref AGENT: ureq::Agent = get_agent(&CONFIG);
    static ref CONFIG: Option<Config> = match fs::read_to_string(WORKBENCH_NSS_CONFIG_PATH) {
        Ok(contents) => match Config::new(&contents) {
            Ok(config) => Some(config),
            Err(_) => None,
        },
        Err(_) => None,
    };
    static ref IS_ROOT: bool = unsafe { libc::geteuid() == 0 };
    static ref TOKEN: RwLock<Option<String>> =
        RwLock::new(get_auth_token_from_files(&CONFIG, *IS_ROOT));
}

fn get_agent(config: &Option<Config>) -> ureq::Agent {
    let mut builder = ureq::builder()
        .middleware(auth_middleware)
        .timeout(Duration::from_secs(3))
        .user_agent("nss/0.1");

    if let Some(config) = config {
        if !config.verify_certs {
            let connector = native_tls::TlsConnector::builder()
                .danger_accept_invalid_certs(true)
                .build()
                .unwrap();

            builder = builder.tls_connector(Arc::new(connector));
        }
    }

    builder.build()
}

/// Get the users API URL from the config file.
///
/// # Arguments
///
/// * `path` - The path to the config file
///
/// # Returns
///
/// * `Option<Url>` - The users API URL, or None if the config file doesn't exist or is invalid
fn get_users_api_url(config: &Option<Config>) -> Option<Url> {
    if let Some(config) = config {
        match Url::parse(&format!(
            "{}/scim/v2/Users",
            config.workbench_server_address.trim().trim_end_matches('/')
        )) {
            Ok(url) => return Some(url),

            Err(_) => return None,
        };
    }
    None
}

fn get_auth_token_from_files(config: &Option<Config>, is_root: bool) -> Option<String> {
    if let Some(config) = config {
        if is_root {
            // attempt to get the admin auth token
            if let Some(admin_token_path) = &config.admin_token_path {
                if let Ok(token) = fs::read_to_string(admin_token_path) {
                    return Some(token.trim().to_owned());
                }
            } else {
                // use the default path
                if let Ok(token) = fs::read_to_string(WORKBENCH_DEFAULT_ADMIN_TOKEN_PATH) {
                    return Some(token.trim().to_owned());
                }
            }
        }
        // attempt to get the user auth token
        if let Some(user_token_path) = &config.user_token_path {
            if let Ok(token) = fs::read_to_string(user_token_path) {
                return Some(token.trim().to_owned());
            }
        } else {
            // use the default path
            if let Ok(token) = fs::read_to_string(WORKBENCH_DEFAULT_USER_TOKEN_PATH) {
                return Some(token.trim().to_owned());
            }
        }
    }
    None
}

fn auth_middleware(
    req: ureq::Request,
    next: ureq::MiddlewareNext,
) -> Result<ureq::Response, ureq::Error> {
    // First, let's check if the static token has already been set
    let mut token: Option<String> = None;
    match TOKEN.try_read() {
        Ok(t) => {
            if let Some(t) = t.clone() {
                token = Some(t);
            }
        }
        Err(_) => (),
    }
    if token.is_none() {
        if let Some(t) = get_auth_token_from_files(&CONFIG, *IS_ROOT) {
            token = Some(t.to_string());
        }
    }

    if let Some(t) = token {
        return next.handle(req.set("Authorization", &format!("Bearer {}", t)));
    }
    next.handle(req)
}

struct PwbPassword;
libnss_passwd_hooks!(pwb, PwbPassword);

impl PasswdHooks for PwbPassword {
    fn get_all_entries() -> Response<Vec<Passwd>> {
        let read_lock = BASE_URL.read().unwrap();
        if let Some(mut url) = read_lock.clone() {
            let mut entries = vec![];
            url.set_query(Some(&format!("filter={}:posixUserId ne -1", SCHEMA)));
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
                "attributes={}:posixUserName,{}:posixUserId&filter={}:posixUserId ne -1",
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
                "attributes={}:posixUserName,{}:shadowPassword&filter={}:posixUserId ne -1",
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
    let mut retry = false;
    loop {
        if let Ok(resp) = AGENT.request_url("GET", &url).call() {
            // If we get a 401 Unauthorized, it's possible the token was changed. Try to get a new one.
            if resp.status() == 401 && !retry {
                match TOKEN.try_write() {
                    Ok(mut t) => {
                        if let Some(token) = get_auth_token_from_files(&CONFIG, *IS_ROOT) {
                            *t = Some(token);
                            retry = true;
                        }
                    }
                    Err(_) => (),
                }
                continue;
            }
            if resp.status() != 200 {
                return Err(Response::Unavail);
            }
            let decoded: serde_json::Value = resp.into_json().map_err(|_| Response::Unavail)?;
            if decoded["totalResults"] == 0 {
                return Err(Response::NotFound);
            }
            return Ok(decoded);
        } else {
            return Err(Response::Unavail);
        }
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
