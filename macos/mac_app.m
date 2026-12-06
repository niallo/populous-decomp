#import <Cocoa/Cocoa.h>
#import <AudioToolbox/AudioToolbox.h>
#import <pthread.h>
#import <stdint.h>
#import <string.h>

/* Game entry point (renamed from main() in staged amiga_sys.c) */
extern int populous_main(int argc, char **argv);

/* Input setters in hal_macos.c */
extern void mac_set_mouse(int x, int y, int left, int right);
extern void mac_set_shift(int down);
extern void mac_push_key(int inkey_val, int asc_val);
extern void mac_set_speed(int ms);

/* ========================================================================= */
/* Real-time 4-Channel Amiga Paula AudioUnit Mixer (44100 Hz Stereo Float32) */
/* ========================================================================= */

#define AUDIO_RATE   44100.0
#define PAULA_CLOCK  3546895.0

typedef struct {
    const int8_t *data;
    int len;
    double pos;
    double step;
    float vol;
    int cycles_left;
    int playing;
} PaulaChannel;

static PaulaChannel g_paula[4];
static pthread_mutex_t g_audio_mtx = PTHREAD_MUTEX_INITIALIZER;
static volatile int g_muted = 0;
static AudioComponentInstance g_audio_unit = NULL;

static OSStatus paula_render_cb(
    void *inRefCon,
    AudioUnitRenderActionFlags *ioActionFlags,
    const AudioTimeStamp *inTimeStamp,
    UInt32 inBusNumber,
    UInt32 inNumberFrames,
    AudioBufferList *ioData
) {
    (void)inRefCon; (void)ioActionFlags; (void)inTimeStamp; (void)inBusNumber;

    float *outL = (float *)ioData->mBuffers[0].mData;
    float *outR = (ioData->mNumberBuffers > 1)
                    ? (float *)ioData->mBuffers[1].mData
                    : outL;

    memset(outL, 0, inNumberFrames * sizeof(float));
    if (outR != outL) {
        memset(outR, 0, inNumberFrames * sizeof(float));
    }

    if (g_muted) return noErr;

    pthread_mutex_lock(&g_audio_mtx);
    for (int ch = 0; ch < 4; ch++) {
        PaulaChannel *c = &g_paula[ch];
        if (!c->playing || !c->data || c->len <= 0) continue;

        /* Authentic Amiga Paula stereo split (softened for headphones) */
        float panL = (ch == 0 || ch == 3) ? 0.80f : 0.35f;
        float panR = (ch == 0 || ch == 3) ? 0.35f : 0.80f;
        float gain = c->vol * 0.30f;

        for (UInt32 i = 0; i < inNumberFrames; i++) {
            int idx = (int)c->pos;
            if (idx >= c->len) {
                if (c->cycles_left > 1) {
                    c->cycles_left--;
                    c->pos -= (double)c->len;
                    idx = (int)c->pos;
                    if (idx < 0 || idx >= c->len) idx = 0;
                } else {
                    c->playing = 0;
                    break;
                }
            }
            float s = ((float)c->data[idx] / 128.0f) * gain;
            outL[i] += s * panL;
            if (outR != outL) outR[i] += s * panR;
            c->pos += c->step;
        }
    }
    pthread_mutex_unlock(&g_audio_mtx);

    /* Soft clip */
    for (UInt32 i = 0; i < inNumberFrames; i++) {
        if (outL[i] > 0.95f) outL[i] = 0.95f;
        if (outL[i] < -0.95f) outL[i] = -0.95f;
        if (outR != outL) {
            if (outR[i] > 0.95f) outR[i] = 0.95f;
            if (outR[i] < -0.95f) outR[i] = -0.95f;
        }
    }
    return noErr;
}

