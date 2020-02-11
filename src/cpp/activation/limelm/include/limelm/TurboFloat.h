#ifndef TURBOFLOAT_H_INCLUDED
#define TURBOFLOAT_H_INCLUDED

/*
  Scroll down below the list of includes & defines for
  a list of every function and error code with full
  detailed descriptions of everything.
*/


/* For size_t definition */
#include <stddef.h>

/* Define "uint32_t" for old versions of MS C++ (VS 2008 and below) */
#if !defined(_WIN32) || _MSC_VER >= 1600
#    include <stdint.h>
#else
typedef unsigned int  uint32_t;
typedef unsigned char uint8_t;
#endif

#ifdef _WIN32
#    include <windows.h>

#    ifdef TURBOFLOAT_EXPORTS
#        ifdef TURBOFLOAT_STATIC
#            define TURBOFLOAT_API extern "C"
#        else
#            define TURBOFLOAT_API extern "C" __declspec(dllexport)
#        endif
#    else
#        ifdef __cplusplus
#            ifdef TURBOFLOAT_STATIC
#                define TURBOFLOAT_API extern "C"
#            else
#                define TURBOFLOAT_API extern "C" __declspec(dllimport)
#            endif
#        else
#            ifdef TURBOFLOAT_STATIC
#                define TURBOFLOAT_API
#            else
#                define TURBOFLOAT_API __declspec(dllimport)
#            endif
#        endif
#    endif

#    if defined(USE_STDCALL_TF_DLL) && !defined(TURBOFLOAT_STATIC)
#        define TF_CC __stdcall
#    else
#        define TF_CC __cdecl
#    endif
#    define TF_DEPRECATED(func) __declspec(deprecated) func

#    ifndef LIMELM_TYPES
#        define LIMELM_TYPES
typedef LPWSTR  STRTYPE;
typedef LPCWSTR STRCTYPE;
#    endif
#else
#    if __GNUC__ >= 4 || defined(__SUNPRO_CC)
#        ifdef __cplusplus
#            define TURBOFLOAT_API extern "C" __attribute__((visibility("default")))
#        else
#            define TURBOFLOAT_API __attribute__((visibility("default")))
#        endif
#    else
#        ifdef __cplusplus
#            define TURBOFLOAT_API extern "C"
#        else
#            define TURBOFLOAT_API
#        endif
#    endif

#    define TF_CC
#    ifdef __GNUC__
#        define TF_DEPRECATED(func) func __attribute__((deprecated))
#    else
#        pragma message("WARNING: You need to implement DEPRECATED for this compiler")
#        define TF_DEPRECATED(func) func
#    endif

#    ifndef LIMELM_TYPES
#        define LIMELM_TYPES
typedef char *        STRTYPE;
typedef const char *  STRCTYPE;
typedef int32_t       HRESULT;
typedef char          TCHAR;
#    endif
#endif

/* Flags for the TF_SaveServer() function. */
#define TF_SYSTEM ((uint32_t)1)
#define TF_USER ((uint32_t)2)
#define TF_REQUEST_OVER_HTTPS ((uint32_t)4)


/*
   Gets the handle that will be used for the TurboFloat functions.


   Returns: 0 on failure. All other return codes are successful.

   If you're getting a "0" return code then it's most likely a result
   of TurboFloat being unable to load your TurboActivate.dat file. So
   use TF_PDetsFromPath() to load the file first and then call this function
   if you're getting an error.
*/
TURBOFLOAT_API uint32_t TF_CC TF_GetHandle(STRCTYPE versionGUID);


