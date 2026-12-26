#include <gtest/gtest.h>

#include "band.h"
#include "bandplane.h"
#include "cache.h"
#include "sp_portable.h"
#include "page.h"

#include <cstdio>
#include <cstdint>
#include <memory>
#include <thread>
#include <vector>

namespace {
class CacheShutdown final {
public:
    ~CacheShutdown() { EXPECT_TRUE(uninitializeCache()); }
};

TEST(CacheConcurrency, ProducesAndConsumesEveryPageInOrder) {
    constexpr uint32_t kPageCount = 64;
    ASSERT_TRUE(initializeCache());
    CacheShutdown shutdown;
    setCachePolicy(EveryPagesIncreasing);

    std::jthread producer([] {
        for (uint32_t pageNumber = 1; pageNumber <= kPageCount; ++pageNumber) {
            auto page = std::make_unique<Page>();
            page->setPageNr(pageNumber);
            registerPage(std::move(page));
        }
        setNumberOfPages(kPageCount);
    });

    std::vector<uint32_t> consumed;
    consumed.reserve(kPageCount);
    for (uint32_t expected = 1; expected <= kPageCount; ++expected) {
        auto result = getNextPage();
        ASSERT_TRUE(result.has_value());
        ASSERT_NE(result.value(), nullptr);
        consumed.push_back(result.value()->pageNr());
    }
    producer.join();

    auto end = getNextPage();
    ASSERT_TRUE(end.has_value());
    EXPECT_EQ(end.value(), nullptr);
    ASSERT_EQ(consumed.size(), kPageCount);
    for (uint32_t index = 0; index < kPageCount; ++index) {
        EXPECT_EQ(consumed[index], index + 1);
    }
}

TEST(CacheConcurrency, PreservesDuplexPagePolicyOrder) {
    constexpr uint32_t kPageCount = 81; // Force swaps above the default 30 resident pages.
    ASSERT_TRUE(initializeCache());
    CacheShutdown shutdown;

    for (uint32_t pageNumber = 1; pageNumber <= kPageCount; ++pageNumber) {
        auto page = std::make_unique<Page>();
        page->setPageNr(pageNumber);
        registerPage(std::move(page));
    }
    setNumberOfPages(kPageCount);
    setCachePolicy(EvenDecreasing);

    std::vector<uint32_t> expectedOrder;
    for (uint32_t n = kPageCount & ~1u; n > 0; n -= 2) expectedOrder.push_back(n);
    for (uint32_t n = 1; n <= kPageCount; n += 2) expectedOrder.push_back(n);
    for (const uint32_t expected : expectedOrder) {
        auto result = getNextPage();
        ASSERT_TRUE(result.has_value());
        ASSERT_NE(result.value(), nullptr);
        EXPECT_EQ(result.value()->pageNr(), expected);
    }
    auto end = getNextPage();
    ASSERT_TRUE(end.has_value());
    EXPECT_EQ(end.value(), nullptr);
}

template<class T>
void checkTruncatedSwap(T& record) {
    auto closeFile = [](FILE* stream) { std::fclose(stream); };
    std::unique_ptr<FILE, decltype(closeFile)> file(std::tmpfile(), closeFile);
    ASSERT_NE(file, nullptr);
    const int fd = fileno(file.get());
    ASSERT_TRUE(record.swapToDisk(fd).has_value());
    const auto length = lseek(fd, 0, SEEK_CUR);
    ASSERT_GT(length, 1);
    ASSERT_EQ(ftruncate(fd, length - 1), 0);
    ASSERT_EQ(lseek(fd, 0, SEEK_SET), 0);
    const auto restored = T::restoreIntoMemory(fd);
    ASSERT_FALSE(restored.has_value());
    EXPECT_EQ(restored.error(), SP::Error::IOError);
}

TEST(CacheConcurrency, RejectsPartialSwapRecords) {
    Page page;
    Band band;
    BandPlane plane;
    checkTruncatedSwap(page);
    checkTruncatedSwap(band);
    checkTruncatedSwap(plane);
}
}  // namespace
