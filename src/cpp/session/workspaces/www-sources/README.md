# Controller

This directory contains the controller for the RStudio Server Pro home page. The controller UI is written in [TypeScript](https://www.typescriptlang.org/). In order to avoid the requirement to set up Node and the TypeScript compiler on all dev and build machines, the compiled JavaScript sources are committed along with the TypeScript source.

## Configuring

To get set up for development, first install Node and Typescript as follows:

    sudo apt-get install nodejs
    npm install typescript

Next, install the type definitions by running, from this directory (`www-sources`):

    npm install --dev

You should now be able to open the code in any Typescript compatible editor and work comfortably.

## Building

After changing the TypeScript source, run the `compile-ui` script to produce the compiled JavaScript:

    $ ./compile-ui.sh


