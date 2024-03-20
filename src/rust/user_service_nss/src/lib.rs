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

use std::sync::{Arc, Mutex};

use crate::nss::PwbNss;
use libc;
use libnss::group::{Group, GroupHooks};
use libnss::interop::Response;
use libnss::passwd::{Passwd, PasswdHooks};
use libnss::shadow::{Shadow, ShadowHooks};
use libnss::{libnss_group_hooks, libnss_passwd_hooks, libnss_shadow_hooks}; // Import the module or crate where PwbNss is defined

const WORKBENCH_NSS_CONFIG_PATH: &str = "/etc/rstudio/workbench-nss.conf";
const CONFIG_READ_TIMEOUT: std::time::Duration = std::time::Duration::from_secs(30);

lazy_static! {
    static ref PWB_NSS: Mutex<PwbNss> = Mutex::new(PwbNss::new(
        Arc::new(config::FileConfigReader::new(WORKBENCH_NSS_CONFIG_PATH, CONFIG_READ_TIMEOUT)),
        Arc::new(token_reader::FileTokenReader::new(unsafe {
            libc::geteuid() == 0
        }))
    ));
}

struct PwbPassword;
libnss_passwd_hooks!(pwb, PwbPassword);

impl PasswdHooks for PwbPassword {
    fn get_all_entries() -> Response<Vec<Passwd>> {
        match PWB_NSS.lock() {
            Ok(mut pwb_nss) => pwb_nss.get_all_passwd_entries(),
            Err(_) => Response::Unavail,
        }
    }

    fn get_entry_by_uid(uid: libc::uid_t) -> Response<Passwd> {
        match PWB_NSS.lock() {
            Ok(mut pwb_nss) => pwb_nss.get_passwd_entry_by_uid(uid),
            Err(_) => Response::Unavail,
        }
    }

    fn get_entry_by_name(name: String) -> Response<Passwd> {
        match PWB_NSS.lock() {
            Ok(mut pwb_nss) => pwb_nss.get_passwd_entry_by_name(name),
            Err(_) => Response::Unavail,
        }
    }
}

struct PwbGroup;
libnss_group_hooks!(pwb, PwbGroup);

impl GroupHooks for PwbGroup {
    fn get_all_entries() -> Response<Vec<Group>> {
        match PWB_NSS.lock() {
            Ok(mut pwb_nss) => pwb_nss.get_all_group_entries(),
            Err(_) => Response::Unavail,
        }
    }

    fn get_entry_by_gid(gid: libc::gid_t) -> Response<Group> {
        match PWB_NSS.lock() {
            Ok(mut pwb_nss) => pwb_nss.get_group_entry_by_gid(gid),
            Err(_) => Response::Unavail,
        }
    }

    fn get_entry_by_name(name: String) -> Response<Group> {
        match PWB_NSS.lock() {
            Ok(mut pwb_nss) => pwb_nss.get_group_entry_by_name(name),
            Err(_) => Response::Unavail,
        }
    }
}

struct PwbShadow;
libnss_shadow_hooks!(pwb, PwbShadow);

impl ShadowHooks for PwbShadow {
    fn get_all_entries() -> Response<Vec<Shadow>> {
        match PWB_NSS.lock() {
            Ok(mut pwb_nss) => pwb_nss.get_all_shadow_entries(),
            Err(_) => Response::Unavail,
        }
    }

    fn get_entry_by_name(name: String) -> Response<Shadow> {
        match PWB_NSS.lock() {
            Ok(mut pwb_nss) => pwb_nss.get_shadow_entry_by_name(name),
            Err(_) => Response::Unavail,
        }
    }
}