static void init_core_audio(void) {
    AudioComponentDescription desc = {0};
    desc.componentType = kAudioUnitType_Output;
    desc.componentSubType = kAudioUnitSubType_DefaultOutput;
    desc.componentManufacturer = kAudioUnitManufacturer_Apple;

    AudioComponent comp = AudioComponentFindNext(NULL, &desc);
    if (!comp) return;
    if (AudioComponentInstanceNew(comp, &g_audio_unit) != noErr) return;

    AudioStreamBasicDescription fmt = {0};
    fmt.mSampleRate = AUDIO_RATE;
    fmt.mFormatID = kAudioFormatLinearPCM;
    fmt.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsNonInterleaved;
    fmt.mBytesPerPacket = sizeof(float);
    fmt.mFramesPerPacket = 1;
    fmt.mBytesPerFrame = sizeof(float);
    fmt.mChannelsPerFrame = 2;
    fmt.mBitsPerChannel = 32;

    AudioUnitSetProperty(g_audio_unit, kAudioUnitProperty_StreamFormat,
                         kAudioUnitScope_Input, 0, &fmt, sizeof(fmt));

    AURenderCallbackStruct cb = { paula_render_cb, NULL };
    AudioUnitSetProperty(g_audio_unit, kAudioUnitProperty_SetRenderCallback,
                         kAudioUnitScope_Input, 0, &cb, sizeof(cb));

    AudioUnitInitialize(g_audio_unit);
    AudioOutputUnitStart(g_audio_unit);
}

static void shutdown_core_audio(void) {
    if (g_audio_unit) {
        AudioOutputUnitStop(g_audio_unit);
        AudioUnitUninitialize(g_audio_unit);
        AudioComponentInstanceDispose(g_audio_unit);
        g_audio_unit = NULL;
    }
}

void mac_audio_play(int chan, const int8_t *data, int len, int period, int vol, int cycles) {
    if (chan < 0 || chan > 3 || !data || len <= 0 || period <= 0 || vol <= 0)
        return;
    double paula_rate = PAULA_CLOCK / (double)period;
    if (paula_rate < 400.0) paula_rate = 400.0;
    if (paula_rate > 64000.0) paula_rate = 64000.0;

    pthread_mutex_lock(&g_audio_mtx);
    PaulaChannel *c = &g_paula[chan];
    c->data = data;
    c->len = len;
    c->pos = 0.0;
    c->step = paula_rate / AUDIO_RATE;
    c->vol = (float)vol / 64.0f;
    c->cycles_left = (cycles > 0) ? cycles : 1;
    c->playing = 1;
    pthread_mutex_unlock(&g_audio_mtx);
}

void mac_audio_stop(int chan) {
    if (chan < 0 || chan > 3) return;
    pthread_mutex_lock(&g_audio_mtx);
    g_paula[chan].playing = 0;
    pthread_mutex_unlock(&g_audio_mtx);
}

int mac_audio_done(int chan) {
    if (chan < 0 || chan > 3) return 1;
    pthread_mutex_lock(&g_audio_mtx);
    int done = !g_paula[chan].playing;
    pthread_mutex_unlock(&g_audio_mtx);
    return done;
}

/* ========================================================================= */
/* Shared Framebuffer & App State                                            */
/* ========================================================================= */

static uint32_t g_front_fb[320 * 200];
static pthread_mutex_t g_fb_mtx = PTHREAD_MUTEX_INITIALIZER;
static volatile int g_quit = 0;

int mac_should_quit(void) {
    return g_quit;
}

@class PopulousView;
@class PopulousAppDelegate;

static PopulousView *g_game_view = nil;
static PopulousAppDelegate *g_delegate = nil;

/* ========================================================================= */
/* PopulousView: Crisp CoreGraphics 320x200 Display + Mouse/Keyboard         */
/* ========================================================================= */

@interface PopulousView : NSView {
    CGColorSpaceRef _cs;
    BOOL _scanlines;
    BOOL _cursorHidden;
    int _leftDown;
    int _rightDown;
    int _lastX;
    int _lastY;
}
@property (nonatomic) BOOL scanlines;
@end