/*
   Saves the TurboFloat server location on the disk. You must call this function at
   least once before requesting a lease from the server. A good place to call this function
   is from your installer (so an IT admin could set the server location once).

   Using the "port" value of 443 is equivalent to passing in the "TF_REQUEST_OVER_HTTPS"
   flag. If you want to contact a TFS instance over HTTPS and not use port 443
   then you *must* pass in the "TF_REQUEST_OVER_HTTPS" flag. You cannot use "raw"
   (non-HTTPS) communication on port 443.


   Note: If you pass in the TF_SYSTEM flag and you don't have "admin" or "elevated"
   permission then the call will fail.

   If you call this function once in the past with the flag TF_SYSTEM and the calling
   process was an admin process then subsequent calls with the TF_SYSTEM flag will
   succeed even if the calling process is *not* admin/elevated.

   If you want to take advantage of this behavior from an admin process
   (e.g. an installer) but the user hasn't entered a product key then you can
   call this function with a null string:

            TF_SaveServer(YourHandle, 0, 0, TF_SYSTEM);

   This will set everything up so that subsequent calls with the TF_SYSTEM flag will
   succeed even if from non-admin processes.


   Returns: TF_OK on success. Handle all other return codes as failures.

   Possible return codes: TF_OK, TF_FAIL, TF_E_PERMISSION,
                          TF_E_INVALID_FLAGS, TF_E_INVALID_HANDLE,
                          TF_E_BAD_HOST_ADDRESS
*/
TURBOFLOAT_API HRESULT TF_CC TF_SaveServer(uint32_t handle, STRCTYPE host_address, unsigned short port, uint32_t flags);


/*
   The lease callback function type.
*/
typedef void(TF_CC * LeaseCallbackType)(uint32_t);

/*
   The lease callback function type with a user-defined pointer.
*/
typedef void(TF_CC * LeaseCallbackTypeEx)(uint32_t, void *);


/*
   Set the function that will be called by a separate background thread that notifies
   your app of lease events (e.g. the lease expired, the features changed, etc.).

   If there's a lease currently assigned to your app, then you won't be able to change
   the callback until either the lease expires (and can't be renewed) or until you
   drop the lease by calling the TF_DropLease() function.

   The lease callback function should handle everything defined below (see:
   "Possible callback statuses" at the bottom of this header). Everything that's
   not defined should be handled as a failure to renew the lease.


   Returns: TF_OK on success. Handle all other return codes as failures.

   Possible return codes: TF_OK, TF_FAIL, TF_E_INVALID_HANDLE
*/
TURBOFLOAT_API HRESULT TF_CC TF_SetLeaseCallback(uint32_t handle, LeaseCallbackType callback);


/*
   Set the function that will be called by a separate background thread that notifies
   your app of lease events (e.g. the lease expired, the features changed, etc.).

   TF_SetLeaseCallbackEx() also allow you to pass allong "context" in the form
   of a pointer that you defined. This is passed back along by the TurboFloat
   Library when the callback function is called.

   If there's a lease currently assigned to your app, then you won't be able to change
   the callback until either the lease expires (and can't be renewed) or until you
   drop the lease by calling the TF_DropLease() function.

   The lease callback function should handle everything defined below (see:
   "Possible callback statuses" at the bottom of this header). Everything that's
   not defined should be handled as a failure to renew the lease.


   Returns: TF_OK on success. Handle all other return codes as failures.

   Possible return codes: TF_OK, TF_FAIL, TF_E_INVALID_HANDLE
*/
TURBOFLOAT_API HRESULT TF_CC TF_SetLeaseCallbackEx(uint32_t handle, LeaseCallbackTypeEx callback, void * userDefinedPtr);


/*
   Requests a floating license lease from the TurboFloat Server. You should run
   this at the top of your app after calling TF_SetLeaseCallback().


   Returns: TF_OK on success. Handle all other return codes as failures.

   Possible return codes: TF_OK, TF_FAIL, TF_E_INVALID_HANDLE, TF_E_SERVER, TF_E_INET,
                          TF_E_INET_TIMEOUT, TF_E_INET_TLS, TF_E_COM, TF_E_NO_CALLBACK, TF_E_LEASE_EXISTS, 
                          TF_E_NO_FREE_LEASES, TF_E_WRONG_TIME, TF_E_WRONG_SERVER_PRODUCT,
                          TF_E_UPGRADE_LIBRARY, TF_E_USERNAME_NOT_ALLOWED, TF_E_SERVER_UUID_MISMATCH
                          TF_E_ENABLE_NETWORK_ADAPTERS, TF_E_CLIENT_IPC
*/
TURBOFLOAT_API HRESULT TF_CC TF_RequestLease(uint32_t handle);


