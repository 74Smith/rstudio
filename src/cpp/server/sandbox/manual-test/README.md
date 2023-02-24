# Testing rsandbox

This directory contains some (manual) tests to run against an `rsandbox` binary.
It requires an `rsandbox` binary built for the same platform as the Docker
image (currently Ubuntu 22.04 (Jammy Jellyfish)).

## Docker container

Build the test image. It is currently expecting a
`rsp-monitor-connect-amd64-2023-02.0.100.tar.gz` file in this same directory,
but the `BUNDLE` build argument can be used to indicate any other archive.

The monitor bundle can either come from a CI build or by using the build
scripts within the top-level `monitor` directory.

```bash
cp ../../../../../package/linux/build-Monitor-connect-jammy/rsp-monitor-connect-amd64-2023-02.0.100.tar.gz
docker build --build-arg BUNDLE=rsp-monitor-connect-amd64-2023-02.0.100.tar.gz -t test-rsandbox .
```

Run this image.

```bash
docker run -it --rm test-rsandbox bash
```

## Input files

A number of JSON inputs to `rsandbox` are contained in this directory.
In these tests, only the STDIN is used.

* `no-stdin.json`: Input file with empty STDIN.
* `no-eol.json`: Input file with one line of STDIN that lacks a trailing newline.
* `eol.json`: Input file with one line of STDIN that has a trailing newline.
* `multiline.json`: Input file having multiple lines of STDIN. Each line has a
  trailing newline.
* `env.json`: Input file defining a custom environment variable.

## Test files

* `program.py`: Python program that prints details about how it was executed.

## Users

* `root`: uid=0
* `alice`: uid=1000
* `bob`: uid=1001

## Tests

### Non-root (OK)

A non-root user can execute a target program in a Docker container.

```bash
docker run -i --init --rm \
    -u bob \
    test-rsandbox \
    /rsp-monitor/rsandbox \
    -U bob \
    --unprivileged \
    -- /data/program.py < eol.json
```

### Command-arguments (OK)

Arguments are provided to the target program.

```bash
docker run -i --init --rm \
    -u bob \
    test-rsandbox \
    /rsp-monitor/rsandbox \
    -U bob \
    --unprivileged \
    -- /data/program.py first second third < eol.json
```

This output shows that the command arguments are received.

```
argv=['/data/program.py', 'first', 'second', 'third']
```

### STDIN (no-stdin) (OK)

STDIN (no-stdin) is provided to the target program.

```bash
docker run -i --init --rm \
    -u bob \
    test-rsandbox \
    /rsp-monitor/rsandbox \
    -U bob \
    --unprivileged \
    -- /data/program.py < no-stdin.json
```

This output shows that empty STDIN is received.

```
stdin=''
```

### STDIN (no-eol) (OK)

STDIN (no-eol) is provided to the target program.

```bash
docker run -i --init --rm \
    -u bob \
    test-rsandbox \
    /rsp-monitor/rsandbox \
    -U bob \
    --unprivileged \
    -- /data/program.py < no-eol.json
```

This output shows that STDIN without a trailing EOL is received.

```
stdin='simple stdin without trailing eol'
```

### STDIN (eol) (OK)

STDIN (eol) is provided to the target program.

```bash
docker run -i --init --rm \
    -u bob \
    test-rsandbox \
    /rsp-monitor/rsandbox \
    -U bob \
    --unprivileged \
    -- /data/program.py < eol.json
```

This output shows that STDIN with a trailing EOL is received.

```
stdin='simple stdin with trailing eol\n'
```

### STDIN (multiline) (OK)

STDIN (multiline) is provided to the target program.

```bash
docker run -i --init --rm \
    -u bob \
    test-rsandbox \
    /rsp-monitor/rsandbox \
    -U bob \
    --unprivileged \
    -- /data/program.py < multiline.json
```

This output shows that multiple lines of STDIN are received.

```
stdin='first stdin line\nsecond stdin line\n'
```

