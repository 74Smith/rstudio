# Admin UI C++ Code Generator

This Go tool automatically generates C++ configuration types from the Admin UI JSON schema. It creates type-safe structs, parsing logic, and validation code for Workbench configuration files.

## Overview

The generator reads the Admin UI schema (`src/go/admin_ui/schema/schema.json`) and produces:

- **ConfigTypes.gen.hpp** - C++ struct definitions with type-safe fields
- **ConfigTypes.gen.cpp** - JSON parsing and validation implementation

These generated files provide a strongly-typed interface between configuration files and C++ code, eliminating the need for manual parsing logic.

## Features

### Automatic Type Generation

The generator converts JSON schema types to C++ types:

| Schema Type | C++ Type |
|------------|----------|
| `string` | `std::string` |
| `boolean` | `bool` |
| `float` | `float` |
| `string-list` | `std::vector<std::string>` |
| `string` with `inList` constraint | Registered enum or `std::string` (fallback) |

### Enum Registry System

For fields with `inList` constraints, the generator supports **external enum registration** to avoid duplicate enum definitions and enable type reuse across the codebase.

#### When to Use Enum Registry

Register an enum when:
- An existing C++ enum type already defines the same values
- You want type safety and direct enum usage (no conversion needed)
- The enum is used across multiple parts of the codebase

#### Fallback Behavior

Fields with `inList` constraints that are **not** registered will automatically use `std::string` as their type. This provides flexibility - you only register enums when type safety is beneficial.

## Enum Registry Configuration

The enum registry is defined in `enum_registry.json`:

```json
{
  "enums": {
    "root.workbench.oauthIntegrations.customOauth.token-endpoint-auth-method": {
      "type": "rstudio::server::openid_auth::TokenEndpointAuthMethod",
      "header": "../openid_auth/OAuthUtils.hpp",
      "valueMapping": {
        "client-secret-post": "ClientSecretPost",
        "client-secret-basic": "ClientSecretBasic"
      }
    }
  }
}
```

### Registry Fields

- **Key** (e.g., `root.workbench.oauthIntegrations.customOauth.token-endpoint-auth-method`)
  - Dot-separated path from schema root to the field
  - Must match the exact path in the schema hierarchy
  - Starts with `root` (the top-level schema key)

- **`type`** - Fully qualified C++ enum type name
  - Example: `rstudio::server::openid_auth::TokenEndpointAuthMethod`
  - Used for field declarations and default values

- **`header`** - Relative path to the header file containing the enum
  - Path is relative to the generated file location
  - Example: `../openid_auth/OAuthUtils.hpp`

- **`valueMapping`** - Maps schema string values to enum value names
  - Keys: String values from the schema's `inList` constraint
  - Values: Corresponding C++ enum value names (without namespace)
  - **Must be complete** - all schema values must have a mapping

### Compile-Time Validation

The generator validates that `valueMapping` is complete. If any schema values are missing, the build **fails immediately** with a clear error:

```
ERROR: Incomplete enum registry for field 'root.workbench.oauthIntegrations.customOauth.token-endpoint-auth-method'
  Registered enum type: rstudio::server::openid_auth::TokenEndpointAuthMethod
  Missing mappings for values: [client-secret-basic]
  Please add these values to valueMapping in enum_registry.json
```

This ensures you can't accidentally deploy code with incomplete enum mappings that would cause runtime bugs.

## How to Register a New Enum

### 1. Find the field path

Run the generator and look for the field you want to register. You can temporarily add debug output or check the schema structure.

Example path: `root.workbench.oauthIntegrations.customOauth.token-endpoint-auth-method`

### 2. Identify the existing enum

Locate the C++ enum type you want to use (or create a new one if needed).
```cpp
// In OAuthUtils.hpp
namespace rstudio::server::openid_auth {
enum class TokenEndpointAuthMethod {
   ClientSecretBasic,
   ClientSecretPost
};
}
```

### 3. Add registry entry

Add an entry to `enum_registry.json`:

```json
{
  "enums": {
    "root.workbench.oauthIntegrations.customOauth.token-endpoint-auth-method": {
      "type": "rstudio::server::openid_auth::TokenEndpointAuthMethod",
      "header": "../openid_auth/OAuthUtils.hpp",
      "valueMapping": {
        "client-secret-post": "ClientSecretPost",
        "client-secret-basic": "ClientSecretBasic"
      }
    }
  }
}
```

### 4. Build and verify

```bash
cd /build
ninja admin-ui-cpp-gen
```

If the `valueMapping` is incomplete, the build will fail with a clear error message.

## Build Process

### Manual Generation

```bash
cd /workspace/rstudio-pro/src/go/admin_ui_cpp_gen
go build -o admin-ui-cpp-gen
./admin-ui-cpp-gen /path/to/output/directory
```

### CMake Integration

The generator is automatically run during CMake builds:

```bash
cd /build
ninja admin-ui-cpp-gen
```

## See Also

- **Schema Definition**: `src/go/admin_ui/schema/schema.json`
- **Generated Output**: `src/cpp/server/admin_ui/ConfigTypes.gen.{hpp,cpp}`
- **Usage Example**: `src/cpp/server/oauth_integrations/CustomOauth.cpp`
