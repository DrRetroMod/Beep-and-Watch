// Phones, tablets and handhelds: touch first, no keyboard to count on, one app at a time.
#pragma once
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif
#if defined(__APPLE__) && TARGET_OS_IOS
#define GW_IOS 1
#endif
#if defined(__ANDROID__) || defined(GW_IOS)
#define GW_MOBILE 1
#endif
