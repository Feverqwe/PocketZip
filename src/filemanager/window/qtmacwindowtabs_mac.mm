#include "filemanager/window/qtmacwindowtabs.h"

#import <AppKit/AppKit.h>
#include <QAction>
#include <QPointer>
#include <QWidget>
#include <QWindow>
#import <objc/runtime.h>

@interface PocketZipTabResponder : NSResponder {
  @public
    QPointer<QAction> newTab;
}
@end

@implementation PocketZipTabResponder
- (void)newWindowForTab:(id)sender {
    Q_UNUSED(sender);
    if (newTab)
        newTab->trigger();
}
@end

namespace {
NSWindow *NativeWindow(QWidget &widget) {
    return reinterpret_cast<NSView *>(widget.winId()).window;
}
} // namespace

void QtConfigureMacWindowTabs(QWidget &widget, QAction &newTab) {
    NSWindow *window = NativeWindow(widget);
    window.tabbingIdentifier = @"PocketZip.Workspace";
    window.tabbingMode = NSWindowTabbingModeAutomatic;
    auto *responder = [[PocketZipTabResponder alloc] init];
    responder->newTab = &newTab;
    responder.nextResponder = window.nextResponder;
    window.nextResponder = responder;
    // Keep Qt's window delegate and retain the extra responder with the window.
    static char responderKey;
    objc_setAssociatedObject(window, &responderKey, responder, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
#if !__has_feature(objc_arc)
    [responder release];
#endif
}

void QtSetMacWindowTabTitle(QWidget &widget, const QString &title) {
    if (!widget.windowHandle())
        return;
    NativeWindow(widget).tab.title = title.toNSString();
}

void QtAddMacWindowTab(QWidget &source, QWidget &tab) {
    NSWindow *parent = NativeWindow(source);
    NSWindow *child = NativeWindow(tab);
    if (!parent || !child)
        return;
    if (![parent.tabbedWindows containsObject:child])
        [parent addTabbedWindow:child ordered:NSWindowAbove];
    [child makeKeyAndOrderFront:nil];
}

void QtKeepMacWindowSeparateOnShow(QWidget &widget) {
    NativeWindow(widget).tabbingMode = NSWindowTabbingModeDisallowed;
    QObject::connect(
        widget.windowHandle(), &QWindow::visibleChanged, &widget,
        [&widget](bool visible) {
            if (visible)
                NativeWindow(widget).tabbingMode = NSWindowTabbingModeAutomatic;
        },
        Qt::ConnectionType(Qt::QueuedConnection | Qt::SingleShotConnection));
}
