package main

import (
	"bytes"
	"context"
	"encoding/base64"
	"encoding/json"
	"fmt"
	"io/fs"
	"log/slog"
	"os"
	"os/exec"
	"path/filepath"
	"slices"
	"strings"

	"github.com/rstudio/rstudio-pro/src/go/rpc"
	"github.com/zcalusic/sysinfo"
)

const maxFileSize = 1 * 1024 * 1024 // 1 MB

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

type EnvironmentSummary struct {
	Python PythonEnvironment     `json:"python_environment"`
	R      REnvironment          `json:"r_environment"`
	Env    []EnvironmentVariable `json:"env"`
	Kernel sysinfo.Kernel        `json:"kernel"`
	OS     sysinfo.OS            `json:"os"`
	Locale string                `json:"locale"`
}

type PythonEnvironment struct {
	Version  string    `json:"version"`
	Packages []Package `json:"packages"`
}

type REnvironment struct {
	Version  string    `json:"version"`
	LibPaths []string  `json:"lib_paths"`
	BlasLib string     `json:"blas_lib"`
	LapackLib string   `json:"lapack_lib"`
	Packages []Package `json:"packages"`
}

type Package struct {
	Name    string `json:"name"`
	Version string `json:"version"`
}

type EnvironmentVariable struct {
	Name  string `json:"name"`
	Value string `json:"value"`
}

type Auditor interface {
	SummarizeEnvironment() (*EnvironmentSummary, error)
	SendAuditDetails(auditedJobId string, environmentSummary *EnvironmentSummary, userAuditDetailsPath string) error
}

type auditor struct {
	sweepDir           string
	lgr                *slog.Logger
	profile            *LaunchProfile
	cmdRunner          func(string, ...string) (string, error)
	auditDetailsSender func(context.Context, rpc.AuditDetailsRequestBody) error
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

func NewAuditor(sweepDir string, lgr *slog.Logger, profile *LaunchProfile) (Auditor, error) {
	client, err := rpc.DefaultClient()
	if err != nil {
		return &auditor{}, err
	}

	return &auditor{
		sweepDir,
		lgr,
		profile,
		runCommand,
		client.SendAuditDetails,
	}, nil
}

func (b *auditor) SummarizeEnvironment() (*EnvironmentSummary, error) {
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

	var rEnvironment = REnvironment{}
	if rBin != "" {

		rVersion, err := b.cmdRunner(rBin, "-e", "cat(paste(version[['major']], version[['minor']], sep='.'))", "--quiet", "--no-echo", "--vanilla")
		b.lgr.Debug("R version found ", "version", rVersion)
		if err != nil {
			slog.Error("Failed to get R version: ", "error", err)
			return nil, err
		}
		rEnvironment.Version = rVersion

		rPackages, err := b.cmdRunner(rBin, "-e", "data.frame(version=installed.packages()[, 'Version'])", "--quiet", "--no-echo", "--vanilla")
		if err != nil {
			slog.Error("Failed to get R packages: ", "error", err)
			return nil, err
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
				return nil, err
			}
			packages = append(packages, Package{Name: parts[0], Version: parts[1]})
		}
		rEnvironment.Packages = packages

		rLibPaths, err := b.cmdRunner(rBin, "-e", "cat(.libPaths())", "--quiet", "--no-echo", "--vanilla")
		if err != nil {
			slog.Error("Failed to get R library paths: ", "error", err)
			return nil, err
		}
		rEnvironment.LibPaths = strings.Split(rLibPaths, " ")

		rBlasLib, err := b.cmdRunner(rBin, "-e", "cat(paste(sessionInfo()$BLAS, sessionInfo()$LAPACK, sep=' '))", "--quiet", "--no-echo", "--vanilla")
		if err != nil {
			slog.Error("Failed to get R BLAS and LAPACK libraries: ", "error", err)
			return nil, err
		}
		blasLibs := strings.Split(rBlasLib, " ")
		if len(blasLibs) == 2 {
			rEnvironment.BlasLib = blasLibs[0]
			rEnvironment.LapackLib = blasLibs[1]
		} else {
			slog.Error("Failed to parse R BLAS and LAPACK libraries: ", "libs", rBlasLib)
			return nil, fmt.Errorf("failed to parse R BLAS and LAPACK libraries")
		}
	}

	var pythonEnvironment = PythonEnvironment{}
	if pythonBin != "" {
		pythonVersion, err := b.cmdRunner(pythonBin, "--version")
		b.lgr.Debug("Python version found ", "version", pythonVersion)
		if err != nil {
			slog.Info("Failed to get Python version: ", "error", err)
			return nil, err
		}
		pythonEnvironment.Version = strings.Split(pythonVersion, " ")[0]

		pythonPackages, err := b.cmdRunner(pythonBin, "-m", "pip", "list", "--format", "json")
		if err != nil {
			slog.Error("Failed to get Python packages: ", "error", err)
			return nil, err
		}

		var packages = []Package{}
		err = json.Unmarshal([]byte(pythonPackages), &packages)
		if err != nil {
			slog.Error("Failed to parse Python packages: ", "error", err, "packages", pythonPackages)
			return nil, err
		}

		pythonEnvironment.Packages = packages
	}

	var environmentVariables = []EnvironmentVariable{}
	for _, env := range os.Environ() {
		parts := strings.SplitN(env, "=", 2)
		if len(parts) == 2 && slices.Contains(relevantEnvironmentVariables, parts[0]) {
			environmentVariables = append(environmentVariables, EnvironmentVariable{Name: parts[0], Value: parts[1]})
		}
	}

	// retrieve locale
	locale, err := b.cmdRunner("locale")
	if err != nil {
		slog.Error("Failed to get locale: ", "error", err)
		return nil, err
	}

	// retrieve system information
	var si sysinfo.SysInfo
	si.GetSysInfo()
	var kernel = si.Kernel
	var os_info = si.OS

	// assemble!
	var environment = EnvironmentSummary{
		Python: pythonEnvironment,
		R:      rEnvironment,
		Env:    environmentVariables,
		Kernel: kernel,
		OS:     os_info,
		Locale: locale,
	}

	return &environment, nil
}

