#ifndef IDENTITY_STORAGE_H
#define IDENTITY_STORAGE_H

#include "protocol/identity.h"

#include <expected>
#include <filesystem>
#include <string>


// TODO: Encrypt the key file with the master password
std::expected<protocol::KeyPair, std::string> loadOrCreateIdentity(const std::filesystem::path& file);

#endif  // IDENTITY_STORAGE_H
