BEGIN TRANSACTION;
CREATE TABLE IF NOT EXISTS "licensed_users_metadata" (
	"uid"	text NOT NULL
);
CREATE TABLE IF NOT EXISTS "licensed_users" (
	"user_name"	text NOT NULL,
	"locked"	boolean NOT NULL,
	"last_sign_in"	text NOT NULL,
	"is_admin"	boolean NOT NULL DEFAULT 0,
	PRIMARY KEY("user_name")
);
CREATE TABLE IF NOT EXISTS "revoked_cookie" (
	"expiration"	text NOT NULL,
	"cookie_data"	text NOT NULL,
	PRIMARY KEY("cookie_data")
);
CREATE TABLE IF NOT EXISTS "schema_version" (
	"current_version"	text
);
INSERT INTO "licensed_users_metadata" ("uid") VALUES ('9974f27ca82549a1a5a664bc69154ee7');
INSERT INTO "licensed_users" ("user_name","locked","last_sign_in","is_admin") VALUES 
 ('testuser',0,'2021-12-01T19:59:27.224085Z',0),
 ('testuser3',0,'2021-12-01T19:59:41.986493Z',0),
 ('testuser2',0,'2021-12-01T20:00:00.650759Z',0);
INSERT INTO "revoked_cookie" ("expiration","cookie_data") VALUES
 ('2121-12-01T20:59:34Z','testuser|Wed%2C%2001%20Dec%202021%2020%3A59%3A34%20GMT|kClkUqJqupcI0KRAaQFB5g5ZrbHn0cRrjN5TiaX8hnE%3D'),
 ('2121-12-01T20:59:50Z','testuser3|Wed%2C%2001%20Dec%202021%2020%3A59%3A50%20GMT|lVf7pskvyVnyeutXpIo9h0kYyuKMIpssDm5QuxEPqeI%3D');
INSERT INTO "schema_version" ("current_version") VALUES ('20200707140052146588318_AddAdminColumnToNamedUsers');
CREATE INDEX IF NOT EXISTS "licensed_users_sign_in_index" ON "licensed_users" (
	"last_sign_in"
);
CREATE INDEX IF NOT EXISTS "revoked_cookie_expiration_index" ON "revoked_cookie" (
	"expiration"
);
COMMIT;