func (b *auditor) SendAuditDetails(auditedJobId string, environmentSummary *EnvironmentSummary, userAuditDetailsPath string) (err error) {
	// create body for the audit details request
	userDefinedAuditDetails := []rpc.UserDefinedAuditDetails{}
	if userAuditDetailsPath != "" {
		totalSize := 0

		err := filepath.WalkDir(userAuditDetailsPath, func(path string, d fs.DirEntry, err error) error {
			if err != nil {
				b.lgr.Error("Failed to access path: ", "error", err, "path", path)
				return err
			}

			if d.IsDir() || d.Type()&os.ModeSymlink != 0 {
				// Skip directories and symlinks
				return nil
			}

			fileInfo, err := d.Info()
			if err != nil {
				b.lgr.Error("Failed to stat file: ", "error", err, "file", path)
				return err
			}

			totalSize += int(fileInfo.Size())
			if totalSize > maxFileSize {
				b.lgr.Error("User defined audit data exceeds 1 MB limit.", "file", path, "size", fileInfo.Size())
				return nil
			}

			fileData, err := os.ReadFile(path)
			if err != nil {
				b.lgr.Error("Failed to read file: ", "error", err, "file", path)
				return err
			}

			encodedData := base64.StdEncoding.EncodeToString(fileData)

			// Get the relative path from the root directory to the file
			relativePath, err := filepath.Rel(userAuditDetailsPath, path)
			if err != nil {
				b.lgr.Error("Failed to get relative path: ", "error", err, "file", path)
				return err
			}

			userDefinedAuditDetails = append(userDefinedAuditDetails, rpc.UserDefinedAuditDetails{
				FileName:     relativePath,
				FileContents: encodedData,
			})

			return nil
		})

		if err != nil {
			return err
		}
	}

	auditDetailsRequestBody := rpc.AuditDetailsRequestBody{
		AuditedJobId:            auditedJobId,
		EnvironmentSummary:      environmentSummary,
		UserDefinedAuditDetails: userDefinedAuditDetails,
	}

	err = b.auditDetailsSender(context.Background(), auditDetailsRequestBody)
	if err != nil {
		b.lgr.Error("Failed to send audit details: ", "error", err)
	}

	return err
}
