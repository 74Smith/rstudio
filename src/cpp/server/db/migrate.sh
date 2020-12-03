#!/usr/bin/env bash
# This script will migrate schema and data from a SQLite3 database to PostgreSQL.
# Some column types are not handled (e.g blobs).
CONFIGFILE=/etc/rstudio/database.conf
echo "Starting RStudio database migration from SQLite to PostgreSQL"

LITECMD=$(command -v sqlite3)
if [[ -z $LITECMD ]]; then
    echo "RStudio database migration requires the command 'sqlite3' to export its database, please install this command and try again"
    exit 1
fi
PSQLCMD=$(command -v psql)
if [[ -z $PSQLCMD ]]; then
    echo "RStudio database migration requires the command 'psql' to import its database, please install this command and try again"
    exit 1
fi

echo "Using settings from $CONFIGFILE"

LOGFILE=migrate.log
echo "" > $LOGFILE # clean log

DB_PROVIDER=$(grep -v -e "^#.*" $CONFIGFILE | awk -F "=" '/provider/ {print $2}' | tr -d ' ')
if [[ $DB_PROVIDER != "postgresql" ]]; then
    echo "RStudio database migration is only supported to PostgreSQL"
    exit 1
fi

SQLITE_DB_PATH=$(grep -v -e "^#.*" $CONFIGFILE | awk -F "=" '/directory/ {print $2}' | tr -d ' ')
if [[ -z $SQLITE_DB_PATH ]]; then
    SQLITE_DB_PATH="/var/run/rstudio-server"
fi
SQLITE_DB_PATH="${SQLITE_DB_PATH}/rstudio.sqlite"

PG_DB_NAME=$(grep -v -e "^#.*" $CONFIGFILE | awk -F "=" '/database/ {print $2}' | tr -d ' ')
if [[ -z $PG_DB_NAME ]]; then
    PG_DB_NAME="rstudio"
fi

PG_USER_NAME=$(grep -v -e "^#.*" $CONFIGFILE | awk -F "=" '/user/ {print $2}' | tr -d ' ')
if [[ -z $PG_USER_NAME ]]; then
    PG_USER_NAME="postgres"
fi

PG_USER_PASS=$(grep -v -e "^#.*" $CONFIGFILE | awk -F "=" '/password/ {print $2}' | tr -d ' ')
if [[ ! -z $PG_USER_PASS ]]; then
    export PGPASSWORD="$PG_USER_PASS"
fi

PG_HOST=$(grep -v -e "^#.*" $CONFIGFILE | awk -F "=" '/host/ {print $2}' | tr -d ' ')
if [[ -z $PG_HOST ]]; then
    PG_HOST="localhost"
fi

PG_PORT=$(grep -v -e "^#.*" $CONFIGFILE | awk -F "=" '/port/ {print $2}' | tr -d ' ')
if [[ -z $PG_PORT ]]; then
    PG_PORT="5432"
fi

# Do not migrate if PostgreSQL version < 9.5
PGVER=$(psql -A -t $PG_DB_NAME $PG_USER_NAME -h $PG_HOST -p $PG_PORT -c "SHOW server_version;" | cut -d' ' -f 1)
if [[ $? -ne 0 ]]; then
    echo "Failed to obtain PostgreSQL version, stopping"
    exit 1
fi
UNSUPPORTED=$(awk -v a="$PGVER" -v b="9.5" 'BEGIN { printf "%s", a<b }' </dev/null)
if [[ $UNSUPPORTED -eq 1 ]]; then
    echo "Unsupported PostgreSQL version $PGVER. Minimum supported version is 9.5, stopping"
    exit 1
fi

SQLITE_DUMP_FILE=/tmp/sqlite_data.sql

echo "Dumping SQLite database from $SQLITE_DB_PATH"
TABLES=$(sqlite3 -list $SQLITE_DB_PATH -cmd "SELECT name FROM sqlite_master WHERE type ='table'" ".exit")
if [[ $? -ne 0 ]]; then
    echo "Failed to list database tables, stopping"
    exit 1
fi

sqlite3 $SQLITE_DB_PATH .dump > $SQLITE_DUMP_FILE
if [[ $? -ne 0 ]]; then
    echo "Failed to dump the database, stopping"
    exit 1
fi

# PRAGMAs are specific to SQLite3.
sed -i '/PRAGMA/d' $SQLITE_DUMP_FILE
# Convert column types.
sed -i 's/boolean/smallint/ig' $SQLITE_DUMP_FILE # postgres has booleans but the default is FALSE not zero.

# check if there are users in the database and if so ask for confirmation
function confirm {
    USERCOUNT=$(psql -t -A $PG_DB_NAME $PG_USER_NAME -h $PG_HOST -p $PG_PORT -c "SELECT COUNT(*) FROM licensed_users;")
    if [[ $? -eq 0 && $USERCOUNT != "0" ]]; then
        read -p "Your database already has user data. This will drop the database '$PG_DB_NAME'. Are you sure? " -n 1 -r
        echo    # (optional) move to a new line
        if [[ $REPLY =~ ^[Yy]$ ]]
        then
            echo "Proceeding..."
        else
            echo "Aborting migration"
            exit 0
            rm $SQLITE_DUMP_FILE
        fi
    fi
}

