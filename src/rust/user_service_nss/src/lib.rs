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
mod nss;
mod token_reader;

use std::fs;
use std::sync::Arc;

use crate::nss::PwbNss;
use config::Config;
use libc;
use libnss::group::{Group, GroupHooks};
use libnss::interop::Response;
use libnss::passwd::{Passwd, PasswdHooks};
use libnss::shadow::{Shadow, ShadowHooks};
use libnss::{libnss_group_hooks, libnss_passwd_hooks, libnss_shadow_hooks}; // Import the module or crate where PwbNss is defined

/// The extension schema containing passwd & shadow-related attributes.
const WORKBENCH_NSS_CONFIG_PATH: &str = "/etc/rstudio/workbench-nss.conf";

lazy_static! {
    static ref PWB_NSS: Option<PwbNss> = match fs::read_to_string(WORKBENCH_NSS_CONFIG_PATH) {
        Ok(contents) => match Config::new(&contents) {
            Ok(config) => Some(PwbNss::new(
                &config,
                Arc::new(token_reader::FileTokenReader::new(&config, unsafe {
                    libc::geteuid() == 0
                }))
            )),
            Err(_) => None,
        },
        Err(_) => None,
    };
}

struct PwbPassword;
libnss_passwd_hooks!(pwb, PwbPassword);

impl PasswdHooks for PwbPassword {
    fn get_all_entries() -> Response<Vec<Passwd>> {
        if let Some(pwb_nss) = PWB_NSS.as_ref() {
            pwb_nss.get_all_passwd_entries()
        } else {
            Response::Unavail
        }
    }

    fn get_entry_by_uid(uid: libc::uid_t) -> Response<Passwd> {
        if let Some(pwb_nss) = PWB_NSS.as_ref() {
            pwb_nss.get_passwd_entry_by_uid(uid)
        } else {
            Response::Unavail
        }
    }

    fn get_entry_by_name(name: String) -> Response<Passwd> {
        if let Some(pwb_nss) = PWB_NSS.as_ref() {
            pwb_nss.get_passwd_entry_by_name(name)
        } else {
            Response::Unavail
        }
    }
}

struct PwbGroup;
libnss_group_hooks!(pwb, PwbGroup);

impl GroupHooks for PwbGroup {
    fn get_all_entries() -> Response<Vec<Group>> {
        if let Some(pwb_nss) = PWB_NSS.as_ref() {
            pwb_nss.get_all_group_entries()
        } else {
            Response::Unavail
        }
    }

    fn get_entry_by_gid(gid: libc::gid_t) -> Response<Group> {
        if let Some(pwb_nss) = PWB_NSS.as_ref() {
            pwb_nss.get_group_entry_by_gid(gid)
        } else {
            Response::Unavail
        }
    }

    fn get_entry_by_name(name: String) -> Response<Group> {
        if let Some(pwb_nss) = PWB_NSS.as_ref() {
            pwb_nss.get_group_entry_by_name(name)
        } else {
            Response::Unavail
        }
    }
}

struct PwbShadow;
libnss_shadow_hooks!(pwb, PwbShadow);

impl ShadowHooks for PwbShadow {
    fn get_all_entries() -> Response<Vec<Shadow>> {
        if let Some(pwb_nss) = PWB_NSS.as_ref() {
            pwb_nss.get_all_shadow_entries()
        } else {
            Response::Unavail
        }
    }

    fn get_entry_by_name(name: String) -> Response<Shadow> {
        if let Some(pwb_nss) = PWB_NSS.as_ref() {
            pwb_nss.get_shadow_entry_by_name(name)
        } else {
            Response::Unavail
        }
    }
}
