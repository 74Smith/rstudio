import { log } from "../logging"
import { isDefined } from "../utils"
import type { ZodCodeOssDbEntry, ZodCodeOssDbState, ZodCodeOssDbStoreEntry } from "./schemas"

export function openDatabase(name: string, stores: string[]): Promise<IDBDatabase> {
  return new Promise((resolve, reject) => {
    const dbRequest = indexedDB.open(name)
    dbRequest.onerror = () => {
      reject(new Error(`Could not open indexedDB ${name}.`))
    }
    dbRequest.onupgradeneeded = () => {
      for (const store of stores) {
        dbRequest.result.createObjectStore(store)
      }
    }
    dbRequest.onsuccess = () => {
      const { result: db } = dbRequest
      // handle versionchange when deleting the database - close connection
      db.addEventListener("versionchange", () => {
        db.close()
      })
      resolve(db)
    }
  })
}

export function openDatabases(dbResult: ZodCodeOssDbState): Promise<IDBDatabase[]> {
  const dbPromises = Object.entries(dbResult).map(([dbName, dbContents]) => {
    const storeNames = Object.keys(dbContents)
    return openDatabase(dbName, storeNames)
  })
  return Promise.all(dbPromises)
}

export function insertDataIntoStore(
  db: IDBDatabase,
  storeName: string,
  contents: ZodCodeOssDbStoreEntry
): Promise<void> {
  return new Promise((resolve, reject) => {
    try {
      const tx: IDBTransaction = db.transaction(storeName, "readwrite")
      const store: IDBObjectStore = tx.objectStore(storeName)

      Object.entries(contents).forEach(([key, value]) => {
        store.add(value, key)
      })

      tx.oncomplete = () => {
        resolve()
      }
    } catch (error) {
      log.error("Error inserting data into store:", error)
      reject(error as Error)
    }
  })
}

async function storeDatabaseContents(db: IDBDatabase, stores: ZodCodeOssDbEntry): Promise<void> {
  try {
    const storePromises = Object.entries(stores).map(([storeName, storeContents]) =>
      insertDataIntoStore(db, storeName, storeContents)
    )
    await Promise.all(storePromises)
  } catch (error) {
    log.error(`Error processing database ${db.name}:`, error)
  } finally {
    db.close()
  }
}

export async function populateDatabases(dbResult: ZodCodeOssDbState): Promise<void> {
  try {
    const databases = await openDatabases(dbResult)
    await Promise.all(databases.map((db) => storeDatabaseContents(db, dbResult[db.name])))
  } catch (error) {
    console.error("Error opening databases:", error)
    throw error
  }
}

async function clearDatabase(dbName: string): Promise<void> {
  return new Promise((resolve, reject) => {
    const request = indexedDB.open(dbName)
    // The reason why we don't delete the databases outright is because
    // deletes can be permanently blocked by other connections that we can't control.
    // By default, requesting a delete sends a versionchange event that those connections _could_ respond to in
    // order to close themselves, but we can't rely on them to do so.
    //
    // This works around that by clearing all the keys in the database instead. This is effectively
    // the same result from a security standpoint; we just need those data to be gone.
    request.onsuccess = () => {
      const db = request.result
      const objectStoreNames = db.objectStoreNames
      for (const storeName of objectStoreNames) {
        const objectStore = db.transaction([storeName], "readwrite").objectStore(storeName)
        objectStore.clear()
      }
      db.close()
      resolve()
    }
    request.onerror = function (event) {
      console.error("Error clearing IndexedDB: ", event)
      reject(new Error(`Could not clear indexedDB ${dbName}.`))
    }
  })
}

export async function clearDatabasesWithPrefix(prefix: "vscode-web" | "positron-web"): Promise<void> {
  try {
    const databases = await indexedDB.databases()
    try {
      await Promise.all(
        databases
          .map((db) => db.name)
          .filter(isDefined)
          .filter((name) => name.startsWith(prefix))
          .map((name) => clearDatabase(name))
      )
    } catch (error) {
      console.error("Error clearing databases with prefix:", error)
      throw error
    }
  } catch (error) {
    console.error("Error accessing IndexedDB:", error)
    throw error
  }
}
