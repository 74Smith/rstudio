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
use crate::token::TokenReader;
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

pub struct PwbNss {
    config: Config,
    api_url: Option<Url>,
    agent: ureq::Agent,
    token: Token,
    token_reader: Arc<dyn TokenReader>,
}

impl PwbNss {
    // config should be passed in as a dependency
    pub fn new(config: &Config, token_reader: Arc<dyn TokenReader>) -> PwbNss {
        let token = Arc::new(Mutex::new(token_reader.get_token()));
        let mut pwb_nss = PwbNss {
            config: config.clone(),
            api_url: None,
            agent: ureq::Agent::new(),
            token,
            token_reader,
        };
        pwb_nss.setapi_url();
        pwb_nss.agent = pwb_nss.getagent();
        pwb_nss
    }

    pub fn get_all_passwd_entries(&self) -> Response<Vec<Passwd>> {
        if let Some(mut url) = self.api_url.clone() {
            let mut entries = vec![];
            url.set_query(Some(&format!("filter={}:posixUserId ne -1", SCHEMA)));
            match self.make_req::<Vec<Passwd>>(&url) {
                Ok(resp) => {
                    if let serde_json::Value::Array(v) = &resp["Resources"] {
                        for elt in v {
                            match self.to_passwd(elt) {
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

    pub fn get_passwd_entry_by_uid(&self, uid: libc::uid_t) -> Response<Passwd> {
        if let Some(mut url) = self.api_url.clone() {
            url.set_query(Some(&format!("filter={}:posixUserId eq {}", SCHEMA, uid)));
            match self.make_req::<Passwd>(&url) {
                Ok(resp) => match self.to_passwd(&resp["Resources"][0]) {
                    Some(p) => Response::Success(p),
                    None => Response::NotFound,
                },
                Err(code) => code,
            }
        } else {
            Response::Unavail
        }
    }

    pub fn get_passwd_entry_by_name(&self, name: String) -> Response<Passwd> {
        if let Some(mut url) = self.api_url.clone() {
            let query = if name.contains("@") {
                format!("filter=userName eq \"{}\"", name)
            } else {
                format!("filter={}:posixUserName eq \"{}\"", SCHEMA, name)
            };
            url.set_query(Some(&query));
            match self.make_req::<Passwd>(&url) {
                Ok(resp) => match self.to_passwd(&resp["Resources"][0]) {
                    Some(p) => Response::Success(p),
                    None => Response::NotFound,
                },
                Err(code) => code,
            }
        } else {
            Response::Unavail
        }
    }

    pub fn get_all_group_entries(&self) -> Response<Vec<Group>> {
        if let Some(mut url) = self.api_url.clone() {
            let mut entries = vec![];
            url.set_query(Some(&format!(
                "attributes={}:posixUserName,{}:posixUserId&filter={}:posixUserId ne -1",
                SCHEMA, SCHEMA, SCHEMA
            )));
            match self.make_req::<Vec<Group>>(&url) {
                Ok(resp) => {
                    if let serde_json::Value::Array(v) = &resp["Resources"] {
                        for elt in v {
                            match self.to_group(elt) {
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

    pub fn get_group_entry_by_gid(&self, gid: libc::gid_t) -> Response<Group> {
        if let Some(mut url) = self.api_url.clone() {
            url.set_query(Some(&format!(
                "attributes={}:posixUserName,{}:posixUserId&filter={}:posixUserId eq {}",
                SCHEMA, SCHEMA, SCHEMA, gid
            )));
            match self.make_req::<Group>(&url) {
                Ok(resp) => match self.to_group(&resp["Resources"][0]) {
                    Some(p) => Response::Success(p),
                    None => Response::NotFound,
                },
                Err(code) => code,
            }
        } else {
            Response::Unavail
        }
    }

    pub fn get_group_entry_by_name(&self, name: String) -> Response<Group> {
        if let Some(mut url) = self.api_url.clone() {
            url.set_query(Some(&format!(
                "attributes={}:posixUserName,{}:posixUserId&filter={}:posixUserName eq \"{}\"",
                SCHEMA, SCHEMA, SCHEMA, name
            )));
            match self.make_req::<Group>(&url) {
                Ok(resp) => match self.to_group(&resp["Resources"][0]) {
                    Some(p) => Response::Success(p),
                    None => Response::NotFound,
                },
                Err(code) => code,
            }
        } else {
            Response::Unavail
        }
    }

    pub fn get_all_shadow_entries(&self) -> Response<Vec<Shadow>> {
        if let Some(mut url) = self.api_url.clone() {
            let mut entries = vec![];
            url.set_query(Some(&format!(
                "attributes={}:posixUserName,{}:shadowPassword&filter={}:posixUserId ne -1",
                SCHEMA, SCHEMA, SCHEMA
            )));
            match self.make_req::<Vec<Shadow>>(&url) {
                Ok(resp) => {
                    if let serde_json::Value::Array(v) = &resp["Resources"] {
                        for elt in v {
                            match self.to_shadow(elt) {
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

    pub fn get_shadow_entry_by_name(&self, name: String) -> Response<Shadow> {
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
            match self.make_req::<Shadow>(&url) {
                Ok(resp) => match self.to_shadow(&resp["Resources"][0]) {
                    Some(p) => Response::Success(p),
                    None => Response::NotFound,
                },
                Err(code) => code,
            }
        } else {
            Response::Unavail
        }
    }

    fn getagent(&self) -> ureq::Agent {
        let token = self.token.clone();
        let token_reader = self.token_reader.clone();

        let middleware = move |req: ureq::Request, next: ureq::MiddlewareNext| {
            // First, let's check if the static token has already been set
            let mut t: Option<String> = None;
            match token.try_lock() {
                Ok(mut token_lock) => {
                    if token_lock.is_some() {
                        t = token_lock.clone();
                    } else {
                        *token_lock = token_reader.get_token();
                        t = token_lock.clone();
                    }
                }
                Err(_) => (),
            }

            if let Some(t) = t {
                return next.handle(req.set("Authorization", &format!("Bearer {}", t)));
            }
            next.handle(req)
        };

        let builder = ureq::builder()
            .middleware(middleware)
            .timeout(Duration::from_secs(3))
            .user_agent("nss/0.1");

        builder.build()
    }

    fn setapi_url(&mut self) {
        match Url::parse(&format!(
            "{}/scim/v2/Users",
            self.config
                .workbench_server_address
                .trim()
                .trim_end_matches('/')
        )) {
            Ok(url) => self.api_url = Some(url),

            Err(_) => self.api_url = None,
        };
    }

    fn make_req<T>(&self, url: &Url) -> Result<serde_json::Value, Response<T>> {
        match self.token.try_lock() {
            Ok(token) => {
                if token.is_none() {
                    return Err(Response::Unavail);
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
                            if let Some(token) = self.token_reader.get_token() {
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

    fn to_passwd(&self, resource: &serde_json::Value) -> Option<Passwd> {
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

    fn to_group(&self, resource: &serde_json::Value) -> Option<Group> {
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

    fn to_shadow(&self, resource: &serde_json::Value) -> Option<Shadow> {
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
}

#[cfg(test)]
mod tests;
