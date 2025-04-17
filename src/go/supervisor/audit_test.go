package main

import (
	"context"
	"encoding/json"
	"log/slog"
	"os"
	"path/filepath"
	"sync"
	"testing"

	"github.com/rstudio/rstudio-pro/src/go/rpc"
	"github.com/stretchr/testify/assert"
)

// mockCmdRunner is a mock function for the command runner
func mockCmdRunner(command string, args ...string) (string, error) {
	// Mock different command outputs based on the command and args
	if command == "R" {
		if args[1] == "cat(paste(version[['major']], version[['minor']], sep='.'))" {
			return "4.2.1", nil
		} else if args[1] == "data.frame(version=installed.packages()[, 'Version'])" {
			return "                 version\nRcpp            1.0.14\ndplyr           1.1.0\n", nil
		} else if args[1] == "cat(.libPaths())" {
            return "/usr/local/lib/R/site-library\n/usr/lib/R/library\n", nil
        } else if args[1] == "sessionInfo()$BLAS" {
            return "/usr/lib/libblas.so.3", nil
        } else if args[1] == "sessionInfo()$LAPACK" {
            return "/usr/lib/liblapack.so.3", nil
        }
	} else if command == "python" {
		if args[0] == "--version" {
			return "Python 3.9.5", nil
		} else if args[1] == "pip" {
			return `[{"name": "numpy", "version": "1.21.0"}, {"name": "pandas", "version": "1.3.0"}]`, nil
		}
	} else if command == "locale" {
		return "LANG=en_US.UTF-8\nLC_ALL=en_US.UTF-8", nil
	}
	return "", nil
}

// Implement any required methods from the client interface
type MockAuditDetailsSender struct {
    mu        sync.Mutex
    callCount int
    lastBody  rpc.AuditDetailsRequestBody
}

func (m *MockAuditDetailsSender) SendAuditDetails(ctx context.Context, body rpc.AuditDetailsRequestBody) error {
    m.mu.Lock()
    defer m.mu.Unlock()
    m.callCount++
    m.lastBody = body
    return nil
}


func TestAuditorSummarizeEnvironment(t *testing.T) {
    // Create a temporary directory for the test
    tmpDir, err := os.MkdirTemp("", "audit_test")
    assert.NoError(t, err)
    defer os.RemoveAll(tmpDir)

    // Create a test logger
    logger := slog.New(slog.NewTextHandler(os.Stdout, nil))

    // Create mock audit details sender
    mockSender := &MockAuditDetailsSender{}

    // Create test profile for R
    rProfile := &LaunchProfile{
        ExecutablePath: "R",
    }

    // Create the auditor with mock function and R profile
    rAuditor := &auditor{
        sweepDir: tmpDir,
        lgr:      logger,
        profile:  rProfile,
        cmdRunner: mockCmdRunner,
        auditDetailsSender: mockSender.SendAuditDetails,
    }

    // Call the function to test for R
    rSummary, err := rAuditor.SummarizeEnvironment()
    assert.NoError(t, err)

    // Verify the content of R environment summary
    assert.Equal(t, "4.2.1", rSummary.R.Version)
    assert.Len(t, rSummary.R.Packages, 2)
    assert.Equal(t, "Rcpp", rSummary.R.Packages[0].Name)
    assert.Equal(t, "1.0.14", rSummary.R.Packages[0].Version)
    assert.Equal(t, "dplyr", rSummary.R.Packages[1].Name)
    assert.Equal(t, "1.1.0", rSummary.R.Packages[1].Version)

    // Optionally save R summary to file for inspection
    rSummaryPath := filepath.Join(tmpDir, "r_environment_summary.json")
    rData, err := json.Marshal(rSummary)
    assert.NoError(t, err)
    err = os.WriteFile(rSummaryPath, rData, 0644)
    assert.NoError(t, err)

    // Create test profile for Python
    pythonProfile := &LaunchProfile{
        ExecutablePath: "python",
    }

    // Create the auditor with mock function and Python profile
    pythonAuditor := &auditor{
        sweepDir: tmpDir,
        lgr:      logger,
        profile:  pythonProfile,
        cmdRunner: mockCmdRunner,
        auditDetailsSender: mockSender.SendAuditDetails,
    }

    // Call the function to test for Python
    pythonSummary, err := pythonAuditor.SummarizeEnvironment()
    assert.NoError(t, err)

    // Verify the content of Python environment summary
    assert.Equal(t, "Python", pythonSummary.Python.Version)
    assert.Len(t, pythonSummary.Python.Packages, 2)
    assert.Equal(t, "numpy", pythonSummary.Python.Packages[0].Name)
    assert.Equal(t, "1.21.0", pythonSummary.Python.Packages[0].Version)
    assert.Equal(t, "pandas", pythonSummary.Python.Packages[1].Name)
    assert.Equal(t, "1.3.0", pythonSummary.Python.Packages[1].Version)
}

func TestSendAuditDetails(t *testing.T) {
    // Create a temporary directory for the test
    tmpDir, err := os.MkdirTemp("", "audit_test")
    assert.NoError(t, err)
    defer os.RemoveAll(tmpDir)

    // Create a test logger
    logger := slog.New(slog.NewTextHandler(os.Stdout, nil))

    // Create mock audit details sender
    mockSender := &MockAuditDetailsSender{}

    // Create test profile
    profile := &LaunchProfile{
        ExecutablePath: "R",
    }

    // Create the auditor
    aud := &auditor{
        sweepDir: tmpDir,
        lgr:      logger,
        profile:  profile,
        cmdRunner: mockCmdRunner,
        auditDetailsSender: mockSender.SendAuditDetails,
    }

    // Test SendAuditDetails with environment info
    summary := &EnvironmentSummary{
        R: REnvironment{
            Version: "4.2.1",
            Packages: []Package{
                {Name: "test-pkg", Version: "1.0.0"},
            },
        },
    }

    // Call SendAuditDetails
	jobId := "job-id-123"
    err = aud.SendAuditDetails(jobId, summary, "")
    assert.NoError(t, err)
    assert.Equal(t, 1, mockSender.callCount)
    
	assert.Equal(t, summary, mockSender.lastBody.EnvironmentSummary)
	assert.Equal(t, jobId, mockSender.lastBody.AuditedJobId)
    
}
