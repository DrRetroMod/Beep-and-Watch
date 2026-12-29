// The one GET the updater needs, for Mac and iOS.
#import <Foundation/Foundation.h>
#include "update.h"
#include <cstdio>

@interface GwFetch : NSObject <NSURLSessionDataDelegate>
@end

@implementation GwFetch {
@public
    ui::update::Reply reply;
    std::FILE* file;
    int64_t limit, got;
    std::function<bool(int64_t)> progress;
    dispatch_semaphore_t done;
}
- (void)URLSession:(NSURLSession*)s task:(NSURLSessionTask*)t willPerformHTTPRedirection:(NSHTTPURLResponse*)r newRequest:(NSURLRequest*)q completionHandler:(void (^)(NSURLRequest*))go {
    const char* to = q.URL.absoluteString.UTF8String;
    go(to && ui::update::allowed(to) ? q : nil);
}
- (void)URLSession:(NSURLSession*)s dataTask:(NSURLSessionDataTask*)t didReceiveResponse:(NSURLResponse*)r completionHandler:(void (^)(NSURLSessionResponseDisposition))go {
    reply.status = [r isKindOfClass:NSHTTPURLResponse.class] ? int(((NSHTTPURLResponse*)r).statusCode) : 0;
    go(NSURLSessionResponseAllow);
}
- (void)URLSession:(NSURLSession*)s dataTask:(NSURLSessionDataTask*)t didReceiveData:(NSData*)d {
    got += int64_t(d.length);
    bool ok = got <= limit;
    if (!ok) reply.error = "too long";
    if (ok && file) ok = std::fwrite(d.bytes, 1, d.length, file) == d.length;
    else if (ok) reply.body.append(static_cast<const char*>(d.bytes), d.length);
    if (ok && progress && !progress(got)) { ok = false; reply.error = "stopped"; }
    if (!ok) { if (reply.error.empty()) reply.error = "cannot write"; [t cancel]; }
}
- (void)URLSession:(NSURLSession*)s task:(NSURLSessionTask*)t didCompleteWithError:(NSError*)e {
    if (e) { if (reply.error.empty()) reply.error = e.localizedDescription.UTF8String ?: "failed"; reply.status = 0; }
    dispatch_semaphore_signal(done);
}
@end

namespace ui::update {
Reply get(const std::string& url, const std::string& file, int64_t limit, const std::function<bool(int64_t)>& progress) {
    @autoreleasepool {
        Reply none;
        NSURL* u = [NSURL URLWithString:@(url.c_str())];
        if (!allowed(url) || !u) { none.error = "not allowed"; return none; }
        GwFetch* f = [GwFetch new];
        f->file = file.empty() ? nullptr : std::fopen(file.c_str(), "wb");
        if (!file.empty() && !f->file) { none.error = "cannot write"; return none; }
        f->limit = limit; f->got = 0; f->progress = progress; f->done = dispatch_semaphore_create(0);
        NSURLSessionConfiguration* c = NSURLSessionConfiguration.ephemeralSessionConfiguration; // no cookies or cache kept
        c.HTTPShouldSetCookies = NO;
        c.timeoutIntervalForRequest = 15;
        c.HTTPAdditionalHeaders = @{@"User-Agent": @"Crystal32", @"Accept-Language": @"en", @"Accept": @"*/*"};
        NSOperationQueue* q = [NSOperationQueue new];
        q.maxConcurrentOperationCount = 1;
        NSURLSession* s = [NSURLSession sessionWithConfiguration:c delegate:f delegateQueue:q];
        [[s dataTaskWithURL:u] resume];
        dispatch_semaphore_wait(f->done, DISPATCH_TIME_FOREVER);
        [s finishTasksAndInvalidate];
        if (f->file && std::fclose(f->file)) f->reply = {0, "", "cannot write"};
        return f->reply;
    }
}
} // namespace ui::update
