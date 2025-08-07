import { IDatabricksInstancesResult } from 'client/Interface';
import { WorkbenchOAuthClient } from '../client/WorkbenchOAuthClient';
import { Credential } from './Credential';
import { DatabricksInstance } from '../launcher/LauncherModel';
import { handle401 } from '../client/Navigation';

const DEFAULT_DATABRICKS_INSTANCE = 'default-databricks-instance';

export class Databricks extends Credential<DatabricksInstance> {
  constructor() { 
    super(DEFAULT_DATABRICKS_INSTANCE, 'url'); 
    this.providerName = 'Databricks';
  }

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

    handle401(response);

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

    // The legacy homepage has been moved to the /n/ prefix, but we also support /s/ just in case.
    const split = window.location.href.includes('/n/') ? '/n/' : '/s/';
    const serverUrl = window.location.href.split(split)[0];

    const instances: DatabricksInstance[] = [];
    for (const entry of result.instances) {
      const instance: DatabricksInstance = { ...entry, oauth_client: null };
      instance.oauth_client = new WorkbenchOAuthClient(
        entry.client_id ?? '',
        entry.auth_url,
        entry.url + '/oidc',
        entry.scopes ?? [ 'all-apis', 'offline_access' ],
        serverUrl,
        this.csrfToken);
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