@implementation PopulousView
@synthesize scanlines = _scanlines;

- (instancetype)initWithFrame:(NSRect)frame {
    self = [super initWithFrame:frame];
    if (self) {
        _cs = CGColorSpaceCreateDeviceRGB();
        _scanlines = NO;
        _cursorHidden = NO;
        _leftDown = 0;
        _rightDown = 0;
        _lastX = 160;
        _lastY = 100;
        self.wantsLayer = YES;
    }
    return self;
}

- (void)dealloc {
    if (_cursorHidden) [NSCursor unhide];
    if (_cs) CGColorSpaceRelease(_cs);
    [super dealloc];
}

- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)isOpaque { return YES; }

- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    for (NSTrackingArea *ta in self.trackingAreas) {
        [self removeTrackingArea:ta];
    }
    NSTrackingAreaOptions opts = NSTrackingMouseEnteredAndExited
                               | NSTrackingMouseMoved
                               | NSTrackingActiveInKeyWindow
                               | NSTrackingInVisibleRect;
    NSTrackingArea *area = [[NSTrackingArea alloc] initWithRect:self.bounds
                                                        options:opts
                                                          owner:self
                                                       userInfo:nil];
    [self addTrackingArea:area];
    [area release];
}

- (NSRect)gameRect {
    /* Maintain 320:200 (16:10) aspect ratio inside a subtle bezel padding */
    NSRect b = NSInsetRect(self.bounds, 14.0, 14.0);
    if (b.size.width < 10 || b.size.height < 10) return self.bounds;
    CGFloat targetAspect = 320.0 / 200.0;
    CGFloat w = b.size.width;
    CGFloat h = w / targetAspect;
    if (h > b.size.height) {
        h = b.size.height;
        w = h * targetAspect;
    }
    CGFloat x = b.origin.x + floor((b.size.width - w) * 0.5);
    CGFloat y = b.origin.y + floor((b.size.height - h) * 0.5);
    return NSMakeRect(x, y, floor(w), floor(h));
}

- (void)drawRect:(NSRect)dirtyRect {
    (void)dirtyRect;
    CGContextRef ctx = [[NSGraphicsContext currentContext] CGContext];
    NSRect bounds = self.bounds;

    /* Dark recessed studio background */
    CGContextSetRGBFillColor(ctx, 0.06, 0.065, 0.08, 1.0);
    CGContextFillRect(ctx, bounds);

    NSRect gr = [self gameRect];

    /* Outer chrome bezel + soft glow border */
    NSRect bezel = NSInsetRect(gr, -4.0, -4.0);
    CGPathRef bezelPath = CGPathCreateWithRoundedRect(bezel, 6.0, 6.0, NULL);
    CGContextSaveGState(ctx);
    CGContextSetShadowWithColor(ctx, CGSizeMake(0, -4), 18.0,
                                [[NSColor colorWithCalibratedWhite:0.0 alpha:0.85] CGColor]);
    CGContextSetRGBFillColor(ctx, 0.14, 0.15, 0.19, 1.0);
    CGContextAddPath(ctx, bezelPath);
    CGContextFillPath(ctx);
    CGContextRestoreGState(ctx);

    CGContextSetRGBStrokeColor(ctx, 0.30, 0.33, 0.42, 0.85);
    CGContextSetLineWidth(ctx, 1.0);
    CGContextAddPath(ctx, bezelPath);
    CGContextStrokePath(ctx);
    CGPathRelease(bezelPath);

    /* Copy framebuffer safely & draw with nearest-neighbor crisp pixels */
    uint32_t local_fb[320 * 200];
    pthread_mutex_lock(&g_fb_mtx);
    memcpy(local_fb, g_front_fb, sizeof(local_fb));
    pthread_mutex_unlock(&g_fb_mtx);

    CGDataProviderRef prov = CGDataProviderCreateWithData(NULL, local_fb, sizeof(local_fb), NULL);
    CGImageRef img = CGImageCreate(
        320, 200, 8, 32, 320 * 4, _cs,
        kCGBitmapByteOrder32Big | kCGImageAlphaNoneSkipLast,
        prov, NULL, false, kCGRenderingIntentDefault
    );

    CGContextSaveGState(ctx);
    CGContextSetInterpolationQuality(ctx, kCGInterpolationNone);
    CGContextDrawImage(ctx, gr, img);

    /* Optional subtle Amiga 1084S CRT scanlines */
    if (_scanlines && gr.size.height >= 400.0) {
        CGContextSetRGBFillColor(ctx, 0.0, 0.0, 0.0, 0.22);
        CGFloat step = gr.size.height / 200.0;
        for (int row = 0; row < 200; row++) {
            CGFloat y = gr.origin.y + row * step;
            CGContextFillRect(ctx, CGRectMake(gr.origin.x, y, gr.size.width, step * 0.32));
        }
    }
    CGContextRestoreGState(ctx);

    CGImageRelease(img);
    CGDataProviderRelease(prov);
}

