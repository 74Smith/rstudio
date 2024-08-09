use core::time;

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
use http::Response;
use http_body_util::BodyExt;
use http_body_util::Empty;
use hyper::body::Bytes;
use hyper::Uri as HyperUri;
use hyper_util::rt::TokioExecutor;
use hyperlocal::Uri;
use tokio::runtime;
use tokio::time::timeout;
use std::panic;

pub type Params<'a> = Vec<(&'a str, &'a str)>;

pub fn send_request<S: Into<String>>(
    url: S,
    path: S,
    token: S,
    params: &Params,
) -> Result<Response<String>, String> {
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

fn send_http_request(url: String, path: String, token: String) -> Result<Response<String>, String> {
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
                        return Err("Failed to build response".to_string());
                    }
                }
                Err(e) => return Err(e.to_string()),
            }
        }
        Err(e) => return Err(e.to_string()),
    }
}

fn send_unix_request(url: String, path: String, token: String) -> Result<Response<String>, String> {
    // url needs to be split from unix:
    let url_parts = url.split("unix:").collect::<Vec<&str>>();
    if url_parts.len() != 2 {
        return Err("Invalid unix socket url".to_string());
    }
    let socket = url_parts[1];
    
    let url_result = panic::catch_unwind(|| {
        let url: HyperUri = Uri::new(&socket, &path).into();
        url
    });
    let url = match url_result {
        Ok(url) => url,
        Err(_) => return Err("Invalid unix socket url".to_string()),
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
                    let response_or_timeout = runtime
                        .block_on( async {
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
                                        Err(e) => Err(e.to_string()),
                                    },
                                    Err(e) => Err(e.to_string()),
                                }
                            }
                            Err(e) => Err(e.to_string())
                        },
                        Err(_elapsed) => Err("Request timed out".to_string()),
                    }
                }
                Err(e) => Err(e.to_string()),
            }
        }
        Err(e) => Err(e.to_string()),
    }
}
