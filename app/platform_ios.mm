// Choosing folders and files on iPhone and iPad. A chosen folder is read where it is; iOS gives a bookmark that
// lets the app read it again next time. Zips can also be put into the app's own folder in the Files app.
#include "platform_ios.h"
#ifdef GW_IOS
#include "app.h"
#import <UIKit/UIKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

namespace { enum class Pick { Folder, ArtFolder, ArtFiles }; }

@interface GWPicker : NSObject <UIDocumentPickerDelegate>
@property(nonatomic) ui::App* app;
@property(nonatomic) Pick what;
@end

static NSString* const kBookmarks = @"folders";
static GWPicker* g_picker;

static std::string text(NSURL* url) { return url.path.fileSystemRepresentation ? url.path.fileSystemRepresentation : ""; }

@implementation GWPicker
- (void)documentPicker:(UIDocumentPickerViewController*)picker didPickDocumentsAtURLs:(NSArray<NSURL*>*)urls {
    ui::App* a = self.app;
    std::vector<ui::Source> art;
    for (NSURL* url in urls) {
        if (self.what != Pick::ArtFiles) [url startAccessingSecurityScopedResource]; // until the app ends
        const std::string path = text(url);
        if (path.empty()) continue;
        if (self.what != Pick::Folder) { art.push_back({std::string(url.lastPathComponent.UTF8String), path}); continue; }
        if (NSData* mark = [url bookmarkDataWithOptions:0 includingResourceValuesForKeys:nil relativeToURL:nil error:nil]) {
            NSUserDefaults* d = NSUserDefaults.standardUserDefaults;
            NSMutableArray* all = [NSMutableArray arrayWithArray:[d arrayForKey:kBookmarks] ?: @[]];
            if (![all containsObject:mark]) [all addObject:mark];
            [d setObject:all forKey:kBookmarks];
        }
        a->finish([a, path] { a->add_folder(path); });
    }
    if (!art.empty()) a->finish([a, art] { a->start_import(art); });
}
@end

namespace ui {

static void show(App& a, Pick what, NSArray<UTType*>* types, bool copy, bool several) {
    UIWindow* w = (__bridge UIWindow*)SDL_GetPointerProperty(SDL_GetWindowProperties(a.window), SDL_PROP_WINDOW_UIKIT_WINDOW_POINTER, nullptr);
    UIViewController* top = w.rootViewController;
    if (!top || top.presentedViewController) return;
    if (!g_picker) g_picker = [GWPicker new];
    g_picker.app = &a;
    g_picker.what = what;
    UIDocumentPickerViewController* p = [[UIDocumentPickerViewController alloc] initForOpeningContentTypes:types asCopy:copy];
    p.delegate = g_picker;
    p.allowsMultipleSelection = several;
    [top presentViewController:p animated:YES completion:nil];
}

void ios_pick_folder(App& a, bool artwork) { show(a, artwork ? Pick::ArtFolder : Pick::Folder, @[UTTypeFolder], false, false); }
void ios_pick_art(App& a) {
    NSMutableArray<UTType*>* types = [NSMutableArray arrayWithObject:UTTypeZIP];
    for (NSString* e in @[@"7z", @"lay"]) if (UTType* t = [UTType typeWithFilenameExtension:e]) [types addObject:t];
    show(a, Pick::ArtFiles, types, true, true);
}

void ios_start(App& a) {
    NSString* own = [NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES).firstObject stringByAppendingPathComponent:@"Games"];
    [NSFileManager.defaultManager createDirectoryAtPath:own withIntermediateDirectories:YES attributes:nil error:nil]; // makes it show up in Files
    a.folders = {std::string(own.stringByDeletingLastPathComponent.fileSystemRepresentation)};
    NSUserDefaults* d = NSUserDefaults.standardUserDefaults;
    NSMutableArray* keep = [NSMutableArray array];
    for (NSData* mark in [d arrayForKey:kBookmarks]) {
        BOOL stale = NO;
        NSURL* url = [NSURL URLByResolvingBookmarkData:mark options:0 relativeToURL:nil bookmarkDataIsStale:&stale error:nil];
        if (!url) { [keep addObject:mark]; continue; } // perhaps on a drive that is not there now
        [url startAccessingSecurityScopedResource];
        NSData* fresh = stale ? [url bookmarkDataWithOptions:0 includingResourceValuesForKeys:nil relativeToURL:nil error:nil] : nil;
        [keep addObject:fresh ?: mark];
        if (const auto path = text(url); !path.empty()) a.folders.push_back(path);
    }
    if (keep.count) [d setObject:keep forKey:kBookmarks];
}

std::string ios_here(const std::string& path) {
    const std::string home = NSHomeDirectory().fileSystemRepresentation;
    for (const char* part : {"/Documents/", "/Library/Application Support/"}) {
        const auto at = path.find(part);
        if (at != std::string::npos && path.find("/Containers/Data/Application/") < at) return home + path.substr(at);
    }
    return path;
}

} // namespace ui
#endif