- (void)updateCursorVisibilityForPoint:(NSPoint)pt {
    BOOL inside = NSPointInRect(pt, [self gameRect]);
    if (inside && !_cursorHidden) {
        [NSCursor hide];
        _cursorHidden = YES;
    } else if (!inside && _cursorHidden) {
        [NSCursor unhide];
        _cursorHidden = NO;
    }
}

- (void)updateMouseFromEvent:(NSEvent *)ev {
    NSPoint pt = [self convertPoint:ev.locationInWindow fromView:nil];
    [self updateCursorVisibilityForPoint:pt];
    NSRect gr = [self gameRect];
    if (gr.size.width > 0 && gr.size.height > 0) {
        double nx = (pt.x - gr.origin.x) / gr.size.width;
        /* NSView origin is bottom-left; Populous origin is top-left */
        double ny = 1.0 - ((pt.y - gr.origin.y) / gr.size.height);
        int gx = (int)(nx * 320.0);
        int gy = (int)(ny * 200.0);
        if (gx < 0) gx = 0;
        if (gx > 319) gx = 319;
        if (gy < 0) gy = 0;
        if (gy > 199) gy = 199;
        _lastX = gx;
        _lastY = gy;
    }
    mac_set_mouse(_lastX, _lastY, _leftDown, _rightDown);
}

- (void)mouseEntered:(NSEvent *)ev { [self updateMouseFromEvent:ev]; }
- (void)mouseExited:(NSEvent *)ev {
    (void)ev;
    if (_cursorHidden) {
        [NSCursor unhide];
        _cursorHidden = NO;
    }
}
- (void)mouseMoved:(NSEvent *)ev { [self updateMouseFromEvent:ev]; }
- (void)mouseDragged:(NSEvent *)ev { [self updateMouseFromEvent:ev]; }
- (void)rightMouseDragged:(NSEvent *)ev { [self updateMouseFromEvent:ev]; }

- (void)mouseDown:(NSEvent *)ev {
    [self.window makeFirstResponder:self];
    _leftDown = 1;
    [self updateMouseFromEvent:ev];
}
- (void)mouseUp:(NSEvent *)ev {
    _leftDown = 0;
    [self updateMouseFromEvent:ev];
}
- (void)rightMouseDown:(NSEvent *)ev {
    [self.window makeFirstResponder:self];
    _rightDown = 1;
    [self updateMouseFromEvent:ev];
}
- (void)rightMouseUp:(NSEvent *)ev {
    _rightDown = 0;
    [self updateMouseFromEvent:ev];
}

- (void)flagsChanged:(NSEvent *)ev {
    BOOL sh = (ev.modifierFlags & NSEventModifierFlagShift) != 0;
    mac_set_shift(sh ? 1 : 0);
}