/*
   Drops the active lease from the TurboFloat Server. This frees up the lease
   so it can be used by another instance of your app.

   We recommend calling this before your application exits.

   Note: This function does *not* call the lease callback function. If you want that
         behavior then you can do it like this:


         if (TF_DropLease(tfHandle) == TF_OK)
         {
             YourLeaseCallbackFunction(TF_CB_EXPIRED);
         }


   Returns: TF_OK on success. Handle all other return codes as failures.

   Possible return codes: TF_OK, TF_FAIL, TF_E_INVALID_HANDLE, TF_E_SERVER, TF_E_INET,
                          TF_E_INET_TIMEOUT, TF_E_INET_TLS, TF_E_NO_LEASE, TF_E_COM,
                          TF_E_WRONG_SERVER_PRODUCT, TF_E_ENABLE_NETWORK_ADAPTERS
*/
TURBOFLOAT_API HRESULT TF_CC TF_DropLease(uint32_t handle);


/*
   Lets you know whether there's an active lease for the handle specified. This function
   isn't necessary if you're tracking the responses from TF_RequestLease(), TF_DropLease(),
   and the callback function that you set in TF_SetLeaseCallback().


   Returns: TF_OK on success (in other words you have a lease). Handle all other return codes as failures.

   Possible return codes: TF_OK, TF_FAIL, TF_E_INVALID_HANDLE
*/
TURBOFLOAT_API HRESULT TF_CC TF_HasLease(uint32_t handle);


/*
   Gets the value of a custom license field.

   More information on custom license fields: https://wyday.com/limelm/help/license-features/


   lpValueStr
   [out] Pointer to a buffer that receives the value of the string.

   cchValue
   [in] Size (in wide characters on Windows or characters in Unix) of the buffer
        pointed to by the lpValueStr parameter.

   If 'cchValue' is zero, the function returns the required buffer size (in wide characters
   on Windows, characters on Unix) and makes no use of the lpValueStr buffer.


   Returns: TF_OK on success. Handle all other return codes as failures.

   Possible return codes: TF_OK, TF_FAIL, TF_E_INVALID_HANDLE, TF_E_NO_LEASE,
                          TF_E_INSUFFICIENT_BUFFER
*/
TURBOFLOAT_API HRESULT TF_CC TF_GetFeatureValue(uint32_t handle, STRCTYPE featureName, STRTYPE lpValueStr, int cchValue);


/*
   Gets the stored TurboFloat Server location.


   lpHostStr
   [out] Pointer to a buffer that receives the value of the string.

   cchHost
   [in] Size (in wide characters on Windows or characters in Unix) of the buffer
        pointed to by the lpHostStr parameter.

   If 'cchHost' is zero, the function returns the required buffer size (in wide characters
   on Windows, characters on Unix) and makes no use of the lpHostStr buffer.

   If you used the 'TF_REQUEST_OVER_HTTPS' flag in TF_SaveServer() then the returned
   'lpHostStr' will always start with the scheme "https://". If that flag is not passed in
   then just the host name (without a "scheme").

   Returns: TF_OK on success. Handle all other return codes as failures.

   Possible return codes: TF_OK, TF_FAIL, TF_E_SERVER, TF_E_INVALID_HANDLE, TF_E_INSUFFICIENT_BUFFER
*/
TURBOFLOAT_API HRESULT TF_CC TF_GetServer(uint32_t handle, STRTYPE lpHostStr, int cchHost, unsigned short * port);


/*
   Loads the "TurboActivate.dat" file from a path rather than loading it
   from the same dir as TurboFloat.dll on Windows or the app that
   uses libTurboFloat.dylib / libTurboFloat.so on Mac / Linux.

   You can load multiple *.dat files for licensing multiple products within
   one process. You can switch between the products by using the
   TF_GetHandle() with the VersionGUID of the product you want to use
   licensing for.


   Returns: TF_OK on success. Handle all other return codes as failures.

   Possible return codes: TF_OK, TF_FAIL, TF_E_PDETS


   Note: Once the product details file has loaded, all subsequent calls to "PDetsFromPath"
   will return TF_FAIL
*/
TURBOFLOAT_API HRESULT TF_CC TF_PDetsFromPath(STRCTYPE filename);


/*
   Loads the "TurboActivate.dat" file from a byte array rather than loading it
   from the same dir as TurboFloat.dll on Windows or the app that
   uses libTurboFloat.dylib / libTurboFloat.so on Mac / Linux.

   You can load multiple *.dat files for licensing multiple products within
   one process. You can switch between the products by using the
   TF_GetHandle() with the VersionGUID of the product you want to use
   licensing for.


   Returns: TF_OK on success. Handle all other return codes as failures.

   Possible return codes: TF_OK, TF_FAIL, TF_E_PDETS


   Note: Once the product details file has loaded, all subsequent calls to "PDetsFromPath"
   will return TF_FAIL
*/
TURBOFLOAT_API HRESULT TF_CC TF_PDetsFromByteArray(const uint8_t * byteArr, size_t byteArrLen);


