/* Stores users that are licensed to use RStudio Server */
CREATE TABLE licensed_users(
   /* The username associated with the user */
   user_name text NOT NULL,

   /* Whether or not the user is locked (disabled from signing in) */
   locked boolean NOT NULL,

   /* The date time when the user last signed in */
   last_sign_in text NOT NULL,

   PRIMARY KEY (user_name)
);

/* Index for quick sorting by sign in time */
CREATE INDEX licensed_users_sign_in_index ON licensed_users(last_sign_in);

/* Stores metadata associated with the current licensed users */
CREATE TABLE licensed_users_metadata(
   /* Randomly generated unique ID associated with the current locked users */
   uid text NOT NULL
);

