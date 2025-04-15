package main

import (
	"encoding/json"
	"fmt"
	"io"
	"os"
	"os/exec"
	"os/user"
	"reflect"
	"runtime"
	"strings"
	"syscall"
	"testing"

	"github.com/google/go-cmp/cmp"
)

func TestProfileFromPipe(t *testing.T) {
	fifo := t.Name() + ".pipe"
	if err := syscall.Mkfifo(fifo, 0666); err != nil {
		t.Fatalf("failed to mkfifo: %v", err)
	}
	defer os.Remove(fifo)
	f, err := os.OpenFile(fifo, os.O_RDWR, os.ModeNamedPipe)
	if err != nil {
		t.Fatalf("failed to open pipe: %v", err)
	}
	defer f.Close()
	f.WriteString(`{
  "context": {
    "username": "doesnotexist",
    "project": "d5de8cfc78a31",
    "id": "0cc58a30"
  }
}`)
	expected := &LaunchProfile{
		Context: SessionContext{
			ID:        "0cc58a30",
			Username:  "doesnotexist",
			ProjectID: ProjectNone,
			UserID:    1000,
		},
		Config: ProcessConfig{
			Env: map[string]string{
				"LOGNAME": "doesnotexist",
				"USER":    "doesnotexist",
			},
		},
	}
	parsed, err := ReadLaunchProfile(f, getEnvFromMap(nil))
	if err != nil {
		t.Errorf("expected no error, got: %v", err)
	}
	if d := cmp.Diff(expected, parsed); d != "" {
		t.Errorf("(-want +got):\n%s", d)
	}
}

func TestProfileHomedirLookup(t *testing.T) {
	u, _ := user.Current()
	profile := fmt.Sprintf(`{
  "context": {
    "username": "%s",
    "project": "d5de8cfc78a31",
    "id": "0cc58a30"
  }
}`, u.Username)
	expected := &LaunchProfile{
		Context: SessionContext{
			ID:        "0cc58a30",
			Username:  u.Username,
			ProjectID: ProjectNone,
			UserID:    1000,
		},
		Config: ProcessConfig{
			Env: map[string]string{
				"HOME":    u.HomeDir,
				"LOGNAME": u.Username,
				"USER":    u.Username,
			},
		},
	}
	parsed, err := ReadLaunchProfile(strings.NewReader(profile),
		getEnvFromMap(nil))
	if err != nil {
		t.Errorf("expected no error, got: %v", err)
	}
	if d := cmp.Diff(expected, parsed); d != "" {
		t.Errorf("(-want +got):\n%s", d)
	}
}

func TestNSSHomedirLookup(t *testing.T) {
	if runtime.GOOS != "linux" {
		t.Skip("no getent on non-Linux platforms")
	}
	u, _ := user.Current()
	output, err := getentHomeDir(u.Username)
	if err != nil {
		t.Errorf("expected no error, got: %v", err)
	}
	if d := cmp.Diff(u.HomeDir, output); d != "" {
		t.Errorf("(-want +got):\n%s", d)
	}
	if _, err := getentHomeDir("doesnotexist"); err == nil {
		t.Errorf("expected an error, got none")
	}
}

func TestProfileNonPipe(t *testing.T) {
	f, err := os.CreateTemp("", t.Name()+".json")
	if err != nil {
		t.Fatalf("failed to mktemp: %v", err)
	}
	defer f.Close()
	defer os.Remove(f.Name())
	_, err = ReadLaunchProfile(f, getEnvFromMap(nil))
	if err == nil {
		t.Fatalf("expected an error got none")
	}
	expected := "stdin is not a pipe"
	if d := cmp.Diff(expected, err.Error()); d != "" {
		t.Errorf("(-want +got):\n%s", d)
	}
}

func TestProfileParseError(t *testing.T) {
	profile := `{
  "context": {
    "username": 1,
    "project": "d5de8cfc78a31",
    "id": "0cc58a30"
  }
}`
	_, err := ReadLaunchProfile(strings.NewReader(profile),
		getEnvFromMap(nil))
	if err == nil {
		t.Errorf("expected an error, got none")
	}
	if !strings.Contains(err.Error(), "cannot unmarshal") {
		t.Fatalf("unexpected error: %v", err)
	}
}