/*
   You should call this before your application exits. This frees up any
   allocated memory for all open handles. If you have an active license
   lease then you should call TF_DropLease() before you call TF_Cleanup().


   Returns: TF_OK on success. Handle all other return codes as failures.

   Possible return codes: TF_OK, TF_FAIL
*/
TURBOFLOAT_API HRESULT TF_CC TF_Cleanup(void);


/* Flags for the TF_IsDateValid() function. */

/* With this flag, TF_IsDateValid() will return TF_OK if the passed in "date_time"
   has not expired and the system dates have not been tampered with. Otherwise,
   TF_FAIL will be returned.
*/
#define TF_HAS_NOT_EXPIRED ((uint32_t)1)

/*
   Checks if the string in the form "YYYY-MM-DD HH:mm:ss" is a valid
   date/time. The date must be in UTC time and "24-hour" format. If your
   date is in some other time format first convert it to UTC time before
   passing it into this function.

   Returns: TF_OK on success. Handle all other return codes as failures.

   Possible return codes: TF_OK, TF_FAIL, TF_E_INVALID_HANDLE, TF_E_NO_LEASE, TF_E_INVALID_FLAGS
*/
TURBOFLOAT_API HRESULT TF_CC TF_IsDateValid(uint32_t handle, STRCTYPE date_time, uint32_t flags);


/*
   Sets the custom proxy to be used when "https" protocol is enabled (when the
   TF_REQUEST_OVER_HTTPS flag is given to the TF_SaveServer() function).

   Proxy in the form: http://username:password@host:port/

   Example 1 (just a host): http://127.0.0.1/
   Example 2 (host and port): http://127.0.0.1:8080/
   Example 3 (all 3): http://user:pass@127.0.0.1:8080/

   If the port is not specified, TurboFloat will default to using port 1080 for proxies.

   Returns: TF_OK on success. Handle all other return codes as failures.

   Possible return codes: TF_OK, TF_FAIL
*/
TURBOFLOAT_API HRESULT TF_CC TF_SetCustomProxy(STRCTYPE proxy);


/*
   Gets the version number of the currently used TurboFloat library.
   This is a useful alternative for platforms which don't support file meta-data
   (like Linux, FreeBSD, and other unix variants).

   The version format is:  Major.Minor.Build.Revision

   Returns: TF_OK on success. Handle all other return codes as failures.

   Possible return codes: TF_OK, TF_FAIL
*/
TURBOFLOAT_API HRESULT TF_CC TF_GetVersion(uint32_t * MajorVersion, uint32_t * MinorVersion, uint32_t * BuildVersion, uint32_t * RevisionVersion);


/*
 General Success and Failure return codes.
*/
#define TF_OK ((HRESULT)0L)
#define TF_FAIL ((HRESULT)1L)

/*
 MessageId: TF_E_SERVER
 Message code (in Hex): 0x2
 Message code (in Decimal): 2

 MessageText:

 There's no server specified. You must call TF_SaveServer() at least once to save the server.
*/
#define TF_E_SERVER ((HRESULT)0x00000002L)


/*
 MessageId: TF_E_NO_CALLBACK
 Message code (in Hex): 0x3
 Message code (in Decimal): 3

 MessageText:

 You didn't specify a callback. Do so using the TF_SetLeaseCallback() or TF_SetLeaseCallbackEx() function.
*/
#define TF_E_NO_CALLBACK ((HRESULT)0x00000003L)


/*
 MessageId: TF_E_INET
 Message code (in Hex): 0x4
 Message code (in Decimal): 4

 MessageText:

 Connection to the TurboFloat Server failed. Make sure the TurboFloat
 Server is running and allows connections (by checking all firewalls,
 both software and hardware firewalls, between your app and the
 TurboFloat Server instance).

 If you're using the "TF_REQUEST_OVER_HTTPS" with TF_SaveServer()
 then you also need to ensure that the machine running your app
 has the CACerts correctly configured on the machine.

 More information here: https://wyday.com/limelm/help/faq/#internet-error
*/
#define TF_E_INET ((HRESULT)0x00000004L)


