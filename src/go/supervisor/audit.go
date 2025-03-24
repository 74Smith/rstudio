package main

import (
	"bytes"
	"encoding/json"
	"fmt"
	"log/slog"
	"os"
	"os/exec"
	"slices"
	"strings"

	"github.com/zcalusic/sysinfo"
)

func runCommand(command string, args ...string) (string, error) {
	cmd := exec.Command(command, args...)
	var out bytes.Buffer
	var stderr bytes.Buffer
	cmd.Stdout = &out
	cmd.Stderr = &stderr
	err := cmd.Run()
	if err != nil {
		return "", fmt.Errorf("failed to run command: %s, stderr: %s", err, stderr.String())
	}
	return out.String(), nil
}

type environmentSummary struct {
	Python pythonEnvironment `json:"python_environment"`
	R      rEnvironment      `json:"r_environment"`
	Env    map[string]string `json:"env"`
	Kernel sysinfo.Kernel    `json:"kernel"`
	OS     sysinfo.OS        `json:"os"`
	Locale string            `json:"locale"`
}

type pythonEnvironment struct {
	Version  string    `json:"version"`
	Packages []Package `json:"packages"`
}

type rEnvironment struct {
	Version  string    `json:"version"`
	Packages []Package `json:"packages"`
}

type Package struct {
	Name    string `json:"name"`
	Version string `json:"version"`
}

type Auditor interface {
	WriteEnvironment() (err error)
	SendAuditDetails() (err error)
}

type auditor struct {
	sweepDir  string
	lgr       *slog.Logger
	profile   *LaunchProfile
	cmdRunner func(string, ...string) (string, error)
}

var relevantEnvironmentVariables = []string{
	// R environment variables
	"R_HOME",
	"R_SHARE_DIR",
	"R_INCLUDE_DIR",
	"R_DOC_DIR",
	"LD_LIBRARY_PATH",
	// Python environment variables
	"PYTHONPATH",
	"PYTHONHOME",
}

func NewAuditor(sweepDir string, lgr *slog.Logger, profile *LaunchProfile) Auditor {
	return &auditor{
		sweepDir,
		lgr,
		profile,
		runCommand,
	}
}

func (b *auditor) WriteEnvironment() (err error) {
	var rBin = ""
	var pythonBin = ""
	if b.profile.ExecutablePath == "R" || strings.HasSuffix(b.profile.ExecutablePath, "/R") {
		rBin = b.profile.ExecutablePath
		b.lgr.Debug("Using R from job exe ", "path", rBin)
	} else {
		b.lgr.Debug("No R found.")
	}

	if b.profile.ExecutablePath == "python" || strings.HasSuffix(b.profile.ExecutablePath, "/python") {
		pythonBin = b.profile.ExecutablePath
		b.lgr.Debug("Using python from job exe ", "path", pythonBin)
	} else {
		b.lgr.Debug("No python found.")
	}

	var rEnvironment = rEnvironment{}
	if rBin != "" {

		rVersion, err := b.cmdRunner(rBin, "-e", "cat(paste(version[['major']], version[['minor']], sep='.'))", "--quiet", "--no-echo", "--vanilla")
		b.lgr.Debug("R version found ", "version", rVersion)
		if err != nil {
			slog.Error("Failed to get R version: ", "error", err)
			return err
		}
		rEnvironment.Version = rVersion

		rPackages, err := b.cmdRunner(rBin, "-e", "data.frame(version=installed.packages()[, 'Version'])", "--quiet", "--no-echo", "--vanilla")
		if err != nil {
			slog.Error("Failed to get R packages: ", "error", err)
			return err
		}

		// The output here is whitespace separated table that looks like the following - and we always skip the first line:
		//                 version
		// Rcpp            1.0.14
		// .... other dependencies
		// (the last line is always empty)
		var packages = []Package{}
		lines := strings.Split(rPackages, "\n")
		for _, line := range lines[1 : len(lines)-1] {
			parts := strings.Fields(line)
			if len(parts) != 2 {
				slog.Error("Failed to parse R package line: ", "line", line)
				return err
			}
			packages = append(packages, Package{Name: parts[0], Version: parts[1]})
		}
		rEnvironment.Packages = packages
	}

	var pythonEnvironment = pythonEnvironment{}
	if pythonBin != "" {
		pythonVersion, err := b.cmdRunner(pythonBin, "--version")
		b.lgr.Debug("Python version found ", "version", pythonVersion)
		if err != nil {
			slog.Info("Failed to get Python version: ", "error", err)
			return err
		}
		pythonEnvironment.Version = strings.Split(pythonVersion, " ")[0]

		pythonPackages, err := b.cmdRunner(pythonBin, "-m", "pip", "list", "--format", "json")
		if err != nil {
			slog.Error("Failed to get Python packages: ", "error", err)
			return err
		}

		var packages = []Package{}
		err = json.Unmarshal([]byte(pythonPackages), &packages)
		if err != nil {
			slog.Error("Failed to parse Python packages: ", "error", err, "packages", pythonPackages)
			return err
		}

		pythonEnvironment.Packages = packages
	}

	var environmentVariables = map[string]string{}
	for _, env := range os.Environ() {
		parts := strings.SplitN(env, "=", 2)
		if len(parts) == 2 && slices.Contains(relevantEnvironmentVariables, parts[0]) {
			environmentVariables[parts[0]] = parts[1]
		}
	}

	// retrieve locale
	locale, err := b.cmdRunner("locale")
	if err != nil {
		slog.Error("Failed to get locale: ", "error", err)
		return err
	}

	// retrieve system information
	var si sysinfo.SysInfo
	si.GetSysInfo()
	var kernel = si.Kernel
	var os_info = si.OS

	// assemble!
	var environment = environmentSummary{
		Python: pythonEnvironment,
		R:      rEnvironment,
		Env:    environmentVariables,
		Kernel: kernel,
		OS:     os_info,
		Locale: locale,
	}

	// Convert the environment summary to JSON
	jsonData, err := json.MarshalIndent(environment, "", "  ")
	if err != nil {
		slog.Error("Failed to marshal environment summary to JSON", "error", err)
		return err
	}

	// Write the JSON data to a file
	file, err := os.Create(b.sweepDir + "/environment_summary.json")
	if err != nil {
		b.lgr.Error("Failed to create JSON file", "error", err)
		return err
	}
	defer file.Close()

	_, err = file.Write(jsonData)
	if err != nil {
		b.lgr.Error("Failed to write JSON data to file", "error", err)
		return err
	}

	b.lgr.Debug("Environment summary written to file", "path", b.sweepDir+"/environment_summary.json", "environment", jsonData)

	return nil
}

func (b *auditor) SendAuditDetails() (err error) {
	return
}
