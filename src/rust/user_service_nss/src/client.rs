/*
 * client.rs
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
use core::time;
use http::Response;
use http_body_util::BodyExt;
use http_body_util::Empty;
use hyper::body::Bytes;
use hyper::Uri as HyperUri;
use hyper_util::rt::TokioExecutor;
use hyperlocal::Uri;
use std::error::Error;
use std::panic;
use tokio::runtime;
use tokio::time::timeout;

pub type Params<'a> = Vec<(&'a str, &'a str)>;

type Result = std::result::Result<Response<String>, Box<dyn Error>>;

pub fn send_request<S: Into<String>>(url: S, path: S, token: S, params: &Params) -> Result {
    let url: String = url.into();
    let token: String = token.into();
    let params = url::form_urlencoded::Serializer::new(String::new())
        .extend_pairs(params)
        .finish();
    // concat path and params
    let path = if params.is_empty() {
        path.into()
    } else {
        format!("{}?{}", path.into(), params)
    };
    if url.starts_with("http") {
        send_http_request(url, path, token)
    } else {
        send_unix_request(url, path, token)
    }
}

fn send_http_request(url: String, path: String, token: String) -> Result {
    let client = reqwest::blocking::ClientBuilder::new()
        .pool_max_idle_per_host(0)
        .build()
        .unwrap();
    let req = client
        .get(&format!("{}{}", url, path))
        .header("Authorization", format!("Bearer {}", token));
    match req.send() {
        Ok(response) => {
            let status = response.status();
            let headers = response.headers().clone();
            match response.text() {
                Ok(text) => {
                    // Translate reqwest response to http response
                    if let Ok(mut resp) = Response::builder().status(status).body(text) {
                        *resp.headers_mut() = headers;
                        return Ok(resp);
                    } else {
                        return Err(Box::from("Failed to build response"));
                    }
                }
                Err(e) => return Err(Box::from(e)),
            }
        }
        Err(e) => return Err(Box::from(e)),
    }
}

fn send_unix_request(url: String, path: String, token: String) -> Result {
    // url needs to be split from unix:
    let url_parts = url.split("unix:").collect::<Vec<&str>>();
    if url_parts.len() != 2 {
        return Err(Box::from("Invalid unix socket url"));
    }
    let socket = url_parts[1];

    let url_result = panic::catch_unwind(|| {
        let url: HyperUri = Uri::new(&socket, &path).into();
        url
    });
    let url = match url_result {
        Ok(url) => url,
        Err(_) => return Err(Box::from("builder error")),
    };
    let connector = hyperlocal::UnixConnector;
    let client = hyper_util::client::legacy::Client::builder(TokioExecutor::new())
        .pool_max_idle_per_host(0)
        .build(connector);
    let req = hyper::Request::builder()
        .method("GET")
        .uri(url)
        .header("Authorization", format!("Bearer {}", token))
        .body(Empty::<Bytes>::new());
    match req {
        Ok(req) => {
            let runtime = runtime::Runtime::new();
            match runtime {
                Ok(runtime) => {
                    let response_or_timeout = runtime.block_on(async {
                        return timeout(time::Duration::from_secs(10), client.request(req)).await;
                    });
                    match response_or_timeout {
                        Ok(response_or_err) => match response_or_err {
                            Ok(response) => {
                                let (parts, body) = response.into_parts();
                                let body = runtime.block_on(body.collect());
                                match body.into() {
                                    Ok(body) => match String::from_utf8(body.to_bytes().to_vec()) {
                                        Ok(body) => Ok(Response::from_parts(parts, body)),
                                        Err(e) => Err(Box::from(e)),
                                    },
                                    Err(e) => Err(Box::from(e)),
                                }
                            }
                            Err(e) => Err(Box::from(e)),
                        },
                        Err(_elapsed) => Err(Box::from("Request timed out")),
                    }
                }
                Err(e) => Err(Box::from(e)),
            }
        }
        Err(e) => Err(Box::from(e)),
    }
}

#[cfg(test)]
mod tests {

    use crate::mock_unix_server::MockUnixServer;
    use http::StatusCode;
    use httpmock::MockServer;

    use super::*;

    #[test]
    fn test_send_http_request() {
        let test_token = "test_token";
        let mock_server = MockServer::start();
        let mock_request = mock_server.mock(|when, then| {
            when.method("GET")
                .path("/test")
                .header("Authorization", format!("Bearer {}", test_token));
            then.status(StatusCode::OK.into()).body("Hello, world!");
        });
        let url = mock_server.base_url();
        let path = "/test";

        let response =
            send_request(url, String::from(path), String::from(test_token), &vec![]).unwrap();

        assert_eq!(response.status(), StatusCode::OK);
        assert_eq!(response.body(), "Hello, world!");
        mock_request.assert();
    }

    #[test]
    fn test_send_http_request_with_params() {
        let test_token = "test_token";
        let mock_server = MockServer::start();
        let mock_request = mock_server.mock(|when, then| {
            when.method("GET")
                .path("/test")
                .header("Authorization", format!("Bearer {}", test_token))
                .query_param("param1", "value1")
                .query_param("param2", "value2");
            then.status(StatusCode::OK.into()).body("Hello, world!");
        });
        let url = mock_server.base_url();
        let path = "/test";

        let response = send_request(
            url,
            String::from(path),
            String::from(test_token),
            &vec![("param1", "value1"), ("param2", "value2")],
        )
        .unwrap();

        assert_eq!(response.status(), StatusCode::OK);
        assert_eq!(response.body(), "Hello, world!");
        mock_request.assert();
    }

    #[test]
    fn test_send_http_request_with_http_status_error() {
        let test_token = "test_token";
        let mock_server = MockServer::start();
        let mock_request = mock_server.mock(|when, then| {
            when.method("GET")
                .path("/test")
                .header("Authorization", format!("Bearer {}", test_token));
            then.status(StatusCode::INTERNAL_SERVER_ERROR.into());
        });
        let url = mock_server.base_url();
        let path = "/test";

        let response =
            send_request(url, String::from(path), String::from(test_token), &vec![]).unwrap();

        assert_eq!(response.status(), StatusCode::INTERNAL_SERVER_ERROR);
        mock_request.assert();
    }

    #[test]
    fn test_send_http_request_with_invalid_url() {
        let test_token = "test_token";
        let url = "httpinvalid_url";
        let path = "/test";

        let response = send_request(url, path, test_token, &vec![]);
        assert_eq!(response.err().unwrap().to_string(), "builder error");
    }

    #[test]
    fn test_send_unix_request() {
        let test_token = "test_token";
        let mut mock_server = MockUnixServer::start();
        let mock_request = mock_server.mock(|when, then| {
            when.method("GET")
                .path("/test")
                .header("Authorization", format!("Bearer {}", test_token).as_str());
            then.status(StatusCode::OK.into()).body("Hello, world!");
        });
        let url = mock_server.url();
        let path = "/test";

        let response =
            send_request(url, String::from(path), String::from(test_token), &vec![]).unwrap();

        assert_eq!(response.status(), StatusCode::OK);
        assert_eq!(response.body(), "Hello, world!");
        mock_request.assert();
    }

    #[test]
    fn test_send_unix_request_with_params() {
        let test_token = "test_token";
        let mut mock_server = MockUnixServer::start();
        let mock_request = mock_server.mock(|when, then| {
            when.method("GET")
                .path("/test")
                .header("Authorization", format!("Bearer {}", test_token).as_str());
            then.status(StatusCode::OK.into()).body("Hello, world!");
        });
        let url = mock_server.url();
        let path = "/test";

        let response = send_request(
            url,
            String::from(path),
            String::from(test_token),
            &vec![("param1", "value1"), ("param2", "value2")],
        )
        .unwrap();

        assert_eq!(response.status(), StatusCode::OK);
        assert_eq!(response.body(), "Hello, world!");
        mock_request.assert();
    }

    #[test]
    fn test_send_unix_request_with_http_status_error() {
        let test_token = "test_token";
        let mut mock_server = MockUnixServer::start();
        let mock_request = mock_server.mock(|when, then| {
            when.method("GET")
                .path("/test")
                .header("Authorization", format!("Bearer {}", test_token).as_str());
            then.status(StatusCode::INTERNAL_SERVER_ERROR.into());
        });
        let url = mock_server.url();
        let path = "/test";

        let response =
            send_request(url, String::from(path), String::from(test_token), &vec![]).unwrap();

        assert_eq!(response.status(), StatusCode::INTERNAL_SERVER_ERROR);
        mock_request.assert();
    }

    #[test]
    fn test_send_unix_request_with_invalid_url() {
        let test_token = "test_token";
        let url = "invalid_url";
        let path = "/test";

        let response = send_request(url, path, test_token, &vec![]);

        assert_eq!(
            response.err().unwrap().to_string(),
            "Invalid unix socket url"
        );
    }
}
