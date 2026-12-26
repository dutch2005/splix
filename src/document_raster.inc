SP::Result<std::unique_ptr<Page>> Document::getNextRawPage(const Request& request)
{
    if (_lastPage)
        return SP::Unexpected(SP::Error::EndOfJob);
    if (!_raster)
        return SP::Unexpected(SP::Error::RasterOpenError);

    // Every error terminates this stream. No worker may interpret the
    // remainder of a failed page as a new header.
    _lastPage = true;
    cups_page_header2_t header{};
    if (!cupsRasterReadHeader2(_raster.get(), &header))
        return SP::Unexpected(_currentPage == 1 ? SP::Error::RasterReadError
                                               : SP::Error::EndOfJob);

    // SpliX PPDs produce packed K or banded CMYK, one bit per component.
    const bool mono = header.cupsColorSpace == CUPS_CSPACE_K;
    const bool cmyk = header.cupsColorSpace == CUPS_CSPACE_CMYK &&
                      header.cupsColorOrder == CUPS_ORDER_BANDED;
    const uint8_t colors = mono ? 1 : 4;
    if ((!mono && !cmyk) || header.cupsBitsPerColor != 1 ||
        !header.cupsWidth || !header.cupsHeight ||
        header.cupsWidth > 20000 || header.cupsHeight > 30000 ||
        header.cupsBytesPerLine != ((header.cupsWidth + 7) / 8) * colors) {
        ERRORMSG(_("Invalid or unsupported SpliX raster layout"));
        return SP::Unexpected(SP::Error::InconsistentData);
    }

    auto page = std::make_unique<Page>();
    page->setXResolution(header.HWResolution[0]);
    page->setYResolution(header.HWResolution[1]);
    const auto width = std::ceil(page->convertToXResolution(request.printer()->pageWidth()));
    const auto height = std::ceil(page->convertToYResolution(request.printer()->pageHeight()));
    const auto marginX = std::ceil(page->convertToXResolution(header.Margins[0]));
    const auto marginY = std::ceil(page->convertToYResolution(header.Margins[1]));
    if (!(width > 0 && width <= 20400 && height > 0 && height <= 30000 &&
          marginX * 2 < width && marginY * 2 < height)) {
        ERRORMSG(_("Invalid raster dimensions or margins"));
        return SP::Unexpected(SP::Error::InconsistentData);
    }

    const uint32_t stride = (static_cast<uint32_t>(width) + 7) / 8;
    const uint32_t rows = static_cast<uint32_t>(height);
    const uint32_t xPad = (static_cast<uint32_t>(marginX) + 7) / 8;
    if (2 * xPad >= stride)
        return SP::Unexpected(SP::Error::InconsistentData);

    page->setWidth(stride * 8);
    page->setHeight(rows);
    page->setColorsNr(colors);
    page->setPageNr(_currentPage);
    page->setCompression(header.cupsCompression);
    page->setCopiesNr(header.NumCopies);

    // Center both axes independently, preserving horizontal clipping even
    // when the raster fits vertically.
    const uint32_t lineSize = header.cupsBytesPerLine / colors;
    const uint32_t copyBytes = std::min(lineSize, stride - 2 * xPad);
    const uint32_t copyRows = std::min(header.cupsHeight, rows - 2 * static_cast<uint32_t>(marginY));
    const uint32_t clipX = (lineSize - copyBytes) / 2;
    const uint32_t clipY = (header.cupsHeight - copyRows) / 2;
    const uint32_t offset = ((rows - copyRows) / 2) * stride + (stride - copyBytes) / 2;

    std::array<std::vector<uint8_t>, 4> planes;
    std::vector<uint8_t> line;
    try {
        line.resize(header.cupsBytesPerLine);
        for (uint8_t i = 0; i < colors; ++i)
            planes[i].resize(stride * rows, 0);
    } catch (const std::bad_alloc&) {
        return SP::Unexpected(SP::Error::MemoryError);
    }

    // CUPS 2.4.21 requires complete scanlines, including skipped rows.
    for (uint32_t y = 0; y < header.cupsHeight; ++y) {
        if (cupsRasterReadPixels(_raster.get(), line.data(), header.cupsBytesPerLine)
            != header.cupsBytesPerLine) {
            ERRORMSG(_("Cannot read complete raster row %u"), y);
            return SP::Unexpected(SP::Error::RasterReadError);
        }
        if (y < clipY || y >= clipY + copyRows)
            continue;
        const uint32_t dest = offset + (y - clipY) * stride;
        for (uint8_t i = 0; i < colors; ++i)
            std::copy_n(line.data() + i * lineSize + clipX, copyBytes, planes[i].data() + dest);
    }

    for (uint8_t i = 0; i < colors; ++i) {
        if (auto result = page->setPlaneBuffer(i, std::move(planes[i])); !result)
            return SP::Unexpected(result.error());
    }
    ++_currentPage;
    _lastPage = false;
    return page;
}
