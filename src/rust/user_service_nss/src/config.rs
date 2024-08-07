/*
 * config.rs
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

use std::fs;
use std::sync::RwLock;
use std::time::{Duration, SystemTime};

#[cfg(test)]
use mockall::automock;

#[cfg_attr(test, automock)]
pub trait ConfigReader: Send + Sync {
    fn read_config(&self) -> Option<Config>;
}

pub struct FileConfigReader {
    config_path: String,
    last_read: RwLock<Option<SystemTime>>,
    timeout: Duration,
}

impl FileConfigReader {
    pub fn new<S: Into<String>>(config_path: S, timeout: Duration) -> FileConfigReader {
        FileConfigReader {
            config_path: config_path.into(),
            last_read: RwLock::new(None),
            timeout,
        }
    }
}

impl ConfigReader for FileConfigReader {
    fn read_config(&self) -> Option<Config> {
        if let Ok(last_read) = self.last_read.try_read() {
            if let Some(last_read) = last_read.as_ref() {
                let elapsed = match last_read.elapsed() {
                    Ok(elapsed) => elapsed,
                    Err(_) => Duration::from_secs(0),
                };
                if elapsed < self.timeout {
                    return None;
                }
            }
        }
        if let Ok(mut last_read) = self.last_read.try_write() {
            *last_read = Some(SystemTime::now());
        }
        match fs::metadata(&self.config_path) {
            Ok(_) => match fs::read_to_string(&self.config_path) {
                Ok(contents) => match Config::new(&contents) {
                    Ok(config) => Some(config),
                    Err(_) => None,
                },
                Err(_) => None,
            },
            Err(_) => None,
        }
    }
}

/// Config struct that holds the config values
#[derive(PartialEq, Clone)]
pub struct Config {
    pub workbench_server_address: String,
    pub admin_token_path: Option<String>,
    pub user_token_path: Option<String>,
    pub verify_certs: bool,
}

/// Parse a config string into a Config struct
/// The config string is a series of lines, each line is a key=value pair
/// The only required key is server-address
/// Comments (starting with #) and blank lines are ignored
///
/// # Arguments
///
/// * `config_string` - A string containing the config
///
/// # Returns
///
/// Result<Config, String> - A Config struct or an error message
///
/// # Example
///
/// ```
/// let config_string = "server-address=https://localhost";
/// let config = Config::new(config_string).unwrap();
/// assert_eq!(config.workbench_server_address, "https://localhost");
/// ```
impl Config {
    pub fn new(config_string: &str) -> Result<Config, String> {
        let mut config = Config {
            workbench_server_address: String::new(),
            admin_token_path: None,
            user_token_path: None,
            verify_certs: true,
        };

        for line in config_string.lines() {
            if line.trim().is_empty() {
                continue;
            }
            if line.starts_with("#") {
                continue;
            }
            let mut split = line.trim().split('=');
            let key = split.next().ok_or("Invalid config line")?.trim();
            let value = split.next().ok_or("Invalid config line")?.trim();

            match key {
                "server-address" => config.workbench_server_address = value.to_string(),
                "admin-token-path" => config.admin_token_path = Some(value.to_string()),
                "user-token-path" => config.user_token_path = Some(value.to_string()),
                "verify-ssl-certs" => config.verify_certs = value == "1",
                _ => continue,
            }
        }

        if config.workbench_server_address.is_empty() {
            return Err("server-address is required".to_string());
        }

        Ok(config)
    }
}

#[cfg(test)]
mod tests {
    use std::io::Write;

    use super::*;
    use tempfile::NamedTempFile;

    #[test]
    fn test_config() {
        let config_string = "server-address=https://localhost";
        let config = Config::new(config_string).unwrap();
        assert_eq!(config.workbench_server_address, "https://localhost");
        assert_eq!(config.admin_token_path, None);
        assert_eq!(config.user_token_path, None);
        assert_eq!(config.verify_certs, true);
    }

    #[test]
    fn test_ignore_invalid_keys() {
        let config_string = "server-address=https://localhost\ninvalid_key=invalid_value";
        let config = Config::new(config_string).unwrap();
        assert!(config.workbench_server_address == "https://localhost");
    }

    #[test]
    fn test_empty_config() {
        let config_string = "";
        let config = Config::new(config_string);
        assert!(config.is_err());
    }

    #[test]
    fn test_empty_line_config() {
        let config_string = "\n\n\n";
        let config = Config::new(config_string);
        assert!(config.is_err());
    }

    #[test]
    fn test_empty_line_config_with_valid_line() {
        let config_string = "\n\n\nserver-address=https://localhost";
        let config = Config::new(config_string).unwrap();
        assert_eq!(config.workbench_server_address, "https://localhost");
    }

    #[test]
    fn test_empty_line_config_with_invalid_line() {
        let config_string = "\n\n\ninvalid_key=invalid_value";
        let config = Config::new(config_string);
        assert!(config.is_err());
    }

    #[test]
    fn test_config_with_spaces() {
        let config_string = "  server-address = https://localhost  ";
        let config = Config::new(config_string).unwrap();
        assert_eq!(config.workbench_server_address, "https://localhost");
    }

    #[test]
    fn test_missing_value() {
        let config_string = "server-address=";
        let config = Config::new(config_string);
        assert!(config.is_err());
    }

    #[test]
    fn test_missing_key() {
        let config_string = "=https://localhost";
        let config = Config::new(config_string);
        assert!(config.is_err());
    }

    #[test]
    fn test_allow_comments_in_config() {
        let config_string = "# This is a comment\nserver-address=https://localhost";
        let config = Config::new(config_string).unwrap();
        assert_eq!(config.workbench_server_address, "https://localhost");
    }

    #[test]
    fn test_set_auth_token_paths() {
        let config_string = "server-address=https://localhost\nadmin-token-path=/path/to/admin/token\nuser-token-path=/path/to/user/token";
        let config = Config::new(config_string).unwrap();
        assert_eq!(config.workbench_server_address, "https://localhost");
        assert_eq!(
            config.admin_token_path,
            Some("/path/to/admin/token".to_string())
        );
        assert_eq!(
            config.user_token_path,
            Some("/path/to/user/token".to_string())
        );
    }

    #[test]
    fn test_verify_certs() {
        let config_string = "server-address=https://localhost\nverify-ssl-certs=1";
        let config = Config::new(config_string).unwrap();
        assert_eq!(config.verify_certs, true);
    }

    #[test]
    fn test_no_verify_certs() {
        let config_string = "server-address=https://localhost\nverify-ssl-certs=0";
        let config = Config::new(config_string).unwrap();
        assert_eq!(config.verify_certs, false);
    }

    #[test]
    fn test_config_reader_valid_file() {
        let mut file = NamedTempFile::new().unwrap();
        file.write(b"server-address=http://localhost").unwrap();
        let reader =
            FileConfigReader::new(file.path().to_str().unwrap(), Duration::from_secs(1));
        let config = reader.read_config();
        assert!(config.is_some());
    }

    #[test]
    fn test_config_reader_no_file() {
        let reader =
            FileConfigReader::new("/path/to/nonexistent/config", Duration::from_secs(1));
        let config = reader.read_config();
        assert!(config.is_none());
    }

    #[test]
    fn test_config_reader_empty_file() {
        let file = NamedTempFile::new().unwrap();
        let reader =
            FileConfigReader::new(file.path().to_str().unwrap(), Duration::from_secs(1));
        let config = reader.read_config();
        assert!(config.is_none());
    }

    #[test]
    fn test_config_reader_timeout_not_elapsed() {
        let mut file = NamedTempFile::new().unwrap();
        let reader =
            FileConfigReader::new(file.path().to_str().unwrap(), Duration::from_secs(10));
        let config = reader.read_config();
        assert!(config.is_none());
        file.write(b"server-address=http://localhost").unwrap();
        let config = reader.read_config();
        assert!(config.is_none());
    }

    #[test]
    fn test_config_reader_timeout_elapsed() {
        let mut file = NamedTempFile::new().unwrap();
        let reader =
            FileConfigReader::new(file.path().to_str().unwrap(), Duration::from_millis(100));
        let config = reader.read_config();
        assert!(config.is_none());
        file.write(b"server-address=http://localhost").unwrap();
        std::thread::sleep(Duration::from_millis(200));
        let config = reader.read_config();
        assert!(config.is_some());
    }
}
