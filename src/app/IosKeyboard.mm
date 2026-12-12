// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The iPad's on-screen keyboard (app/SoftKeyboard.h): where its top is, so a floating window's field can be lifted above it,
// and no Scribble on SDL's hidden text field, so an Apple Pencil tap on a field brings the keyboard as a finger's does.
#include "app/SoftKeyboard.h"

#include <SDL3/SDL.h>

#import <UIKit/UIKit.h>

@interface SFKeyboardWatch : NSObject <UIScribbleInteractionDelegate>
@property(nonatomic) CGRect frame; // the keyboard's end frame in screen coordinates; empty while hidden
@end

@implementation SFKeyboardWatch
- (instancetype)init {
    if ((self = [super init])) {
        NSNotificationCenter* nc = NSNotificationCenter.defaultCenter;
        [nc addObserver:self selector:@selector(changed:) name:UIKeyboardWillChangeFrameNotification object:nil];
        [nc addObserver:self selector:@selector(hidden:) name:UIKeyboardWillHideNotification object:nil];
    }
    return self;
}
- (void)changed:(NSNotification*)note {
    self.frame = [note.userInfo[UIKeyboardFrameEndUserInfoKey] CGRectValue];
}
- (void)hidden:(NSNotification*)note {
    self.frame = CGRectZero;
}
// Nothing is ever handwritten into SDL's field (it is hidden): no Scribble, so iPadOS shows the keyboard for a Pencil tap.
- (BOOL)scribbleInteraction:(UIScribbleInteraction*)interaction shouldBeginAtLocation:(CGPoint)location {
    return NO;
}
@end

static SFKeyboardWatch* watch() {
    static SFKeyboardWatch* w = [SFKeyboardWatch new];
    return w;
}

static UIWindow* uiWindow(SDL_Window* window) {
    return (__bridge UIWindow*)SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_UIKIT_WINDOW_POINTER, nullptr);
}

namespace sf::softkb {

float iosKeyboardTopPoints(SDL_Window* window) {
    UIWindow* w = uiWindow(window);
    const CGRect f = watch().frame;
    if (!w || CGRectIsEmpty(f)) return 0.0f;
    const CGRect in = [w convertRect:f fromCoordinateSpace:w.screen.coordinateSpace];
    const CGFloat height = w.bounds.size.height;
    if (in.origin.y >= height || CGRectGetMaxY(in) < height - 1.0) return 0.0f; // off screen, or floating (it covers no bottom edge)
    return float(std::max<CGFloat>(in.origin.y, 0.0));
}

void iosTextFieldNoScribble(SDL_Window* window) {
    UIWindow* w = uiWindow(window);
    UIView* root = w.rootViewController.view;
    if (!root) return;
    for (UIView* v in root.subviews) {
        if (![v isKindOfClass:UITextField.class]) continue;
        bool has = false;
        for (id<UIInteraction> i in v.interactions)
            if ([(NSObject*)i isKindOfClass:UIScribbleInteraction.class]) has = true;
        if (!has) [v addInteraction:[[UIScribbleInteraction alloc] initWithDelegate:watch()]];
    }
}

} // namespace sf::softkb