### Environment (OK)

Custom environment variables are provided to the target program.

```bash
docker run -i --init --rm \
    -u bob \
    test-rsandbox \
    /rsp-monitor/rsandbox \
    -U bob \
    --unprivileged \
    -- /data/program.py < env.json
```

This output shows that the custom environment variable was received.

```
FRUIT=bananas
```

### Non-root requires `--unprivileged` (OK-ERR)

The `--unprivileged` command-line option is required when running as a
non-root user.

```bash
docker run -i --init --rm \
    -u bob \
    test-rsandbox \
    /rsp-monitor/rsandbox \
    -U bob \
    -- /data/program.py < eol.json
```

An error results.

```
2022-08-23T20:43:55.252161Z [rsandbox] ERROR system error 13 (Permission denied); OCCURRED AT int main(int, char* const*) src/cpp/server/sandbox/SandboxMain.cpp:135; LOGGED FROM: int main(int, char* const*) src/cpp/server/sandbox/SandboxMain.cpp:136
```

### Non-root requires `-U <username>` (OK-ERR)

The `-U <username>` command-line option is required even when running as a
non-root user (not user-switching).

```bash
docker run -i --init --rm \
    -u bob \
    test-rsandbox \
    /rsp-monitor/rsandbox \
    --unprivileged \
    -- /data/program.py < eol.json
```

An error results.

```
2022-08-23T20:36:35.340408Z [rsandbox] ERROR Required option username not specified; LOGGED FROM: bool rstudio::core::program_options::{anonymous}::validateOptionsProvided(const rstudio_boost::program_options::variables_map&, const rstudio_boost::program_options::options_description&, const string&) src/cpp/core/ProgramOptions.cpp:53
```

### Non-root sets environment using `-U <username>` (BUG?)

The `-U <username>` command-line option is used to define `USER`, `USERNAME`,
and `LOGNAME` even when that option is different than the name of the current,
unprivileged user. (BUG?)


```bash
docker run -i --init --rm \
    -u bob \
    test-rsandbox \
    /rsp-monitor/rsandbox \
    -U alice \
    --unprivileged \
    -- /data/program.py < eol.json
```

This output shows that "alice" is used by environment variables even though
the uid=1001, which corresponds to "bob".

```
ruid=1001, suid=1001
rgid=1001, sgid=1001
USER=alice
USERNAME=alice
LOGNAME=alice
...
```

### Non-root ignores `-M <mount>` (OK)

The `-M <mount>` command-line option is ignored when running as a non-root
user.

```bash
docker run -i --init --rm \
    -u bob \
    test-rsandbox \
    /rsp-monitor/rsandbox \
    -U bob \
    -M /data/source:/data/target \
    -M /data/empty:/data/source:ro \
    --unprivileged \
    -- /data/program.py < eol.json
```

This output shows that the `source` and `target` directories are not modified.

```
source=['source.txt']
target=['target.txt']
```

### Root can switch user (OK)

The root user can run a command as another user.

```bash
docker run -i --init --rm \
    test-rsandbox \
    /rsp-monitor/rsandbox \
    -U bob \
    --unprivileged \
    -- /data/program.py < eol.json
```

This output shows that we are running as `bob` with 1001.

```
ruid=1001, suid=1001
rgid=1001, sgid=1001
USER=bob
USERNAME=bob
LOGNAME=bob
```

### Root can switch to root (OK)

The root user can run a command as root.

```bash
docker run -i --init --rm \
    test-rsandbox \
    /rsp-monitor/rsandbox \
    -U root \
    --unprivileged \
    -- /data/program.py < eol.json
```

This output shows that we are running as `root` with 0.

```
ruid=0, suid=0
rgid=0, sgid=0
USER=root
USERNAME=root
LOGNAME=root
```

### Root can mount volumes with privileges (OK)

The root user can mount volumes in privileged containers.

