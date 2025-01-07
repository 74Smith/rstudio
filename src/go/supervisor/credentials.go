package main

import (
	"context"
	"fmt"
	"log/slog"
	"net/url"
	"os"
	"strings"
	"time"

	"github.com/rstudio/rstudio-pro/src/go/rpc"
)

var ErrNoManagedCredentials = fmt.Errorf("no managed credentials available")

// Handles Workbench-managed credentials for AWS, Databricks, and Snowflake.
type CredentialManager struct {
	awsRoleARN           string
	awsRoleSessionName   string
	awsTokenFile         string
	databricksURL        *url.URL
	databricksConfigFile string
	snowflakeAccount     string
	snowflakeRole        string
	snowflakeHome        string
}

func NewCredentialManager(o *Options) (*CredentialManager, error) {
	var err error
	var dbURL *url.URL
	if o.DatabricksInstance != "" {
		dbURL, err = url.Parse(o.DatabricksInstance)
	}
	if err != nil {
		return nil, fmt.Errorf(
			"failed to parse Databricks workspace URL: %w", err)
	}
	if err := os.MkdirAll(o.RuntimeDir, 0755); err != nil {
		return nil, fmt.Errorf(
			"failed to create runtime directory %s: %w",
			o.RuntimeDir, err)
	}
	return &CredentialManager{
		awsRoleARN:           o.AWSRoleARN,
		awsRoleSessionName:   o.AWSRoleSessionName,
		awsTokenFile:         o.RuntimeDir + "/id_token",
		databricksURL:        dbURL,
		databricksConfigFile: o.RuntimeDir + "/databricks.cfg",
		snowflakeAccount:     o.SnowflakeAccount,
		snowflakeRole:        o.SnowflakeRole,
		snowflakeHome:        o.RuntimeDir,
	}, nil
}

// InjectVars modifies a given process configuration with appropriate
// environment variables for all managed credentials.
func (m *CredentialManager) InjectVars(cfg *ProcessConfig) {
	// For details on AWS_WEB_IDENTITY_TOKEN_FILE and related environment
	// variables, see
	// https://docs.aws.amazon.com/cli/latest/userguide/cli-configure-envvars.html
	if m.awsRoleARN != "" {
		cfg.Env["AWS_ROLE_ARN"] = m.awsRoleARN
		cfg.Env["AWS_WEB_IDENTITY_TOKEN_FILE"] = m.awsTokenFile
	}
	// This is optional and AWS will generate one automatically if not present.
	// Best practice is for it to identify the user.
	if m.awsRoleSessionName != "" {
		cfg.Env["AWS_ROLE_SESSION_NAME"] = m.awsRoleSessionName
	}
	if m.databricksURL != nil {
		cfg.Env["DATABRICKS_HOST"] = m.databricksURL.Host
		cfg.Env["DATABRICKS_CONFIG_FILE"] = m.databricksConfigFile
		cfg.Env["DATABRICKS_CONFIG_PROFILE"] = "workbench"
	}
	// For Snowflake, we only need to point at the configuration directory
	// for most tools to work, but some R packages also check the
	// SNOWFLAKE_ACCOUNT environment variable, too.
	if m.snowflakeAccount != "" {
		cfg.Env["SNOWFLAKE_ACCOUNT"] = m.snowflakeAccount
		cfg.Env["SNOWFLAKE_HOME"] = m.snowflakeHome
	}
}

// Start generates configuration files for all managed credentials and starts a
// goroutine to refresh them on a given interval.
func (m *CredentialManager) Start(ctx context.Context, lgr *slog.Logger, client *rpc.Client, interval time.Duration) error {
	if m.awsRoleARN == "" && m.databricksURL == nil && m.snowflakeAccount == "" {
		// No credentials to manage.
		return nil
	}
	// Note: Failure to write the initial credentials terminates this
	// method, but subsequent errors during refresh are logged instead.
	if err := m.generateFiles(ctx, client); err != nil {
		return err
	}
	if m.awsRoleARN != "" {
		lgr.Debug("Writing tokens for AWS credentials into " +
			m.awsTokenFile)
	}
	if m.databricksURL != nil {
		lgr.Debug("Writing Databricks configuration into " +
			m.databricksConfigFile)
	}
	if m.snowflakeAccount != "" {
		lgr.Debug("Writing Snowflake configuration files into " +
			m.snowflakeHome)
	}
	go func() {
		ticker := time.NewTicker(interval)
		defer ticker.Stop()
		for {
			select {
			case <-ctx.Done():
				return
			case <-ticker.C:
				err := m.generateFiles(ctx, client)
				if err != nil {
					lgr.Error(err.Error())
				} else {
					lgr.Debug("Refreshed credentials")
				}
			}
		}
	}()
	return nil
}

