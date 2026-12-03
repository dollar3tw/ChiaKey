// [AUTO_HEADER]

#import "CVNotifyController.h"

@implementation CVNotifyController

int c_count;
NSPoint c_lastLocation;

#pragma mark Class methods

+ (void)notify:(NSString *)message {
  CVNotifyController *c = [[CVNotifyController alloc] init];
  [c setMessage:message];
  [c setShouldStay:NO];
  [c showNotifyWindow];
}
+ (void)notifyAndStay:(NSString *)message {
  CVNotifyController *c = [[CVNotifyController alloc] init];
  [c setMessage:message];
  [c setShouldStay:YES];
  [c showNotifyWindow];
}
+ (CVNotifyController *)newPersistentNotice:(NSString *)message {
  CVNotifyController *c = [[CVNotifyController alloc] init];
  c->_persistent = YES;
  [c applyPersistentStyle];
  [c setMessage:message];
  [c showNotifyWindow];
  // One reference belongs to the controller itself (see close), this one to
  // the caller.
  return [c retain];
}
+ (void)addInstanceCount {
  c_count++;
}
+ (void)removeInstanceCount {
  c_count--;
  if (c_count < 0) c_count = 0;
}
+ (void)resetCount {
  c_count = 0;
}
+ (int)countNotifyWindows {
  return c_count;
}
+ (void)setLastLocation:(NSPoint)location {
  c_lastLocation = location;
}
+ (NSPoint)lastLocation {
  return c_lastLocation;
}

#pragma mark Instance methods