func TestSessionID(t *testing.T) {
	ctx := SessionContext{
		ID:        "0cc58a30",
		ProjectID: ProjectNone,
		UserID:    1000,
	}
	expected := "0cc58a30d5de8cfc78a31"
	sid := ctx.SessionID()
	if sid != expected {
		t.Errorf("expected session ID: %v, got: %v", expected, sid)
	}
}

func TestSessionIDNoUID(t *testing.T) {
	ctx := SessionContext{
		ID:        "0cc58a30",
		ProjectID: ProjectNone,
	}
	expected := "0cc58a3000000cfc78a31"
	sid := ctx.SessionID()
	if sid != expected {
		t.Errorf("expected session ID: %v, got: %v", expected, sid)
	}
}

func TestProfileParsing(t *testing.T) {
	tests := []struct {
		Name     string
		Input    string
		Env      map[string]string
		Expected *LaunchProfile
	}{
		{
			Name:     "Empty",
			Input:    "{}",
			Expected: &LaunchProfile{},
		},
		{
			Name: "ProjectNone",
			Input: `{
  "context": {
    "username": "doesnotexist",
    "project": "d5de8cfc78a31",
    "id": "0cc58a30"
  }
}`,
			Expected: &LaunchProfile{
				Context: SessionContext{
					ID:        "0cc58a30",
					Username:  "doesnotexist",
					ProjectID: ProjectNone,
					UserID:    1000,
				},
				Config: ProcessConfig{
					Env: map[string]string{
						"LOGNAME": "doesnotexist",
						"USER":    "doesnotexist",
					},
				},
			},
		},
		{
			Name: "ProjectJupyterLab",
			Input: `{
  "context": {
    "username": "doesnotexist",
    "project": "3b4b321f2ed72",
    "id": "7bbc5cc5"
  }
}`,
			Expected: &LaunchProfile{
				Context: SessionContext{
					ID:        "7bbc5cc5",
					Username:  "doesnotexist",
					ProjectID: ProjectJupyterLab,
					UserID:    1011,
				},
				Config: ProcessConfig{
					Env: map[string]string{
						"LOGNAME": "doesnotexist",
						"USER":    "doesnotexist",
					},
				},
			},
		},
		{
			Name: "LSFRStudioSession",
			Input: `{
  "context": {
    "username": "doesnotexist",
    "project": "6083ccfc78a31",
    "id": "914891a4"
  },
  "password": "",
  "executablePath": "/usr/lib/rstudio-server/bin/rsession-run",
  "config": {
    "args": [
      "-u=doesnotexist",
      "-p=6083ccfc78a31",
      "-s=914891a4",
      "--session-use-secure-cookies=1",
      "--session-root-path=/",
      "--session-same-site=0",
      "--session-use-file-storage=1",
      "--launcher-token=3D380E4E",
      "--launcher-available=1",
      "--server-shared-storage-path=/var/lib/rstudio-server/shared-storage",
      "--session-proxy-enabled=1",
      "--www-port=0",
      "--session-proxy-port=0",
      "--rserver-address=https://rkalvrswtst.kau.roche.com",
      "--rserver-tcp-port=8787",
      "--rserver-verify-ssl-certs=1",
      "--rserver-connection-timeout=10"
    ],
    "environment": {
      "RSTUDIO_LIMIT_RPC_CLIENT_UID": "2019969",
      "RSTUDIO_SESSION_SCOPE_PROJECT": "6083ccfc78a31",
      "RSTUDIO_SESSION_SCOPE_ID": "914891a4",
      "RS_SERVER_TMP_DIR": "/var/run/rstudio-server/rstudio-rserver",
      "RS_SERVER_LOCAL_SOCKET_PATH": "/var/run/rstudio-server/rstudio-rserver/rserver.socket",
      "RS_MONITOR_SOCKET_PATH": "/var/run/rstudio-server/rstudio-rserver/rserver-monitor.socket",
      "SPARK_CONNECT_USER_AGENT": "posit-workbench-rstudio/2023.12.0-daily+252.pro20",
      "R_HOME": "/apps/rocs/2020.08/broadwell/software/R/4.3.0-foss-2020a/lib64/R",
      "R_SHARE_DIR": "/apps/rocs/2020.08/broadwell/software/R/4.3.0-foss-2020a/lib64/R/share",
      "R_INCLUDE_DIR": "/apps/rocs/2020.08/broadwell/software/R/4.3.0-foss-2020a/lib64/R/include",
      "R_DOC_DIR": "/apps/rocs/2020.08/broadwell/software/R/4.3.0-foss-2020a/lib64/R/doc",
      "LD_LIBRARY_PATH": "scrubbed",
      "RSTUDIO_R_VERSION_LABEL": "R-Roche-bundle/2023.05-foss-2020a-R-4.3.0-Anaconda3-2021.05",
      "RSTUDIO_R_MODULE": "R-Roche-bundle/2023.05-foss-2020a-R-4.3.0-Anaconda3-2021.05",
      "RSTUDIO_R_PRELAUNCH_SCRIPT": "",
      "RSTUDIO_R_REPO": "",
      "RSTUDIO_DEFAULT_R_VERSION": "4.3.0",
      "RSTUDIO_DEFAULT_R_VERSION_HOME": "/apps/rocs/2020.08/broadwell/software/R/4.3.0-foss-2020a/lib64/R",
      "RSTUDIO_REQUIRED_USER_GROUP": "itu",
      "RSTUDIO_MINIMUM_USER_ID": "500",
      "RSTUDIO_VERSION": "2023.12.0-daily+252.pro20",
      "RS_SESSION_TMP_DIR": "/var/run/rstudio-server/rstudio-rsession",
      "RS_SERVER_RPC_SOCKET_PATH": "/var/run/rstudio-server/rstudio-rserver/session-server-rpc.socket",
      "RSTUDIO_DATA_HOME": "/gpfs/homefs/site/home/$USER/.local/share/posit-workbench-test",
      "RSTUDIO_DISABLE_PROJECT_SHARING": "1",
      "RSTUDIO_MULTI_SESSION": "1",
      "RSTUDIO_USER_HOME_PAGE": "1",
      "RSESSION_EXEC_COMMAND": "/pmount/projects/site/pred/positwb-pred/test/conf/supervisor.sh",
      "RSESSION_PROFILE_OPTIONS": "",
      "RSTUDIO_R_MODULE_SCRIPT": "/apps/rocs/2020.08/prefix/usr/lmod/8.5.2/init/bash",
      "RS_R_VERSIONS_PATH": "/var/lib/rstudio-server/r-versions",
      "RS_SESSION_RPC_COOKIE": "user-id=doesnotexist|Thu%2C%2028%20Nov%202024%2008%3A58%3A07%20GMT|goSfRsmojlSzACzPNdtgbCs4tUrYtqD%2FpGextTW4i1Q%3D; path=/; HttpOnly",
      "RSTUDIO_SIGNING_KEY": "-----BEGIN PUBLIC KEY-----\nMIIBIjANBgkqhkiG9w0BAQEFAAOCAQ8AMIIBCgKCAQEAvyeUG3lNY6I6q+D5HqGU\nnyz1fuG689VL8QqY/EqZCrzxjWuA2beCmGraNxvN/jsivjLh2gdcAmh+KjMQa3vU\n6yY/+sU+Vnt76/yPWX02PFSIZ51lRDilAm9PPlQj1ZPFp7x2rddOZsGwikZmVB3a\n2YSSMrhcjCEEjqJMW+7zTux9dBdhe+b2oH8gXzJh/kHJGCg+AQpxblLFs/1yD5en\nMlc0oD2iu3k4usiJ0h6trNkv8ikRgnwBc8twqQTd2S6f2M6qvb3R+x/pGmCvBlNy\nH1qzjPL8WX7/Xb4Q2pWUDVi/EdIeVRcvZ/oQByL+yZlWtGi9eJdUWrmCjzF5ibR3\nhwIDAQAB\n-----END PUBLIC KEY-----\n",
      "RSTUDIO_DISTRIBUTED_LOCKING_ENABLED": "1",
      "USER": "doesnotexist"
    },
    "stdInput": "",
    "stdStreamBehavior": 2,
    "priority": 0,
    "memoryLimitBytes": 0,
    "stackLimitBytes": 0,
    "userProcessesLimit": 0,
    "cpuLimit": 0,
    "niceLimit": 0,
    "filesLimit": 0,
    "cpuAffinity": []
  }
}`,
			Expected: &LaunchProfile{
				Context: SessionContext{
					ID:        "914891a4",
					Username:  "doesnotexist",
					ProjectID: ProjectNone,
					UserID:    960828,
				},
				ExecutablePath: "/usr/lib/rstudio-server/bin/rsession-run",
				Config: ProcessConfig{
					Args: []string{
						"-u=doesnotexist",
						"-p=6083ccfc78a31",
						"-s=914891a4",
						"--session-use-secure-cookies=1",
						"--session-root-path=/",
						"--session-same-site=0",
						"--session-use-file-storage=1",
						"--launcher-token=3D380E4E",
						"--launcher-available=1",
						"--server-shared-storage-path=/var/lib/rstudio-server/shared-storage",
						"--session-proxy-enabled=1",
						"--www-port=0",
						"--session-proxy-port=0",
						"--rserver-address=https://rkalvrswtst.kau.roche.com",
						"--rserver-tcp-port=8787",
						"--rserver-verify-ssl-certs=1",
						"--rserver-connection-timeout=10",
					},
					Env: map[string]string{
						"LD_LIBRARY_PATH":                     "scrubbed",
						"LOGNAME":                             "doesnotexist",
						"RSESSION_EXEC_COMMAND":               "/pmount/projects/site/pred/positwb-pred/test/conf/supervisor.sh",
						"RSESSION_PROFILE_OPTIONS":            "",
						"RSTUDIO_DATA_HOME":                   "/gpfs/homefs/site/home/$USER/.local/share/posit-workbench-test",
						"RSTUDIO_DEFAULT_R_VERSION":           "4.3.0",
						"RSTUDIO_DEFAULT_R_VERSION_HOME":      "/apps/rocs/2020.08/broadwell/software/R/4.3.0-foss-2020a/lib64/R",
						"RSTUDIO_DISABLE_PROJECT_SHARING":     "1",
						"RSTUDIO_DISTRIBUTED_LOCKING_ENABLED": "1",
						"RSTUDIO_LIMIT_RPC_CLIENT_UID":        "2019969",
						"RSTUDIO_MINIMUM_USER_ID":             "500",
						"RSTUDIO_MULTI_SESSION":               "1",
						"RSTUDIO_REQUIRED_USER_GROUP":         "itu",
						"RSTUDIO_R_MODULE":                    "R-Roche-bundle/2023.05-foss-2020a-R-4.3.0-Anaconda3-2021.05",
						"RSTUDIO_R_MODULE_SCRIPT":             "/apps/rocs/2020.08/prefix/usr/lmod/8.5.2/init/bash",
						"RSTUDIO_R_PRELAUNCH_SCRIPT":          "",
						"RSTUDIO_R_REPO":                      "",
						"RSTUDIO_R_VERSION_LABEL":             "R-Roche-bundle/2023.05-foss-2020a-R-4.3.0-Anaconda3-2021.05",
						"RSTUDIO_SESSION_SCOPE_ID":            "914891a4",
						"RSTUDIO_SESSION_SCOPE_PROJECT":       "6083ccfc78a31",
						"RSTUDIO_SIGNING_KEY": `-----BEGIN PUBLIC KEY-----
MIIBIjANBgkqhkiG9w0BAQEFAAOCAQ8AMIIBCgKCAQEAvyeUG3lNY6I6q+D5HqGU
nyz1fuG689VL8QqY/EqZCrzxjWuA2beCmGraNxvN/jsivjLh2gdcAmh+KjMQa3vU
6yY/+sU+Vnt76/yPWX02PFSIZ51lRDilAm9PPlQj1ZPFp7x2rddOZsGwikZmVB3a
2YSSMrhcjCEEjqJMW+7zTux9dBdhe+b2oH8gXzJh/kHJGCg+AQpxblLFs/1yD5en
Mlc0oD2iu3k4usiJ0h6trNkv8ikRgnwBc8twqQTd2S6f2M6qvb3R+x/pGmCvBlNy
H1qzjPL8WX7/Xb4Q2pWUDVi/EdIeVRcvZ/oQByL+yZlWtGi9eJdUWrmCjzF5ibR3
hwIDAQAB
-----END PUBLIC KEY-----
`,
						"RSTUDIO_USER_HOME_PAGE":      "1",
						"RSTUDIO_VERSION":             "2023.12.0-daily+252.pro20",
						"RS_MONITOR_SOCKET_PATH":      "/var/run/rstudio-server/rstudio-rserver/rserver-monitor.socket",
						"RS_R_VERSIONS_PATH":          "/var/lib/rstudio-server/r-versions",
						"RS_SERVER_LOCAL_SOCKET_PATH": "/var/run/rstudio-server/rstudio-rserver/rserver.socket",
						"RS_SERVER_RPC_SOCKET_PATH":   "/var/run/rstudio-server/rstudio-rserver/session-server-rpc.socket",
						"RS_SERVER_TMP_DIR":           "/var/run/rstudio-server/rstudio-rserver",
						"RS_SESSION_RPC_COOKIE":       "user-id=doesnotexist|Thu%2C%2028%20Nov%202024%2008%3A58%3A07%20GMT|goSfRsmojlSzACzPNdtgbCs4tUrYtqD%2FpGextTW4i1Q%3D; path=/; HttpOnly",
						"RS_SESSION_TMP_DIR":          "/var/run/rstudio-server/rstudio-rsession",
						"R_DOC_DIR":                   "/apps/rocs/2020.08/broadwell/software/R/4.3.0-foss-2020a/lib64/R/doc",
						"R_HOME":                      "/apps/rocs/2020.08/broadwell/software/R/4.3.0-foss-2020a/lib64/R",
						"R_INCLUDE_DIR":               "/apps/rocs/2020.08/broadwell/software/R/4.3.0-foss-2020a/lib64/R/include",
						"R_SHARE_DIR":                 "/apps/rocs/2020.08/broadwell/software/R/4.3.0-foss-2020a/lib64/R/share",
						"SPARK_CONNECT_USER_AGENT":    "posit-workbench-rstudio/2023.12.0-daily+252.pro20",
						"USER":                        "doesnotexist",
					},
				},
			},
		},
		{
			Name: "NonEmptyStdin",
			Input: `{
  "context": {
    "username": "doesnotexist"
  },
  "executablePath": "/usr/lib/R/bin/R",
  "config": {
    "args": [
      "--slave",
      "--no-save",
      "--no-restore"
    ],
    "stdInput": "1 + 1"
  }
}`,
			Expected: &LaunchProfile{
				Context: SessionContext{
					Username: "doesnotexist",
				},
				ExecutablePath: "/usr/lib/R/bin/R",
				Config: ProcessConfig{
					Args: []string{
						"--slave",
						"--no-save",
						"--no-restore",
					},
					Env: map[string]string{
						"LOGNAME": "doesnotexist",
						"USER":    "doesnotexist",
					},
					Stdin: "1 + 1",
				},
			},
		},
		{
			Name: "EnvOverrides",
			Input: `{
  "context": {
    "username": "doesnotexist"
  },
  "config": {
    "environment": {
      "PATH": "gone",
      "HOME": "gone",
      "LANG": "gone"
    }
  }
}`,
			Env: map[string]string{
				"HOME": "/home/doesnotexist",
				"LANG": "en_CA.UTF-8",
				"PATH": "/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin",
			},
			Expected: &LaunchProfile{
				Context: SessionContext{
					Username: "doesnotexist",
				},
				Config: ProcessConfig{
					Env: map[string]string{
						"HOME":    "/home/doesnotexist",
						"LANG":    "en_CA.UTF-8",
						"LOGNAME": "doesnotexist",
						"PATH":    "/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin",
						"USER":    "doesnotexist",
					},
				},
			},
		},
	}
	for i, tc := range tests {
		t.Run(tc.Name, func(t *testing.T) {
			parsed, err := ReadLaunchProfile(
				strings.NewReader(tc.Input),
				getEnvFromMap(tc.Env))
			if err != nil {
				t.Errorf("test %d: expected no error, got: %v",
					i, err)
			}
			if d := cmp.Diff(tc.Expected, parsed); d != "" {
				t.Errorf("test %d: (-want +got):\n%s", i, d)
			}
		})
		t.Run(tc.Name+"Roundtrip", func(t *testing.T) {
			parsed, _ := roundtripJSON(tc.Expected)
			if d := cmp.Diff(tc.Expected, parsed); d != "" {
				t.Errorf("roundtrip test %d: (-want +got):\n%s",
					i, d)
			}
		})
	}
}