- (void)keyDown:(NSEvent *)ev {
    /* Let Command shortcuts pass through to the macOS menu bar */
    if (ev.modifierFlags & NSEventModifierFlagCommand) {
        [super keyDown:ev];
        return;
    }
    unsigned short kc = ev.keyCode;
    switch (kc) {
        case 126: mac_push_key(0x83, 0x0C); return; /* Up */
        case 125: mac_push_key(0xC3, 0x0D); return; /* Down */
        case 123: mac_push_key(0xA5, 0x0E); return; /* Left */
        case 124: mac_push_key(0xA1, 0x0F); return; /* Right */
        case 36:
        case 76:  mac_push_key(0x77, 0x0D); return; /* Return / Enter */
        case 51:  mac_push_key(0x7D, 0x08); return; /* Backspace */
        case 53:  mac_push_key(0x75, 0x1B); return; /* Escape */
        case 117: mac_push_key(0x73, 0x7F); return; /* Forward Delete */
        default: break;
    }
    NSString *chars = ev.characters;
    if (chars.length == 1) {
        unichar ch = [chars characterAtIndex:0];
        if (ch >= 32 && ch < 127) {
            mac_push_key(0xFF, (int)ch);
        }
    }
}

@end

/* ========================================================================= */
/* PopulousAppDelegate: Native macOS Window Chrome, Toolbar, Status Bar      */
/* ========================================================================= */

@interface PopulousAppDelegate : NSObject <NSApplicationDelegate, NSWindowDelegate, NSToolbarDelegate> {
    NSWindow *_window;
    PopulousView *_view;
    NSTextField *_statusLeft;
    NSTextField *_statusRight;
    NSSegmentedControl *_speedSeg;
    NSButton *_muteBtn;
    NSButton *_crtBtn;
    pthread_t _gameThread;
}
- (void)updateStatusGood:(long)good evil:(long)evil paused:(int)paused;
@end

static void *game_thread_entry(void *arg) {
    (void)arg;
    char *argv[] = { "populous", "0", NULL };
    populous_main(2, argv);
    return NULL;
}

@implementation PopulousAppDelegate

- (void)setupMainMenu {
    NSMenu *menubar = [[NSMenu alloc] init];
    [NSApp setMainMenu:menubar];

    /* App menu */
    NSMenuItem *appItem = [[NSMenuItem alloc] init];
    [menubar addItem:appItem];
    NSMenu *appMenu = [[NSMenu alloc] initWithTitle:@"Populous"];
    [appMenu addItemWithTitle:@"About Populous" action:@selector(orderFrontStandardAboutPanel:) keyEquivalent:@""];
    [appMenu addItem:[NSMenuItem separatorItem]];
    [appMenu addItemWithTitle:@"Quit Populous" action:@selector(terminate:) keyEquivalent:@"q"];
    [appItem setSubmenu:appMenu];

    /* View menu */
    NSMenuItem *viewItem = [[NSMenuItem alloc] init];
    [menubar addItem:viewItem];
    NSMenu *viewMenu = [[NSMenu alloc] initWithTitle:@"View"];
    [viewMenu addItemWithTitle:@"Toggle CRT Scanlines" action:@selector(toggleScanlines:) keyEquivalent:@"l"];
    NSMenuItem *fsItem = [viewMenu addItemWithTitle:@"Toggle Full Screen" action:@selector(toggleFullScreen:) keyEquivalent:@"f"];
    fsItem.keyEquivalentModifierMask = NSEventModifierFlagControl | NSEventModifierFlagCommand;
    [viewItem setSubmenu:viewMenu];

    /* Audio menu */
    NSMenuItem *audioItem = [[NSMenuItem alloc] init];
    [menubar addItem:audioItem];
    NSMenu *audioMenu = [[NSMenu alloc] initWithTitle:@"Audio"];
    [audioMenu addItemWithTitle:@"Mute / Unmute Paula Audio" action:@selector(toggleMute:) keyEquivalent:@"m"];
    [audioItem setSubmenu:audioMenu];
}

