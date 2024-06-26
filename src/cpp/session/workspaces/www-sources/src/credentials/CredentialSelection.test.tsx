import React from 'react';
import '@testing-library/jest-dom';
import { render } from '@testing-library/react';
import { CredentialSelection } from './CredentialSelection';
import LauncherClient from '../launcher/LauncherClient';
import { testInstances } from './Databricks';
import { testRoles } from './Snowflake';

test('Credential selection smoke test', () => {
  render(<CredentialSelection/>);
});

test('Hidden when providers have no credentials', () => {
  const output = render(<CredentialSelection/>);

  expect(output.container).toBeEmptyDOMElement();
});

test('Visible when providers have credentials', () => {
  const launcherClient = new LauncherClient({});
  launcherClient.aws.credentials = [ 'role1', 'role2' ];

  const output = render(
    <CredentialSelection launcherClient={ launcherClient }/>
  );

  expect(output.container).not.toBeEmptyDOMElement();
});


describe('Credential selection button visibility', () => {
  test('Show AWS when AWS credentials are available', () => {
    const launcherClient = new LauncherClient({});
    launcherClient.aws.credentials = [ 'role1', 'role2' ];

    const output = render(
      <CredentialSelection launcherClient={ launcherClient }/>
    );

    const awsButton = output.container.querySelector('#aws-credential-selection');
    expect(awsButton).toBeVisible();
    expect(output.container.querySelector('.credential-selection')?.childElementCount).toBe(1);
  });
  test('Show Databricks when Databricks credentials are available', () => {
    const launcherClient = new LauncherClient({});
    launcherClient.databricks.credentials = testInstances();

    const output = render(
      <CredentialSelection launcherClient={ launcherClient }/>
    );

    const databricksButton = output.container.querySelector('#databricks-credential-selection');
    expect(databricksButton).toBeVisible();
    expect(output.container.querySelector('.credential-selection')?.childElementCount).toBe(1);
  });
  test('Show Snowflake when Snowflake credentials are available', () => {
    const launcherClient = new LauncherClient({});
    launcherClient.snowflake.credentials = testRoles();

    const output = render(
      <CredentialSelection launcherClient={ launcherClient }/>
    );

    const snowflakeButton = output.container.querySelector('#snowflake-credential-selection');
    expect(snowflakeButton).toBeVisible();
    expect(output.container.querySelector('.credential-selection')?.childElementCount).toBe(1);
  });

  test('All visible at once', () => {
    const launcherClient = new LauncherClient({});
    launcherClient.aws.credentials = [ 'role1', 'role2' ];
    launcherClient.databricks.credentials = testInstances();
    launcherClient.snowflake.credentials = testRoles();

    const output = render(
      <CredentialSelection launcherClient={ launcherClient }/>
    );

    expect(output.container.querySelector('.credential-selection')?.childElementCount).toBe(3);
  });
});


