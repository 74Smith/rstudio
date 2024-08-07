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

use libnss::group::Group;
use libnss::interop::Response;
use libnss::passwd::Passwd;
use libnss::shadow::Shadow;
use std::sync::{Arc, RwLock};
use std::time::Duration;
use url::Url;

#[cfg(test)]
use mockall::automock;

pub const SCHEMA: &str = "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User";
const HOMEDIR: &str = "/home";
const SHELL: &str = "/bin/bash";

type Token = Option<String>;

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
    api_url: RwLock<Option<Url>>,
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

    fn get_agent(&self) -> ureq::Agent {
        let mut token = None;
        match &self.token.try_read() {
            Ok(t) => {
                if let Some(t) = t.as_ref() {
                    token = Some(t.clone());
                }
            }
            Err(_) => (),
        }
        let middleware = move |req: ureq::Request, next: ureq::MiddlewareNext| {
            if let Some(token) = token.clone() {
                return next.handle(req.set("Authorization", &format!("Bearer {}", token)));
            }
            next.handle(req)
        };

        let mut builder = ureq::builder()
            .middleware(middleware)
            .timeout(Duration::from_secs(3))
            .user_agent("nss/0.1");

        match self.config.try_read() {
            Ok(config) => {
                if let Some(config) = config.as_ref() {
                    if !config.verify_certs {
                        let connector = native_tls::TlsConnector::builder()
                            .danger_accept_invalid_certs(true)
                            .build()
                            .unwrap();

                        builder = builder.tls_connector(Arc::new(connector));
                    }
                }
            }
            Err(_) => (),
        }

        builder.build()
    }

    fn set_api_url(&self) {
        let mut new_url: Option<Url> = None;
        match self.config.try_read() {
            Ok(config) => {
                if let Some(config) = config.as_ref() {
                    match Url::parse(&format!(
                        "{}/scim/v2/Users",
                        config.workbench_server_address.trim().trim_end_matches('/')
                    )) {
                        Ok(url) => new_url = Some(url),

                        Err(_) => new_url = None,
                    }
                }
            }
            Err(_) => return,
        }
        match self.api_url.try_write() {
            Ok(mut url) => *url = new_url,
            Err(_) => (),
        }
    }

    fn make_req<T>(&self, url: &Url) -> Result<serde_json::Value, Response<T>> {
        match &self.token.try_read() {
            Ok(token) => {
                if token.is_none() {
                    return Err(Response::Unavail);
                }
            }
            Err(_) => return Err(Response::Unavail),
        }
        let agent = self.get_agent();
        let result = agent.request_url("GET", &url).call();
        match result {
            Ok(resp) => {
                if resp.status() != 200 {
                    return Err(Response::Unavail);
                }
                let decoded: serde_json::Value = resp.into_json().map_err(|_| Response::Unavail)?;
                if decoded["totalResults"] == 0 {
                    return Err(Response::NotFound);
                }
                return Ok(decoded);
            }
            Err(e) => {
                if let Some(response) = e.into_response() {
                    if response.status() == 401 {
                        // Token is invalid, so we should try to get a new one.
                        return Err(Response::TryAgain);
                    }
                }
                return Err(Response::Unavail);
            }
        }
    }
}

impl Nss for PwbNss {
    fn get_config(&self) -> Option<Config> {
        match self.config.try_read() {
            Ok(config) => config.clone(),
            Err(_) => None,
        }
    }

    fn set_config(&self, config: Config) {
        match self.config.try_write() {
            Ok(mut c) => *c = Some(config),
            Err(_) => (),
        }
        self.set_api_url();
    }

    fn get_token(&self) -> Token {
        match self.token.try_read() {
            Ok(token) => token.clone(),
            Err(_) => None,
        }
    }

    fn set_token(&self, token: Token) {
        match self.token.try_write() {
            Ok(mut t) => *t = token,
            Err(_) => (),
        }
    }

