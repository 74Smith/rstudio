


#import <AppKit/NSApplication.h>
#import "Activation.h"

@interface AppDelegate : NSObject <NSApplicationDelegate> {
   NSString* openFile_;
   NSMenu* dockMenu_;
   BOOL initialized_;
   Activation* activation_;
}
@end