func TestProfileCommandBuilder(t *testing.T) {
	tests := []struct {
		Name     string
		Input    *LaunchProfile
		Env      map[string]string
		Dir      string
		Expected *exec.Cmd
	}{
		{
			// Tests that a working directory like "~" is resolved
			// and set correctly.
			Name: "WorkingDir",
			Input: &LaunchProfile{
				Context: SessionContext{
					Username:  "doesnotexist",
					ProjectID: ProjectJupyterLab,
				},
				ExecutablePath: "/usr/bin/R",
				Config: ProcessConfig{
					Args: []string{
						"--slave",
						"--no-save",
						"--no-restore",
						"-f",
						"~/script.R",
					},
					Env: map[string]string{
						"HOME": "/home/doesnotexist",
					},
				},
			},
			Dir: "~",
			Expected: &exec.Cmd{
				Path: "/bin/bash",
				Args: []string{
					"/bin/bash",
					"-l",
					"-c",
					"/usr/bin/R --slave --no-save --no-restore -f /home/doesnotexist/script.R",
				},
				Env: []string{
					"HOME=/home/doesnotexist",
					"PWD=/home/doesnotexist",
				},
				Dir: "/home/doesnotexist",
			},
		},
		{
			// Tests that "~" and environment variables in program
			// arguments are resolved and expanded correctly.
			Name: "ArgumentExpansion",
			Input: &LaunchProfile{
				Context: SessionContext{
					Username:  "doesnotexist",
					ProjectID: ProjectScript,
				},
				ExecutablePath: "/usr/bin/R",
				Config: ProcessConfig{
					Args: []string{
						"--slave",
						"--no-save",
						"--no-restore",
						"-f",
						"$TMPDIR/script.R",
						"-f",
						"~/script.R",
					},
					Env: map[string]string{
						"HOME":   "/home/doesnotexist",
						"TMPDIR": "/tmp",
					},
				},
			},
			Expected: &exec.Cmd{
				Path: "/bin/bash",
				Args: []string{
					"/bin/bash",
					"-l",
					"-c",
					"/usr/bin/R --slave --no-save --no-restore -f /tmp/script.R -f /home/doesnotexist/script.R",
				},
				Env: []string{
					"HOME=/home/doesnotexist",
					"TMPDIR=/tmp",
				},
			},
		},
		{
			// Tests that standard input is passed to the child
			// process correctly.
			Name: "Stdin",
			Input: &LaunchProfile{
				Context: SessionContext{
					Username:  "doesnotexist",
					ProjectID: ProjectScript,
				},
				ExecutablePath: "/usr/bin/R",
				Config: ProcessConfig{
					Args: []string{
						"--slave",
						"--no-save",
						"--no-restore",
					},
					Env: map[string]string{
						"HOME": "/home/doesnotexist",
					},
					Stdin: "1 + 1",
				},
			},
			Expected: &exec.Cmd{
				Path: "/bin/bash",
				Args: []string{
					"/bin/bash",
					"-l",
					"-c",
					"/usr/bin/R --slave --no-save --no-restore",
				},
				Env: []string{
					"HOME=/home/doesnotexist",
				},
				Stdin: strings.NewReader("1 + 1"),
			},
		},
		{
			Name: "No RSTUDIO_R_MODULE, no args",
			Input: &LaunchProfile{
				Context: SessionContext{
					Username:  "doesnotexist",
					ProjectID: ProjectScript,
				},
				ExecutablePath: "/usr/bin/my-executable",
				Config: ProcessConfig{
					Args: []string{},
					Env: map[string]string{
						"HOME": "/home/doesnotexist",
					},
				},
			},
			Expected: &exec.Cmd{
				Path: "/bin/bash",
				Args: []string{
					"/bin/bash",
					"-l",
					"-c",
					"/usr/bin/my-executable",
				},
				Env: []string{
					"HOME=/home/doesnotexist",
				},
			},
		},
		{
			Name: "RSTUDIO_R_MODULE set",
			Input: &LaunchProfile{
				Context: SessionContext{
					Username:  "doesnotexist",
					ProjectID: ProjectScript,
				},
				ExecutablePath: "/usr/bin/my-executable",
				Config: ProcessConfig{
					Args: []string{"arg1", "arg2"},
					Env: map[string]string{
						"HOME":             "/home/doesnotexist",
						"RSTUDIO_R_MODULE": "test-module",
					},
				},
			},
			Expected: &exec.Cmd{
				Path: "/bin/bash",
				Args: []string{
					"/bin/bash",
					"-l",
					"-c",
					"module load test-module && exec /usr/bin/my-executable arg1 arg2",
				},
				Env: []string{
					"HOME=/home/doesnotexist",
					"RSTUDIO_R_MODULE=test-module",
				},
			},
		},
		{
			Name: "Arguments with special characters",
			Input: &LaunchProfile{
				Context: SessionContext{
					Username:  "doesnotexist",
					ProjectID: ProjectScript,
				},
				ExecutablePath: "/usr/bin/my-executable",
				Config: ProcessConfig{
					Args: []string{"arg$", "arg&", "arg*"},
					Env: map[string]string{
						"HOME": "/home/doesnotexist",
					},
				},
			},
			Expected: &exec.Cmd{
				Path: "/bin/bash",
				Args: []string{
					"/bin/bash",
					"-l",
					"-c",
					"/usr/bin/my-executable arg\\$ arg\\& arg\\*",
				},
				Env: []string{
					"HOME=/home/doesnotexist",
				},
			},
		},
		{
			Name: "RSTUDIO_R_MODULE and special characters in args",
			Input: &LaunchProfile{
				Context: SessionContext{
					Username:  "doesnotexist",
					ProjectID: ProjectScript,
				},
				ExecutablePath: "/usr/bin/my-executable",
				Config: ProcessConfig{
					Args: []string{"arg$", "arg&", "arg*"},
					Env: map[string]string{
						"HOME":             "/home/doesnotexist",
						"RSTUDIO_R_MODULE": "test-module",
					},
				},
			},
			Expected: &exec.Cmd{
				Path: "/bin/bash",
				Args: []string{
					"/bin/bash",
					"-l",
					"-c",
					"module load test-module && exec /usr/bin/my-executable arg\\$ arg\\& arg\\*",
				},
				Env: []string{
					"HOME=/home/doesnotexist",
					"RSTUDIO_R_MODULE=test-module",
				},
			},
		},
	}
	for i, tc := range tests {
		t.Run(tc.Name, func(t *testing.T) {
			// Note: we can't diff the actual exec.Cmd{} structure
			// due to some of its internal fields. So we just check
			// what's important.
			cmd := tc.Input.AdhocJobCommand(discardLogger, tc.Dir)
			if d := cmp.Diff(tc.Expected.Path, cmd.Path); d != "" {
				t.Errorf("test %d path: (-want +got):\n%s", i, d)
			}
			if d := cmp.Diff(tc.Expected.Args, cmd.Args); d != "" {
				t.Errorf("test %d args: (-want +got):\n%s", i, d)
			}
			if d := cmp.Diff(tc.Expected.Env, cmd.Env); d != "" {
				t.Errorf("test %d env: (-want +got):\n%s", i, d)
			}
			if d := cmp.Diff(tc.Expected.Dir, cmd.Dir); d != "" {
				t.Errorf("test %d dir: (-want +got):\n%s", i, d)
			}
			if tc.Expected.Stdin == nil {
				// Skip stdin comparisons.
				return
			}
			expectedStdin, _ := io.ReadAll(tc.Expected.Stdin)
			cmdStdin, _ := io.ReadAll(cmd.Stdin)
			if string(expectedStdin) != string(cmdStdin) {
				t.Errorf("test %d stdin: want %q, got %q)", i,
					string(expectedStdin), string(cmdStdin))
			}
		})
	}
}

