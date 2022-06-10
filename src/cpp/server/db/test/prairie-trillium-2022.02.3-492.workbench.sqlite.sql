BEGIN TRANSACTION;
CREATE TABLE IF NOT EXISTS "licensed_users_metadata" (
	"uid"	text NOT NULL
);
CREATE TABLE IF NOT EXISTS "active_session_metadata" (
	"session_id"	text NOT NULL,
	"user_id"	integer NOT NULL,
	"workbench"	text NOT NULL,
	"created"	text NOT NULL,
	"last_used"	text NOT NULL,
	"r_version"	text,
	"r_version_label"	text,
	"r_version_home"	text,
	"project"	text,
	"working_directory"	text,
	"activity_state"	text NOT NULL,
	"label"	text NOT NULL,
	"launch_parameters"	text NOT NULL,
	"save_prompt_required"	text NOT NULL DEFAULT 'not_required',
	FOREIGN KEY("user_id") REFERENCES "licensed_users"("id") ON DELETE CASCADE,
	PRIMARY KEY("session_id")
);
CREATE TABLE IF NOT EXISTS "licensed_users" (
	"user_name"	text NOT NULL,
	"locked"	boolean NOT NULL DEFAULT 0,
	"last_sign_in"	text NOT NULL,
	"is_admin"	boolean NOT NULL DEFAULT 0,
	"user_id"	integer NOT NULL DEFAULT -1,
	"id"	integer,
	PRIMARY KEY("id")
);
CREATE TABLE IF NOT EXISTS "revoked_cookie" (
	"expiration"	text NOT NULL,
	"cookie_data"	text NOT NULL,
	PRIMARY KEY("cookie_data")
);
CREATE TABLE IF NOT EXISTS "schema_version" (
	"current_version"	text NOT NULL,
	"release_name"	text NOT NULL
);
INSERT INTO "licensed_users_metadata" ("uid") VALUES ('c6842584ba0e4362b59ef18e2a354593');
INSERT INTO "licensed_users" ("user_name","locked","last_sign_in","is_admin","user_id","id") VALUES ('amcclain',0,'2022-06-07T15:13:23.976124Z',0,1000,1),
 ('testuser',0,'2022-06-07T20:30:30.652831Z',0,-1,2),
 ('testuser2',0,'2022-06-07T20:31:30.363453Z',0,-1,3),
 ('testuser3',0,'2022-06-07T20:31:39.371129Z',0,-1,4);
INSERT INTO "revoked_cookie" ("expiration","cookie_data") VALUES ('2022-06-07T21:30:30Z','testuser|Tue%2C%2007%20Jun%202022%2021%3A30%3A30%20GMT|ilUW0lK2bNTpfIp%2FfIvbOmh6vpuCrGdpaWRDy1uvpzM%3D'),
 ('2022-06-07T21:31:07Z','testuser|Tue%2C%2007%20Jun%202022%2021%3A31%3A07%20GMT|HXcoaHBnk8QbjWaK7r6M%2BX3L%2F5AxEoXLhgLjW0RX%2Fyg%3D'),
 ('2022-06-07T21:31:30Z','testuser2|Tue%2C%2007%20Jun%202022%2021%3A31%3A30%20GMT|sbN9xeyXhL%2B1HqVsab%2BzbMzROer44opqthrMfCMVW4A%3D');
INSERT INTO "schema_version" ("current_version","release_name") VALUES ('20210916132211194382021','Prairie Trillium');
CREATE INDEX IF NOT EXISTS "licensed_users_sign_in_index" ON "licensed_users" (
	"last_sign_in"
);
COMMIT;