    fn get_all_passwd_entries(&self) -> Response<Vec<Passwd>> {
        if let Ok(api_url) = self.api_url.try_read() {
            if let Some(api_url) = api_url.as_ref() {
                let mut url = api_url.clone();
                let mut entries = vec![];
                url.set_query(Some(&format!("filter={}:posixUserId ne -1", SCHEMA)));
                return match self.make_req::<Vec<Passwd>>(&url) {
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
        }
        Response::Unavail
    }

    fn get_passwd_entry_by_uid(&self, uid: libc::uid_t) -> Response<Passwd> {
        if let Ok(api_url) = self.api_url.try_read() {
            if let Some(api_url) = api_url.as_ref() {
                let mut url = api_url.clone();
                url.set_query(Some(&format!("filter={}:posixUserId eq {}", SCHEMA, uid)));
                return match self.make_req::<Passwd>(&url) {
                    Ok(resp) => match to_passwd(&resp["Resources"][0]) {
                        Some(p) => Response::Success(p),
                        None => Response::NotFound,
                    },
                    Err(code) => code,
                };
            }
        }
        Response::Unavail
    }

    fn get_passwd_entry_by_name(&self, name: String) -> Response<Passwd> {
        if let Ok(api_url) = self.api_url.try_read() {
            if let Some(api_url) = api_url.as_ref() {
                let mut url = api_url.clone();
                let query = if name.contains("@") {
                    format!("filter=userName eq \"{}\"", name)
                } else {
                    format!("filter={}:posixUserName eq \"{}\"", SCHEMA, name)
                };
                url.set_query(Some(&query));
                return match self.make_req::<Passwd>(&url) {
                    Ok(resp) => match to_passwd(&resp["Resources"][0]) {
                        Some(p) => Response::Success(p),
                        None => Response::NotFound,
                    },
                    Err(code) => code,
                };
            }
        }
        Response::Unavail
    }

    fn get_all_group_entries(&self) -> Response<Vec<Group>> {
        if let Ok(api_url) = self.api_url.try_read() {
            if let Some(api_url) = api_url.as_ref() {
                let mut url = api_url.clone();
                let mut entries = vec![];
                url.set_query(Some(&format!(
                    "attributes={}:posixUserName,{}:posixUserId&filter={}:posixUserId ne -1",
                    SCHEMA, SCHEMA, SCHEMA
                )));
                return match self.make_req::<Vec<Group>>(&url) {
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
        }
        Response::Unavail
    }

    fn get_group_entry_by_gid(&self, gid: libc::gid_t) -> Response<Group> {
        if let Ok(api_url) = self.api_url.try_read() {
            if let Some(api_url) = api_url.as_ref() {
                let mut url = api_url.clone();
                url.set_query(Some(&format!(
                    "attributes={}:posixUserName,{}:posixUserId&filter={}:posixUserId eq {}",
                    SCHEMA, SCHEMA, SCHEMA, gid
                )));
                return match self.make_req::<Group>(&url) {
                    Ok(resp) => match to_group(&resp["Resources"][0]) {
                        Some(p) => Response::Success(p),
                        None => Response::NotFound,
                    },
                    Err(code) => code,
                };
            }
        }
        Response::Unavail
    }

    fn get_group_entry_by_name(&self, name: String) -> Response<Group> {
        if let Ok(api_url) = self.api_url.try_read() {
            if let Some(api_url) = api_url.as_ref() {
                let mut url = api_url.clone();
                url.set_query(Some(&format!(
                    "attributes={}:posixUserName,{}:posixUserId&filter={}:posixUserName eq \"{}\"",
                    SCHEMA, SCHEMA, SCHEMA, name
                )));
                return match self.make_req::<Group>(&url) {
                    Ok(resp) => match to_group(&resp["Resources"][0]) {
                        Some(p) => Response::Success(p),
                        None => Response::NotFound,
                    },
                    Err(code) => code,
                };
            }
        }
        Response::Unavail
    }

    fn get_all_shadow_entries(&self) -> Response<Vec<Shadow>> {
        if let Ok(api_url) = self.api_url.try_read() {
            if let Some(api_url) = api_url.as_ref() {
                let mut url = api_url.clone();
                let mut entries = vec![];
                url.set_query(Some(&format!(
                    "attributes={}:posixUserName,{}:shadowPassword&filter={}:posixUserId ne -1",
                    SCHEMA, SCHEMA, SCHEMA
                )));
                return match self.make_req::<Vec<Shadow>>(&url) {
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
        }
        Response::Unavail
    }

    fn get_shadow_entry_by_name(&self, name: String) -> Response<Shadow> {
        if let Ok(api_url) = self.api_url.try_read() {
            if let Some(api_url) = api_url.as_ref() {
                let mut url = api_url.clone();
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
                return match self.make_req::<Shadow>(&url) {
                    Ok(resp) => match to_shadow(&resp["Resources"][0]) {
                        Some(p) => Response::Success(p),
                        None => Response::NotFound,
                    },
                    Err(code) => code,
                };
            }
        }
        Response::Unavail
    }
}

#[cfg(test)]
mod tests;