/*
 MessageId: TF_E_NO_FREE_LEASES
 Message code (in Hex): 0x5
 Message code (in Decimal): 5

 MessageText:

 There are no more free leases available from the TurboFloat server. Either
 increase the number of allowed floating licenses for the TurboFloat server
 or wait for one of the other leases to expire.
*/
#define TF_E_NO_FREE_LEASES ((HRESULT)0x00000005L)


/*
 MessageId: TF_E_LEASE_EXISTS
 Message code (in Hex): 0x6
 Message code (in Decimal): 6

 MessageText:

 The lease has already been acquired. TurboFloat automatically renews the lease
 when it needs to based on the information the TurboFloat Server provides.
*/
#define TF_E_LEASE_EXISTS ((HRESULT)0x00000006L)


/*
 MessageId: TF_E_WRONG_TIME
 Message code (in Hex): 0x7
 Message code (in Decimal): 7

 MessageText:

 This computer's system time is more than 5 minutes (before/after)
 different from the TurboFloat Server's system time. Make sure
 the server's Date, Time, and Timezone are set correctly and make
 sure this computer's Date, Time, and Timezone are set correctly.

 Note: That TurboFloat and TurboFloat Server work even if the timezones
       of the computer/server are different. In other words, your
       TurboFloat Server could be hosted in France and have a "client"
       computer running in New York (a 6 hour time difference) and
       everything will work fine provided both server and computer
       have their date, time, and timzones correctly configured.
*/
#define TF_E_WRONG_TIME ((HRESULT)0x00000007L)


/*
 MessageId: TF_E_PDETS
 Message code (in Hex): 0x8
 Message code (in Decimal): 8

 MessageText:

 The product details file "TurboActivate.dat" failed to load.

 On Windows the TurboActivate.dat must be in the same folder as the TurboFloat.dll file.
 On Unix (Linux / Mac OS X / etc.) the TurboActivate.dat file must be in the same
 folder as the executable calling the TurboFloat functions. Also, on Windows,
 if you're using static linking with the TurboFloat library then the TurboActivate.dat
 must be in the same folder as the executable (or DLL) using the TurboFloat library
 functions.

 On Mac OS X this can be confusing because a ".app" file isn't really a file
 at all, it's just a folder (or "bundle") that contains assets, and a few levels
 of directories like this:

 MyApp.app/
     Contents/
         Info.plist
         MacOS/
         Resources/

 In a Mac OS X application bundle the "actual executable" is inside the "MacOS"
 folder. That's where your should put TurboActivate.dat.


 If you can't or don't want to include TurboActivate.dat alongside TurboFloat.dll
 on Windows or alongside your app on Unix, or you just want to rename TurboActivate.dat
 to something else, then your only option is to call TF_PDetsFromPath().
*/
#define TF_E_PDETS ((HRESULT)0x00000008L)


/*
 MessageId: TF_E_INVALID_HANDLE
 Message code (in Hex): 0x9
 Message code (in Decimal): 9

 MessageText:

 The handle is not valid. To get a handle use TF_GetHandle().
*/
#define TF_E_INVALID_HANDLE ((HRESULT)0x00000009L)


/*
 MessageId: TF_E_NO_LEASE
 Message code (in Hex): 0xA
 Message code (in Decimal): 10

 MessageText:

 There's no lease. Your must first have a lease before you can
 drop it or get information on it.
*/
#define TF_E_NO_LEASE ((HRESULT)0x0000000AL)


/*
 MessageId: TF_E_COM
 Message code (in Hex): 0xB
 Message code (in Decimal): 11

 MessageText:

 The hardware id couldn't be generated due to an error in the COM setup.
 Re-enable Windows Management Instrumentation (WMI) in your group policy
 editor or reset the local group policy to the default values. Contact
 your system admin for more information.

 This error is Windows only.

 This error can also be caused by the user (or another program) disabling
 the "Windows Management Instrumentation" service. Make sure the "Startup type"
 is set to Automatic and then start the service.


 To further debug WMI problems open the "Computer Management" (compmgmt.msc),
 expand the "Services and Applications", right click "WMI Control" click
 "Properties" and view the status of the WMI.
*/
#define TF_E_COM ((HRESULT)0x0000000BL)


