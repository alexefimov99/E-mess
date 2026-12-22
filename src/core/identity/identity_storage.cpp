#include "identity_storage.h"

#include <fstream>


namespace fs = std::filesystem;

namespace {
std::expected<protocol::KeyPair, std::string> loadIdentity(const fs::path& file) {
    std::ifstream input(file, std::ios::binary);
    protocol::Seed seed;
    input.read(reinterpret_cast<char*>(seed.data()), seed.size());
    if (input.gcount() != static_cast<std::streamsize>(seed.size()) || input.peek() != std::ifstream::traits_type::eof()) {
        return std::unexpected("The key file is damaged: " + file.string());
    }
    return protocol::KeyPair::fromSeed(seed);
}

std::expected<protocol::KeyPair, std::string> createIdentity(const fs::path& file) {
    const protocol::KeyPair key_pair = protocol::KeyPair::generate();
    const fs::path temp_file = file.string() + ".tmp";
    std::error_code error;
    fs::create_directories(file.parent_path(), error);

    {
        std::ofstream output(temp_file, std::ios::binary | std::ios::trunc);
        fs::permissions(temp_file, fs::perms::owner_read | fs::perms::owner_write, error);
        output.write(reinterpret_cast<const char*>(key_pair.seed().data()), key_pair.seed().size());
        if (!output || error) {
            return std::unexpected("Can't write the key file: " + temp_file.string());
        }
    }

    fs::rename(temp_file, file, error);
    if (error) {
        return std::unexpected("Can't write the key file: " + file.string());
    }
    return key_pair;
}
}  // namespace

std::expected<protocol::KeyPair, std::string> loadOrCreateIdentity(const fs::path& file) {
    std::error_code error;
    return fs::exists(file, error) ? loadIdentity(file) : createIdentity(file);
}
