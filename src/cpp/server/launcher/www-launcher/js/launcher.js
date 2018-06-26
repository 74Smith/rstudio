/*
 * launcher.ts
 *
 * Copyright (C) 2018 by RStudio, Inc.
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */
function launcherUi(host) {
    host.innerText = "loading..";
    var xhr = new XMLHttpRequest();
    xhr.open('get', '../../../spawner_rpc/get_info');
    xhr.onload = function (evt) {
        host.innerText = xhr.responseText;
    };
    xhr.onerror = function (evt) {
        host.innerText = xhr.statusText;
    };
    xhr.send();
}
