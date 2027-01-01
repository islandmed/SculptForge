// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The iPad's Open dialog (NativeDialog.cpp; SDL has none on iPadOS): the system's document picker, which hands back copies
// of the chosen files. Each copy is moved into the app's own storage (Library/Application Support/SculptForge/Opened), so a
// recent file still opens after iPadOS clears its temporary folder. Saving needs no picker: Documents (dialogs::iosDocumentsDir),
// which the Files app shows as "On My iPad > SculptForge".
#include "app/NativeDialog.h"
#include "app/PickedFile.h"

#import <UIKit/UIKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

@interface SFDocumentPickerDelegate : NSObject <UIDocumentPickerDelegate>
@property(nonatomic) SDL_DialogFileCallback callback;
@property(nonatomic) void* userdata;
@end

// SDL swaps the view during a return from another app, after the last event the loop sees: a loop that sleeps in
// SDL_WaitEvent would keep the wrong view until the next touch. This watches the view's frame and puts it right a runloop turn
// later (outside SDL's own setter), whether or not the app is awake.
@interface SFViewFitObserver : NSObject
@property(nonatomic, copy) void (^fit)(void);
@property(nonatomic, strong) UIView* view;
@end

@implementation SFViewFitObserver
- (void)observeValueForKeyPath:(NSString*)keyPath ofObject:(id)object change:(NSDictionary*)change context:(void*)context {
    dispatch_async(dispatch_get_main_queue(), self.fit);
}
@end

static SFViewFitObserver* g_fitObserver = nil;
static SFDocumentPickerDelegate* g_pending = nil; // (the picker holds its delegate weakly: kept here until it answers)

// The callback gets the kept copies, or an empty list for a cancel (as SDL's dialogs do).
static void answer(SFDocumentPickerDelegate* d, const std::vector<std::string>& paths) {
    std::vector<const char*> list;
    for (const std::string& p : paths) list.push_back(p.c_str());
    list.push_back(nullptr);
    d.callback(d.userdata, list.data(), -1);
    g_pending = nil;
}

@implementation SFDocumentPickerDelegate
- (void)documentPicker:(UIDocumentPickerViewController*)controller didPickDocumentsAtURLs:(NSArray<NSURL*>*)urls {
    NSFileManager* fm = NSFileManager.defaultManager;
    NSURL* support = [[fm URLsForDirectory:NSApplicationSupportDirectory inDomains:NSUserDomainMask] firstObject];
    NSURL* dir = [support URLByAppendingPathComponent:@"SculptForge/Opened" isDirectory:YES];
    [fm createDirectoryAtURL:dir withIntermediateDirectories:YES attributes:nil error:nil];
    std::vector<std::string> paths;
    for (NSURL* url in urls) {
        if (!url.fileURL) continue;
        // (first beside the kept files, then under its name by the rule Android uses too: never over a project saved since)
        const std::string incoming = [dir URLByAppendingPathComponent:@(sf::dialogs::kPickedIncoming)].path.UTF8String;
        [fm removeItemAtPath:@(incoming.c_str()) error:nil];
        NSError* error = nil;
        if (![fm moveItemAtURL:url toURL:[NSURL fileURLWithPath:@(incoming.c_str())] error:&error] &&
            ![fm copyItemAtURL:url toURL:[NSURL fileURLWithPath:@(incoming.c_str())] error:&error]) {
            SDL_Log("Couldn't keep %s: %s", url.path.UTF8String, error.localizedDescription.UTF8String);
            sf::dialogs::setPickedNote(sf::dialogs::kPickedUnread);
            continue;
        }
        const sf::dialogs::KeptFile kept =
            sf::dialogs::keepPicked(incoming, dir.path.UTF8String, url.lastPathComponent.precomposedStringWithCanonicalMapping.UTF8String, paths);
        if (kept.path.empty()) {
            [fm removeItemAtPath:@(incoming.c_str()) error:nil];
            sf::dialogs::setPickedNote(sf::dialogs::kPickedUnread);
            continue;
        }
        if (kept.note) sf::dialogs::setPickedNote(kept.note);
        paths.push_back(kept.path);
    }
    answer(self, paths);
}
- (void)documentPickerWasCancelled:(UIDocumentPickerViewController*)controller {
    answer(self, {});
}
@end