/*
 MessageId: TF_E_INSUFFICIENT_BUFFER
 Message code (in Hex): 0xC
 Message code (in Decimal): 12

 MessageText:

 The the buffer size was too small. Create a larger buffer and try again.
*/
#define TF_E_INSUFFICIENT_BUFFER ((HRESULT)0x0000000CL)


/*
 MessageId: TF_E_PERMISSION
 Message code (in Hex): 0xD
 Message code (in Decimal): 13

 MessageText:

 Insufficient system permission. Either start your process as an
 admin / elevated user or call the function again with the
 TF_USER flag instead of the TF_SYSTEM flag.
*/
#define TF_E_PERMISSION ((HRESULT)0x0000000DL)


/*
 MessageId: TF_E_INVALID_FLAGS
 Message code (in Hex): 0xE
 Message code (in Decimal): 14

 MessageText:

 The flags you passed to SaveServer(...) were invalid or missing.
 Flags like "TF_SYSTEM" and "TF_USER" are mutually exclusive --
 you can only use one or the other.
*/
#define TF_E_INVALID_FLAGS ((HRESULT)0x0000000EL)


/*
 MessageId: TF_E_WRONG_SERVER_PRODUCT
 Message code (in Hex): 0xF
 Message code (in Decimal): 15

 MessageText:
 
 The TurboFloat Server you're trying to contact can't give license
 leases for this product version.
*/
#define TF_E_WRONG_SERVER_PRODUCT ((HRESULT)0x0000000FL)


/*
 MessageId: TF_E_INET_TIMEOUT
 Message code (in Hex): 0x10
 Message code (in Decimal): 16
 
 MessageText:
 
 The connection to the server timed out because a long period of time
 elapsed since the last data was sent or recieved.
*/
#define TF_E_INET_TIMEOUT ((HRESULT)0x00000010L)


/*
 MessageId: TF_E_UPGRADE_LIBRARY
 Message code (in Hex): 0x11
 Message code (in Decimal): 17
 
 MessageText:
 
 The TurboFloat Library you're currently using cannot be used
 to communicate with the TurboFloat Server instance. Release a new
 version of your app with the latest version of the TurboFloat Library.
 
 Get it here: https://wyday.com/limelm/api/#turbofloat
*/
#define TF_E_UPGRADE_LIBRARY ((HRESULT)0x00000011L)


/*
 MessageId: TF_E_USERNAME_NOT_ALLOWED
 Message code (in Hex): 0x12
 Message code (in Decimal): 18
 
 MessageText:
 
 The current user cannot request a license lease from the server because
 their username has not been added to the whitelist of approved usernames.

 More information about per-seat licensing: https://wyday.com/limelm/help/licensing-types/#named-user
*/
#define TF_E_USERNAME_NOT_ALLOWED ((HRESULT)0x00000012L)


/*
 MessageId: TF_E_BAD_HOST_ADDRESS
 Message code (in Hex): 0x13
 Message code (in Decimal): 19
 
 MessageText:
 
 The host_address value you passed to SaveServer(...) was invalid.
 The value should not contain a leading protocol prefix (i.e., "http://")
 or a trailing port number (i.e., ":443").
*/
#define TF_E_BAD_HOST_ADDRESS ((HRESULT)0x00000013L)


/*
 MessageId: TF_E_CLIENT_IPC
 Message code (in Hex): 0x14
 Message code (in Decimal): 20
 
 MessageText:
 
 An error occurred while the TurboFloat client library was trying
 use interprocess communication facilities. These are needed to
 coordinate between multiple client-program instances running in
 the same operating-system session.
*/
#define TF_E_CLIENT_IPC ((HRESULT)0x00000014L)


/*
 MessageId: TF_E_SERVER_UUID_MISMATCH
 Message code (in Hex): 0x1B
 Message code (in Decimal): 27
 
 MessageText:
 
 The host_address value passed to SaveServer(...) contained an invalid
 'server' parameter. (The 'server' parameter is used with the hosted
  version of the TurboFloatServer.)
*/
#define TF_E_SERVER_UUID_MISMATCH ((HRESULT)0x0000001BL)