func TestEnvironForwarding(t *testing.T) {
	tests := []struct {
		Name     string
		Input    *LaunchProfile
		Env      map[string]string
		Expected *LaunchProfile
	}{
		{
			Name: "None",
			Input: &LaunchProfile{
				Config: ProcessConfig{
					Env: map[string]string{
						"TZ":     "Etc/UTC",
						"CUSTOM": "value",
					},
				},
			},
			Expected: &LaunchProfile{
				Config: ProcessConfig{
					Env: map[string]string{
						"TZ":     "Etc/UTC",
						"CUSTOM": "value",
					},
				},
			},
		},
		{
			Name:  "Empty",
			Input: &LaunchProfile{},
			Env: map[string]string{
				"TZ":     "Etc/UTC",
				"CUSTOM": "value",
			},
			Expected: &LaunchProfile{
				Config: ProcessConfig{
					Env: map[string]string{
						"TZ":     "Etc/UTC",
						"CUSTOM": "value",
					},
				},
			},
		},
		{
			Name: "NonEmpty",
			Input: &LaunchProfile{
				Config: ProcessConfig{
					Env: map[string]string{
						"TZ":     "Etc/UTC",
						"CUSTOM": "value",
					},
				},
			},
			Env: map[string]string{
				"TZ":               "America/Toronto",
				"SINGULARITY_BIND": "/var/lib/sss",
			},
			Expected: &LaunchProfile{
				Config: ProcessConfig{
					Env: map[string]string{
						"TZ":               "Etc/UTC",
						"CUSTOM":           "value",
						"SINGULARITY_BIND": "/var/lib/sss",
					},
				},
			},
		},
	}
	for i, tc := range tests {
		t.Run(tc.Name, func(t *testing.T) {
			cfg := tc.Input
			cfg.ForwardEnv(environ(tc.Env))
			if d := cmp.Diff(tc.Expected, cfg); d != "" {
				t.Errorf("test %d: (-want +got):\n%s", i, d)
			}
		})
	}
}

