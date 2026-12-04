#include "eldoria/ecology/species_catalog.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace eldoria::ecology;

TEST_CASE("Species catalog generation is deterministic and versioned")
{
    const auto first = generate_species_catalog(0x123456789abcdef0ULL);
    const auto second = generate_species_catalog(0x123456789abcdef0ULL);
    REQUIRE(first);
    REQUIRE(second);
    CHECK(first.value().canonical_hash == second.value().canonical_hash);
    CHECK(first.value().plants == second.value().plants);
    CHECK(first.value().animals == second.value().animals);
    CHECK(first.value().schema_version == species_catalog_schema_version);
    CHECK(first.value().generator_version == species_generator_version);
}

TEST_CASE("Species identifiers are category-typed, stable and unique")
{
    const auto catalog = generate_species_catalog(42U, {24U, 18U, 64U});
    REQUIRE(catalog);
    CHECK(catalog.value().plants.size() == 24U);
    CHECK(catalog.value().animals.size() == 18U);
    for (std::size_t i = 0; i < catalog.value().plants.size(); ++i)
        for (std::size_t j = i + 1; j < catalog.value().plants.size(); ++j)
            CHECK(catalog.value().plants[i].id != catalog.value().plants[j].id);
    for (std::size_t i = 0; i < catalog.value().animals.size(); ++i)
        for (std::size_t j = i + 1; j < catalog.value().animals.size(); ++j)
            CHECK(catalog.value().animals[i].id != catalog.value().animals[j].id);
}

TEST_CASE("Species catalog configuration rejects invalid bounds")
{
    CHECK_FALSE(validate_species_catalog_configuration({0U, 1U, 256U}));
    CHECK_FALSE(validate_species_catalog_configuration({1U, 0U, 256U}));
    CHECK_FALSE(validate_species_catalog_configuration({257U, 1U, 256U}));
    CHECK_FALSE(generate_species_catalog(1U, {1U, 1U, 0U}));
}

TEST_CASE("Plant and animal generation use isolated deterministic domains")
{
    const auto baseline = generate_species_catalog(100U);
    const auto changed_count = generate_species_catalog(100U, {17U, 12U, 256U});
    REQUIRE(baseline);
    REQUIRE(changed_count);
    for (std::size_t i = 0; i < baseline.value().animals.size(); ++i)
        CHECK(baseline.value().animals[i] == changed_count.value().animals[i]);
}
