The Admin UI allows administrators to configure Posit Workbench settings through a user interface instead of manually editing configuration files. 

# Adding new settings to the Admin UI

tl;dr: To add a new setting (called a field in the schema), add it into `schema/schema.json`. That's it. That's all you (probably) need to do.

More detail on the schema and the steps involved are below:

## 0. Schema Overview

The schema is broken up into categories, sections, subsections, and fields (a field being the actual setting itself). Each section can have multiple subsections, and each subsection can have multiple fields. The schema is defined in `schema/schema.json` and is used to generate the Admin UI interface.

If your field already has its category, section, and/or subsection defined (see [step 1](#1-identify-the-field-category) below), you can just append your field into the schema. If not, you'll need to add the appropriate structure into the schema along with your fields.

### Category

A category is a top-level ("top" meaning the level under `root` in the schema) grouping of settings. Categories include Distributed Workloads, Editors, Integrations, and Workbench.

Categories must have the following properties:
- **name**: The name of the category (e.g., "Distributed Workloads")
- **key**: A unique identifier for the category (e.g., "distributedWorkloads
- **description**: A helpful description of the category for the Admin
- **sections**: An array of sections that belong to this category

### Section

A section is a grouping of related fields within a category, like Authentication or API under the Workbench category. Sections can have subsections, which further organize fields, or fields which are the individual settings themselves, or both.

Sections must have the following properties:
- **name**: The name of the section (e.g., "Authentication")
- **key**: A unique identifier for the section (e.g., "authentication")
- **description**: A helpful description of the section for the Admin
- **sections**: An array of subsections that belong to this section.
- **fields**: An array of fields that belong to this section
- **source**: (optional) The configuration file this section maps to (e.g., `database.conf`) Take special care when adding this attribute. See [sources](#sources) below for more information.
- **docUrl** (optional): A link to documentation for more information
- **docUrlLabel** (optional): A label for the documentation link

### Subsection

A subsection is a further grouping of fields within a section. It allows for more granular organization of settings. Subsections contain fields.

Subsections must have the following properties:
- **name**: The name of the subsection (e.g., "Custom Proxy")
- **key**: A unique identifier for the subsection (e.g., "customProxy")
- **description**: A helpful description of the subsection for the Admin
- **fields**: An array of fields that belong to this subsection
- **multiValued**: (optional) If true, indicates that this subsection can have multiple instances (e.g., multiple resource profiles)
- **source**: (optional) The configuration file this subsection maps to (e.g., `database.conf`)
- **docUrl** (optional): A link to documentation for more information
- **docUrlLabel** (optional): A label for the documentation link

### Field

A field is an individual setting that can be configured by the Admin. Fields are defined within sections or subsections and have specific properties that determine their behavior in the UI.

Fields must have the following properties:
- **name**: The configuration key name (e.g., `allow-custom-resources`)  
- **type**: The data type (`string`, `boolean`, `float`, or `string-list`)  
- **description**: A clear explanation to the Admin of what the setting does
- **default**: The default value  
- **constraints** (optional): Validation rules such as minimum/maximum values, required fields, or regex patterns 
- **docUrl** (optional): A link to documentation for more information
- **docUrlLabel** (optional): A label for the documentation link

The following field types are available:

- **string**: Text values
- **boolean**: True/false values
- **float**: Numeric values (including Integers)
- **string-list**: Lists of strings (comma-separated)

## 1. Identify the field category

You can use this [Config Options Google Sheet](https://docs.google.com/spreadsheets/d/1x8BaACdpoZXExnE8txOG7y3IvoBYlZ4wwL7wxr-S8c0/edit?gid=976268696#gid=976268696) put together by the Admin UI team to determine the appropriate category, section, and subsection for your field. This hierarchy organizes fields in a logical structure that matches how fields are presented in the UI. If your field doesn't appear in the sheet, or the google sheet has become outdated or inconsistent then start a conversation with the rest of the dev team about which section your field should go in.

<details open>

<summary> Example Workbench Category Layout </summary>

```bash
Workbench
├── Administration
│   └── Filesystem
├── API
├── Authentication
│   ├── Custom Proxy
│   ├── Google
│   ├── OpenID
│   ├── PAM
│   └── SAML
├── Database
│   ├── Internal
│   └── Auditing
├── Licensing
├── Logging
│   ├── Auditing
│   └── Metrics
├── Networking
│   ├── Proxy
│   ├── SSL
│   └── User Provisioning
└── User Provisioning
```

Note that a field can live under either a section or a subsection. For example a field could live under `Workbench > Networking` or `Workbench > Networking > Proxy`, whichever is more appropriate.

</details>


## 2. Update the Schema Definition

Add your field definition to `schema/schema.json`. See the [Schema Overview](#0-schema-overview) section for definitions and structure. `schema.json` defines the structure of all configurable settings and how they'll be rendered in the UI. Refer to the Google Sheet and the docs for the info needed below. 

## 3. Add Constraints, as Needed

The Admin UI provides some basic setting validation to prevent simple configuration mistakes via Constraints. Constraints will alert admins if they put in an invalid value. 

The following constraints are available:

- **required**
- **pattern**
- **inList**
- **min/max**
- **fromSections**
- **fromUri**

Only certain constraints can be applied to a given field type:

|               | required | pattern | inList | min/max | fromSections | fromUri |
|---------------|:--------:|:-------:|:------:|:-------:|:------------:|:-------:|
| `string`      |    ✓     |    ✓    |   ✓    |         |              |         |
| `boolean`     |    ✓     |         |        |         |              |         |
| `float`       |    ✓     |         |        |    ✓    |              |         |
| `string-list` |    ✓     |    ✓    |        |         |       ✓      |    ✓    |

### Constraints Defined

- **required**: Specifies whether a value must be provided for this field. When `true`, the field cannot be left empty.
  ```json
  "constraints": { "required": true }
  ```

- **pattern**: Validates string values against a regular expression. Applicable to both `string` and `string-list` types (for the latter, each item in the list is validated).
  ```json
  "constraints": {
    "pattern": {
      "regexp": "^[a-z0-9]+$",
      "error": "Only lowercase letters and numbers allowed"
    }
  }
  ```

- **inList**: Restricts valid string values to a predefined set of options.
  ```json
  "constraints": { "inList": ["option1", "option2", "option3"] }
  ```

- **minimum/maximum and exclusiveMinimum/exclusiveMaximum**: Sets value boundaries for numeric (`float`) types. There are several variations:
  - `minimum`: Value must be ≥ minimum
  - `maximum`: Value must be ≤ maximum
  - `exclusiveMinimum`: Value must be > exclusiveMinimum
  - `exclusiveMaximum`: Value must be < exclusiveMaximum
  ```json
  "constraints": {
    "minimum": 0.0,
    "maximum": 100.0
  }
  ```

- **fromSections**: References another section in the schema to populate valid values. Commonly used with `string-list` fields to source values from elsewhere in the config.
  ```json
  "constraints": { "fromSections": "root.distributedWorkloads.kubernetes.resourceProfiles" }
  ```

- **fromUri**: (not actually implemented yet) Use the specified URI endpoint to perform extra validation. Maybe useful if you created an endpoint on Workbench to verify a configured Slurm cluster is reachable.

## 3. Multi-valued Sections

For fields that can have multiple instances (e.g., resource profiles), use the `multiValued` attribute and leave the `key` empty:

```json
{
  "name": "Resource Profiles",
  "key": "resourceProfiles",
  "sections": [
    {
      "name": "Resource Profile",
      "key": "",
      "multiValued": true,
      "fields": [
        // Fields for each resource profile
      ]
    }
  ]
}
```

## 4. Adding Documentation Links

Include helpful documentation links for complex fields:

```json
{
  "name": "My Feature",
  "key": "myFeature",
  "description": "Description of the feature",
  "docUrl": "https://docs.posit.co/path/to/docs",
  "docUrlLabel": "My Feature Documentation"
}
```

## 5. Add Configuration File Mapping

Check `values/store.go` and verify that the configuration file your field lives in is included as a source. If it is not already there, add it to map the configuration file to the appropriate store:

```go
func (f *DefaultStoreFactory) NewStore(source string) (Store, error) {
  switch source {
  // Existing cases
  case "my.new.config.file":
    return &IniStore{source: source, pathResolver: &DefaultPathResolver{}}, nil
  // Add new cases as needed
}
```

If you try to run the Admin UI and get the error:

```
ERROR Error processing request [error: Error loading config: unknown source: database.conf, method: GET, path: /api/dev/values]
```

then you forgot this step.

### Sources

The `source` attribute in the schema is used to map the section or subsection to a specific configuration file. It is important to ensure that the structure of the sections and fields under the section with a `source` attribute matches the structure of the configuration file it maps to. 

If the source file contains subsections, the schema should reflect those subsections in a 1:1 mapping. If the source file contains only settings, without any subsections, the schema should reflect that as well.

### Supported configuration file formats

The Admin UI currently supports the following configuration file formats:
- INI-formatted files

If you need to add support for a new format, you will need to implement a new `Store` type in `values/store.go` (ex `JsonStore`) and update the `NewStore` method to handle it.

## 6. Test Your Changes

After adding your fields, test them thoroughly by running the Admin UI and verifying that:

- The fields appear in the correct category/section
- Validation works correctly
- Changes are properly saved to the appropriate config files
- Default values are applied correctly

# Development

## Setup

```bash
npm install

cd web && npm install
```

## Development

```bash
npm run dev
```

This rebuilds the go binary, then starts the go binary and also starts the Vite dev server in the `web` directory

All development work should be done on port `3030` while the go server runs on `3031`. Any API requests should be written through the `/api/v1` route because Vite is configured to proxy those requests through to the go server on `3031`. This means you don't have to deal with CORS while developing, and switching to a built version should not introduce any further issues.

## Building

```bash
npm run build
```

Will build both the go binary and the web app for production. 
