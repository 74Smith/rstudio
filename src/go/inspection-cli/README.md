# Workbench Inspection

This cli is used by the rstudio-server cli to handle various interpreter and inspection operations. This is run through the rstudio-server cli,

`sudo rstudio-server interpreters --help`

## Usage

```
sudo inspection-cli [command] [options]
```

### Global Options

| Option | Description | Default |
|--------|-------------|---------|
| `--verbose`, `-v` | Verbosity level (0-2): 0=errors only, 1=info, 2=debug | 0 |

### Commands

#### add

Add one or more interpreter environments from JSON input.

```
sudo inspection-cli add [json-string] [options]
```

| Option | Description |
|--------|-------------|
| `--file`, `-f` | Read interpreter JSON from file |
| `--stdin` | Read interpreter JSON from standard input |

#### list

List available interpreter environments with optional filtering.

```
sudo inspection-cli list [options]
```

| Option | Description |
|--------|-------------|
| `--cluster`, `-n` | Filter by cluster name |
| `--resource-id`, `-r` | Filter by resource ID (optional) |

#### delete

Delete interpreter environments by ID or cluster information.

```
sudo inspection-cli delete [options]
```

| Option | Description |
|--------|-------------|
| `--id` | Delete interpreter by ID |
| `--cluster`, `-n` | Delete interpreters by cluster name |
| `--resource-id`, `-r` | Delete interpreters by resource ID (optional) |

#### inspect

Inspect interpreter environments in the specified cluster and resource.

```
sudo inspection-cli inspect [options]
```

| Option | Description |
|--------|-------------|
| `--cluster`, `-n` | Inspect interpreter by cluster name |
| `--image`, `-i` | Inspect interpreters in this cluster using this image |
| `--queue`, `-q` | Inspect interpreters in this cluster using this queue |

## Architecture

### rpcsend

We wrap around rpcsend (similar to how other c++ based clis operate). These calls end up hitting rpc handlers which 
are being run by workbench.

### sudo

This cli requires sudo to run.