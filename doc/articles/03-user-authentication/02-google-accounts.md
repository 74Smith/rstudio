## Google Accounts

RStudio Server can be configured to authenticate users via Google Accounts. This enables users to login with their existing Gmail or Google Apps credentials and to be automatically authenticated to RStudio Server whenever they are already logged into their Google account.

### Registering with Google

In order to use Google Accounts with RStudio Server you need to register your server with Google for OAuth authentication. You do this by creating a new "Project"" for your server in the **Google Developer Console**:

<https://console.developers.google.com/>

Once you've created a project you go to the *Credentials* area of *APIs and auth* and choose to **Create New Client ID**:

![Create Client Id](images/CreateClientID.png)

\newpage

You'll then be presented with a dialog used to create a new client ID:

![Create Client Id](images/CreateClientIDDialog.png)

You should select "Web Application" as the application type, and provide two URLs that correspond to the server you are deploying on (the example above uses https://www.example.com as the domain, you should substitute your domain and path to RStudio Server if it's not served from the root in place of it).

This will result in two values which you'll need to provide as part of the RStudio Server configuration. A `client-id` and `client-secret` (they'll be displayed in the Google Developer Console after your complete the dialog).

### Enabling Google Accounts

To enable authentication with Google Accounts you add the `auth-google-accounts` option to the RStudio Server configuration file:

*/etc/rstudio/rserver.conf*

```ini
auth-google-accounts=1
```

In addition, you need to add a configuration file (`/etc/rstudio/google-client-secret`) containing the client id and client secret that you received when registering your site with Google. For example, this configuration file might look like this:

*/etc/rstudio/google-client-secret*

```ini
client-id=lllllllllllll-xxxxxxxxxxxxxxxxxxxxxx.apps.googleusercontent.com
client-secret=BhCC6rK7Sj2ZtPH0ord7lO1w
```

Note that the above `client-id` and `client-secret` are dummy values. For your installation you should substitute the values that you obtained from Google when registering your site for OAuth authentication.

Once you enable authentication with Google Accounts that becomes the exclusive means of authentication (you can't concurrently use both PAM and Google Account authentication).

### Translating to Local Accounts

#### Creating Matching Accounts

Once a user is authenticated via Google Accounts it's necessary to map their Google Accounts identity to a local system account. The default and most straightforward way to do this is to create a local account with a username identical to their Google email address.

If you choose to create local accounts that match Google email addresses be sure to use only lowercase characters in the account name, since Google email addresses are transformed to lower-case prior to matching them to local account names.

One problem with creating local accounts that match Google email addresses is that they often contain characters that are invalid by default within Linux usernames (e.g. @ or .). On Debian/Ubuntu systems it's possible to force the system to create a user with these characters. Here's an example of creating a user with a username that contains typically invalid characters:

```bash
$ sudo adduser --force-badname <username>
```

Note that the `--force-badname` option is only available on Debian/Ubuntu systems and is not available on RedHat/CentOS systems.

If the users you are creating will only be accessing the server via RStudio, you may also want to disable their ability to login as a normal interactive user and to specify that they have no password. For example:

```bash
$ sudo adduser --force-badname --disabled-login --disabled-password <username>
```

#### Using an Account Mappings File

Alternatively, you map create local accounts that do not match Google email addresses and then specify a mapping of Google accounts to local accounts via the `/etc/rstudio/google-accounts` configuration file. For example:

*/etc/rstudio/google-accounts*

```ini
john.smith@gmail.com=jsmith
sally.jones@gmail.com=sjones
```

Note that changes to the `google-accounts` configuration file take effect immediately and do not require a server restart.

### Requiring Sign In

By default if users are already signed in to their Google Account they don't need to type their password again in order to authenticate with RStudio Server. If you'd like to force users to always provide a password when logging in you can use the `auth-google-accounts-force-login` option. For example:

*/etc/rstudio/rserver.conf*

```ini
auth-google-accounts=1
auth-google-accounts-force-login=1
```

Note that users will be forced to enter their full login credentials including password the first time they authenticate using a given browser however may be authenticated automatically for subsequent visits from the same browser.