- (void)applicationDidFinishLaunching:(NSNotification *)note {
    (void)note;
    g_delegate = self;
    [self setupMainMenu];
    init_core_audio();

    NSRect winRect = NSMakeRect(0, 0, 992, 690);
    NSWindowStyleMask style = NSWindowStyleMaskTitled
                            | NSWindowStyleMaskClosable
                            | NSWindowStyleMaskMiniaturizable
                            | NSWindowStyleMaskResizable;

    _window = [[NSWindow alloc] initWithContentRect:winRect
                                          styleMask:style
                                            backing:NSBackingStoreBuffered
                                              defer:NO];
    _window.title = @"Populous";
    if ([_window respondsToSelector:@selector(setSubtitle:)]) {
        [_window setSubtitle:@"Amiga v2.7 — Native C Engine"];
    }
    _window.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    _window.backgroundColor = [NSColor colorWithCalibratedRed:0.08 green:0.085 blue:0.105 alpha:1.0];
    _window.collectionBehavior = NSWindowCollectionBehaviorFullScreenPrimary;
    _window.minSize = NSMakeSize(668, 490);
    _window.delegate = self;
    [_window center];

    /* Native macOS Unified Toolbar */
    NSToolbar *toolbar = [[NSToolbar alloc] initWithIdentifier:@"PopulousToolbar"];
    toolbar.delegate = self;
    toolbar.displayMode = NSToolbarDisplayModeIconOnly;
    toolbar.allowsUserCustomization = NO;
    _window.toolbar = toolbar;
    if ([_window respondsToSelector:@selector(setToolbarStyle:)]) {
        _window.toolbarStyle = NSWindowToolbarStyleUnified;
    }

    /* Root vertical layout: PopulousView + Native Bottom Status Bar */
    NSView *content = _window.contentView;
    content.wantsLayer = YES;

    _view = [[PopulousView alloc] initWithFrame:NSZeroRect];
    _view.translatesAutoresizingMaskIntoConstraints = NO;
    g_game_view = _view;

    NSView *statusBar = [[NSView alloc] initWithFrame:NSZeroRect];
    statusBar.translatesAutoresizingMaskIntoConstraints = NO;
    statusBar.wantsLayer = YES;
    statusBar.layer.backgroundColor = [[NSColor colorWithCalibratedRed:0.10 green:0.105 blue:0.13 alpha:1.0] CGColor];

    /* Top hairline separator on status bar */
    NSBox *sep = [[NSBox alloc] initWithFrame:NSZeroRect];
    sep.translatesAutoresizingMaskIntoConstraints = NO;
    sep.boxType = NSBoxSeparator;
    [statusBar addSubview:sep];

    _statusLeft = [NSTextField labelWithString:@"Good: 0   |   Evil: 0"];
    _statusLeft.translatesAutoresizingMaskIntoConstraints = NO;
    _statusLeft.font = [NSFont monospacedDigitSystemFontOfSize:11.5 weight:NSFontWeightMedium];
    _statusLeft.textColor = [NSColor colorWithCalibratedRed:0.94 green:0.77 blue:0.38 alpha:1.0];

    _statusRight = [NSTextField labelWithString:@"Left Click: Raise / Select   •   Right Click: Lower / Inspect   •   Arrows: Scroll"];
    _statusRight.translatesAutoresizingMaskIntoConstraints = NO;
    _statusRight.font = [NSFont systemFontOfSize:11.0 weight:NSFontWeightRegular];
    _statusRight.textColor = [NSColor secondaryLabelColor];
    _statusRight.alignment = NSTextAlignmentRight;

    [statusBar addSubview:_statusLeft];
    [statusBar addSubview:_statusRight];

    [content addSubview:_view];
    [content addSubview:statusBar];

    [NSLayoutConstraint activateConstraints:@[
        [_view.topAnchor constraintEqualToAnchor:content.topAnchor],
        [_view.leadingAnchor constraintEqualToAnchor:content.leadingAnchor],
        [_view.trailingAnchor constraintEqualToAnchor:content.trailingAnchor],
        [_view.bottomAnchor constraintEqualToAnchor:statusBar.topAnchor],

        [statusBar.leadingAnchor constraintEqualToAnchor:content.leadingAnchor],
        [statusBar.trailingAnchor constraintEqualToAnchor:content.trailingAnchor],
        [statusBar.bottomAnchor constraintEqualToAnchor:content.bottomAnchor],
        [statusBar.heightAnchor constraintEqualToConstant:28.0],

        [sep.topAnchor constraintEqualToAnchor:statusBar.topAnchor],
        [sep.leadingAnchor constraintEqualToAnchor:statusBar.leadingAnchor],
        [sep.trailingAnchor constraintEqualToAnchor:statusBar.trailingAnchor],

        [_statusLeft.leadingAnchor constraintEqualToAnchor:statusBar.leadingAnchor constant:14.0],
        [_statusLeft.centerYAnchor constraintEqualToAnchor:statusBar.centerYAnchor],

        [_statusRight.trailingAnchor constraintEqualToAnchor:statusBar.trailingAnchor constant:-14.0],
        [_statusRight.centerYAnchor constraintEqualToAnchor:statusBar.centerYAnchor],
    ]];

    [_window makeKeyAndOrderFront:nil];
    [_window makeFirstResponder:_view];
    [NSApp activateIgnoringOtherApps:YES];

    /* Start the original Bullfrog Populous C engine on its own thread */
    pthread_create(&_gameThread, NULL, game_thread_entry, NULL);
}

