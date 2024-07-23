PRAGMA foreign_keys=OFF;
BEGIN TRANSACTION;
CREATE TABLE schema_version(
   /* The date at which this schema version was created. */
   current_version text NOT NULL,

   /* The name of the release to which this version of the schema belongs. */
   release_name text NOT NULL
);
INSERT INTO schema_version VALUES('20240311031137763108053','Chocolate Cosmos');
CREATE TABLE revoked_cookie(
   /* The expiration date string at which this cookie expires. Derivative of the CookieData,
      used for sorting purposes
   */
   expiration text NOT NULL,
   
   /* The actual cookie data */
   cookie_data text NOT NULL,

   /* Primary key is the actual cookie data itself (no duplicate cookies can be issued) */
   PRIMARY KEY (cookie_data)
);
CREATE TABLE login_state(
   /* A generated state key */
   state_key TEXT NOT NULL,

   /* The URI */
   uri TEXT NOT NULL,

   /* Whether to stay signed in */
   stay_signed_in BOOLEAN NOT NULL,

   /* Time after which the state key should be considered invalid */
   expiration TEXT NOT NULL,

   PRIMARY KEY (state_key)
);
CREATE TABLE licensed_users(

   /* The username associated with the user */
   user_name text NOT NULL,

   /* Always false column, to keep the order the same as in Workbench */
   locked boolean NOT NULL DEFAULT 0,

   /* The date time when the user last signed in */
   last_sign_in text NOT NULL,

   /* Always false column, to keep the order the same as in Workbench */
   is_admin boolean NOT NULL DEFAULT 0,

   /* The Posix/Operating-System-Level ID of the user */
   user_id integer NOT NULL DEFAULT -1,

   /* One or more AWS roles for the user, if any */
   aws_role_arn text,

   /* An AWS role session name for the user, if any */
   aws_role_session_name text,

   /* A security token for the user */
   id_token text,

   /* An optional refresh token, for offline access */
   refresh_token text,

   /* The time after which the security token expires */
   token_expiry text,

   /* Auto incrementing ID for each user for internal FK relationships. */
   id integer PRIMARY KEY,

   /* Creation time for the user */
   created TEXT,

   /* The last time this user record was modified */
   last_modified TEXT,

   /* A version field to support the SCIM spec */
   version TEXT,

   /* The email for the user */
   email TEXT,

   /* The display name for the user */
   display_name TEXT,

   /* The POSIX-compatible name for the user */
   posix_name TEXT,

   /* The /etc/shadow entry for the user */
   shadow TEXT,

   /* The home directory for the user */
   homedir TEXT,

   /* The active status of the user */
   active BOOLEAN NOT NULL DEFAULT 1
);
CREATE TABLE active_session_metadata(

   /* The ID of the session which this row describes */
   session_id text NOT NULL,

   /* The ID of the row in licensed_users which corresponds to the user that owns this session */
   user_id integer NOT NULL,

   /* The type of workbench for this session */
   workbench text NOT NULL,

   /* The time at which this session was first created */
   created text NOT NULL,

   /* The time at which this session was last used */
   last_used text NOT NULL,

   /* The version of R in use, if this session's workbench type is R */
   r_version text,

   /* The label of the version of R in use, if this session's workbench type is R */
   r_version_label text,

   /* The R home of the version of R in use, if this session's workbench type is R */
   r_version_home text,

   /* The open project, if any */
   project text,

   /* The working directory of the session */
   working_directory text,

   /* The state of the session (running, executing, suspended) */
   activity_state text NOT NULL,

   /* The display label for this session */
   label text NOT NULL,

   /* The parameters with which this session was launched */
   launch_parameters text NOT NULL,

   /* Whether or not a save prompt is required */
   save_prompt_required text NOT NULL DEFAULT 'not_required',

   /* Boolean representing whether the session is currently executing R code */
   executing TEXT,

   /* Boolean representing whether the session is currently running */
   running TEXT,

   /* The last session state updated */
   last_state_updated TEXT,

   /* Initial */
   initial TEXT,

   /* Time the session was last resumed */
   last_resumed TEXT,

   /* Things which are blocking the suspension of the session, if any */
   blocking_suspend TEXT,

   /* Time at which the session suspended */
   suspend_timestamp TEXT,

   PRIMARY KEY (session_id),
   
   /* User entries should not be deleted, but if they are, remove all of that user's sessions */
   FOREIGN KEY (user_id) REFERENCES licensed_users(id) ON DELETE CASCADE
);
CREATE TABLE licensed_users_metadata(
   /* Randomly generated unique ID associated with the current locked users */
   uid text NOT NULL
);
CREATE TABLE oauth2_state(
   /* A unique state parameter */
   state TEXT NOT NULL,

   /* The authorization code */
   code TEXT NOT NULL,

   /* Creation time */
   created TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,

   PRIMARY KEY (state)
);
CREATE TABLE user_service_tokens(
   /* The hashed token key */
   key TEXT NOT NULL,

   /* The name of the token */
   name TEXT NOT NULL,

   /* The time at which the token was created */
   created TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,

   /* The time at which the token expires */
   expires TEXT NOT NULL,

   /* The last time the token was used */
   last_used TEXT NOT NULL,

   /* DEPRECATED */
   scope integer NOT NULL DEFAULT 0,

   /* The access level of the token */
   access_level integer NOT NULL DEFAULT 0,

   /* The permission of the token */
   permission integer NOT NULL DEFAULT 0,

   PRIMARY KEY (key)
);
CREATE TABLE oauth2_tokens(
   /* The user this token belongs to */
   user_name TEXT NOT NULL,

   /* The token issuer, which is a URL */
   issuer TEXT NOT NULL,

   /* The OAuth2 access token */
   access_token TEXT NOT NULL,

   /* The OAuth2 scope for this access token */
   token_scope TEXT NOT NULL,

   /* The time after which the access token expires */
   token_expiry TEXT NOT NULL,

   /* An optional refresh token, for offline access */
   refresh_token TEXT,

   UNIQUE (user_name, issuer, token_scope)
);
CREATE TABLE oauth2_clients(
   /* The token issuer, which is a URL */
   issuer TEXT NOT NULL,

   /* The token endpoint for the issuer, which is also a URL */
   token_url TEXT NOT NULL,

   /* The OAuth2 access token */
   client_id TEXT NOT NULL,

   /* The OAuth2 scope for this access token */
   client_secret TEXT NOT NULL,

   UNIQUE (issuer)
);
CREATE TRIGGER login_state_expire
    AFTER INSERT ON login_state
BEGIN
    DELETE FROM login_state WHERE datetime(expiration) <= datetime('now'); END;
CREATE TRIGGER insert_licensed_users_timestamps
   AFTER INSERT ON licensed_users
BEGIN
   UPDATE licensed_users
   SET
      last_modified = strftime('%Y-%m-%dT%H:%M:%fZ'),
      created = strftime('%Y-%m-%dT%H:%M:%fZ'),
      version = lower(hex(randomblob(8)))
   WHERE ROWID = new.ROWID; END;
CREATE TRIGGER update_licensed_users_version
   AFTER UPDATE OF
      user_name, locked, is_admin, user_id, email, display_name, posix_name, shadow, homedir
   ON licensed_users
BEGIN
   UPDATE licensed_users
   SET
      last_modified = strftime('%Y-%m-%dT%H:%M:%fZ'),
      version = lower(hex(randomblob(8)))
   WHERE ROWID = new.ROWID; END;
CREATE INDEX licensed_users_sign_in_index ON licensed_users(last_sign_in);
CREATE TRIGGER oauth2_state_expire
    BEFORE INSERT ON oauth2_state
BEGIN
    DELETE FROM oauth2_state WHERE datetime(created) <= datetime('now', '-1 hours'); END;
COMMIT;
