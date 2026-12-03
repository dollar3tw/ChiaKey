//
//  ChiaKeySecureInputWatch.h
//
//  Spots loginwindow leaving Secure Event Input on after the user is already
//  in. While any process holds it, macOS greys every third-party input method
//  out of the input menu; loginwindow enables it once per lock-screen redraw
//  but disables it only once on unlock, so lock/unlock does not clear it and
//  only logging out does. Seen on macOS 26.7.1 right after an OS update.
//
//  Header-only and free of C++ and of the loader, so the policy can be tested
//  on its own (Scripts/test-secure-input-watch.sh).
//

#ifndef CHIAKEY_SECURE_INPUT_WATCH_H_
#define CHIAKEY_SECURE_INPUT_WATCH_H_

#import <Foundation/Foundation.h>
#include <sys/types.h>

// loginwindow drops its hold within milliseconds of a normal unlock, so a hold
// that survives the first delay is suspicious and one that survives both is
// treated as stuck. Two looks keep a slow unlock from ever raising a warning.
#define kChiaKeySecureInputFirstCheckDelay 10.0
#define kChiaKeySecureInputConfirmDelay 20.0

typedef struct {
  pid_t holderPID;  // 0 when nobody holds Secure Event Input
  BOOL screenLocked;
  BOOL onConsole;
} ChiaKeySecureInputSession;

static inline BOOL ChiaKeySecureInputBoolValue(id value) {
  return [value respondsToSelector:@selector(boolValue)] && [value boolValue];
}

// Reads the dictionary CGSessionCopyCurrentDictionary() answers.
static inline ChiaKeySecureInputSession ChiaKeySecureInputSessionFromDictionary(
    NSDictionary *session) {
  ChiaKeySecureInputSession result = {0, NO, NO};
  id pid = [session objectForKey:@"kCGSSessionSecureInputPID"];
  if ([pid isKindOfClass:[NSNumber class]]) result.holderPID = [pid intValue];
  // The lock key has shipped under both spellings.
  result.screenLocked =
      ChiaKeySecureInputBoolValue(
          [session objectForKey:@"CGSSessionScreenIsLocked"]) ||
      ChiaKeySecureInputBoolValue(
          [session objectForKey:@"kCGSSessionScreenIsLocked"]);
  result.onConsole = ChiaKeySecureInputBoolValue(
      [session objectForKey:@"kCGSSessionOnConsoleKey"]);
  return result;
}

static inline BOOL ChiaKeySecureInputPathIsLoginwindow(NSString *path) {
  return [[path lastPathComponent] isEqualToString:@"loginwindow"];
}

// loginwindow holding it is expected while the screen is locked or another
// user owns the console; only an unlocked session of ours counts as stuck.
static inline BOOL ChiaKeySecureInputIsStuck(ChiaKeySecureInputSession session,
                                             NSString *holderPath) {
  if (session.holderPID <= 0) return NO;
  if (session.screenLocked || !session.onConsole) return NO;
  return ChiaKeySecureInputPathIsLoginwindow(holderPath);
}

typedef enum {
  ChiaKeySecureInputWatchIdle = 0,
  ChiaKeySecureInputWatchSuspected,
  ChiaKeySecureInputWatchWarned,
} ChiaKeySecureInputWatchPhase;

typedef enum {
  ChiaKeySecureInputWatchNone = 0,
  ChiaKeySecureInputWatchScheduleConfirm,
  ChiaKeySecureInputWatchShowWarning,
  ChiaKeySecureInputWatchHideWarning,
} ChiaKeySecureInputWatchAction;

// One step per check. The warning shows once per stuck episode: dismissing it
// leaves the phase at Warned, so later unlocks do not nag again until a check
// sees the hold gone.
static inline ChiaKeySecureInputWatchAction ChiaKeySecureInputWatchAdvance(
    ChiaKeySecureInputWatchPhase *phase, BOOL stuck) {
  if (!stuck) {
    BOOL wasWarned = *phase == ChiaKeySecureInputWatchWarned;
    *phase = ChiaKeySecureInputWatchIdle;
    return wasWarned ? ChiaKeySecureInputWatchHideWarning
                     : ChiaKeySecureInputWatchNone;
  }

  switch (*phase) {
    case ChiaKeySecureInputWatchIdle:
      *phase = ChiaKeySecureInputWatchSuspected;
      return ChiaKeySecureInputWatchScheduleConfirm;
    case ChiaKeySecureInputWatchSuspected:
      *phase = ChiaKeySecureInputWatchWarned;
      return ChiaKeySecureInputWatchShowWarning;
    case ChiaKeySecureInputWatchWarned:
      return ChiaKeySecureInputWatchNone;
  }
  return ChiaKeySecureInputWatchNone;
}

// A lock (or a new unlock) restarts the look: a suspicion from before it says
// nothing about the session after it. A warning already shown stays shown.
static inline void ChiaKeySecureInputWatchRestart(
    ChiaKeySecureInputWatchPhase *phase) {
  if (*phase == ChiaKeySecureInputWatchSuspected)
    *phase = ChiaKeySecureInputWatchIdle;
}

