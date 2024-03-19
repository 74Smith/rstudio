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
            admin_token_path: match &config.admin_token_path {
                Some(path) => path.to_owned(),
                None => WORKBENCH_DEFAULT_ADMIN_TOKEN_PATH.to_string(),
            },
            user_token_path: match &config.user_token_path {
                Some(path) => path.to_owned(),
                None => WORKBENCH_DEFAULT_USER_TOKEN_PATH.to_string(),
            },
            is_root,
        }
    }
}

impl TokenReader for FileTokenReader {
    fn get_token(&self) -> Option<String> {
        if self.is_root {
            match std::fs::read_to_string(&self.admin_token_path) {
                Ok(token) => return Some(token),
                Err(_) => (),
            };
        }
        std::fs::read_to_string(&self.user_token_path).ok()
    }
}

#[cfg(test)]
mod tests {
    use std::io::Write;

    use super::*;
    use tempfile::NamedTempFile;

    struct FileTokenReaderTest {
        admin_token_file: NamedTempFile,
        user_token_file: NamedTempFile,
    }

    const ADMIN_TOKEN: &str = "admin-token";
    const USER_TOKEN: &str = "user-token";

    impl FileTokenReaderTest {
        fn new(admin_token: &str, user_token: &str) -> FileTokenReaderTest {
            // Generate random path for admin and user token in /tmp
            let mut random_admin_token_file = NamedTempFile::new().unwrap();
            let mut random_user_token_file = NamedTempFile::new().unwrap();
            random_admin_token_file
                .write(admin_token.as_bytes())
                .unwrap();
            random_user_token_file.write(user_token.as_bytes()).unwrap();
            FileTokenReaderTest {
                admin_token_file: random_admin_token_file,
                user_token_file: random_user_token_file,
            }
        }
        fn admin_token_path(&self) -> String {
            self.admin_token_file.path().to_str().unwrap().to_string()
        }

        fn user_token_path(&self) -> String {
            self.user_token_file.path().to_str().unwrap().to_string()
        }
    }

    #[test]
    fn test_file_token_reader_user_token() {
        let test = FileTokenReaderTest::new(ADMIN_TOKEN, USER_TOKEN);
        let config = Config::new(
            format!(
                "server-address=https://localhost\nadmin-token-path={}\nuser-token-path={}",
                test.admin_token_path(),
                test.user_token_path()
            )
            .as_str(),
        )
        .unwrap();
        let reader = FileTokenReader::new(&config, false);
        assert_eq!(reader.get_token(), Some(USER_TOKEN.to_string()));
    }

    #[test]
    fn test_file_token_reader_admin_token() {
        let test = FileTokenReaderTest::new(ADMIN_TOKEN, USER_TOKEN);
        let config = Config::new(
            format!(
                "server-address=https://localhost\nadmin-token-path={}\nuser-token-path={}",
                test.admin_token_path(),
                test.user_token_path()
            )
            .as_str(),
        )
        .unwrap();
        let reader = FileTokenReader::new(&config, true);
        assert_eq!(reader.get_token(), Some(ADMIN_TOKEN.to_string()));
    }

    #[test]
    fn test_file_token_reader_none_user_token() {
        let test = FileTokenReaderTest::new(ADMIN_TOKEN, USER_TOKEN);
        std::fs::remove_file(&test.user_token_path()).ok();
        std::fs::remove_file(&test.admin_token_path()).ok();
        let config = Config::new(
            format!(
                "server-address=https://localhost\nadmin-token-path={}\nuser-token-path={}",
                test.admin_token_path(),
                test.user_token_path()
            )
            .as_str(),
        )
        .unwrap();
        let reader = FileTokenReader::new(&config, false);
        assert_eq!(reader.get_token(), None);
    }

    #[test]
    fn test_file_token_reader_none_token_root() {
        let test = FileTokenReaderTest::new(ADMIN_TOKEN, USER_TOKEN);
        std::fs::remove_file(&test.user_token_path()).ok();
        std::fs::remove_file(&test.admin_token_path()).ok();
        let config = Config::new(
            format!(
                "server-address=https://localhost\nadmin-token-path={}\nuser-token-path={}",
                test.admin_token_path(),
                test.user_token_path()
            )
            .as_str(),
        )
        .unwrap();
        let reader = FileTokenReader::new(&config, true);
        assert_eq!(reader.get_token(), None);
    }

    #[test]
    fn test_file_token_reader_user_token_if_no_admin_token() {
        let test = FileTokenReaderTest::new(ADMIN_TOKEN, USER_TOKEN);
        std::fs::remove_file(&test.admin_token_path()).ok();
        let config = Config::new(
            format!(
                "server-address=https://localhost\nadmin-token-path={}\nuser-token-path={}",
                test.admin_token_path(),
                test.user_token_path()
            )
            .as_str(),
        )
        .unwrap();
        let reader = FileTokenReader::new(&config, true);
        assert_eq!(reader.get_token(), Some(USER_TOKEN.to_string()));
    }
}
