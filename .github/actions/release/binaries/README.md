# Release Binaries Configuration

Defines which binary files are built and deployed for each release branch.

## File Structure

```
binaries/
├── binaries_config.py          # Pydantic models defining configuration structure
├── binaries_config_tests.py    # Unit tests
├── data/
│   ├── platform_metadata.json  # Shared platform metadata (cross-release)
│   └── globemaster-allium.json # Per-branch configuration files
└── README.md
```

## Configuration File Format

Each branch has a JSON configuration file (e.g., `globemaster-allium.json`) that defines:

### Top-Level Fields

Most configuration values have sensible defaults and don't need to be specified:

- **`files`** (required): Array of binary files to deploy for this branch

**Optional fields with defaults:**
- **`s3_source_bucket`**: Source S3 bucket (default: "rstudio-ide-build")
- **`s3_server_release_bucket`**: Destination bucket for server releases (default: "rstudio-server")
- **`s3_desktop_release_bucket`**: Destination bucket for desktop releases (default: "rstudio-desktop")
- **`s3_debug_source_bucket`**: Source bucket for debug symbols (default: "rstudio-debug-symbols")
- **`s3_debug_dest_bucket`**: Destination bucket for debug symbols (default: "rstudio-dbginfo")
- **`cloudsmith_org`**: Cloudsmith organization name (default: "posit")
- **`platform_metadata`**: Additional platform metadata (merges with shared platform_metadata.json)

### Platform Metadata

Platform display information is defined in the shared `data/platform_metadata.json` file and automatically loaded for all branches. This ensures consistent platform names and metadata across releases.

**Shared file location:** `data/platform_metadata.json`

**Format:**
```json
{
  "rhel9": {
    "display_name": "Red Hat 9",
    "architecture": "64bit",
    "icon": "os_linux.png",
    "category": "desktop"
  }
}
```

**Fields:**
- `display_name`: Human-readable name shown on downloads page
- `architecture`: "64bit", "32bit", or "universal"
- `icon`: Icon filename (e.g., "os_linux.png", "os_mac.png", "os_win.png")
- `category`: "desktop" or "server"

Branch-specific config files can optionally override or add platform metadata by including a `platform_metadata` section, which will be merged with the shared metadata (branch-specific takes precedence).

### File Configuration

Each file entry defines a binary to deploy:

```json
{
  "product_type": "electron",
  "platform": "jammy",
  "arch": "amd64",
  "package_name": "rstudio",
  "filename_template": "rstudio-{version}-amd64.deb",
  "cloudsmith": {
    "targets": ["ubuntu/jammy", "ubuntu/noble"]
  },
  "rstudio_com": {
    "targets": ["jammy", "noble"]
  }
}
```

**Required Fields:**
- `product_type`: Product being built - enum values:
  - `"electron"` - Desktop IDE (family: desktop)
  - `"server"` - Server products (family: server)
  - `"selinux"` - SELinux packages (family: server)
  - `"session"` - Session components (family: session)
- `platform`: Build platform (e.g., "jammy", "rhel9", "macos", "windows")
- `arch`: Architecture (e.g., "amd64", "x86_64") or `null` for universal binaries
- `package_name`: Package name - determines license type:
  - OSS: `"rstudio"`, `"rstudio-server"`, `"rstudio-server-rhel"`
  - Pro: All others
- `filename_template`: Filename with `{version}` placeholder

**Optional Fields:**
- `destination_path_prefix`: Custom S3 path prefix (used for SELinux files)
- `cloudsmith`: Cloudsmith upload configuration
  - `targets`: Array of Cloudsmith distribution targets (format: `"family/version"`)
- `rstudio_com`: RStudio.com downloads page configuration
  - `targets`: Array of platform IDs from `platform_metadata`

### Derived Properties

The system automatically derives these properties from `product_type` and `package_name`:

- **License Type**: OSS or Pro (based on `package_name`)
- **Product Family**: Desktop, Server, or Session (derived from `product_type`)
- **Format**: Installer or Archive (based on file extension)
- **Download Category**: Category name for downloads (e.g., "oss_desktop_installer", "pro_selinux_installer")
- **Destination Bucket**: S3 bucket based on product type

## How It's Used

### Build Process
1. Build artifacts are uploaded to `s3_source_bucket`
2. Release automation reads the branch config file
3. Files are copied to release buckets and optionally uploaded to Cloudsmith
4. Platform metadata is used to update rstudio.com downloads pages

### Consumers
- **`publish_release_v2.py`**: Deploys binaries to S3 release buckets
- **`cloudsmith-upload.py`**: Uploads packages to Cloudsmith repositories
- **`update-platform-mappings.py`**: Updates rstudio.com downloads pages
- **`update-builds-yaml.py`**: Updates builds metadata for rstudio.com

## Adding a New Platform

1. **Build the platform**: Ensure builds produce artifacts in `s3_source_bucket`

2. **Add platform metadata** to `data/platform_metadata.json` (if showing on rstudio.com):
   ```json
   "debian13": {
     "display_name": "Debian 13",
     "architecture": "64bit",
     "icon": "os_linux.png",
     "category": "desktop"
   }
   ```

3. **Add file entry** to the branch config's `files` array:
   ```json
   {
     "product_type": "electron",
     "platform": "debian13",
     "arch": "amd64",
     "package_name": "rstudio",
     "filename_template": "rstudio-{version}-amd64.deb",
     "cloudsmith": {
       "targets": ["debian/trixie"]
     },
     "rstudio_com": {
       "targets": ["debian13"]
     }
   }
   ```

4. **Run tests**: `pytest binaries_config_tests.py`

5. **Verify**: Test the release workflow on a test branch

## Adding a New Product Type

If adding a completely new product type (not ELECTRON, SERVER, SELINUX, or SESSION):

1. **Update `binaries_config.py`**: Add new enum value to `ProductType`
2. **Update `family` property**: Add mapping to `ProductFamily`
3. **Update constants**: Add to `DESKTOP_PRODUCTS` or `SERVER_PRODUCTS`
4. **Add tests**: Update `binaries_config_tests.py`

## Validation

The Pydantic models in `binaries_config.py` validate:
- Required fields are present
- Enum values are valid
- File paths can be constructed
- Platform metadata exists for all rstudio_com targets

Run tests: `pytest binaries_config_tests.py -v`

## Notes

- Platform metadata is shared across all releases via `data/platform_metadata.json`
- S3 bucket names and Cloudsmith org have defaults in Python - no need to specify in branch configs
- Platform names in `rstudio_com.targets` must exist in `platform_metadata` (either shared or branch-specific)
- Cloudsmith targets use format `"family/version"` (e.g., `"ubuntu/jammy"`)
- RStudio.com targets use simple IDs (e.g., `"jammy"`)
- SELinux files should set `destination_path_prefix: "server"`
- Session files with `platform: "multi"` should map to `"linux_x86"` in rstudio_com