- (void)dealloc {
  [_foregroundColor release];
  [_backgroundColor release];
  [super dealloc];
}
- (id)init {
  if (self = [super init]) {
    BOOL loaded = [[NSBundle mainBundle] loadNibNamed:@"NotifyWindow" owner:self topLevelObjects:nil];
    NSAssert((loaded == YES), @"NIB did not load");
  }
  return self;
}
- (void)awakeFromNib {
  _backgroundColor = [[NSColor blackColor] retain];
  _foregroundColor = [[NSColor whiteColor] retain];
  [[[self window] contentView] setBackgroundFillColor:_backgroundColor];
  [[[self window] contentView] setBorderColor:_foregroundColor];
  [_messageTextField setTextColor:_foregroundColor];

  NSRect screenRect = [[NSScreen mainScreen] visibleFrame];
  NSRect windowRect = [[self window] frame];
  float x =
      screenRect.origin.x + screenRect.size.width - windowRect.size.width - 10;
  float y = screenRect.origin.y + screenRect.size.height -
            windowRect.size.height - 10;
  float w = windowRect.size.width;
  float h = windowRect.size.height;

  [[self window] setFrame:NSMakeRect(x, y, w, h) display:YES];
}
// A persistent notice reports something that stops the user from typing, so
// it must be impossible to miss: the stock 233pt black tile in a corner goes
// unnoticed on a wide display. It is wider, in a warning colour, and sits at
// the top centre of the screen.
- (void)applyPersistentStyle {
  static const CGFloat kWidth = 520.0;
  NSColor *fill = [NSColor colorWithCalibratedRed:0.78
                                            green:0.16
                                             blue:0.16
                                            alpha:0.96];
  [[[self window] contentView] setBackgroundFillColor:fill];
  [[self window] setLevel:NSStatusWindowLevel];

  NSRect screenRect = [[NSScreen mainScreen] visibleFrame];
  NSRect frame = [[self window] frame];
  frame.size.width = MIN(kWidth, screenRect.size.width - 20);
  frame.origin.x = NSMidX(screenRect) - frame.size.width / 2;
  frame.origin.y = NSMaxY(screenRect) - frame.size.height - 10;
  [[self window] setFrame:frame display:NO];
}
- (NSFont *)messageFont {
  if (_persistent) return [NSFont boldSystemFontOfSize:16.0];
  return [NSFont systemFontOfSize:[NSFont systemFontSize]];
}
- (NSString *)message {
  return [_messageTextField stringValue];
}
- (void)setMessage:(NSString *)message {
  NSMutableParagraphStyle *paragraphStyle =
      [[NSMutableParagraphStyle new] autorelease];
  [paragraphStyle setAlignment:NSTextAlignmentCenter];
  NSDictionary *attributes = [NSDictionary
      dictionaryWithObjectsAndKeys:[self messageFont], NSFontAttributeName,
                                   paragraphStyle,
                                   NSParagraphStyleAttributeName,
                                   [NSColor whiteColor],
                                   NSForegroundColorAttributeName, nil];
  NSAttributedString *a = [[[NSAttributedString alloc]
      initWithString:message attributes:attributes] autorelease];
  [_messageTextField setAttributedStringValue:a];
  float width = [_messageTextField bounds].size.width;
  NSRect rect = [a boundingRectWithSize:NSMakeSize(width, 1600)
                                options:NSStringDrawingUsesLineFragmentOrigin];
  float height = rect.size.height;
  // The nib's fixed height clips anything past three lines.
  NSRect windowFrame = [[self window] frame];
  CGFloat neededHeight = ceil(height) + (_persistent ? 28 : 12);
  if (neededHeight > windowFrame.size.height) {
    windowFrame.origin.y -= neededHeight - windowFrame.size.height;
    windowFrame.size.height = neededHeight;
    [[self window] setFrame:windowFrame display:NO];
  }
  float x = [_messageTextField frame].origin.x;
  float y = ([[self window] frame].size.height - height) / 2;
  NSRect newFrame = NSMakeRect(x, y, width, height);
  [_messageTextField setFrame:newFrame];
}
- (NSColor *)textColor {
  return [_messageTextField textColor];
}
- (void)setTextColor:(NSColor *)aColor {
  [_messageTextField setTextColor:aColor];
}
- (BOOL)shouldStay {
  return _shouldStay;
}
- (void)setShouldStay:(BOOL)shouldStay {
  _shouldStay = shouldStay;
}
- (void)setStartLocation {
  // A persistent notice has its own spot and does not join the corner stack.
  if (_persistent) return;
  if ([CVNotifyController countNotifyWindows] > 0) {
    NSPoint p = [CVNotifyController lastLocation];
    NSRect screenRect = [[NSScreen mainScreen] visibleFrame];
    NSRect windowRect = [[self window] frame];

    float x = p.x;
    float y = p.y - windowRect.size.height - 10;

    if (y < screenRect.origin.y) return;

    float w = windowRect.size.width;
    float h = windowRect.size.height;
    [[self window] setFrame:NSMakeRect(x, y, w, h) display:YES];
  }
}
- (void)moveIn {
  NSRect afterRect = [[self window] frame];
  NSPoint p = afterRect.origin;
  if (!_persistent) [CVNotifyController setLastLocation:p];

  NSRect beforeRect = afterRect;
  beforeRect.origin.y += 10;
  [[self window] setFrame:beforeRect display:YES];
  [[self window] orderFront:self];
  [[self window] setFrame:afterRect display:YES animate:YES];
}
- (void)showNotifyWindow {
  [[[self window] contentView] setNeedsDisplay:YES];
  [self setStartLocation];
  [self moveIn];
  if (_persistent) return;
  [CVNotifyController addInstanceCount];
  if (_shouldStay)
    _waitTimer =
        [NSTimer scheduledTimerWithTimeInterval:5
                                         target:self
                                       selector:@selector(fadeNotifyWindow)
                                       userInfo:nil
                                        repeats:NO];
  else
    _waitTimer =
        [NSTimer scheduledTimerWithTimeInterval:1
                                         target:self
                                       selector:@selector(fadeNotifyWindow)
                                       userInfo:nil
                                        repeats:NO];
}
- (void)doFade {
  float opacity = [[self window] alphaValue];
  opacity = opacity - 0.2;
  if (opacity <= 0)
    [self close];
  else
    [[self window] setAlphaValue:opacity];
}
- (void)fadeNotifyWindow {
  // A persistent notice can be faded by its owner after a click closed it.
  if (_closed) return;
  [_waitTimer invalidate];
  _waitTimer = nil;
  // A click may have started the fade already; a second repeating timer
  // would orphan the first, and the orphan would over-release via close.
  if (_fadeTimer) return;
  if (!_persistent) [CVNotifyController removeInstanceCount];
  _fadeTimer = [NSTimer scheduledTimerWithTimeInterval:0.1
                                                target:self
                                              selector:@selector(doFade)
                                              userInfo:nil
                                               repeats:YES];
}
- (void)close {
  // The controller owns itself (notify: never releases it); the autorelease
  // below is that release and must happen exactly once.
  if (_closed) return;
  _closed = YES;
  [_waitTimer invalidate];
  _waitTimer = nil;
  [_fadeTimer invalidate];
  _fadeTimer = nil;
  [[self window] orderOut:self];
  [self autorelease];
}
- (IBAction)fade {
  [self fadeNotifyWindow];
}
@end
