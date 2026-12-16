#pragma once
// DUSHI: first Team Dushi app (Aruba greeting). Catalogue entry lives here.
#define POCKET_OS_DUSHI_CATALOGUE_ENTRY                                       \
    {"DUSHI", "Bon Bini from Team Dushi", pocket_os_app_icon("DUSHI"),       \
     dushi_init, dushi_update, nullptr, dushi_event, nullptr, 0, nullptr, 0,  \
     DUSHI_ACCENT, false}
