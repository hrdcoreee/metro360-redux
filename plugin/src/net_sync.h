#pragma once

#include <stdint.h>

namespace metro360 {

typedef void (*LogFn)(const char* fmt, ...);
typedef void (*MountFn)(const char* drive_name, const char* target_device);

const unsigned short kLayoutSyncPort = 36088;

void StartLayoutSyncServer(volatile int32_t* running_flag, LogFn log_fn, MountFn mount_fn);

}  // namespace metro360