/* ---- NSToolbarDelegate ---- */

- (NSArray<NSToolbarItemIdentifier> *)toolbarAllowedItemIdentifiers:(NSToolbar *)toolbar {
    (void)toolbar;
    return @[ NSToolbarFlexibleSpaceItemIdentifier, @"SpeedItem", @"CRTItem", @"MuteItem", @"FSItem" ];
}

- (NSArray<NSToolbarItemIdentifier> *)toolbarDefaultItemIdentifiers:(NSToolbar *)toolbar {
    (void)toolbar;
    return @[ NSToolbarFlexibleSpaceItemIdentifier, @"SpeedItem", @"CRTItem", @"MuteItem", @"FSItem" ];
}

- (NSToolbarItem *)toolbar:(NSToolbar *)toolbar itemForItemIdentifier:(NSToolbarItemIdentifier)ident willBeInsertedIntoToolbar:(BOOL)flag {
    (void)toolbar; (void)flag;
    NSToolbarItem *item = [[[NSToolbarItem alloc] initWithItemIdentifier:ident] autorelease];

    if ([ident isEqualToString:@"SpeedItem"]) {
        _speedSeg = [NSSegmentedControl segmentedControlWithLabels:@[@"1× PAL", @"1.6×", @"3×"]
                                                      trackingMode:NSSegmentSwitchTrackingSelectOne
                                                            target:self
                                                            action:@selector(speedChanged:)];
        _speedSeg.selectedSegment = 0;
        item.view = _speedSeg;
        item.label = @"Speed";
        item.toolTip = @"Emulation Speed";
    } else if ([ident isEqualToString:@"CRTItem"]) {
        NSImage *img = [NSImage imageWithSystemSymbolName:@"tv" accessibilityDescription:@"CRT Scanlines"];
        _crtBtn = [NSButton buttonWithImage:img target:self action:@selector(toggleScanlines:)];
        _crtBtn.bezelStyle = NSBezelStyleTexturedRounded;
        _crtBtn.buttonType = NSButtonTypePushOnPushOff;
        item.view = _crtBtn;
        item.label = @"Scanlines";
        item.toolTip = @"Toggle Amiga 1084S CRT Scanlines";
    } else if ([ident isEqualToString:@"MuteItem"]) {
        NSImage *img = [NSImage imageWithSystemSymbolName:@"speaker.wave.2.fill" accessibilityDescription:@"Sound"];
        _muteBtn = [NSButton buttonWithImage:img target:self action:@selector(toggleMute:)];
        _muteBtn.bezelStyle = NSBezelStyleTexturedRounded;
        item.view = _muteBtn;
        item.label = @"Sound";
        item.toolTip = @"Mute / Unmute Amiga Paula Audio";
    } else if ([ident isEqualToString:@"FSItem"]) {
        NSImage *img = [NSImage imageWithSystemSymbolName:@"arrow.up.left.and.arrow.down.right" accessibilityDescription:@"Fullscreen"];
        NSButton *btn = [NSButton buttonWithImage:img target:self action:@selector(toggleFullScreen:)];
        btn.bezelStyle = NSBezelStyleTexturedRounded;
        item.view = btn;
        item.label = @"Full Screen";
        item.toolTip = @"Toggle Full Screen";
    }
    return item;
}

