#include <cgm/mows.h>
#include <cgm/cgm.h>

#include "../lib/gksws.h"

#include <catch2/catch.hpp>
#include <type_traits>
#include <utility>

static_assert(std::is_same_v<
    decltype(cgm::create(std::declval<std::unique_ptr<cgm::MetafileWriter>>(), cgm::Encoding::Binary)),
    std::unique_ptr<cgm::MetafileOutputWorkstation>>);

TEST_CASE("GKS workstation type codes map explicitly to CGM encodings", "[workstation]")
{
    const auto fixture = GENERATE(table<int, std::optional<cgm::Encoding>>({
        {7, cgm::Encoding::Binary},
        {8, cgm::Encoding::ClearText},
        {7 | 0x50000, cgm::Encoding::Binary},
        {0, std::nullopt},
        {2, std::nullopt},
        {9, std::nullopt},
        {8 | 0x50000, std::nullopt}
    }));

    const std::optional<cgm::Encoding> encoding = cgm::encodingForGksWorkstation(std::get<0>(fixture));

    CHECK(encoding == std::get<1>(fixture));
}
