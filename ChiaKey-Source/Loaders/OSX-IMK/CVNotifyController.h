// [AUTO_HEADER]

#import <Cocoa/Cocoa.h>

#import "CVFloatingBackground.h"
#import "CVFloatingWindow.h"
#import "CVNotifyWindow.h"

@interface CVNotifyController : NSWindowController {
  IBOutlet NSTextField *_messageTextField;

  BOOL _shouldStay;
  BOOL _persistent;
  NSColor *_backgroundColor;
  NSColor *_foregroundColor;
  NSTimer *_waitTimer;
  NSTimer *_fadeTimer;
  BOOL _closed;
}

#pragma mark Class Methods
+ (void)notify:(NSString *)message;
+ (void)notifyAndStay:(NSString *)message;
// Stays up until the caller fades it or the user clicks it. The caller owns
// the returned reference and must release it; fadeNotifyWindow is safe to
// send after the user has already dismissed the window.
+ (CVNotifyController *)newPersistentNotice:(NSString *)message;
+ (void)addInstanceCount;
+ (void)removeInstanceCount;
+ (void)resetCount;
+ (int)countNotifyWindows;
+ (void)setLastLocation:(NSPoint)location;
+ (NSPoint)lastLocation;

#pragma mark Instance Methods
//- (CVFloatingWindow *)window;
- (NSString *)message;
- (void)setMessage:(NSString *)message;
- (NSColor *)textColor;
- (void)setTextColor:(NSColor *)aColor;
- (BOOL)shouldStay;
- (void)setShouldStay:(BOOL)flag;
- (void)showNotifyWindow;
- (void)fadeNotifyWindow;
- (void)close;
- (IBAction)fade;
@end
