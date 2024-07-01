import { IDatabricksInstancesResult } from 'client/Interface';
import { WorkbenchOAuthClient } from '../client/WorkbenchOAuthClient';
import { Credential } from './Credential';
import { DatabricksInstance } from '../launcher/LauncherModel';

const DEFAULT_DATABRICKS_INSTANCE = 'default-databricks-instance';

export class Databricks extends Credential<DatabricksInstance> {
  constructor() { super(DEFAULT_DATABRICKS_INSTANCE, 'url'); }

  getCredentialName(instanceUrl?: string) {
    const [ , instance ] = this.getCredential(instanceUrl);
    return instance?.display_name || instance?.name || instance?.url || 'Databricks';
  }

  /**
   * Populates available Databricks instances.
   */
  async fetchCredentials() {
    if (!this.csrfToken || this.csrfToken === '') {
      return [];
    }

    // Query the Workbench server for available Databricks instances.
    const response = await fetch(`${this.urlPrefix}databricks_instances`, {
      method: 'POST',
      headers: {
        'Content-Type': 'application/json; charset=utf-8',
        'X-RS-CSRF-Token': this.csrfToken
      },
      body: JSON.stringify({
        method: 'databricks_instances'
      })
    });

    if (response.status !== 200) {
      throw Error(`Could not fetch Databricks instances. Request failed with status ${response.statusText}`);
    }

    let result: IDatabricksInstancesResult;
    try {
      result = await response.json();
    } catch (err) {
      throw Error('There was an error parsing the response from the server');
    }

    if (result.error) {
      throw Error(`Could not fetch Databricks instances: ${result.error?.message}`);
    }

    if (!result.result || !result.instances) {
      // No Databricks instances configured.
      return [];
    }

    const serverUrl = window.location.href.split('/s/')[0];
    const instances: DatabricksInstance[] = [];
    for (const entry of result.instances) {
      const instance: DatabricksInstance = { ...entry, oauth_client: null };
      if (!instance.authenticated) {
        // Create an OAuth client for instances that we aren't already signed in
        // to.
        const scopes = entry.scopes ?? [ 'all-apis', 'offline_access' ];
        instance.oauth_client = new WorkbenchOAuthClient(
          entry.client_id ?? '',
          entry.auth_url,
          entry.url + '/oidc',
          scopes,
          serverUrl,
          this.csrfToken);
      }
      instances.push(instance);
    }

    return instances;
  }
}

export const testInstances = (): DatabricksInstance[] => ([
  {
    name: 'main',
    url: 'https://rstudio-partner-posit-default.cloud.databricks.com',
    authenticated: false,
    oauth_client: null
  },
  {
    name: 'aws',
    display_name: 'Example',
    url: 'https://my-databricks-instance.com',
    authenticated: false,
    oauth_client: null
  } 
]);
