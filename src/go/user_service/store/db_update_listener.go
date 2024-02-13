/*
 * db_update_listener.go
 *
 * Copyright (C) 2023 by Posit Software, PBC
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

// Listen for updates to the licensed_users table via the 'licensed_users_updated' channel using pgx's LISTEN/NOTIFY functionality.

package store

import (
	"context"
	"database/sql"

	"github.com/jackc/pgx/v5/pgconn"
	"github.com/jackc/pgx/v5/stdlib"
)

type NotificationCallback func(notification *pgconn.Notification)
type ErrorCallback func(err error)

type DbUpdateListener struct {
	listenChannel        string
	notificationCallback NotificationCallback
	errorCallback        ErrorCallback
}

func NewDbUpdateListener(channel string) *DbUpdateListener {
	return &DbUpdateListener{
		listenChannel: channel,
	}
}

func (l *DbUpdateListener) Listen(db *sql.DB, notificationCallback NotificationCallback, errorCallback ErrorCallback) {
	l.notificationCallback = notificationCallback
	l.errorCallback = errorCallback
	go l.listenRoutine(db)
}

func (l *DbUpdateListener) listenRoutine(db *sql.DB) {
	ctx := context.Background()
	conn, err := db.Conn(ctx)

	if err != nil {
		l.errorCallback(err)
		return
	}
	defer conn.Close()

	_, err = conn.ExecContext(ctx, "LISTEN "+l.listenChannel)
	if err != nil {
		l.errorCallback(err)
		return
	}

	err = conn.Raw(func(driverConn interface{}) error {
		pgxConn := driverConn.(*stdlib.Conn).Conn()
		for {
			// wait for a notification
			notification, err := pgxConn.WaitForNotification(ctx)
			if err != nil {
				return err
			}
			// send the notification to the channel
			l.notificationCallback(notification)
		}
	})
	if err != nil {
		l.errorCallback(err)
		return
	}
}