#define kChiaKeySecureInputLeakFirstCheckDelay 0.3
#define kChiaKeySecureInputLeakPollInterval 1.0
// The Cmd+Tab that left the origin takes up to ~0.8s to show in the key clock,
// so the baseline is taken only on the second look away.
#define kChiaKeySecureInputLeakBaselineCheck 2
#define kChiaKeySecureInputLeakKeyTolerance 0.1

typedef struct {
  pid_t originPID;  // frontmost app when the hold was first seen
  int awayChecks;
  BOOL notified;
  NSTimeInterval keyBaseline;
} ChiaKeySecureInputLeakWatch;

typedef enum {
  ChiaKeySecureInputLeakStop = 0,
  ChiaKeySecureInputLeakContinue,
  ChiaKeySecureInputLeakNotify,
  // The user is back in the origin, where the hint has nothing left to say.
  ChiaKeySecureInputLeakHide,
} ChiaKeySecureInputLeakAction;

// loginwindow's hold is the warning panel's job.
static inline BOOL ChiaKeySecureInputIsHeldByApp(
    ChiaKeySecureInputSession session, NSString *holderPath) {
  if (session.holderPID <= 0) return NO;
  if (session.screenLocked || !session.onConsole) return NO;
  return !ChiaKeySecureInputPathIsLoginwindow(holderPath);
}

// A Chrome password field keeps the hold after Chrome leaves the front. The
// origin is normally the frontmost app when the hold is first seen, but that
// first look can come late: if the hold only shows up after the user has
// already switched away, the app they switched to would be taken for the
// origin and the hint would never fire. kCGSSessionSecureInputPID settles
// that case when it names a regular app other than the frontmost one (seen
// on macOS 27.2: Chrome's own pid while VS Code was in front), so
// holderAppPID, when set and not in front, overrides the remembered origin.
// Pass 0 when the holder is not a regular app. On systems where the pid
// follows the frontmost app instead, it never differs and nothing changes.
//
// lastKeyDownAt is uptime minus the system's key-age clock; it is compared
// rather than the age because the age never gets near zero during a hold,
// even mid-typing.
//
// The hint stays up for as long as the user is away from the origin, so
// Notify is answered by Hide (back in the origin) or Stop (hold released),
// and leaving the origin again re-arms it.
static inline ChiaKeySecureInputLeakAction ChiaKeySecureInputLeakAdvance(
    ChiaKeySecureInputLeakWatch *watch, BOOL held, pid_t frontPID,
    pid_t holderAppPID, NSTimeInterval lastKeyDownAt) {
  if (!held) {
    watch->originPID = 0;
    watch->awayChecks = 0;
    watch->notified = NO;
    watch->keyBaseline = 0;
    return ChiaKeySecureInputLeakStop;
  }
  if (frontPID <= 0) return ChiaKeySecureInputLeakContinue;
  if (holderAppPID > 0 && holderAppPID != frontPID &&
      holderAppPID != watch->originPID) {
    BOOL hadOrigin = watch->originPID != 0;
    BOOL wasNotified = watch->notified;
    watch->originPID = holderAppPID;
    watch->awayChecks = 0;
    watch->notified = NO;
    watch->keyBaseline = 0;
    // A hint naming the wrong app must come down before the right one goes up.
    if (wasNotified) return ChiaKeySecureInputLeakHide;
    if (!hadOrigin) return ChiaKeySecureInputLeakContinue;
  }
  if (watch->originPID == 0) {
    watch->originPID = frontPID;
    return ChiaKeySecureInputLeakContinue;
  }
  if (frontPID == watch->originPID) {
    watch->awayChecks = 0;
    if (watch->notified) {
      watch->notified = NO;
      return ChiaKeySecureInputLeakHide;
    }
    return ChiaKeySecureInputLeakContinue;
  }
  if (watch->notified) return ChiaKeySecureInputLeakContinue;
  watch->awayChecks++;
  if (watch->awayChecks < kChiaKeySecureInputLeakBaselineCheck)
    return ChiaKeySecureInputLeakContinue;
  if (watch->awayChecks == kChiaKeySecureInputLeakBaselineCheck) {
    watch->keyBaseline = lastKeyDownAt;
    return ChiaKeySecureInputLeakContinue;
  }
  if (lastKeyDownAt <= watch->keyBaseline + kChiaKeySecureInputLeakKeyTolerance)
    return ChiaKeySecureInputLeakContinue;
  watch->notified = YES;
  return ChiaKeySecureInputLeakNotify;
}

// osascript's "User canceled." (-128) means the logout dialog came up and the
// user said no, which is not a failure to report.
static inline BOOL ChiaKeyLogoutRequestSucceeded(int status, NSString *output) {
  if (status == 0) return YES;
  return output && [output rangeOfString:@"(-128)"].location != NSNotFound;
}

#endif  // CHIAKEY_SECURE_INPUT_WATCH_H_
