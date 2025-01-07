/*
 * MockUnixServer.rs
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

use http::StatusCode;
use hyper::body::Incoming;
use hyperlocal::UnixListenerExt;
use std::{
    path::PathBuf,
    sync::{Arc, Mutex},
};
use tokio::net::UnixListener;

#[derive(Debug)]
pub struct When {
    method: String,
    path: String,
    headers: Vec<(String, String)>,
    query_params: Vec<(String, String)>,
    pub hits: u32,
}

impl When {
    pub fn hit(&mut self) {
        self.hits += 1;
    }

    pub fn method(&mut self, method: &str) -> &mut Self {
        self.method = method.to_string();
        self
    }

    pub fn path(&mut self, path: &str) -> &mut Self {
        self.path = path.to_string();
        self
    }

    pub fn header(&mut self, key: &str, value: &str) -> &mut Self {
        // Header values seem to come in to the mock server in lowercase,
        // so we need to convert the key to lowercase to match
        self.headers.push((key.to_string().to_lowercase(), value.to_string()));
        self
    }

    pub fn query_param(&mut self, key: &str, value: &str) -> &mut Self {
        self.query_params.push((key.to_string(), value.to_string()));
        self
    }
}

#[derive(Debug, Clone)]
pub struct Then {
    status: StatusCode,
    headers: Vec<(String, String)>,
    body: String,
}

impl Then {
    pub fn status(&mut self, status: StatusCode) -> &mut Self {
        self.status = status;
        self
    }

    pub fn header(&mut self, key: &str, value: &str) -> &mut Self {
        self.headers.push((key.to_string(), value.to_string()));
        self
    }

    pub fn body(&mut self, body: &str) -> &mut Self {
        self.body = body.to_string();
        self
    }
}

pub struct MockRef {
    id: u32,
    mocks: Arc<Mutex<Mocks>>,
}

impl MockRef {
    pub(crate) fn new(id: u32, mocks: Arc<Mutex<Mocks>>) -> Self {
        Self { id, mocks }
    }

    pub fn assert(&self) {
        let mocks = self.mocks.lock().unwrap();
        let mock = mocks.mocks.get(self.id as usize - 1).unwrap();
        assert_eq!(mock.0.hits, 1);
    }
}

pub(crate) struct Mocks {
    mocks: Vec<(When, Then)>,
}
impl Mocks {
    pub fn new() -> Self {
        Self { mocks: vec![] }
    }
    pub fn add_mock(&mut self, when: When, then: Then) -> u32 {
        self.mocks.push((when, then));
        self.mocks.len() as u32
    }
    pub fn find_mock(&mut self, request: &When) -> Option<Then> {
        for (when, then) in &mut self.mocks {
            if when.method == request.method
                && when.path == request.path
                && Mocks::compare_vec(&when.headers, &request.headers)
                && Mocks::compare_vec(&when.query_params, &request.query_params)
            {
                when.hit();
                return Some(then.clone());
            }
        }
        None
    }

    fn compare_vec(a: &Vec<(String, String)>, b: &Vec<(String, String)>) -> bool {
        for (k, v) in a {
            if !b.contains(&(k.clone(), v.clone())) {
                return false;
            }
        }
        true
    }
}

pub struct MockUnixServer {
    _folder: tempfile::TempDir,
    socket: PathBuf,
    mocks: Arc<Mutex<Mocks>>,
    rt: tokio::runtime::Runtime,
}

impl MockUnixServer {
    pub fn start() -> Self {
        let rt = tokio::runtime::Runtime::new().unwrap();
        let socket_folder = tempfile::Builder::new()
            .prefix("mock_unix_server")
            .tempdir()
            .unwrap();
        let socket = socket_folder.path().join("sock");
        let mocks = Arc::new(Mutex::new(Mocks::new()));
        let _guard = rt.enter();
        let listener = UnixListener::bind(&socket);
        let listener = match listener {
            Ok(listener) => listener,
            Err(e) => {
                println!("Failed to bind to socket: {:?}", e);
                panic!();
            }
        };
        let server = Self {
            _folder: socket_folder,
            socket,
            mocks: mocks.clone(),
            rt,
        };
        server.rt.spawn(listener.serve(move || {
            let mocks = mocks.clone();
            move |request| {
                let mocks = mocks.clone();
                async move { MockUnixServer::handle_request(request, mocks) }
            }
        }));
        server
    }

    pub fn url(&self) -> String {
        format!("unix:{}", self.socket.to_str().unwrap())
    }

    fn handle_request(
        request: http::Request<Incoming>,
        mocks: Arc<Mutex<Mocks>>,
    ) -> Result<http::Response<String>, hyper::Error> {
        let (parts, _body) = request.into_parts();
        let method = parts.method.to_string();
        let path = String::from(parts.uri.path());
        let headers = parts
            .headers
            .iter()
            .map(|(k, v)| (k.to_string(), v.to_str().unwrap().to_string()))
            .collect();
        let query_params = parts.uri.query().unwrap_or("");
        let query_params = url::form_urlencoded::parse(query_params.as_bytes())
            .map(|(k, v)| (k.to_string(), v.to_string()))
            .collect();
        let mock_request = When {
            method,
            path,
            headers,
            query_params,
            hits: 0,
        };
        match mocks.lock().unwrap().find_mock(&mock_request) {
            Some(mock_response) => {
                let mut response = http::Response::builder()
                    .status(mock_response.status.clone())
                    .body(mock_response.body.clone())
                    .unwrap();
                let headers = response.headers_mut();
                let mock_headers = mock_response.headers.clone();
                for (k, v) in mock_headers {
                    let header = http::header::HeaderName::from_bytes(k.as_bytes()).unwrap();
                    let value = http::header::HeaderValue::from_str(&v).unwrap();
                    headers.insert(header, value);
                }
                return Ok::<_, hyper::Error>(response);
            }
            None => panic!("Unexpected request: {:?}", mock_request),
        };
    }

    pub fn mock(&mut self, config_fn: impl FnOnce(&mut When, &mut Then)) -> MockRef {
        let mut when = When {
            method: String::new(),
            path: String::new(),
            headers: vec![],
            query_params: vec![],
            hits: 0,
        };
        let mut then = Then {
            status: StatusCode::OK,
            headers: vec![],
            body: String::new(),
        };
        config_fn(&mut when, &mut then);
        let mock_id = self.mocks.lock().unwrap().add_mock(when, then);
        MockRef::new(mock_id, self.mocks.clone())
    }
}
