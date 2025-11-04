-- Tracks the migration status of user-specific data
ALTER TABLE licensed_users
ADD COLUMN migration_version TEXT DEFAULT NULL;

-- Stores metadata about projects
-- Unused in Apple Blossom, will be used in Globemaster Allium
CREATE TABLE project_metadata (
    project_id TEXT NOT NULL,
    owner_id INTEGER NOT NULL,
    name TEXT NOT NULL,
    canonical_path TEXT NOT NULL,
    display_path TEXT, -- only used for the project owner
    project_paths TEXT, -- JSON-formatted array
    display_name TEXT,
    editors TEXT, -- JSON-formatted
    last_r_version TEXT,
    last_python_version TEXT,
    launch_parameters TEXT, -- JSON-formatted
    created TEXT DEFAULT CURRENT_TIMESTAMP,

    PRIMARY KEY (project_id),
    FOREIGN KEY (owner_id) REFERENCES licensed_users(id) ON DELETE CASCADE
);

-- Connects users to shared/recent projects and tracks visibility state
-- Only used to track closed status in Apple Blossom, will be wiped and rebuilt in Globemaster Allium
CREATE TABLE user_projects (
    user_id INTEGER NOT NULL,
    original_project_id TEXT NOT NULL,
    project_id TEXT NOT NULL, -- for the project owner, this will always match original_project_id
    share_time TEXT, -- null for project owner
    last_session_id TEXT,
    last_used TEXT, -- timestamp
    last_editor TEXT,
    is_closed BOOLEAN DEFAULT '0',

    PRIMARY KEY (user_id, original_project_id),
    UNIQUE (user_id, project_id),
    FOREIGN KEY (user_id) REFERENCES licensed_users(id) ON DELETE CASCADE,
    FOREIGN KEY (original_project_id) REFERENCES project_metadata(project_id) ON DELETE CASCADE
);

UPDATE schema_version SET current_version = '20251031175531180842924', release_name = 'Apple Blossom';
