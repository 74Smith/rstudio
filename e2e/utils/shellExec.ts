import { execSync } from 'child_process';

/**
 * Execute a shell command either directly or inside a Workbench container
 *
 * @param command - The shell command to execute
 * @returns Buffer containing the command output
 *
 * @example
 * // Check if directory exists
 * const result = execCommand('test -d /path/to/dir && echo "exists" || echo "not found"');
 * console.log(result.toString().trim());
 *
 * @example
 * // List files
 * const files = execCommand('ls -la /path/to/dir');
 * console.log(files.toString());
 */
export function execCommand(command: string): Buffer {
  const containerName = process.env.WORKBENCH_CONTAINER || 'workbench-jammy-arm64';
  const useContainer = process.env.USE_WORKBENCH_CONTAINER !== 'false';

  if (useContainer) {
    const escapedCommand = command.replace(/"/g, '\\"').replace(/\$/g, '\\$');
    return execSync(`docker exec ${containerName} bash -c "${escapedCommand}"`);
  }
  return execSync(command);
}
