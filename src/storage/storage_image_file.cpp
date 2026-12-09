#include "storage_image_file.h"

#include <cerfcore/core/log.h>
#include <cerfcore/platform/host_error.h>

#include <cstdarg>
#include <cstdio>
#include <utility>

namespace cerfcore {

StorageImageFile::StorageImageFile(UserErrorFn user_error) : user_error_(std::move(user_error)) {}

bool StorageImageFile::Open(std::string owner, const std::string& path, uint64_t size, host_platform::FileMode mode) {
    owner_ = std::move(owner);
    path_  = path;
    if (!file_.Open(path, mode)) {
        Refuse("%s: cannot open '%s' (error %u)", owner_.c_str(), path.c_str(), host_platform::LastErrorCode());
    }
    uint64_t bytes = 0;
    if (!file_.Size(bytes)) Refuse("%s: cannot read the size of '%s'", owner_.c_str(), path.c_str());
    if (bytes == 0u) {
        LOG(Boot, "%s: created '%s' (%llu bytes)\n", owner_.c_str(), path.c_str(), static_cast<unsigned long long>(size));
        return true;
    }
    if (bytes != size) {
        Refuse("%s: '%s' holds %llu bytes; the part holds %llu", owner_.c_str(), path.c_str(),
               static_cast<unsigned long long>(bytes), static_cast<unsigned long long>(size));
    }
    LOG(Boot, "%s: using '%s'\n", owner_.c_str(), path.c_str());
    return false;
}

void StorageImageFile::Bind(std::string owner, const std::string& path, uint8_t* image, uint32_t size,
                            host_platform::FileMode mode) {
    if (Open(std::move(owner), path, size, mode)) {
        WriteAt(0u, image, size);
    } else {
        ReadAt(0u, image, size);
    }
}

void StorageImageFile::ReadAt(uint64_t offset, uint8_t* dst, uint32_t length) {
    uint32_t done = 0u;
    if (!file_.SeekTo(offset) || !file_.Read(dst, length, done) || done != length) {
        Refuse("%s: read of %u bytes at %llu from '%s' failed", owner_.c_str(), length,
               static_cast<unsigned long long>(offset), path_.c_str());
    }
}

void StorageImageFile::WriteAt(uint64_t offset, const uint8_t* src, uint32_t length) {
    if (!file_.SeekTo(offset) || !file_.WriteAll(src, length)) {
        Refuse("%s: write of %u bytes at %llu to '%s' failed", owner_.c_str(), length,
               static_cast<unsigned long long>(offset), path_.c_str());
    }
}

void StorageImageFile::Refuse(const char* format, ...) {
    char    message[1024];
    va_list args;
    va_start(args, format);
    std::vsnprintf(message, sizeof(message), format, args);
    va_end(args);
    user_error_(message);
}

}
