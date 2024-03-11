/*
 * token.rs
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

const WORKBENCH_DEFAULT_ADMIN_TOKEN_PATH: &str = "/etc/rstudio/admin-token";
const WORKBENCH_DEFAULT_USER_TOKEN_PATH: &str = "/etc/rstudio/user-token";

pub struct FileTokenReader {
    admin_token_path: String,
    user_token_path: String,
    is_root: bool,
}

pub trait TokenReader: Sync + Send {
    fn get_token(&self) -> Option<String>;
}

impl FileTokenReader {
    pub fn new(config: &Config, is_root: bool) -> FileTokenReader {
        FileTokenReader {
            admin_token_path: config
                .admin_token_path
                .as_deref()
                .unwrap_or(WORKBENCH_DEFAULT_ADMIN_TOKEN_PATH)
                .to_string(),
            user_token_path: config
                .user_token_path
                .as_deref()
                .unwrap_or(WORKBENCH_DEFAULT_USER_TOKEN_PATH)
                .to_string(),
            is_root,
        }
    }
}

impl TokenReader for FileTokenReader {
    fn get_token(&self) -> Option<String> {
        if self.is_root {
            std::fs::read_to_string(&self.admin_token_path).ok()
        } else {
            std::fs::read_to_string(&self.user_token_path).ok()
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use rand::Rng;

    struct FileTokenReaderTest {
        admin_token_path: String,
        user_token_path: String,
    }

    impl FileTokenReaderTest {
        fn new(admin_token: String, user_token: String) -> FileTokenReaderTest {
            // Generate random path for admin and user token in /tmp
            let random_admin_token_path = format!("/tmp/{}", rand::thread_rng().gen::<u32>());
            let random_user_token_path = format!("/tmp/{}", rand::thread_rng().gen::<u32>());
            std::fs::write(&random_admin_token_path, admin_token).ok();
            std::fs::write(&random_user_token_path, user_token).ok();
            FileTokenReaderTest {
                admin_token_path: random_admin_token_path,
                user_token_path: random_user_token_path,
            }
        }
    }

    impl Drop for FileTokenReaderTest {
        fn drop(&mut self) {
            std::fs::remove_file(&self.admin_token_path).ok();
            std::fs::remove_file(&self.user_token_path).ok();
        }
    }

    #[test]
    fn test_file_token_reader_user_token() {
        let test = FileTokenReaderTest::new("admin-token".to_string(), "user-token".to_string());
        let config = Config::new(
            format!(
                "server-address=https://localhost\nadmin-token-path={}\nuser-token-path={}",
                test.admin_token_path, test.user_token_path
            )
            .as_str(),
        )
        .unwrap();
        let reader = FileTokenReader::new(&config, false);
        assert_eq!(reader.get_token(), Some("user-token".to_string()));
    }

    #[test]
    fn test_file_token_reader_admin_token() {
        let test = FileTokenReaderTest::new("admin-token".to_string(), "user-token".to_string());
        let config = Config::new(
            format!(
                "server-address=https://localhost\nadmin-token-path={}\nuser-token-path={}",
                test.admin_token_path, test.user_token_path
            )
            .as_str(),
        )
        .unwrap();
        let reader = FileTokenReader::new(&config, true);
        assert_eq!(reader.get_token(), Some("admin-token".to_string()));
    }

    #[test]
    fn test_file_token_reader_none_user_token() {
        let test = FileTokenReaderTest::new("admin-token".to_string(), "user-token".to_string());
        std::fs::remove_file(&test.user_token_path).ok();
        std::fs::remove_file(&test.admin_token_path).ok();
        let config = Config::new(
            format!(
                "server-address=https://localhost\nadmin-token-path={}\nuser-token-path={}",
                test.admin_token_path, test.user_token_path
            )
            .as_str(),
        )
        .unwrap();
        let reader = FileTokenReader::new(&config, false);
        assert_eq!(reader.get_token(), None);
    }

    #[test]
    fn test_file_token_reader_none_token_root() {
        let test = FileTokenReaderTest::new("admin-token".to_string(), "user-token".to_string());
        std::fs::remove_file(&test.user_token_path).ok();
        std::fs::remove_file(&test.admin_token_path).ok();
        let config = Config::new(
            format!(
                "server-address=https://localhost\nadmin-token-path={}\nuser-token-path={}",
                test.admin_token_path, test.user_token_path
            )
            .as_str(),
        )
        .unwrap();
        let reader = FileTokenReader::new(&config, true);
        assert_eq!(reader.get_token(), None);
    }

    #[test]
    fn test_file_token_reader_user_token_if_no_admin_token() {
        let test = FileTokenReaderTest::new("admin-token".to_string(), "user-token".to_string());
        std::fs::remove_file(&test.admin_token_path).ok();
        let config = Config::new(
            format!(
                "server-address=https://localhost\nadmin-token-path={}\nuser-token-path={}",
                test.admin_token_path, test.user_token_path
            )
            .as_str(),
        )
        .unwrap();
        let reader = FileTokenReader::new(&config, false);
        assert_eq!(reader.get_token(), Some("user-token".to_string()));
    }
}
