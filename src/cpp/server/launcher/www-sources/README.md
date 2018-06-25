# Launcher UI

This directory contains the user interface for launching jobs and sessions using the Job Spawner. It's used in several different places:

- The server home page, when creating a new session
- Inside a session, when launching a new session
- Inside a session, when starting a new job

## Building

The spawner UI is written in [TypeScript](https://www.typescriptlang.org/). In order to avoid the requirement to set up Node and the TypeScript compiler on all dev and build machines to build this relatively small component, the compiled JavaScript sources are committed along with the TypeScript source.

After changing the TypeScript source, run the `compile-ui` script to produce the compiled JavaScript:

    $ ./compile-ui.sh


