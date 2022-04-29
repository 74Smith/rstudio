/*
 * constants.ts
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

// default process names
export const kShinyApp = 'Shiny Project';
export const kQuartoApp = 'Quarto Project';

// constants for processing processes
export const kCommandsToSkip: string[] = ['^$', 'rsession', 'code-server'];
export const kProcDir: string = '/proc/';
export const kArgsToSkip: string[] = [
  'jupyter-lab|ipykernel_launcher|jupyter-notebook',
  "cat\\('---vsc---'",
  'debugpy/adapter',
];

// port tokens for generating secure URLs
export const kDefaultPortToken = 'a433e59dc087';