func roundtripJSON(p *LaunchProfile) (*LaunchProfile, error) {
	bytes, err := json.Marshal(p)
	if err != nil {
		return nil, err
	}
	parsed := &LaunchProfile{}
	if err := json.Unmarshal(bytes, parsed); err != nil {
		return nil, err
	}
	return parsed, nil
}

func getEnvFromMap(env map[string]string) func(string) string {
	return func(k string) string {
		if env == nil {
			return ""
		}
		return env[k]
	}
}

func TestEscapeBashArgs(t *testing.T) {
	tests := []struct {
		name     string
		input    []string
		expected []string
	}{
		{
			name:     "No special characters",
			input:    []string{"arg1", "arg2", "arg3"},
			expected: []string{"arg1", "arg2", "arg3"},
		},
		{
			name:     "Special characters",
			input:    []string{"arg$", "arg&", "arg*"},
			expected: []string{"arg\\$", "arg\\&", "arg\\*"},
		},
		{
			name:     "Mixed characters",
			input:    []string{"arg1", "arg$"},
			expected: []string{"arg1", "arg\\$"},
		},
		{
			name:     "Empty arguments",
			input:    []string{"", "arg$", ""},
			expected: []string{"", "arg\\$", ""},
		},
		{
			name:     "Only special characters",
			input:    []string{"$", "&", "*", "!", "~"},
			expected: []string{"\\$", "\\&", "\\*", "\\!", "\\~"},
		},
		{
			name:     "With spaces",
			input:    []string{"arg 1", "arg$ 2", "arg& 3"},
			expected: []string{"\"arg 1\"", "\"arg\\$ 2\"", "\"arg\\& 3\""},
		},
	}

	for _, tc := range tests {
		t.Run(tc.name, func(t *testing.T) {
			result := escapeBashArgs(tc.input)
			if !reflect.DeepEqual(result, tc.expected) {
				t.Errorf("escapeBashArgs(%v) = %v; want %v", tc.input, result, tc.expected)
			}
		})
	}
}