- (void)speedChanged:(NSSegmentedControl *)sender {
    int speeds[3] = { 20, 12, 6 };
    NSInteger idx = sender.selectedSegment;
    if (idx >= 0 && idx < 3) mac_set_speed(speeds[idx]);
}

- (void)toggleScanlines:(id)sender {
    (void)sender;
    _view.scanlines = !_view.scanlines;
    if (_crtBtn) _crtBtn.state = _view.scanlines ? NSControlStateValueOn : NSControlStateValueOff;
    [_view setNeedsDisplay:YES];
}

- (void)toggleMute:(id)sender {
    (void)sender;
    g_muted = !g_muted;
    NSString *sym = g_muted ? @"speaker.slash.fill" : @"speaker.wave.2.fill";
    if (_muteBtn) {
        _muteBtn.image = [NSImage imageWithSystemSymbolName:sym accessibilityDescription:@"Sound"];
    }
}

- (void)toggleFullScreen:(id)sender {
    [_window toggleFullScreen:sender];
}

- (void)updateStatusGood:(long)good evil:(long)evil paused:(int)paused {
    NSString *s = [NSString stringWithFormat:@"Good: %ld   |   Evil: %ld%s",
                   good, evil, paused ? "   •   PAUSED" : ""];
    _statusLeft.stringValue = s;
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)sender {
    (void)sender;
    return YES;
}

- (void)applicationWillTerminate:(NSNotification *)note {
    (void)note;
    g_quit = 1;
    shutdown_core_audio();
}

@end

/* ---- C -> Objective-C bridge calls from Game Thread ---- */

void mac_present_frame(const uint32_t *rgba320x200) {
    pthread_mutex_lock(&g_fb_mtx);
    memcpy(g_front_fb, rgba320x200, sizeof(g_front_fb));
    pthread_mutex_unlock(&g_fb_mtx);

    dispatch_async(dispatch_get_main_queue(), ^{
        if (g_game_view) [g_game_view setNeedsDisplay:YES];
    });
}

void mac_update_status(long good_pop, long evil_pop, int mode_val, int paused) {
    (void)mode_val;
    dispatch_async(dispatch_get_main_queue(), ^{
        if (g_delegate) [g_delegate updateStatusGood:good_pop evil:evil_pop paused:paused];
    });
}

int main(int argc, const char *argv[]) {
    (void)argc; (void)argv;
    @autoreleasepool {
        NSApplication *app = [NSApplication sharedApplication];
        [app setActivationPolicy:NSApplicationActivationPolicyRegular];
        PopulousAppDelegate *del = [[PopulousAppDelegate alloc] init];
        [app setDelegate:del];
        [app run];
    }
    return 0;
}
