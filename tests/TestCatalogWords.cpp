// Bazarish project (c) 2026
#include "CatalogWords.hpp"
#include "TestUtil.hpp"

#include <cstdio>

using bazarish::app::catalogWords;
using Words = std::vector<std::string>;

int main()
try {
    CHECK(catalogWords("\u0401\u043b\u043a\u0430") == catalogWords("\u0435\u043b\u043a\u0430"));
    CHECK(catalogWords("CAF\u00c9") == Words{"cafe"});
    CHECK(catalogWords("Cafe\u0301") == Words{"cafe"});
    CHECK(catalogWords(" News, of-2026!") == (Words{"news", "of", "2026"}));
    CHECK(catalogWords("\U0001D400b") == Words{"\U0001D400b"});
    CHECK(catalogWords("... !").empty());
    std::printf("TestCatalogWords: ok\n");
    return 0;
} catch (...) {
    return testutil::failed();
}