func (m *CredentialManager) generateFiles(ctx context.Context, client *rpc.Client) error {
	if err := m.generateAWSFiles(ctx, client); err != nil {
		return fmt.Errorf("failed to write AWS credentials: %w", err)
	}
	if err := m.generateDatabricksFiles(ctx, client); err != nil {
		return fmt.Errorf("failed to write Databricks credentials: %w",
			err)
	}
	if err := m.generateSnowflakeFiles(ctx, client); err != nil {
		return fmt.Errorf("failed to write Snowflake credentials: %w",
			err)
	}
	return nil
}

func (m *CredentialManager) generateAWSFiles(ctx context.Context, client *rpc.Client) error {
	if m.awsRoleARN == "" {
		return nil
	}
	token, err := client.IDToken(ctx)
	if err != nil {
		return err
	}
	if token == "" {
		return ErrNoManagedCredentials
	}
	return os.WriteFile(m.awsTokenFile, []byte(token), 0o600)
}

func (m *CredentialManager) generateDatabricksFiles(ctx context.Context, client *rpc.Client) error {
	if m.databricksURL == nil {
		return nil
	}
	issuer := m.databricksURL.String() + "/oidc"
	token, err := client.OAuthToken(ctx, issuer, "")
	if err != nil {
		return err
	}
	if token == nil {
		return ErrNoManagedCredentials
	}
	connections := fmt.Sprintf(`# This file was automatically generated by Posit Workbench. Do not edit.
[workbench]
host = %s
token = %s
`, m.databricksURL, token.AccessToken)
	return os.WriteFile(m.databricksConfigFile, []byte(connections), 0o600)
}

func (m *CredentialManager) generateSnowflakeFiles(ctx context.Context, client *rpc.Client) error {
	if m.snowflakeAccount == "" {
		return nil
	}
	issuer := fmt.Sprintf("https://%s.snowflakecomputing.com/oauth",
		m.snowflakeAccount)
	scope := expectedScopeForSnowflakeRole(m.snowflakeRole)
	token, err := client.OAuthToken(ctx, issuer, scope)
	if err != nil {
		return err
	}
	if token == nil {
		return ErrNoManagedCredentials
	}
	connections := fmt.Sprintf(`# This file was automatically generated by Posit Workbench. Do not edit.
[workbench]
account = "%s"
token = "%s"
authenticator = "oauth"
`, m.snowflakeAccount, token.AccessToken)
	err = os.WriteFile(m.snowflakeHome+"/connections.toml", []byte(connections),
		0o600)
	if err != nil {
		return err
	}
	const config = `# This file was automatically generated by Posit Workbench. Do not edit.
default_connection_name = "workbench"
`
	return os.WriteFile(m.snowflakeHome+"/config.toml", []byte(config), 0o600)
}

// This function constructs the expected scope for a role by stripping any
// enclosing double quotes from the given role identifier.
//
// Snowflake allows role identifiers to be enclosed in double quotes, but the
// quotes are not present in the token scope returned by the OAuth token
// endpoint. As this becomes the value stored by Workbench, when searching for a
// token we construct the expected scope as such (without any enclosing quotes).
func expectedScopeForSnowflakeRole(role string) string {
	if strings.HasPrefix(role, "\"") && strings.HasSuffix(role, "\"") {
		if len(role) < 2 {
			role = ""
		} else {
			role = role[1 : len(role)-1]
		}
	}
	return fmt.Sprintf("refresh_token session:role:%s", role)
}
