/*
 * launcherclient.go
 *
 * Copyright (C) 2025 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */
package launcherclient

import (
	"bytes"
	"context"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"log/slog"
	"net"
	"net/http"
	"path"

	"github.com/rstudio/rstudio-pro/src/go/admin_ui/values"
	"gopkg.in/ini.v1"
)

const launcherSocketFilename = "rserver-launcher.socket"

type LauncherClient struct {
	httpClient *http.Client
	BaseUrl    string
	SocketPath string
	address    string
	port       int
	useSsl     bool
}

type ReloadError struct {
	Cluster      string `json:"cluster"`
	ErrorType    string `json:"ErrorType"`
	ErrorMessage string `json:"ErrorMessage"`
}

func newLauncherClientFromIni(rserverConfFile *ini.File) (*LauncherClient, error) {
	client := &LauncherClient{}

	rserverConf := rserverConfFile.Section("")

	client.useSsl = false
	if rserverConf.HasKey("launcher-use-ssl") {
		client.useSsl = rserverConf.Key("launcher-use-ssl").String() == "1"
	}

	if rserverConf.HasKey("launcher-port") {
		port, err := rserverConf.Key("launcher-port").Int()
		if err != nil {
			return nil, err
		}
		if port < 1 || port > 65535 {
			return nil, errors.New("invalid launcher-port in rserver.conf")
		}
		client.port = port
		addressKey := rserverConf.Key("launcher-address")
		if addressKey != nil {
			client.address = addressKey.String()
		}
		if client.address == "" {
			client.address = "localhost"
		}
		client.BaseUrl = net.JoinHostPort(client.address, fmt.Sprintf("%d", client.port))
		client.httpClient = &http.Client{}
	} else {
		serverDataDir := "/var/run/rstudio-server"
		if rserverConf.HasKey("server-data-dir") {
			serverDataDir = rserverConf.Key("server-data-dir").String()
		}
		client.SocketPath = path.Join(serverDataDir, launcherSocketFilename)
		client.BaseUrl = "unix"
		dialFn := func(ctx context.Context, _, _ string) (net.Conn, error) {
			return (&net.Dialer{}).DialContext(ctx, "unix", client.SocketPath)
		}
		client.httpClient = &http.Client{
			Transport: &http.Transport{
				DialContext: dialFn,
			},
		}
	}

	if client.useSsl {
		client.BaseUrl = "https://" + client.BaseUrl
	} else {
		client.BaseUrl = "http://" + client.BaseUrl
	}

	return client, nil
}

func NewLauncherClientFromConfig(config []byte) (*LauncherClient, error) {
	rserverConfFile, err := ini.Load(config)

	if err != nil {
		slog.Error("Error parsing ini data", "error", err)
		return nil, err
	}

	return newLauncherClientFromIni(rserverConfFile)
}

func NewLauncherClient() (*LauncherClient, error) {
	resolver := &values.DefaultPathResolver{}
	rserverConfPath := resolver.ResolvePath("rserver.conf")
	rserverConfFile, err := ini.Load(rserverConfPath)

	if err != nil {
		slog.Error("Error reading rserver.conf", "error", err)
		return nil, err
	}

	return newLauncherClientFromIni(rserverConfFile)
}

func ParseReloadErrors(data []byte) ([]ReloadError, error) {
	reloadErrors := []ReloadError{}
	if err := json.Unmarshal(data, &reloadErrors); err != nil {
		// If it can't be unmarshalled as errors, maybe it's a success
		var response map[string]interface{}
		if innerErr := json.Unmarshal(data, &response); innerErr != nil {
			// It's not an object, so this really is an error
			return nil, err
		}
		if len(response) != 0 {
			// It is an object, but it's not empty like we expected
			return nil, err
		}
	}

	return reloadErrors, nil
}

func (lc *LauncherClient) reloadConfigImpl(body []byte) ([]ReloadError, error) {
	resp, err := lc.httpClient.Post(
		lc.BaseUrl+"/v2/config/reload",
		"application/json",
		bytes.NewReader(body),
	)
	if err != nil {
		return nil, err
	}
	defer resp.Body.Close()

	if resp.StatusCode != 200 {
		return nil, errors.New(fmt.Sprintf("Launcher returned HTTP %d", resp.StatusCode))
	}

	data, err := io.ReadAll(resp.Body)
	if err != nil {
		return nil, err
	}
	return ParseReloadErrors(data)
}

func (lc *LauncherClient) ReloadConfigForCluster(cluster string) ([]ReloadError, error) {
	body := []byte(fmt.Sprintf(`{"cluster":"%s"}`, cluster))
	return lc.reloadConfigImpl(body)
}

func (lc *LauncherClient) ReloadConfig() ([]ReloadError, error) {
	body := []byte("{}")
	return lc.reloadConfigImpl(body)
}