namespace sf::dialogs {

std::string iosDocumentsDir() {
    NSURL* docs = [[NSFileManager.defaultManager URLsForDirectory:NSDocumentDirectory inDomains:NSUserDomainMask] firstObject];
    return docs ? std::string(docs.path.UTF8String) : std::string();
}

// Asks the window's scene to turn to portrait or landscape (iPadOS 16: a geometry update, as if the iPad were turned). The
// simulator job uses it (ios-sim-shots.sh: SF_IOS_TURN), because a simulator has no turning from a script. The turn comes back
// as SDL's resize events like any other.
void iosRequestOrientation(SDL_Window* window, bool portrait) {
    UIWindow* uiWindow = window ? (__bridge UIWindow*)SDL_GetPointerProperty(SDL_GetWindowProperties(window),
                                                                             SDL_PROP_WINDOW_UIKIT_WINDOW_POINTER, nullptr)
                                : nil;
    UIWindowScene* scene = uiWindow.windowScene;
    if (!scene) {
        SDL_Log("turn: no window scene");
        return;
    }
    UIWindowSceneGeometryPreferencesIOS* preferences = [[UIWindowSceneGeometryPreferencesIOS alloc]
        initWithInterfaceOrientations:portrait ? UIInterfaceOrientationMaskPortrait : UIInterfaceOrientationMaskLandscape];
    [scene requestGeometryUpdateWithPreferences:preferences
                                   errorHandler:^(NSError* error) {
                                       SDL_Log("turn: %s", error.localizedDescription.UTF8String);
                                   }];
}

// SDL keeps its view as big as the UIWindow, except when UIKit_ComputeViewFrame (run again by the keyboard, a fullscreen change,
// a status bar change) believes the interface orientation disagrees with the window's shape (an old iOS 10 workaround; the
// orientation it reads, UIApplication.statusBarOrientation, is Unknown from iOS 27): it then swaps the width and the height. After
// the app was minimised and brought back the view becomes the portrait shape (1024x1366 pt) in the top-left corner of a landscape
// window, the rest black. The window's own bounds are the truth: the view's size is put back to them (its offset stays: SDL
// lifts the view for the keyboard with it). The view's parent is a UIDropShadowView, not the window. true: the view was the wrong size.
static bool fitViewTo(UIWindow* uiWindow) {
    UIView* view = uiWindow.rootViewController.view;
    const CGSize want = uiWindow.bounds.size;
    if (!view || view.window != uiWindow || want.width < 1.0 || want.height < 1.0) return false;
    if (UIApplication.sharedApplication.applicationState == UIApplicationStateBackground) return false; // (no GL while hidden)
    const CGRect frame = view.frame;
    if (std::abs(frame.size.width - want.width) < 0.5 && std::abs(frame.size.height - want.height) < 0.5) return false;
    SDL_Log("view frame %.0fx%.0f at %.0f,%.0f, window %.0fx%.0f: the view is set back to the window's size", frame.size.width,
            frame.size.height, frame.origin.x, frame.origin.y, want.width, want.height);
    view.frame = CGRectMake(frame.origin.x, frame.origin.y, want.width, want.height);
    [view setNeedsLayout];
    [view layoutIfNeeded]; // (the drawable is resized now, SDL sends the resize event)
    return true;
}

bool iosFitViewToWindow(SDL_Window* window) {
    UIWindow* uiWindow = window ? (__bridge UIWindow*)SDL_GetPointerProperty(SDL_GetWindowProperties(window),
                                                                             SDL_PROP_WINDOW_UIKIT_WINDOW_POINTER, nullptr)
                                : nil;
    if (!uiWindow) return false;
    UIView* view = uiWindow.rootViewController.view;
    if (view && (!g_fitObserver || g_fitObserver.view != view)) { // (SDL replaces the view when a window gets a new GL context)
        if (g_fitObserver) {
            [g_fitObserver.view removeObserver:g_fitObserver forKeyPath:@"frame"];
            [g_fitObserver.view removeObserver:g_fitObserver forKeyPath:@"bounds"];
        }
        g_fitObserver = [SFViewFitObserver new];
        __weak UIWindow* weakWindow = uiWindow;
        g_fitObserver.fit = ^{
            if (UIWindow* w = weakWindow) fitViewTo(w);
        };
        g_fitObserver.view = view;
        [view addObserver:g_fitObserver forKeyPath:@"frame" options:0 context:nullptr];
        [view addObserver:g_fitObserver forKeyPath:@"bounds" options:0 context:nullptr];
    }
    return fitViewTo(uiWindow);
}

void iosOpenFile(SDL_DialogFileCallback callback, void* userdata, SDL_Window* window, const SDL_DialogFileFilter* filters,
                 int nfilters, bool allowMany) {
    // The filters' extensions as content types ("sfproj;obj" -> two); "*" or none: any file.
    NSMutableArray<UTType*>* types = [NSMutableArray array];
    for (int i = 0; filters && i < nfilters; ++i) {
        const std::string pattern = filters[i].pattern ? filters[i].pattern : "*";
        size_t at = 0;
        while (at <= pattern.size()) {
            const size_t end = std::min(pattern.find(';', at), pattern.size());
            const std::string ext = pattern.substr(at, end - at);
            if (ext == "*") [types addObject:UTTypeItem];
            else if (!ext.empty())
                if (UTType* t = [UTType typeWithFilenameExtension:[NSString stringWithUTF8String:ext.c_str()]]) [types addObject:t];
            at = end + 1;
        }
    }
    if (types.count == 0) [types addObject:UTTypeItem];
    UIWindow* uiWindow = window ? (__bridge UIWindow*)SDL_GetPointerProperty(SDL_GetWindowProperties(window),
                                                                             SDL_PROP_WINDOW_UIKIT_WINDOW_POINTER, nullptr)
                                : nil;
    UIViewController* top = uiWindow.rootViewController;
    while (top.presentedViewController) top = top.presentedViewController;
    if (!top || g_pending) { // (no window to show it on, or one already open)
        SDL_SetError("no document picker now");
        callback(userdata, nullptr, -1);
        return;
    }
    SFDocumentPickerDelegate* d = [SFDocumentPickerDelegate new];
    d.callback = callback;
    d.userdata = userdata;
    g_pending = d;
    UIDocumentPickerViewController* picker = [[UIDocumentPickerViewController alloc] initForOpeningContentTypes:types asCopy:YES];
    picker.allowsMultipleSelection = allowMany;
    picker.delegate = d;
    [top presentViewController:picker animated:YES completion:nil];
}

} // namespace sf::dialogs
