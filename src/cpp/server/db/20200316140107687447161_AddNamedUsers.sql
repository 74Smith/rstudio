/* Stores users that are licensed to use RStudio Server */
CREATE TABLE LicensedUsers(
   /* The username associated with the user */
   UserName text NOT NULL,

   /* Whether or not the user is locked (disabled from signing in) */
   Locked boolean NOT NULL,

   /* The date time when the user last signed in */
   LastSignIn text NOT NULL,

   PRIMARY KEY (UserName)
);

/* Index for quick sorting by sign in time */
CREATE INDEX LicensedUsersSignInIndex ON LicensedUsers(LastSignIn);

/* Stores metadata associated with the current licensed users */
CREATE TABLE LicensedUsersMetaData(
   /* Randomly generated unique ID associated with the current locked users */
   Uid text NOT NULL
);

