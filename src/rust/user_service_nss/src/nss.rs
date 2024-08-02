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

use crate::config::{Config, ConfigReader};
use crate::token_reader::TokenReader;
use libnss::group::Group;
use libnss::interop::Response;
use libnss::passwd::Passwd;
use libnss::shadow::Shadow;
use std::sync::{Arc, Mutex};
use std::time::Duration;
use url::Url;

const SCHEMA: &str = "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User";
const HOMEDIR: &str = "/home";
const SHELL: &str = "/bin/bash";

type Token = Arc<Mutex<Option<String>>>;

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
    config: Option<Config>,
    config_reader: Box<dyn ConfigReader>,
    api_url: Option<Url>,
    agent: ureq::Agent,
    token: Token,
    token_reader: Box<dyn TokenReader>,
}

impl PwbNss {
    // config should be passed in as a dependency
    pub fn new(
        mut config_reader: Box<dyn ConfigReader>,
        token_reader: Box<dyn TokenReader>,
    ) -> PwbNss {
        let config = config_reader.read_config();
        let token = Arc::new(Mutex::new(token_reader.get_token(&config)));
        let mut pwb_nss = PwbNss {
            config,
            config_reader,
            api_url: None,
            agent: ureq::Agent::new(),
            token,
            token_reader,
        };
        if pwb_nss.config.is_some() {
            pwb_nss.init_agent();
        }
        pwb_nss
    }

    pub fn get_all_passwd_entries(&mut self) -> Response<Vec<Passwd>> {
        if self.check_config() {
            if let Some(mut url) = self.api_url.clone() {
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

    pub fn get_passwd_entry_by_uid(&mut self, uid: libc::uid_t) -> Response<Passwd> {
        if self.check_config() {
            if let Some(mut url) = self.api_url.clone() {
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

    pub fn get_passwd_entry_by_name(&mut self, name: String) -> Response<Passwd> {
        if self.check_config() {
            if let Some(mut url) = self.api_url.clone() {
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

    pub fn get_all_group_entries(&mut self) -> Response<Vec<Group>> {
        if self.check_config() {
            if let Some(mut url) = self.api_url.clone() {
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

    pub fn get_group_entry_by_gid(&mut self, gid: libc::gid_t) -> Response<Group> {
        if self.check_config() {
            if let Some(mut url) = self.api_url.clone() {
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

    pub fn get_group_entry_by_name(&mut self, name: String) -> Response<Group> {
        if self.check_config() {
            if let Some(mut url) = self.api_url.clone() {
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

    pub fn get_all_shadow_entries(&mut self) -> Response<Vec<Shadow>> {
        if self.check_config() {
            if let Some(mut url) = self.api_url.clone() {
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

    pub fn get_shadow_entry_by_name(&mut self, name: String) -> Response<Shadow> {
        if self.check_config() {
            if let Some(mut url) = self.api_url.clone() {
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

    fn check_config(&mut self) -> bool {
        if self.config.is_none() {
            self.config = self.config_reader.read_config();
            if self.config.is_some() {
                self.init_agent();
            }
            return self.config.is_some();
        }
        true
    }

    fn init_agent(&mut self) {
        self.set_api_url();
        self.agent = self.get_agent();
    }

    fn get_agent(&self) -> ureq::Agent {
        let token = self.token.clone();
        let middleware = move |req: ureq::Request, next: ureq::MiddlewareNext| {
            match token.try_lock() {
                Ok(token) => {
                    if let Some(token) = token.clone() {
                        return next.handle(req.set("Authorization", &format!("Bearer {}", token)));
                    }
                }
                Err(_) => (),
            }
            next.handle(req)
        };

        let mut builder = ureq::builder()
            .middleware(middleware)
            .timeout(Duration::from_secs(10))
            .max_idle_connections(0)
            .user_agent("nss/0.1");

        match &self.config {
            Some(config) => {
                if !config.verify_certs {
                    let connector = native_tls::TlsConnector::builder()
                        .danger_accept_invalid_certs(true)
                        .build()
                        .unwrap();

                    builder = builder.tls_connector(Arc::new(connector));
                }
            }
            None => (),
        }

        builder.build()
    }

    fn set_api_url(&mut self) {
        match &self.config {
            Some(config) => match Url::parse(&format!(
                "{}/scim/v2/Users",
                config.workbench_server_address.trim().trim_end_matches('/')
            )) {
                Ok(url) => self.api_url = Some(url),

                Err(_) => self.api_url = None,
            },
            None => self.api_url = None,
        }
    }

    fn make_req<T>(&self, url: &Url) -> Result<serde_json::Value, Response<T>> {
        match self.token.try_lock() {
            Ok(mut token) => {
                if token.is_none() {
                    *token = self.token_reader.get_token(&self.config);
                    if token.is_none() {
                        return Err(Response::Unavail);
                    }
                }
            }
            Err(_) => (),
        }

        let mut retry = true;
        loop {
            let result = self.agent.request_url("GET", &url).call();
            match result {
                Ok(resp) => {
                    if resp.status() != 200 {
                        return Err(Response::Unavail);
                    }
                    let decoded: serde_json::Value =
                        resp.into_json().map_err(|_| Response::Unavail)?;
                    if decoded["totalResults"] == 0 {
                        return Err(Response::NotFound);
                    }
                    return Ok(decoded);
                }
                Err(e) => {
                    if let Some(response) = e.into_response() {
                        if response.status() == 401 && retry {
                            retry = false;
                            if let Some(token) = self.token_reader.get_token(&self.config) {
                                match self.token.try_lock() {
                                    Ok(mut token_lock) => {
                                        *token_lock = Some(token);
                                        // Only retry if we get a new token.
                                        continue;
                                    }
                                    Err(_) => (),
                                }
                            } else {
                                match self.token.try_lock() {
                                    Ok(mut token_lock) => {
                                        *token_lock = None;
                                    }
                                    Err(_) => (),
                                }
                            }
                        }
                    }
                    return Err(Response::Unavail);
                }
            }
        }
    }
}

#[cfg(test)]
mod tests;
