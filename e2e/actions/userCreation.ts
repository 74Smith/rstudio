import { execSync } from 'child_process';
import * as fs from 'fs';
import * as path from 'path';
import * as os from 'os';

  interface User {
    username: string;
    password: string;
    homedir: string;
    admin: boolean;
    accountName: string;
    groupName: string;
  }

  // File-based mutex to serialize user creation across Playwright workers
  const LOCK_FILE = path.join(os.tmpdir(), 'playwright-user-creation.lock');
  const LOCK_TIMEOUT_MS = 60000; // 60 seconds

  async function withLock<T>(fn: () => Promise<T>): Promise<T> {
    const startTime = Date.now();
    let lockFd: number | null = null;

    // Try to acquire the lock
    while (true) {
      try {
        lockFd = fs.openSync(LOCK_FILE, 'wx');
        break;
      } catch (error: any) {
        if (error.code === 'EEXIST') {
          // Lock file exists, check if it's stale
          try {
            const stats = fs.statSync(LOCK_FILE);
            const lockAge = Date.now() - stats.mtimeMs;
            if (lockAge > LOCK_TIMEOUT_MS) {
              // Stale lock, remove it
              try {
                fs.unlinkSync(LOCK_FILE);
              } catch {}
            }
          } catch {}

          // Wait and retry
          if (Date.now() - startTime > LOCK_TIMEOUT_MS) {
            throw new Error('Failed to acquire user creation lock: timeout');
          }
          await new Promise(resolve => setTimeout(resolve, 100));
        } else {
          throw error;
        }
      }
    }

    try {
      return await fn();
    } finally {
      // Release the lock
      if (lockFd !== null) {
        try {
          fs.closeSync(lockFd);
          fs.unlinkSync(LOCK_FILE);
        } catch {}
      }
    }
  }

  // Execute command either directly or inside Workbench container
  function execCommand(command: string): Buffer {
    const containerName = process.env.WORKBENCH_CONTAINER || 'workbench-jammy-arm64';
    const useContainer = process.env.USE_WORKBENCH_CONTAINER !== 'false';

    if (useContainer) {
      const escapedCommand = command.replace(/"/g, '\\"').replace(/\$/g, '\\$');
      return execSync(`docker exec ${containerName} bash -c "${escapedCommand}"`);
    }
    return execSync(command);
  }

  // Helper functions for string generation
  function generateRandomString(length: number, charset: string): string {
    let result = '';
    const charsetLength = charset.length;
    for (let i = 0; i < length; i++) {
      result += charset.charAt(Math.floor(Math.random() * charsetLength));
    }
    return result;
  }

  function generateUsername(length: number = 10): string {
    const charset = 'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789';
    return generateRandomString(length, charset);
  }

  function generatePassword(length: number = 20): string {
    const charset = 'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!@#$%^&*()';
    return generateRandomString(length, charset);
  }

  function generateGroupName(length: number = 10): string {
    const letters = 'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ';
    const alphanumeric = letters + '0123456789';
    return generateRandomString(1, letters) + generateRandomString(length - 1, alphanumeric);
  }

  // Get next available UID
  function getNextUid(): number {
    try {
      const result = execCommand("getent passwd | awk -F: '{print $3}' | sort -n | tail -1").toString().trim();
      const maxUid = parseInt(result);
      return maxUid + 1;
    } catch {
      return 2000; // Default starting UID if command fails
    }
  }

  // Get next available GID
  function getNextGid(): number {
    try {
      const result = execCommand("getent group | awk -F: '{print $3}' | sort -n | tail -1").toString().trim();
      const maxGid = parseInt(result);
      return maxGid + 1;
    } catch {
      return 2000; // Default starting GID if command fails
    }
  }

  // Wait for condition with timeout
  async function waitFor(checkFn: () => boolean, timeoutSeconds: number = 30): Promise<void> {
    const startTime = Date.now();
    while (!checkFn()) {
      if ((Date.now() - startTime) / 1000 > timeoutSeconds) {
        throw new Error(`Timeout waiting for condition after ${timeoutSeconds} seconds`);
      }
      await new Promise(resolve => setTimeout(resolve, 1000));
    }
  }

  // Main user creation function
  export async function createUser(
    username?: string,
    password?: string,
    admin: boolean = false
  ): Promise<User> {
    return withLock(async () => {
      const user: User = {
        username: username || `user_${generateUsername(10)}`,
        password: password || generatePassword(20),
        admin: admin,
        accountName: '',
        groupName: generateGroupName(10),
        homedir: '',
      };

      user.accountName = user.username;
      user.homedir = `/home/${user.accountName}`;

      const uid = getNextUid();
      const gid = getNextGid();

      try {
        console.log(`Creating user: ${user.accountName}`);

        // Add group
        execCommand(`sudo groupadd -g ${gid} ${user.groupName}`);
        console.log(`Created group: ${user.groupName} with GID ${gid}`);

        // Add user
        const useraddCmd = `sudo useradd --create-home --shell /bin/bash --home-dir ${user.homedir} -u ${uid} -g ${user.groupName} ${user.accountName}`;
        execCommand(useraddCmd);
        console.log(`Created user: ${user.accountName} with UID ${uid}`);

        // Set password
        execCommand(`echo '${user.accountName}:${user.password}' | sudo chpasswd`);
        console.log(`Set password for user: ${user.accountName}`);

        // Add user to workbench (for named user licenses)
        const userType = admin ? 1 : 0;
        try {
          execCommand(`sudo rstudio-server add-user ${user.accountName} ${userType}`);
          console.log(`Added user to rstudio-server as ${admin ? 'admin' : 'regular user'}`);
        } catch (error) {
          console.warn(`Warning: Failed to add user to rstudio-server: ${error}`);
          // Check logs if needed
          try {
            const logs = execCommand('sudo tail /var/log/rstudio/rstudio-server/rserver.log').toString();
            console.log(`rserver.log:\n${logs}`);
          } catch {}
        }

        // Wait for user to be recognized by getent
        await waitFor(() => {
          try {
            execCommand(`getent passwd | grep ${user.accountName}`);
            return true;
          } catch {
            return false;
          }
        }, 30);
        console.log(`User ${user.accountName} is now recognized by the system`);

        return user;
      } catch (error) {
        console.error(`Failed to create user: ${error}`);
        throw error;
      }
    });
  }

  // // Cleanup function to delete user
  // export async function deleteUser(user: User): Promise<void> {
  //   try {
  //     // Kill user processes
  //     try {
  //       execCommand(`sudo pkill -KILL -u ${user.accountName} || true`);
  //       // Wait for processes to end
  //       await waitFor(() => {
  //         try {
  //           const count = execCommand(`pgrep -c -u ${user.accountName}`).toString().trim();
  //           return count === '0';
  //         } catch {
  //           return true; // No processes found
  //         }
  //       }, 30);
  //     } catch {}

  //     // Lock user in rstudio-server
  //     try {
  //       execCommand(`sudo rstudio-server lock-user ${user.accountName}`);
  //     } catch {}

  //     // Delete user and group
  //     execCommand(`sudo userdel --force --remove ${user.accountName} || true`);
  //     execCommand(`sudo groupdel -f ${user.groupName} || true`);

  //     console.log(`Deleted user: ${user.accountName}`);
  //   } catch (error) {
  //     console.warn(`Warning during user cleanup: ${error}`);
  //   }
  // }
