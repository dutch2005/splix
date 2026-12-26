// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <pappl/pappl.h>
#include "splix_models.h"
#include "splix_media.h"
#include "page.h"

namespace SP {
const Model* findModel(const char* id) noexcept;
const char* matchDevice(const char*, const char*, const char* deviceId, void*);
bool configureDriver(pappl_system_t*, const char*, const char*, const char*,
                     pappl_pr_driver_data_t*, ipp_t**, void*);
void installCallbacks(pappl_pr_driver_data_t& driver);

using Header = decltype(pappl_pr_options_t::header);
const Media* mediaForRaster(const Header& header, const Model& model) noexcept;
bool preparePage(Page&, const Model&, const pappl_pr_options_t&, unsigned number);
bool writeLine(Page&, const Header&, unsigned y, const uint8_t* line) noexcept;
}
