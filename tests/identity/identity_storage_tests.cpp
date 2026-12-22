#include <gtest/gtest.h>

#include "../../src/core/identity/identity_storage.h"

#include <fstream>

namespace fs = std::filesystem;


class IdentityStorageTest : public ::testing::Test {
public:
    const fs::path dir = fs::current_path() / "identity_storage_test";
    const fs::path file = dir / "keys" / "identity.key";

protected:
    void SetUp() override {
        fs::remove_all(dir);
    }

    void TearDown() override {
        fs::remove_all(dir);
    }
};

TEST_F(IdentityStorageTest, CreatesKeyFileOnFirstLaunch) {
    const auto identity = loadOrCreateIdentity(file);

    ASSERT_TRUE(identity) << identity.error();
    EXPECT_EQ(fs::file_size(file), sizeof(protocol::Seed));
#ifndef _WIN32
    EXPECT_EQ(fs::status(file).permissions() & fs::perms::all, fs::perms::owner_read | fs::perms::owner_write);
#endif
    EXPECT_FALSE(fs::exists(file.string() + ".tmp"));
}

TEST_F(IdentityStorageTest, LoadsSameIdentityNextTime) {
    const auto created = loadOrCreateIdentity(file);
    const auto loaded = loadOrCreateIdentity(file);

    ASSERT_TRUE(created && loaded);
    EXPECT_EQ(loaded->userId(), created->userId());
}

TEST_F(IdentityStorageTest, RefusesDamagedFileAndKeepsIt) {
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << "too short";

    const auto identity = loadOrCreateIdentity(file);

    ASSERT_FALSE(identity);
    EXPECT_NE(identity.error().find(file.string()), std::string::npos);
    EXPECT_EQ(fs::file_size(file), std::string("too short").size());
}

TEST_F(IdentityStorageTest, RefusesFileWithExtraBytes) {
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << std::string(sizeof(protocol::Seed) + 1, 'x');

    EXPECT_FALSE(loadOrCreateIdentity(file));
}
