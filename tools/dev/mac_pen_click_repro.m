// Build on a Mac next to a static SDL3 build: clang -std=c++17 -x objective-c++ mac_pen_click_repro.m -x none -I<SDL>/include <SDL build>/libSDL3.a
//   -framework Cocoa -framework IOKit -framework CoreVideo -framework CoreAudio -framework AudioToolbox -framework Metal -framework QuartzCore
//   -framework ForceFeedback -framework GameController -framework CoreHaptics -framework Carbon -framework CoreMedia -framework AVFoundation
//   -framework UniformTypeIdentifiers -framework CoreServices -lc++ -liconv   (plain SDL 3.2.30: the tagged click makes no mouse down)
// #275 repro: an SDL window; its view gets a left click as a plain mouse event, then as a mouse event tagged as a tablet
// point event (what a Wacom driver sends) with no pen registered (no proximity-in), then plain again.
// Prints how many SDL mouse button downs and pen events SDL made of them.
#import <Cocoa/Cocoa.h>
#import <objc/runtime.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <initializer_list>

@interface TabletTagged : NSObject
@end
@implementation TabletTagged // (the class a real left-click event is switched to: only what SDL asks for differs)
- (NSEventSubtype)subtype { return NSEventSubtypeTabletPoint; }
- (NSUInteger)deviceID { return 7; }
- (NSUInteger)pointingDeviceID { return 3; }
@end

static void click(NSWindow* win, NSView* view, bool tagged, int n) {
    for (int d = 1; d >= 0; d--) {
        NSPoint p = NSMakePoint(200, 150);
        NSEvent* e = [NSEvent mouseEventWithType:d ? NSEventTypeLeftMouseDown : NSEventTypeLeftMouseUp
                                        location:p modifierFlags:0 timestamp:[NSProcessInfo processInfo].systemUptime
                                    windowNumber:win.windowNumber context:nil eventNumber:n clickCount:1 pressure:1];
        if (tagged) {
            Class c = object_getClass(e);
            Class sub = objc_allocateClassPair(c, "TabletTaggedEvent", 0);
            if (sub) {
                for (SEL s : {@selector(subtype), @selector(deviceID), @selector(pointingDeviceID)}) {
                    Method m = class_getInstanceMethod([TabletTagged class], s);
                    class_addMethod(sub, s, method_getImplementation(m), method_getTypeEncoding(m));
                }
                objc_registerClassPair(sub);
            } else sub = objc_getClass("TabletTaggedEvent");
            object_setClass(e, sub);
        }
        if (d) [view mouseDown:e]; else [view mouseUp:e];
    }
}

int main(void) {
    SDL_SetHint(SDL_HINT_PEN_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_PEN_TOUCH_EVENTS, "0");
    SDL_Init(SDL_INIT_VIDEO);
    SDL_Window* w = SDL_CreateWindow("repro", 400, 300, 0);
    for (int i = 0; i < 50; i++) { SDL_PumpEvents(); SDL_Delay(20); }
    NSWindow* win = (__bridge NSWindow*)SDL_GetPointerProperty(SDL_GetWindowProperties(w), SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, NULL);
    NSView* view = win.contentView;
    const char* names[] = {"plain click", "tablet-tagged click, no pen registered", "plain click again"};
    for (int step = 0; step < 3; step++) {
        SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
        click(win, view, step == 1, step + 1);
        for (int i = 0; i < 20; i++) { SDL_PumpEvents(); SDL_Delay(5); }
        int downs = 0, pens = 0; SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) downs++;
            if (e.type >= SDL_EVENT_PEN_PROXIMITY_IN && e.type <= SDL_EVENT_PEN_AXIS) pens++;
        }
        printf("%-42s mouse button downs: %d, pen events: %d\n", names[step], downs, pens);
    }
    return 0;
}
