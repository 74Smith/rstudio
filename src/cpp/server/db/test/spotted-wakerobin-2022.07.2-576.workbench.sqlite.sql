PRAGMA foreign_keys=OFF;
BEGIN TRANSACTION;
CREATE TABLE schema_version(
   /* The date at which this schema version was created. */
   current_version text NOT NULL,

   /* The name of the release to which this version of the schema belongs. */
   release_name text NOT NULL
);
INSERT INTO schema_version VALUES('20220610180402900844286','Spotted Wakerobin');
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

   /* Auto incrementing ID for each user for internal FK relationships. */
   id integer PRIMARY KEY
);
INSERT INTO licensed_users VALUES('testuser3',0,'2023-02-24T17:30:25.092511Z',0,1003,1);
INSERT INTO licensed_users VALUES('testuser2',0,'2023-02-24T17:30:54.721527Z',0,1002,2);
INSERT INTO licensed_users VALUES('testuser',0,'2023-02-24T17:31:11.418310Z',0,1001,3);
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

   /* Time at which the session suspeneded */
   suspend_timestamp TEXT,

   PRIMARY KEY (session_id),
   
   /* User entries should not be deleted, but if they are, remove all of that user's sessions */
   FOREIGN KEY (user_id) REFERENCES licensed_users(id) ON DELETE CASCADE
);
INSERT INTO active_session_metadata VALUES('65b20b8e',1,'RStudio','1677259825896.000000','1677259828627.000000','4.2.2','','/usr/lib/R','none','~','running','~','','0','0','1','1677259828602.000000','0','2023-02-24T17:30:25','[]',NULL);
INSERT INTO active_session_metadata VALUES('e85db5d1',1,'RStudio','1677259845782.000000','1677259847804.000000','4.2.2','','/usr/lib/R','none','~','running','~','','0','0','1','1677259847789.000000','0','2023-02-24T17:30:45','[]',NULL);
INSERT INTO active_session_metadata VALUES('d6fbbe71',2,'RStudio','1677259854839.000000','1677259917149.000000','4.2.2','','/usr/lib/R','none','~','running','~','','0','0','1','1677259857127.000000','0','2023-02-24T17:30:54',replace('[\n    "Waiting for event: console_input",\n    "Incomplete command prompt entered"\n]','\n',char(10)),NULL);
INSERT INTO active_session_metadata VALUES('adc61d31',3,'RStudio','1677259871950.000000','1677259874121.000000','4.2.2','','/usr/lib/R','none','~','running','~','','0','0','1','1677259874100.000000','0','2023-02-24T17:31:23','[]','not-a-date-time');
CREATE TABLE licensed_users_metadata(
   /* Randomly generated unique ID associated with the current locked users */
   uid text NOT NULL
);
INSERT INTO licensed_users_metadata VALUES('15611e962ac74993a8931b73f5fb6a8a');
CREATE INDEX licensed_users_sign_in_index ON licensed_users(last_sign_in);
COMMIT;
