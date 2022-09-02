/*
 * artificial_auth.ts
 *
 * Copyright (C) 2022 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

import { exec } from 'child_process';
import { promises as fsp } from 'fs';
import { resolve } from 'path';
import vm from 'vm';
import http from 'http';
import { URLSearchParams } from 'url';

type EvalResult = {
  stdout: string | Buffer,
  stderr: string | Buffer
}

const TEMP_USER_FILE = 'temp_users';

// we do need to use an any here, in order to properly shim over the original
// exec functionality
// eslint-disable-next-line @typescript-eslint/no-explicit-any
const execp = (...args: [ string, any? ]): Promise<EvalResult> => {
  return new Promise(resolve => {
    const [ command, options = {} ] = args;
    exec(command, options, (err, stdout, stderr) => {
      err;
      resolve({ stdout, stderr }); 
    });
  });
};

const getCsrfToken = (): Promise<string> => {
  return new Promise((resolve, reject) => {
    const req = http.request('http://localhost:8787/auth-sign-in');
  
    req.on('error', () => {
      reject(Error('Unable to reach the rserver')); 
    });

    req.once('response', res => {
      const cookies = res.headers['set-cookie'];
      if (!cookies) {
        reject(Error('Cookies not found'));
        return;
      }
      let csrf = '';
      for (const cookie of cookies) {
        if (cookie.toLowerCase().startsWith('rs-csrf-token=')) {
          csrf = cookie.toLowerCase().split(';')[0].split('=')[1];
        }
      }
      if (!csrf) {
        reject(Error('Could not get CSRF token'));
        return;
      }

      resolve(csrf);
    });

    req.end();
  });
};

const encrypt = async (text: string): Promise<string> => {
  // load the encrypt.min.js script from the server 
  const encryptionCode = await fsp.readFile(resolve('../../../../gwt/tools/rsa.js'), 'utf8');
  const script = new vm.Script(encryptionCode);
  const context = vm.createContext({ navigator: { appName: '' } });

  // context now has functions(classes) that let us call the exact same
  // encryption function (in the same context)
  script.runInContext(context);

  const callEncryptionScript = new vm.Script(
    `
    function encrypt (value, exponent, modulo) {
      const rsa = new RSAKey();
      rsa.setPublic(modulo, exponent);
      return hex2b64(rsa.encrypt(value));
    }
    `
  );

  callEncryptionScript.runInContext(context);
  // now context has a function called "encrypt" in it that can 
  // be used later

  try {
    const keyValues = await new Promise<string>((resolve, reject) => {
      const req = http.request('http://localhost:8787/auth-public-key');
      req.on('error', () => {
        reject(Error('Could not retrieve the public key info from server'));
      });
      req.once('response', res => {
        let bufferedData = '';
        res.on('data', chunk => {
          bufferedData += chunk.toString('utf8');
        });
        res.on('end', () => {
          resolve(bufferedData);
        });
      });
      
      // ALWAYS remember to put this here or the request is never sent out
      req.end();
    });
    const [ exp, mod ] = keyValues.split(':', 2);
    return context.encrypt(text, exp, mod);
  } catch (err) {
    throw(err);  
  }
};

export type SignInData = {
  userId: { unparsed: string, name: string, ts: string, uid: string } // [ name: string, ts: string, uid: string ]
  userListId: { unparsed: string, hex: string, ts: string, uid: string } // [ hex: string, ts: string, uid: string ]
  csrf: string
  url?: string
}

const signIn = (encryptedCreds: string, csrf: string): Promise<SignInData> => {
  return new Promise((resolve, reject) => {
    const params = { 
      persist: '0',
      'rs-csrf-token': csrf,
      appUri: '',
      clientPath: '/auth-sign-in',
      v: encryptedCreds
    };

    const req = http.request(
      'http://localhost:8787/auth-do-sign-in',
      {
        method: 'POST'
      }
    );

    req.setHeader('Cookie', `rs-csrf-token=${csrf}`);
    req.setHeader('Content-Type', 'application/x-www-form-urlencoded');
    
    req.on('error', () => {
      reject(Error('Unable to perform the sign in request'));
    });

    req.once('response', res => {
      // this should be a redirect, but we don't need to follow it
      // because we only care about the fact that we've auth'd the
      // CSRF token and retrieved the cookie data
      const cookies = res.headers['set-cookie'];
      if (!cookies) {
        reject(Error('Cookies not found'));
        return;
      }
      let userIdRaw = '';
      let userId: string[] = [];
      let userListIdRaw = '';
      let userListId: string[] = [];
      for (const cookie of cookies) {
        const [ name, value ] = cookie.split(';')[0].split('=');
        switch(name.toLowerCase()) {
        case 'user-id':
          userIdRaw = value;
          userId = value.split('|').map(decodeURIComponent);
          break;
        case 'user-list-id':
          userListIdRaw = value;
          userListId = value.split('|').map(decodeURIComponent);
          break;
        }
      }
      if (userId.length !== 3) {
        reject(Error('Could not get userId data'));
        return;
      }
      if (userListId.length !== 3) {
        reject(Error('Could not get userListId data'));
        return;
      }
      resolve({ 
        csrf,
        userId: {
          unparsed: userIdRaw,
          name: userId[0],
          ts: userId[1],
          uid: userId[2]
        },
        userListId: {
          unparsed: userListIdRaw,
          hex : userListId[0],
          ts: userListId[1],
          uid: userListId[2]
        }
      });
    });

    req.write(new URLSearchParams(params).toString());
    req.end();
  });

};

const getWorkspaceUrl = (signInData: SignInData): Promise<string> => {
  // assuming there is a valid CSRF token, this page should re-direct to
  // the location of the workspace. We can get that from the "Location"
  // header on the response of the redirect (302);
  return new Promise((resolve, reject) => {
    const req = http.request('http://localhost:8787/');
    req.on('error', () => {
      reject(Error('Error connecting to server'));
    });

    const cookie = [
      `rs-csrf-token=${signInData.csrf}`,
      `user-id=${signInData.userId.unparsed}`,
      `user-list-id=${signInData.userListId.unparsed}`,
      'persist-auth=0'
    ].join('; ');
    req.setHeader('Cookie', cookie);
    req.setHeader('Referer', 'http://localhost:8787/auth-sign-in');

    req.once('response', res => {
      const location = res.headers['location'];
      const statusCode = res.statusCode || 0;
      if (statusCode < 300 || statusCode >= 400) {
        reject(Error('No redirect was attempted'));
        return;
      }
      if (!location) {
        reject(Error('No location header in response'));
        return;
      }

      resolve(location);

    });

    req.end();
  });
  
};

const teardown = async (username = '') => {
  try {
    if (username) {
      await execp(`userdel -f ${username}`);
      console.log(`removed temp user: ${username}`);
    } else {
      const userFileText = await fsp.readFile(resolve(TEMP_USER_FILE), 'utf8');

      if (!userFileText) {
        throw(Error('temp user file is empty'));
      }

      const users = userFileText.split('\n').map(str => str.trim());
      for (const user of users) {
        if (!user) { continue; }
        try {
          await teardown(user);
        } catch (err) {
          // this will error if the user does not exist, and that's fine
        }
      }

      await fsp.unlink(resolve(TEMP_USER_FILE));
      console.log('removed temp user file');
    }
  } catch (err) {
    // do nothing :(
  }
};

export { teardown };

export interface AuthResult {
  requestWithAuth: (url: string, options?: http.RequestOptions) => http.ClientRequest
  signInData: SignInData
}

export default async function auth(): Promise<AuthResult> {

  try {
    const username = `temp${Math.round(Math.random() * 0xFFFFFFFF).toString(16).padStart(8, '0')}`;
    await execp(`echo '${username}' >> ${resolve(TEMP_USER_FILE)}`);
    console.log(`added temp user ${username} to temp user file`);

    await execp(`useradd ${username}`);
    console.log(`added temp user: ${username}`);

    await execp(`yes ${username} | passwd ${username}`);
    console.log(`set passwd for temp user: ${username} to "${username}"`);

    const [ encryptedCreds, csrf ] = await Promise.all([ encrypt(`${username}\n${username}`), getCsrfToken() ]);
    console.log(`got csrf token: ${csrf.slice(0, 6)}...${csrf.slice(-6)}`);
    console.log(`got encrypted creds: ${encryptedCreds.slice(0, 6)}...${encryptedCreds.slice(-6)}`);

    const signInData = await signIn(encryptedCreds, csrf);
    console.log('signed in');

    const url = await getWorkspaceUrl(signInData);
    console.log(`workspace url: ${url}`);

    signInData.url = url.replace(/\/$/, '') + '/';

    const requestWithAuth = (url: string, options: http.RequestOptions = {}): http.ClientRequest => {
      const req = http.request(new URL(url, signInData.url).toString(), options);
      const cookie = [
        `rs-csrf-token=${signInData.csrf}`,
        `user-id=${signInData.userId.unparsed}`,
        `user-list-id=${signInData.userListId.unparsed}`,
        'persist-auth=0'
      ].join('; ');
      req.setHeader('Cookie', cookie);
      req.setHeader('Referer', url);
      return req;
    };

    return {
      requestWithAuth,
      signInData
    };
  } catch (err) {
    console.error('Sign-in was unable to be completed! Attempting to clean up temp user(s)...');

    await teardown();
    throw (err);
  }

}

