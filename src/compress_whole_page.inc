static SP::Result<> _compressWholePage(const Request& request, Page* page)
{
    uint32_t hardMarginX, hardMarginXInB, hardMarginY, lineWidthInB;
    uint32_t pageWidth, bandHeight, planeHeight, pageHeight, index;
    uint32_t bandNumber=0;
    std::vector<uint8_t> buffer;
    Algo0x13 algo[4];

    if (!request.printer()) {
        return SP::Unexpected(SP::Error::InvalidArgument);
    }

    hardMarginX = (static_cast<uint32_t>(std::ceil(page->convertToXResolution(request.
        printer()->hardMarginX()))) + 7) & ~7;
    hardMarginY = static_cast<uint32_t>(std::ceil(page->convertToYResolution(request.printer()->
        hardMarginY())));
    hardMarginXInB = hardMarginX / 8;

    if (page->width() <= hardMarginX * 2 || page->height() <= hardMarginY * 2) {
        ERRORMSG(_("Page dimensions too small for margins"));
        return SP::Unexpected(SP::Error::InvalidArgument);
    }

    pageWidth = page->width() - hardMarginX * 2;
    pageHeight = page->height() - hardMarginY * 2;
    page->setWidth(pageWidth);
    page->setHeight(pageHeight);
    lineWidthInB = (pageWidth + 7) / 8;
    bandHeight = static_cast<uint32_t>(request.printer()->bandHeight());
    if (!bandHeight) {
        ERRORMSG(_("Invalid zero band height"));
        return SP::Unexpected(SP::Error::InvalidArgument);
    }

    // Alignment of the page height on band height
    planeHeight = ((pageHeight + bandHeight - 1) / bandHeight) * bandHeight;

    try {
        buffer.resize(lineWidthInB * planeHeight);
    } catch (const std::bad_alloc&) {
        return SP::Unexpected(SP::Error::MemoryError);
    }

    // JBIG encodes each whole plane once. Drain its packet queue in band
    // order without re-copying the bitmap or treating normal EOF as an error.
    const auto sourceStride = lineWidthInB + 2 * hardMarginXInB;
    index = hardMarginY * sourceStride + hardMarginXInB;
    auto first = std::make_unique<Band>(0, pageWidth, bandHeight);
    for (uint8_t i = 0; i < page->colorsNr(); ++i) {
        const auto* source = page->planeBuffer(i);
        if (!source)
            return SP::Unexpected(SP::Error::LogicError);
        for (uint32_t y = 0; y < pageHeight; ++y)
            std::copy_n(source + index + y * sourceStride, lineWidthInB,
                        buffer.data() + y * lineWidthInB);

        auto result = algo[i].compress(request, buffer, pageWidth, planeHeight);
        if (!result)
            return SP::Unexpected(result.error());
        (*result)->setColorNr(static_cast<uint8_t>(i + 1));
        first->registerPlane(std::move(*result));
    }
    page->registerBand(std::move(first));
    for (bandNumber = 1; ; ++bandNumber) {
        std::unique_ptr<Band> current;
        for (uint8_t i = 0; i < page->colorsNr(); ++i) {
            auto packet = algo[i].nextPacket();
            if (!packet)
                continue;
            if (!current)
                current = std::make_unique<Band>(bandNumber, pageWidth, bandHeight);
            packet->setColorNr(static_cast<uint8_t>(i + 1));
            current->registerPlane(std::move(packet));
        }
        if (!current)
            break;
        page->registerBand(std::move(current));
    }
    page->flushPlanes();

    return {};
}