/*
 MessageId: TF_E_ENABLE_NETWORK_ADAPTERS
 Message code (in Hex): 0x1C
 Message code (in Decimal): 28

 MessageText:

 There are network adapters on the system that are disabled and
 TurboFloat couldn't read their hardware properties (even after trying
 and failing to enable the adapters automatically). Enable the network adapters,
 re-run the function, and TurboFloat will be able to "remember" the adapters
 even if the adapters are disabled in the future.

 Note: The network adapters do not need an active Internet connections. They just
       need to not be disabled. Whether they are or are not connected to the
       internet/intranet is not important and does not affect this error code at all.


 On Linux you'll get this error if you don't have any real network adapters attached.
 For example if you have no "eth[x]", "wlan[x]", "en[x]", "wl[x]", "ww[x]", or "sl[x]"
 network interface devices.

 See: https://wyday.com/limelm/help/faq/#disabled-adapters
*/
#define TF_E_ENABLE_NETWORK_ADAPTERS ((HRESULT)0x0000001CL)


/*
 MessageId: TF_E_BROKEN_WMI
 Message code (in Hex): 0x22
 Message code (in Decimal): 34

 MessageText:

 The WMI repository on the computer is broken. To fix the WMI repository
 see the instructions here:

 https://wyday.com/limelm/help/faq/#fix-broken-wmi
*/
#define TF_E_BROKEN_WMI ((HRESULT)0x00000022L)


/*
 MessageId: TF_E_INET_TLS
 Message code (in Hex): 0x24
 Message code (in Decimal): 36

 MessageText:

 The secure connection to the activation servers failed due to a TLS or certificate
 error. This is most often caused by MITM (man-in-the-middle) attempts on corporate
 networks or, if on Unix operating systems (macOS, Linux, BSD, etc.), it's caused
 by out-of-date or missing "CA certificates". This means either keeping your system
 itself up-to-date, or manually updating the CA certs.

 More information here: https://wyday.com/limelm/help/faq/#internet-error
*/
#define TF_E_INET_TLS ((HRESULT)0x00000024L)


/* Possible callback statuses from the LeaseCallbackType and LeaseCallbackTypeEx
   functions:
*/

/* Called when the lease has expired and couldn't be renewed. You
   should disable your app immediately when this return code is called.
   Of course give your user a way to save the current state of their
   data and/or request a lease renewal from the server.

   In other words, don't make the user mad. Make sure you test this
   extensively with real end-users so you get the best behavior.
*/
#define TF_CB_EXPIRED ((HRESULT)0x00000000UL)

/* Called when the lease has expired and couldn't be renewed due to
   failure to connect to the TurboFloat Server.
*/
#define TF_CB_EXPIRED_INET ((HRESULT)0x00000001UL)

/* Called when the lease was renewed and some or all of the custom
   license fields have since changed. If you use the TF_GetFeatureValue()
   function then it behooves you to get the latest changed feature
   values upon this callback status.
*/
#define TF_CB_FEATURES_CHANGED ((HRESULT)0x00000002UL)

/* Called when the lease has been dropped by the TurboFloat Server. You
   should disable your app immediately when this return code is called.
   Of course give your user a way to save the current state of their
   data and/or request a lease renewal from the server.

   In other words, don't make the user mad. Make sure you test this
   extensively with real end-users so you get the best behavior.
*/
#define TF_CB_LEASE_DROPPED ((HRESULT)0x00000003UL)

/* Called when the lease has been dropped because the system has entered
   sleep or hibernation mode. You should disable your app immediately when
   this return code is called. Of course give your user a way to save the
   current state of their data and/or request a lease renewal from the server.

   In other words, don't make the user mad. Make sure you test this
   extensively with real end-users so you get the best behavior.

   When / if the system is resumed, TurboFloat will automatically attempt
   to request the lease again. If it's successful the LeaseCallback
   will be TF_CB_LEASE_REGAINED.
*/
#define TF_CB_LEASE_DROPPED_SLEEP ((HRESULT)0x00000004UL)

/* Called when the lease has been regained after having been
   dropped from TF_CB_LEASE_DROPPED_SLEEP.

   If the lease request is attempted and fails, this will
   never be called.

   The best real-world usage of this is when the lease
   callback function drops the lease (or the lease expires)
   show a user-prompt for the customer (whether via a dialog
   box or other interactive method) and if this "TF_CB_LEASE_REGAINED"
   is called, then hide that re-attempt dialog and re-enable your
   app.
*/
#define TF_CB_LEASE_REGAINED ((HRESULT)0x00000005UL)


#endif /* TURBOFLOAT_H_INCLUDED */