```bash
docker run -i --init --rm --privileged \
    test-rsandbox \
    /rsp-monitor/rsandbox \
    -U bob \
    -M /data/source:/data/target \
    -M /data/empty:/data/source:ro \
    -- /data/program.py < eol.json
```

This output shows that the source and target have had their mounts modified.

```
source=[]
target=['source.txt']
```

### Root cannot mount volumes when no privileges (OK-ERR)

Mounts err in an unprivileged container.

```bash
docker run -i --init --rm \
    test-rsandbox \
    /rsp-monitor/rsandbox \
    -U bob \
    -M /data/source:/data/target \
    -M /data/empty:/data/source:ro \
    -- /data/program.py < eol.json
```

This output shows the `unshare(CLONE_NEWNS)` system call failing.

```
2022-08-23T20:52:07.162163Z [rsandbox] ERROR system error 1 (Operation not permitted); OCCURRED AT int main(int, char* const*) src/cpp/server/sandbox/SandboxMain.cpp:149; LOGGED FROM: int main(int, char* const*) src/cpp/server/sandbox/SandboxMain.cpp:150
```

### Root can switch user with `--unprivileged` (OK)

The `--unprivileged` flag avoids the mount error, but does not perform any mounts.

```bash
docker run -i --init --rm \
    test-rsandbox \
    /rsp-monitor/rsandbox \
    -U bob \
    -M /data/source:/data/target \
    -M /data/empty:/data/source:ro \
    --unprivileged \
    -- /data/program.py < eol.json
```

This output shows that the source and target directories are unmodified.

```
source=['source.txt']
target=['target.txt']
```

### Process limits are set (OK)

Process limits specified in the input JSON are successfully applied to the
running process.

```bash
docker run -i --init --rm \
    test-rsandbox \
    /rsp-monitor/rsandbox \
    -U bob \
    --unprivileged \
    -- /data/program.py < limits.json
```

This output shows that the memory rlimit has been set.

```
memlimit=(524288000, 524288000)
```

### User namespace (OK)

The root user can run a command as another user in a user namespace within a
container having the `CAP_SYS_ADMIN` capability.

```bash
docker run -i --init --rm --cap-add=CAP_SYS_ADMIN \
    test-rsandbox \
    /rsp-monitor/rsandbox \
    -U bob \
    --userns=true \
    -- /data/program.py < eol.json
```

This output shows that we are running as `bob` with 1001.

```
ruid=1001, suid=1001
rgid=1001, sgid=1001
USER=bob
USERNAME=bob
LOGNAME=bob
```

### User namespace with `--unprivileged` (OK)

The root user can run a command as another user in a user namespace within a
container having the `CAP_SYS_ADMIN` capability.

```bash
docker run -i --init --rm --cap-add=CAP_SYS_ADMIN \
    test-rsandbox \
    /rsp-monitor/rsandbox \
    -U bob \
    --unprivileged \
    --userns=true \
    -- /data/program.py < eol.json
```

This output shows that we are running as `bob` with 1001.

```
ruid=1001, suid=1001
rgid=1001, sgid=1001
USER=bob
USERNAME=bob
LOGNAME=bob
```

### User namespace without CAP_SYS_ADMIN (OK-ERR)

The root user can run a command as another user in a user namespace within a
container NOT having the `CAP_SYS_ADMIN` capability.

> Note: This may be a Docker restriction, not a general one
> (<https://github.com/moby/moby/issues/42441>).


```bash
docker run -i --init --rm \
    test-rsandbox \
    /rsp-monitor/rsandbox \
    -U bob \
    --unprivileged \
    --userns=true \
    -- /data/program.py < eol.json
```

This output shows the `unshare(CLONE_NEWUSER)` system call failing.

```
2023-02-24T18:07:25.955562Z [rsandbox] ERROR system error 1 (Operation not permitted); OCCURRED AT int main(int, char* const*) src/cpp/server/sandbox/SandboxMain.cpp:383; LOGGED FROM: int main(int, char* const*) src/cpp/server/sandbox/SandboxMain.cpp:384
```
