// SPDX-License-Identifier: GPL-2.0-only
#include "ipp_driver.h"
#include "compress.h"
#include "qpdl.h"
#include "request.h"
#include <cstring>
#include <format>
#include <new>
#include <string_view>

namespace SP {
namespace {
struct Job {
    const Model* model;
    std::unique_ptr<Page> page;
    unsigned number = 0;
    unsigned rows = 0;
    bool monochrome = false;
    bool started = false;
    bool failed = false;
    Request::Duplex duplex = Request::Simplex;
    unsigned xdpi = 0, ydpi = 0;
};

Job* state(pappl_job_t* job)
{
    return static_cast<Job*>(papplJobGetData(job));
}

bool fail(pappl_job_t* job, const char* message)
{
    if (auto* j = state(job)) j->failed = true;
    papplLogJob(job, PAPPL_LOGLEVEL_ERROR, "%s", message);
    return false;
}

bool sendBytes(void* device, std::span<const uint8_t> bytes)
{
    while (!bytes.empty()) {
        auto n = papplDeviceWrite(static_cast<pappl_device_t*>(device), bytes.data(), bytes.size());
        if (n <= 0 || static_cast<size_t>(n) > bytes.size()) return false;
        bytes = bytes.subspan(static_cast<size_t>(n));
    }
    return true;
}

bool sendText(pappl_device_t* device, std::string_view s)
{
    return sendBytes(device, {reinterpret_cast<const uint8_t*>(s.data()), s.size()});
}

std::string jobHeader(const Job& j, int id)
{
    // Do not embed client-supplied strings in PJL commands.
    std::string out = "\x1b%-12345X";
    if (j.model->compression == 0x15)
        out += std::format("@PJL JOB NAME=\"SpliX {}\"\n@PJL SET MULTIBINMODE=PRINTERDEFAULT\n", id);
    out += std::format("@PJL SET JOBNAME=\"SpliX {}\"\n", id);
    if (j.model->color)
        out += !j.monochrome ? "@PJL SET COLORMODE=COLOR\n" : "@PJL SET COLORMODE=MONO\n";
    if (j.model->compression == 0x15) {
        out += std::format("@PJL SET RESOLUTION={}\n", j.ydpi);
        if (j.ydpi == 600) out += std::format("@PJL SET IMAGEQUALITY={}\n", j.xdpi == 1200 ? 1 : 0);
        out += "@PJL SET RGBCOLOR=STANDARD\n@PJL SET BANNERSHEET=OFF\n@PJL SET TIMESTAMP=OFF\n";
    }
    if (j.duplex == Request::Simplex) out += "@PJL SET DUPLEX=OFF\n";
    else {
        out += "@PJL SET DUPLEX=ON\n";
        out += j.duplex == Request::LongEdge ? "@PJL SET BINDING=LONGEDGE\n" :
                                              "@PJL SET BINDING=SHORTEDGE\n";
    }
    return out + "@PJL SET PAPERTYPE=OFF\n@PJL ENTER LANGUAGE = QPDL\n";
}

bool startJob(pappl_job_t* job, pappl_pr_options_t*, pappl_device_t*)
{
    auto* model = findModel(papplPrinterGetDriverName(papplJobGetPrinter(job)));
    if (!model) return false;
    auto* j = new(std::nothrow) Job{};
    if (!j) return false;
    j->model = model;
    // In auto mode the first page can be gray and later pages color.
    // Only an explicit monochrome job should lock PJL into mono mode.
    if (auto* attr = papplJobGetAttribute(job, "print-color-mode")) {
        const auto* mode = ippGetString(attr, 0, nullptr);
        j->monochrome = mode && !std::strcmp(mode, "monochrome");
    }
    papplJobSetData(job, j);
    return true;
}

bool startPage(pappl_job_t* job, pappl_pr_options_t* options, pappl_device_t*, unsigned)
try {
    auto* j = state(job);
    if (!j || j->failed || j->page || papplJobIsCanceled(job)) return false;
    const auto sides = options->sides;
    const auto duplex = sides == PAPPL_SIDES_TWO_SIDED_LONG_EDGE ? Request::LongEdge :
                        sides == PAPPL_SIDES_TWO_SIDED_SHORT_EDGE ? Request::ShortEdge :
                        Request::Simplex;
    if (duplex != Request::Simplex && !j->model->duplex)
        return fail(job, "Automatic duplex unavailable on this printer");
    j->page = std::make_unique<Page>();
    j->rows = 0;
    if (!preparePage(*j->page, *j->model, *options, ++j->number))
        return fail(job, "Unsupported raster geometry, resolution or pixel format");
    if (j->started && (j->duplex != duplex || (j->model->compression == 0x15 &&
        (j->xdpi != j->page->xResolution() || j->ydpi != j->page->yResolution()))))
        return fail(job, "Cannot change PJL settings within a job");
    j->duplex = duplex;
    j->xdpi = j->page->xResolution();
    j->ydpi = j->page->yResolution();
    return true;
} catch (...) {
    return fail(job, "Unable to initialize the raster page");
}

bool writeRow(pappl_job_t* job, pappl_pr_options_t* options, pappl_device_t*,
              unsigned y, const unsigned char* line)
{
    auto* j = state(job);
    if (!j || !j->page || j->failed) return false;
    if (y != j->rows || !writeLine(*j->page, options->header, y, line))
        return fail(job, "Missing or out-of-order raster line");
    ++j->rows;
    return true;
}

bool endPage(pappl_job_t* job, pappl_pr_options_t* options, pappl_device_t* device, unsigned)
try {
    auto* j = state(job);
    if (!j || j->failed || !j->page || papplJobIsCanceled(job)) return false;
    if (j->rows != j->page->height()) return fail(job, "Incomplete raster page");
    const auto* media = mediaForRaster(options->header, *j->model);
    if (!media) return fail(job, "Unsupported page size");
    Request request(*j->model, *media, !std::strcmp(options->media.source, "manual"));
    request.setOutput(sendBytes, device);
    request.setDuplex(j->duplex);
    if (!compressPage(request, j->page.get()))
        return fail(job, "SPL compression failed");
    if (papplJobIsCanceled(job)) return false;
    if (!j->started) {
        if (!sendText(device, jobHeader(*j, papplJobGetID(job))))
            return fail(job, "PJL header write failed");
        j->started = true;
    }
    if (!renderPage(request, j->page.get()))
        return fail(job, "QPDL write failed");
    j->page.reset();
    return true;
} catch (...) {
    return fail(job, "Unable to encode page");
}

bool endJob(pappl_job_t* job, pappl_pr_options_t*, pappl_device_t* device)
{
    std::unique_ptr<Job> j(state(job));
    papplJobSetData(job, nullptr);
    if (!j || !j->started) return false;
    bool ok = sendText(device, "\t\x1b%-12345X");
    papplDeviceFlush(device);
    return ok && !j->failed && !j->page;
}
}

void installCallbacks(pappl_pr_driver_data_t& d)
{
    d.rstartjob_cb = startJob;
    d.rstartpage_cb = startPage;
    d.rwriteline_cb = writeRow;
    d.rendpage_cb = endPage;
    d.rendjob_cb = endJob;
}
}
