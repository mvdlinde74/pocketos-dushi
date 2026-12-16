#pragma once
// CAMERA: Team Dushi proof of concept. Photos come from the host's camera
// picker (web target) as 160x120 RGB565 frames in apps/cam_inbox.raw.
#define POCKET_OS_CAMERA_CATALOGUE_ENTRY                                     \
    {"CAMERA", "Take and keep photos", pocket_os_app_icon("CAMERA"),        \
     camera_init, camera_update, nullptr, camera_event, nullptr, 0, nullptr, 0, \
     CAMERA_ACCENT, true, false,                                             \
     PocketOSPermissionStorageRead | PocketOSPermissionStorageWrite}
