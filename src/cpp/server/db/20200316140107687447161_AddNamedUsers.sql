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

/* Stores metadata associated with the current licensed users */
CREATE TABLE LicensedUsersMetaData(
   /* Sequence which is incremented every time the licensed user data changes */
   Sequence bigint NOT NULL,
   
   /* Randomly generated unique ID associated with the current license data */
   Uid text NOT NULL
);

