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
	"current_version"	text NOT NULL,
	"release_name"	text NOT NULL
);
INSERT INTO "licensed_users_metadata" ("uid") VALUES ('260c115d304e4382b7b749c1e349990c');
INSERT INTO "licensed_users" ("user_name","locked","last_sign_in","is_admin") VALUES ('testuser',0,'2021-12-07T19:44:14.746970Z',0),
 ('testuser3',0,'2021-12-07T19:44:40.091903Z',0),
 ('testuser2',0,'2021-12-07T19:45:03.036382Z',0);
INSERT INTO "revoked_cookie" ("expiration","cookie_data") VALUES ('2021-12-07T20:44:28Z','testuser|Tue%2C%2007%20Dec%202021%2020%3A44%3A28%20GMT|EwwGCcQWzphwksa1RcfYLvUBYmVs7x83pvZUsT%2Bzxyg%3D'),
 ('2021-12-07T20:44:53Z','testuser3|Tue%2C%2007%20Dec%202021%2020%3A44%3A53%20GMT|90Tfuy2URxv01U51jAhcevEs6MARrawGM4dEfwpsbJU%3D');
INSERT INTO "schema_version" ("current_version","release_name") VALUES ('20210712182145921760944','Ghost Orchid');
CREATE INDEX IF NOT EXISTS "licensed_users_sign_in_index" ON "licensed_users" (
	"last_sign_in"
);
CREATE INDEX IF NOT EXISTS "revoked_cookie_expiration_index" ON "revoked_cookie" (
	"expiration"
);
COMMIT;