echo "Using PostreSQL database '$PG_DB_NAME' with user '$PG_USER_NAME' at $PG_HOST:$PG_PORT"
# Keep an existing database unless requested to drop it and create a new one
if [[ ! -z $NEWDB ]]; then
    confirm
    echo "Dropping the '$PG_DB_NAME' database"
    dropdb --if-exists -U $PG_USER_NAME -h $PG_HOST -p $PG_PORT $PG_DB_NAME 2>&1 >> $LOGFILE
    if [[ $? -ne 0 ]]; then
        echo "Failed to drop the database, stopping"
        rm $SQLITE_DUMP_FILE
        exit 1
    fi
    echo "Creating the '$PG_DB_NAME' database"
    createdb -U $PG_USER_NAME -h $PG_HOST -p $PG_PORT $PG_DB_NAME 2>&1 >> $LOGFILE
    if [[ $? -ne 0 ]]; then
        echo "Failed to create the database, stopping"
        rm $SQLITE_DUMP_FILE
        exit 1
    fi
else
    confirm
    echo "Dropping all RStudio tables from the '$PG_DB_NAME' database"
    echo "$TABLES" |
    while read table_name; do
        psql $PG_DB_NAME $PG_USER_NAME -h $PG_HOST -p $PG_PORT -c "DROP TABLE $table_name;" 2>&1 >> $LOGFILE
        if [[ $? -ne 0 ]]; then
            echo "Failed to drop the table '$table_name', stopping"
            rm $SQLITE_DUMP_FILE
            exit 1
        fi
    done
fi

echo "Importing RStudio tables into the '$PG_DB_NAME' database"
psql $PG_DB_NAME $PG_USER_NAME -h $PG_HOST -p $PG_PORT < $SQLITE_DUMP_FILE 2>&1 >> $LOGFILE
if [[ $? -ne 0 ]]; then
    echo "Failed to load database from '$(realpath $SQLITE_DUMP_FILE)', stopping"
    echo "DUMP FILE:" >> $LOGFILE
    echo "----------" >> $LOGFILE
    cat $SQLITE_DUMP_FILE >> $LOGFILE
    rm $SQLITE_DUMP_FILE
    exit 1
fi
rm $SQLITE_DUMP_FILE

echo "Adjust RStudio tables type for the '$PG_DB_NAME' database"
# Use Postgres booleans - first generate the SQL for:
# - Dropping the default 0 from columns
DROP_DEFAULT_SQL=$(psql -A -t $PG_DB_NAME $PG_USER_NAME -h $PG_HOST -p $PG_PORT -c "select 'ALTER TABLE '||table_name||' ALTER COLUMN '||column_name||' DROP DEFAULT;' from information_schema.columns where data_type='smallint' and table_schema='public' and column_default='0';")
# - Then alter the type (columns with or without defaults)
ALTER_TYPE_SQL=$(psql -A -t $PG_DB_NAME $PG_USER_NAME -h $PG_HOST -p $PG_PORT -c "select 'ALTER TABLE '||table_name||' ALTER COLUMN '||column_name||' TYPE boolean USING CASE WHEN '||column_name||'=0 THEN FALSE ELSE TRUE END;' from information_schema.columns where data_type='smallint' and table_schema='public';")
# - Then set back the default to false
ADD_DEFAULT_SQL=$(psql -A -t $PG_DB_NAME $PG_USER_NAME -h $PG_HOST -p $PG_PORT -c "select 'ALTER TABLE '||table_name||' ALTER COLUMN '||column_name||' SET DEFAULT FALSE;' from information_schema.columns where data_type='smallint' and table_schema='public' and column_default='0';")

# Now execute the SQL in the proper order
psql $PG_DB_NAME $PG_USER_NAME -h $PG_HOST -p $PG_PORT -c "$DROP_DEFAULT_SQL" 2>&1 >> $LOGFILE
if [[ $? -ne 0 ]]; then
    echo "Failed to adjust table types (#1), stopping"
    exit 1
fi

psql $PG_DB_NAME $PG_USER_NAME -h $PG_HOST -p $PG_PORT -c "$ALTER_TYPE_SQL" 2>&1 >> $LOGFILE
if [[ $? -ne 0 ]]; then
    echo "Failed to adjust table types (#2), stopping"
    exit 1
fi

psql $PG_DB_NAME $PG_USER_NAME -h $PG_HOST -p $PG_PORT -c "$ADD_DEFAULT_SQL" 2>&1 >> $LOGFILE
if [[ $? -ne 0 ]]; then
    echo "Failed to adjust table types (#3), stopping"
    exit 1
fi

VERIFIED=1
echo "Verifying data..."
echo "$TABLES" |
while read table_name; do
    LITECOUNT=$(sqlite3 -list $SQLITE_DB_PATH -cmd "SELECT COUNT(*) FROM $table_name;" ".exit")
    if [[ $? -ne 0 ]]; then
        echo "Failed to query table '$table_name' in SQLite, stopping"
        exit 1
    fi
    PSQLCOUNT=$(psql -A -t $PG_DB_NAME $PG_USER_NAME -h $PG_HOST -p $PG_PORT -c "SELECT COUNT(*) FROM $table_name;")
    if [[ $? -ne 0 ]]; then
        echo "Failed to query table '$table_name' in PostgreSQL, stopping"
        exit 1
    fi

    if [[ "$LITECOUNT" != "$PSQLCOUNT" ]]; then
        VERIFIED=0
        echo "There are missing rows at the '$table_name': SQLite=$LITECOUNT vs. PostgreSQL=$PSQLCOUNT"
    fi
done
if [[ $VERIFIED -ne 0 ]]; then
    echo "RStudio database migration completed, further details on $(realpath $LOGFILE)"
else
    echo "RStudio database verification failed, further details on $(realpath $LOGFILE). Do not attempt to use this database!"
fi
